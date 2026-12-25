//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  link_move.cpp
//
//  Link moves: walking, jumping, swimming, slopes, rafts, conveyors, and what he pushes and unlocks.
//  (part of link.cpp until X.18)
//
//--------------------------------------------------------

#include "link_local.h"

// 2.55/3.0: a Roc's Feather's jump (upstream do_jump): with its flag 1 ("Jump is Power/100") the
// power itself, which can be past the 255 itemdata keeps
static int q30_roc_jump_fall(int itemid)
{
    int power = itemsbuf[itemid].power;

    if(q30_active())
    {
        const Q30ItemRec *r = q30_item_rec(itemid);

        if(r && r->power > 255 && power == 255)     // (unless a script changed it)
            power = (int)r->power;

        if(itemsbuf[itemid].flags & ITEM_FLAG1)
            return power;
    }

    return FEATHERJUMP*(power+2);
}

// upstream's did_passive_jump: after a passive jump the feather's button use doesn't jump again
// that frame
static bool q30_did_passive_jump = false;

// 2.55/3.0, each frame before gravity (upstream's animate): on the ground his air jumps and coyote time
// start over; then the feather whose button is held, and a flag 6 feather's jump once it is let go of
void LinkClass::q30_jump_frame()
{
    if(fall == 0 && q30_is_standing())
    {
        q30_jump_count = q30_coyote = q30_hover_rest = 0;
        q30_hover_out = false;
    }
    else if(q30_coyote < 65535)
        ++q30_coyote;

    q30_rocs_held = q30_rocs_pressed();

    if(q30_rocs_jumped < 0)
        return;

    if(q30_rocs_jumped != q30_rocs_held)
        q30_rocs_released = true;

    if(!q30_rocs_released)
        return;

    if(fall < 0 && (itemsbuf[q30_rocs_jumped].flags & Q30_ITEM_FLAG6))
    {
        const int loss = (int)(itemsbuf[q30_rocs_jumped].misc6 / 100);  // 0: all of it
        fall = loss && fall + loss < 0 ? fall + loss : 0;
    }

    if(fall >= 0)
    {
        q30_rocs_jumped = -1;
        q30_rocs_released = false;
    }
}

// 2.55/3.0: upstream's do_jump, for a feather's button use and (passive, jumpid -1) from
// handle_passive_buttons before the item buttons: a Roc's Feather with buttons in its attribute 2
// jumps when one of them is pressed, whether it is on a button or not. He jumps from the ground, within
// the feather's coyote time after leaving it, or in the air while it has extra jumps left. Upstream
// checks the cooldown before it knows the feather, so a passive jump doesn't wait for it (it starts
// it); the item's script runs unless qr_ACTIVE_SHIELD_PASSIVE_ROC_NO_SCRIPT.
bool LinkClass::q30_do_jump(int jumpid, bool passive)
{
    if(passive)
        q30_did_passive_jump = false;
    else if(q30_did_passive_jump)
        return false;

    if(!q30_active() || q30_nomove_action() || q30_drown_water(true))
        return false;

    if(jumpid < 0)
        jumpid = current_item_id(itype_rocs);

    if(jumpid < 0 || (charging && !q30_quest_rule(590))     // qr_ALLOW_JUMP_WHILE_CHARGING
       || inlikelike || !q30_item_jinx_ok(jumpid, false))
        return false;

    const bool standing = q30_is_standing();
    const bool coyote = !standing && q30_coyote < zc_min(65535, (int)itemsbuf[jumpid].misc5);

    if(!standing && !coyote && q30_jump_count >= itemsbuf[jumpid].misc1)
        return false;

    if(!q30_bunny_allows(jumpid) || !checkmagiccost(jumpid))
    {
        q30_item_error();
        return false;
    }

    const byte intbtn = (byte)(itemsbuf[jumpid].misc2 & 0xFF);

    if(passive && (!intbtn || !q30_btn_pressed(intbtn)))
        return false;

    paymagiccost(jumpid);
    q30_start_cooldown(jumpid);

    if(itemsbuf[jumpid].flags & Q30_ITEM_FLAG6)
    {
        q30_rocs_jumped = jumpid;
        q30_rocs_released = false;
    }

    if(!standing)
    {
        if(!coyote)
            ++q30_jump_count;

        fall = 0;

        if(hoverclk)
        {
            q30_hover_rest = q30_hover_land_only() ? hoverclk : 0;
            hoverclk = 0;
        }
    }

    setFall(fall - q30_roc_jump_fall(jumpid));
    q30_coyote = 65535;     // jumped: no coyote time
    q30_set_sv_ladder(false);

    // Reset the ladder, unless on an unwalkable combo
    if((ladderx || laddery) && !(_walkflag(ladderx,laddery,0)))
        reset_ladder();

    if(itemsbuf[jumpid].usesound)
        sfx(itemsbuf[jumpid].usesound,pan(int(x)));

    if(passive)
    {
        q30_did_passive_jump = true;
        q30_btn_take(intbtn);

        if(!q30_shield_roc_no_script())
            q30_item_action_script(jumpid, true);
    }

    return true;
}

void LinkClass::do_hopping()
{
    do_lens();
    
    if(hopclk==0xFF) //|| (diagonalMovement && hopclk >= 0xFF) ))                                         // swimming
			//Possible fix for exiting water in diagonal movement. -Z
    {
        if(q30_active())
            q30_tick_diving();      // 2.55/3.0: the flippers' button and dive length
        else if(diveclk>0)
            --diveclk;
        else if(DrunkrAbtn())
        {
            bool global_diving=q30_no_diving();     // (2.55/3.0: the flippers' flag 1)
            bool screen_diving=(tmpscr->flags5&fTOGGLEDIVING) != 0;
            
            if(global_diving==screen_diving)
                diveclk=80;
        }
        
        if((!(int(x)&7) && !(int(y)&7)) || diagonalMovement || q30_no_gridlock())
        {
            q30_set_swim();
            hopclk = 0;

            if(!q30_is_side_swim())
            {
                charging = attackclk = 0;
                tapping = false;
            }
        }
        else
        {
            linkstep();
            
            if(diveclk<=30 || (frame&1))
            {
                switch(dir)
                {
                case up:
                    y -= 1;
                    break;
                    
                case down:
                    y += 1;
                    break;
                    
                case left:
                    x -= 1;
                    break;
                    
                case right:
                    x += 1;
                    break;
                }
            }
        }
    }
    else                                                      // hopping in or out (need to separate the cases...)
    {
        // (2.55/3.0's quick solid water hops go at Link's walking speed: in every 100 frames the
        // step rate's number of pixels, animated once a frame; any other hop a pixel a frame)
        int q30_hop_steps = 1;

        if(q30_fast_water_hops())
        {
            const int rate = q30_steprate + q30_step_boost, f = (frame - q30_game_frame_base) % 100;
            q30_hop_steps = ((f + 1) * rate) / 100 - (f * rate) / 100;
        }

        if(diagonalMovement||q30_no_gridlock())
        for(int q30_hop = 0; q30_hop < q30_hop_steps; ++q30_hop)
        {
            auto linkstep = [&]() { if(!q30_hop) this->linkstep(); };

            if(hopclk==1) //hopping out
		    //>= 1 possible fix for getting stuck on land edges. 
		//No, this is not a clock. it's a type. 1 == out, 2 == in. 
            {
                if(hopdir!=-1) dir=hopdir;
                
                landswim=0;
                
                if(dir==up)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(iswater(MAPCOMBO(x,y+(bigHitbox?0:8)-1)) && !iswater(MAPCOMBO(x+8,y+(bigHitbox?0:8)-1)) && !iswater(MAPCOMBO(x+15,y+(bigHitbox?0:8)-1)))
                        sidestep=1;
                    else if(!iswater(MAPCOMBO(x,y+(bigHitbox?0:8)-1)) && !iswater(MAPCOMBO(x+7,y+(bigHitbox?0:8)-1)) && iswater(MAPCOMBO(x+15,y+(bigHitbox?0:8)-1)))
                        sidestep=2;
                        
                    if(sidestep==1) x++;
                    else if(sidestep==2) x--;
                    else y--;
                    
                    if(!iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&!iswater(MAPCOMBO(int(x),int(y)+15)))
                    {
                        hopclk=0;
                        diveclk=0;
                        action=none;
                        hopdir=-1;
                    }
                }
                
                if(dir==down)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(iswater(MAPCOMBO(x,y+16)) && !iswater(MAPCOMBO(x+8,y+16)) && !iswater(MAPCOMBO(x+15,y+16)))
                        sidestep=1;
                    else if(!iswater(MAPCOMBO(x,y+16)) && !iswater(MAPCOMBO(x+7,y+16)) && iswater(MAPCOMBO(x+15,y+16)))
                        sidestep=2;
                        
                    if(sidestep==1) x++;
                    else if(sidestep==2) x--;
                    else y++;
                    
                    if(!iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&!iswater(MAPCOMBO(int(x),int(y)+15)))
                    {
                        hopclk=0;
                        diveclk=0;
                        action=none;
                        hopdir=-1;
                    }
                }
                
                if(dir==left)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(iswater(MAPCOMBO(x-1,y+(bigHitbox?0:8))) && !iswater(MAPCOMBO(x-1,y+(bigHitbox?8:12))) && !iswater(MAPCOMBO(x-1,y+15)))
                        sidestep=1;
                    else if(!iswater(MAPCOMBO(x-1,y+(bigHitbox?0:8))) && !iswater(MAPCOMBO(x-1,y+(bigHitbox?7:11))) && iswater(MAPCOMBO(x-1,y+15)))
                        sidestep=2;
                        
                    if(sidestep==1) y++;
                    else if(sidestep==2) y--;
                    else x--;
                    
                    if(!iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&!iswater(MAPCOMBO(int(x)+15,int(y)+8)))
                    {
                        hopclk=0;
                        diveclk=0;
                        action=none;
                        hopdir=-1;
                    }
                }
                
                if(dir==right)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(iswater(MAPCOMBO(x+16,y+(bigHitbox?0:8))) && !iswater(MAPCOMBO(x+16,y+(bigHitbox?8:12))) && !iswater(MAPCOMBO(x+16,y+15)))
                        sidestep=1;
                    else if(!iswater(MAPCOMBO(x+16,y+(bigHitbox?0:8))) && !iswater(MAPCOMBO(x+16,y+(bigHitbox?7:11))) && iswater(MAPCOMBO(x+16,y+15)))
                        sidestep=2;
                        
                    if(sidestep==1) y++;
                    else if(sidestep==2) y--;
                    else x++;
                    
                    if(!iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&!iswater(MAPCOMBO(int(x)+15,int(y)+8)))
                    {
                        hopclk=0;
                        diveclk=0;
                        action=none;
                        hopdir=-1;
                    }
                }
            }
            
            if(hopclk==2) //hopping in
            {
                landswim=0;
                
                if(dir==up)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(!iswater(MAPCOMBO(x,y+(bigHitbox?0:8)-1)) && iswater(MAPCOMBO(x+8,y+(bigHitbox?0:8)-1)) && iswater(MAPCOMBO(x+15,y+(bigHitbox?0:8)-1)))
                        sidestep=1;
                    else if(iswater(MAPCOMBO(x,y+(bigHitbox?0:8)-1)) && iswater(MAPCOMBO(x+7,y+(bigHitbox?0:8)-1)) && !iswater(MAPCOMBO(x+15,y+(bigHitbox?0:8)-1)))
                        sidestep=2;
                        
                    if(sidestep==1) x++;
                    else if(sidestep==2) x--;
                    else y--;
                    
                    if(iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&iswater(MAPCOMBO(int(x),int(y)+15)))
                    {
                        hopclk=0xFF;
                        diveclk=0;
                        q30_set_swim();
                    }
                }
                
                if(dir==down)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(!iswater(MAPCOMBO(x,y+16)) && iswater(MAPCOMBO(x+8,y+16)) && iswater(MAPCOMBO(x+15,y+16)))
                        sidestep=1;
                    else if(iswater(MAPCOMBO(x,y+16)) && iswater(MAPCOMBO(x+7,y+16)) && !iswater(MAPCOMBO(x+15,y+16)))
                        sidestep=2;
                        
                    if(sidestep==1) x++;
                    else if(sidestep==2) x--;
                    else y++;
                    
                    if(iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&iswater(MAPCOMBO(int(x),int(y)+15)))
                    {
                        hopclk=0xFF;
                        diveclk=0;
                        reset_swordcharge();
                        q30_set_swim();
                    }
                }
                
                if(dir==left)
                {
                    linkstep();
                    linkstep();
                    int sidestep=0;
                    
                    if(!iswater(MAPCOMBO(x-1,y+(bigHitbox?0:8))) && iswater(MAPCOMBO(x-1,y+(bigHitbox?8:12))) && iswater(MAPCOMBO(x-1,y+15)))
                        sidestep=1;
                    else if(iswater(MAPCOMBO(x-1,y+(bigHitbox?0:8))) && iswater(MAPCOMBO(x-1,y+(bigHitbox?7:11))) && !iswater(MAPCOMBO(x-1,y+15)))
                        sidestep=2;
                        
                    if(sidestep==1) y++;
                    else if(sidestep==2) y--;
                    else x--;
                    
                    if(iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&iswater(MAPCOMBO(int(x)+15,int(y)+8)))
                    {
                        hopclk=0xFF;
                        diveclk=0;
                        q30_set_swim();
                    }
                }
                
                if(dir==right)
                {
                    linkstep();
                    linkstep();
                    
                    int sidestep=0;
                    
                    if(!iswater(MAPCOMBO(x+16,y+(bigHitbox?0:8))) && iswater(MAPCOMBO(x+16,y+(bigHitbox?8:12))) && iswater(MAPCOMBO(x+16,y+15)))
                        sidestep=1;
                    else if(iswater(MAPCOMBO(x+16,y+(bigHitbox?0:8))) && iswater(MAPCOMBO(x+16,y+(bigHitbox?7:11))) && !iswater(MAPCOMBO(x+16,y+15)))
                        sidestep=2;
                        
                    if(sidestep==1) y++;
                    else if(sidestep==2) y--;
                    else x++;
                    
                    if(iswater(MAPCOMBO(int(x),int(y)+(bigHitbox?0:8)))&&iswater(MAPCOMBO(int(x)+15,int(y)+8)))
                    {
                        hopclk=0xFF;
                        diveclk=0;
                        q30_set_swim();
                    }
                }
            }
            
        }
        else
        {
            if(dir<left ? !(int(x)&7) && !(int(y)&15) : !(int(x)&15) && !(int(y)&7))
            {
                action = none;
                hopclk = 0;
                diveclk = 0;
                
                if(iswater(MAPCOMBO(int(x),int(y)+8)))
                {
                    // hopped in
                    attackclk = charging = spins = 0;
                    q30_set_swim();
                }
            }
            else
            {
                linkstep();
                linkstep();
                
                if(++link_count>(16*link_animation_speed))
                    link_count=0;
                    
                int xofs2 = int(x)&15;
                int yofs2 = int(y)&15;
                int s = 1 + (frame&1);
                
                switch(dir)
                {
                case up:
                    if(yofs2<3 || yofs2>13) --y;
                    else y-=s;
                    
                    break;
                    
                case down:
                    if(yofs2<3 || yofs2>13) ++y;
                    else y+=s;
                    
                    break;
                    
                case left:
                    if(xofs2<3 || xofs2>13) --x;
                    else x-=s;
                    
                    break;
                    
                case right:
                    if(xofs2<3 || xofs2>13) ++x;
                    else x+=s;
                    
                    break;
                }
            }
        }
    }
}

void LinkClass::do_rafting()
{
    int q30_raft_px = 1;    // pixels a step

    if(toogam)
    {
        action=none;
        return;
    }
    
    do_lens();
    
    linkstep();

    if(q30_active())    // 2.55/3.0: the raft's attribute 1 is its speed
    {
        const int raft = current_item_id(itype_raft);
        int step = raft < 0 ? 1 : vbound((int)itemsbuf[raft].misc1, -8, 5);
        const int every = step < 0 ? 1 << -step : 1;    // negative: a pixel each 2, 4, 8, ... frames

        if(step < 0)
            step = 1;

        if(step > 1)    // 2, 4, 8 or 16 pixels a frame, in places that far apart
        {
            q30_raft_px = 1 << (step - 1);
            x = int(x) & ~(q30_raft_px - 1);
            y = int(y) & ~(q30_raft_px - 1);
        }

        q30_raft_clk = (q30_raft_clk + 1) & 255;

        if(!step || q30_raft_clk % every)
            return;
    }
    
    if(!(int(x)&15) && !(int(y)&15))
    {
        // this sections handles switching to raft branches
        if((MAPFLAG(x,y)==mfRAFT_BRANCH||MAPCOMBOFLAG(x,y)==mfRAFT_BRANCH))
        {
            if(dir!=down && DrunkUp() && (isRaftFlag(nextflag(x,y,up,false))||isRaftFlag(nextflag(x,y,up,true))))
            {
                dir = up;
                goto skip;
            }
            
            if(dir!=up && DrunkDown() && (isRaftFlag(nextflag(x,y,down,false))||isRaftFlag(nextflag(x,y,down,true))))
            {
                dir = down;
                goto skip;
            }
            
            if(dir!=right && DrunkLeft() && (isRaftFlag(nextflag(x,y,left,false))||isRaftFlag(nextflag(x,y,left,true))))
            {
                dir = left;
                goto skip;
            }
            
            if(dir!=left && DrunkRight() && (isRaftFlag(nextflag(x,y,right,false))||isRaftFlag(nextflag(x,y,right,true))))
            {
                dir = right;
                goto skip;
            }
        }
        else if((MAPFLAG(x,y)==mfRAFT_BOUNCE||MAPCOMBOFLAG(x,y)==mfRAFT_BOUNCE))
        {
            if(dir == left) dir = right;
            else if(dir == right) dir = left;
            else if(dir == up) dir = down;
            else if(dir == down) dir = up;
        }
        
        
        if(!isRaftFlag(nextflag(x,y,dir,false))&&!isRaftFlag(nextflag(x,y,dir,true)))
        {
            if(dir<left) //going up or down
            {
                if((isRaftFlag(nextflag(x,y,right,false))||isRaftFlag(nextflag(x,y,right,true))))
                    dir=right;
                else if((isRaftFlag(nextflag(x,y,left,false))||isRaftFlag(nextflag(x,y,left,true))))
                    dir=left;
                else if(y>0 && y<160)
                    action=none;
            }
            else //going left or right
            {
                if((isRaftFlag(nextflag(x,y,down,false))||isRaftFlag(nextflag(x,y,down,true))))
                    dir=down;
                else if((isRaftFlag(nextflag(x,y,up,false))||isRaftFlag(nextflag(x,y,up,true))))
                    dir=up;
                else if(x>0 && x<240)
                    action=none;
            }
        }
    }
    
skip:

    switch(dir)
    {
    case up:
        if(int(x)&15)
        {
            if(int(x)&8)
                x++;
            else x--;
        }
        else	y -= q30_raft_px;
        
        break;
        
    case down:
        if(int(x)&15)
        {
            if(int(x)&8)
                x++;
            else x--;
        }
        else y += q30_raft_px;
        
        break;
        
    case left:
        if(int(y)&15)
        {
            if(int(y)&8)
                y++;
            else y--;
        }
        else x -= q30_raft_px;
        
        break;
        
    case right:
        if(int(y)&15)
        {
            if(int(y)&8)
                y++;
            else y--;
        }
        else x += q30_raft_px;
        
        break;
    }
}

// 2.55/3.0 (upstream's newmove_slide): his step of dx, dy (0 and 0 with no way held) on icy floor, which it
// changes to the slide's. False: he isn't on ice, or hasn't qr_NEW_HERO_MOVEMENT2's walk, the only one that slides.
bool LinkClass::q30_ice_step(double dx, double dy, int push)
{
    if(!q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) || !q30_ice_slide(dx, dy, (q30_steprate + q30_step_boost) / 100.0))
        return false;

    if(!dx && !dy)
        return true;

    if(action != swimming)
    {
        linkstep();

        if(charging == 0 && spins == 0 && q30_hz() == 0 && action == none && !(isSideview() && !ON_SIDEPLATFORM && !q30_on_svladder))
            action = walking;

        if(++link_count > (16 * link_animation_speed))
            link_count = 0;
    }
    else if(!(frame & 1))
        linkstep();

    if(charging != 0 && attack == wHammer)
        return true;

    if(!q30_move_xy(dx, dy, true))
        pushing = push + 1;

    x = fix(floor(double(x) * 10000 + 0.5) / 10000);
    y = fix(floor(double(y) * 10000 + 0.5) / 10000);
    return true;
}

// ... in a frame he can't walk in, an attack's or a stunned one (upstream's movehero(false)): he slides on, unless
// qr_PAUSE_ICE_SLIDING_WHILE_ATTACKING holds him while he attacks
void LinkClass::q30_slide_on(int push)
{
    if(q30_active() && q30_ice_sliding() && action != rafting && !(action == attacking && q30_quest_rule(573)))
        q30_ice_step(0, 0, push);
}

// Where Link got off the raft last (upstream's raftwarpx and raftwarpy; -1: he has left it since): a dock there
// doesn't take him in another direction again (qr_BETTER_RAFT)
int g_raft_x = -1, g_raft_y = -1;

void LinkClass::movelink()
{
    int xoff=int(x)&7;
    int yoff=int(y)&7;
    if(q30_no_gridlock())
    {
        xoff=0;
        yoff=0;
    }
    int push=pushing;
    int oldladderx=-1000, oldladdery=-1000; // moved here because linux complains "init crosses goto ~Koopa
    pushing=0;

    if(q30_active() && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
        q30_ice_stop();

    if(q30_autowalk_frame() || q30_conv_walk())     // (3.0: a "Cutscene Effects" combo walks him; 2.55/3.0: a flag 6 conveyor)
    {
        q30_ice_stop();
        return;
    }

    if(q30_link_stunned())
    {
        q30_slide_on(push);
        return;
    }

    if(q30_pit_slide())     // 2.55/3.0 pits: the fall, or a pull he can't fight (upstream's pitslide)
        return;

    if(q30_active())
        q30_tick_diving();          // 2.55/3.0: the flippers' button and dive length
    else if(diveclk>0)
    {
        --diveclk;
    }
    else if(action==swimming && !q30_can_side_swim())
    {
        bool global_diving=q30_no_diving();     // (2.55/3.0: the flippers' flag 1)
        bool screen_diving=(tmpscr->flags5&fTOGGLEDIVING) != 0;
        
        if(DrunkrAbtn()&&(global_diving==screen_diving))
        {
            diveclk=80;
        }
    }
    
    if(action==rafting)
    {
        do_rafting();
        
        if(action==rafting)
        {
            return;
        }
        
        g_raft_x = int(x);
        g_raft_y = int(y);
        setEntryPoints(x,y);
    }
    
    int olddirectwpn = directWpn; // To be reinstated if startwpn() fails
    int btnwpn = -1;
    
    //&0xFFF removes the "bow & arrows" bitmask
    //The Quick Sword is allowed to interrupt attacks.
    // (2.55/3.0: the Quick Sword is the swinging sword's or wand's flag 5)
    if((!attackclk && action!=attacking) || ((attack==wSword || attack==wWand) &&
        q30_quick_sword((directWpn>-1 && (itemsbuf[directWpn].family==itype_sword || itemsbuf[directWpn].family==itype_wand))
                        ? directWpn : current_item_id(attack==wSword ? itype_sword : itype_wand))))
    {
        if(DrunkrBbtn())
        {
            btnwpn=getItemFamily(itemsbuf,Bwpn&0xFFF);
            dowpn = Bwpn&0xFFF;
            directWpn = directItemB;
        }
        else if(DrunkrAbtn())
        {
            btnwpn=getItemFamily(itemsbuf,Awpn&0xFFF);
            dowpn = Awpn&0xFFF;
            directWpn = directItemA;
        }
        else if(q30_use_x_button() && Xwpn > 0 && rEx1btn())
        {
            btnwpn=getItemFamily(itemsbuf,Xwpn&0xFFF);
            dowpn = Xwpn&0xFFF;
            directWpn = directItemX;
        }
        else if(q30_use_y_button() && Ywpn > 0 && rEx2btn())
        {
            btnwpn=getItemFamily(itemsbuf,Ywpn&0xFFF);
            dowpn = Ywpn&0xFFF;
            directWpn = directItemY;
        }
        
        if(directWpn > 255) directWpn = 0;

        // 2.55/3.0: an item "disabled in sideview water" acts as if its button wasn't pressed
        if(btnwpn > -1 && q30_is_side_swim() && q30_item_flag(directWpn > -1 ? directWpn : dowpn, 1UL << 25))
        {
            directWpn = olddirectwpn;
            btnwpn = -1;
            dowpn = -1;
        }

        // 2.55/3.0: so does an item on cooldown (upstream's can_be_used)
        if(btnwpn > -1 && q30_active() && q30_on_cooldown(directWpn > -1 ? directWpn : dowpn > -1 ? dowpn : current_item_id(btnwpn)))
        {
            directWpn = olddirectwpn;
            btnwpn = -1;
            dowpn = -1;
            did_scriptb = false;
        }

        // The Quick Sword only allows repeated sword or wand swings.
        if(action==attacking && ((attack==wSword && btnwpn!=itype_sword) || (attack==wWand && btnwpn!=itype_wand)))
            btnwpn=-1;
    }
    
    // (2.55/3.0: an item flagged immune to jinxes works through them, upstream's checkitem_jinx)
    if(can_attack() && (directWpn>-1 ? itemsbuf[directWpn].family==itype_sword : current_item(itype_sword)) && q30_item_jinx_ok(directWpn>-1 ? directWpn : current_item_id(itype_sword), true) && btnwpn==itype_sword && charging==0)
    {
        
        attackid=directWpn>-1 ? directWpn : current_item_id(itype_sword);
	if(q30_active() ? !q30_swing_refused(attackid, Q30_PAID_SWORD) : (checkmagiccost(attackid) || (get_bit(extra_rules, er_MAGICCOSTSWORD) == 0)))
		//2.50.2 quests may have had a magic cost only on sword beams. Need to add this to the Item Editor in 2.54+ 
		//as a flag on sword class items (Beams Use Magic, Sword Blade Uses Magic)
	{
		action=attacking;
		attack=wSword;
		attackclk=0;
		q30_start_cooldown(attackid);    // (2.55/3.0: the sword's cooldown starts as it swings, upstream)
		sfx(itemsbuf[(q30_active() || directWpn>-1) ? attackid : current_item_id(itype_sword)].usesound, pan(int(x)));
        
		if(dowpn>-1 && itemsbuf[dowpn].script!=0 && !did_scripta && !q30_item_script_busy(dowpn))
		{
			if(!checkmagiccost(dowpn))
				q30_item_error();	// (2.55/3.0)
			else
			{
				q30_use_item_script(dowpn);
				did_scripta=true;
			}
		}
	}
    }
    else
    {
        did_scripta=false;
    }
    
    int wx=x;
    int wy=y-q30_fz();
    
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
    
    do_lens();
    
    WalkflagInfo info;
    
    if(can_attack() && (btnwpn>itype_sword ? q30_item_jinx_ok(directWpn>-1 ? directWpn : current_item_id(btnwpn), false) : itemclk==0) && btnwpn>itype_sword && charging==0 && btnwpn!=itype_rupee) // This depends on item 0 being a rupee...
    {
        bool paidmagic = false;
        
        if(btnwpn==itype_wand && (directWpn>-1 ? (!item_disabled(directWpn) ? itemsbuf[directWpn].family==itype_wand : false) : current_item(itype_wand)))
        {
            attackid=directWpn>-1 ? directWpn : current_item_id(itype_wand);

            if(!q30_swing_refused(attackid, Q30_PAID_WAND))
            {
                action=attacking;
                attack=wWand;
                attackclk=0;
                q30_start_cooldown(attackid);   // (2.55/3.0, upstream)
            }
        }
        else if((btnwpn==itype_hammer)&&!(action==attacking && attack==wHammer)
                && (directWpn>-1 ? (!item_disabled(directWpn) ? itemsbuf[directWpn].family==itype_hammer : false) : current_item(itype_hammer)) && !checkmagiccost(dowpn) && q30_active())
            q30_item_error();   // (2.55/3.0: a hammer Link can't pay for isn't used otherwise)
        else if((btnwpn==itype_hammer)&&!(action==attacking && attack==wHammer)
                && (directWpn>-1 ? (!item_disabled(directWpn) ? itemsbuf[directWpn].family==itype_hammer : false) : current_item(itype_hammer)) && checkmagiccost(dowpn))
        {
            paymagiccost(dowpn);
            q30_start_cooldown(dowpn);      // (2.55/3.0, upstream)
            paidmagic = true;
            action=attacking;
            attack=wHammer;
            attackid=directWpn>-1 ? directWpn : current_item_id(itype_hammer);
            attackclk=0;
        }
        else if((btnwpn==itype_candle)&&!(action==attacking && attack==wFire)
                && (directWpn>-1 ? (!item_disabled(directWpn) ? itemsbuf[directWpn].family==itype_candle : false) : current_item(itype_candle)))
        {
            action=attacking;
            attack=wFire;
            attackid=directWpn>-1 ? directWpn : current_item_id(itype_candle);
            attackclk=0;
        }
        else if((btnwpn==itype_cbyrna)&&!(action==attacking && attack==wCByrna)
                && (directWpn>-1 ? (!item_disabled(directWpn) ? itemsbuf[directWpn].family==itype_cbyrna : false) : current_item(itype_cbyrna)))
        {
            attackid=directWpn>-1 ? directWpn : current_item_id(itype_cbyrna);

            if(!q30_swing_refused(attackid, Q30_PAID_BYRNA))
            {
                action=attacking;
                attack=wCByrna;
                attackclk=0;
            }
        }
        else
        {
            paidmagic = startwpn(directWpn>-1 ? directWpn : current_item_id(btnwpn));
            
            if(paidmagic)
            {
                if(action==casting || action==drowning)
                {
                    ;
                }
                else
                {
                    action=attacking;
                    attackclk=0;
                    attack=none;
                    
                    if(btnwpn==itype_brang)
                    {
                        attack=wBrang;
                    }
                }
            }
            else
            {
                // Weapon not started: directWpn should be reset to prev. value.
                directWpn = olddirectwpn;
            }
        }
        
        if(dowpn>-1 && itemsbuf[dowpn].script!=0 && !did_scriptb && !paidmagic && !checkmagiccost(dowpn) && !q30_item_script_busy(dowpn))
            q30_item_error();   // (2.55/3.0)
        else if(dowpn>-1 && itemsbuf[dowpn].script!=0 && !did_scriptb && (paidmagic || checkmagiccost(dowpn)) && !q30_item_script_busy(dowpn))
        {
            // Only charge for magic if item's magic cost wasn't already charged
            // for the item's main use.
            if(!paidmagic && attack!=wWand)
                paymagiccost(dowpn);

            q30_use_item_script(dowpn);
            did_scriptb=true;
        }
        
        if(action==casting || action==drowning)
        {
            return;
        }
    }
    else
    {
        did_scriptb=false;
    }
    
    // 2.55/3.0: up or down onto a sideview ladder (upstream's movehero; a 2.53 quest never asks,
    // as the drunk inputs draw random numbers)
    if(q30_active() && action!=swimming && !q30_is_side_swim() && !q30_on_svladder)
    {
        if(DrunkUp() && q30_can_sv_ladder())
            q30_set_sv_ladder(true);
        else if(DrunkDown() && q30_can_sv_ladder(true))
        {
            y+=1;
            q30_set_sv_ladder(true);
        }
    }

    q30_conv_face();    // (2.55/3.0: a flag 3 conveyor's facing)

    if(attackclk || action==attacking)
    {
        q30_conv_face();
        bool attacked = doattack();
        
        // This section below interferes with script-setting Link->Dir, so it comes after doattack
        if(q30_active() && q30_conv_forcedir > -1 && !spins)
            q30_conv_face();
        else if(!inlikelike && attackclk>4 && (attackclk&3)==0 && charging==0 && spins==0 && !q30_is_side_swim())
        {
            if((xoff==0)||diagonalMovement)
            {
                if(DrunkUp()) dir=up;
                
                if(DrunkDown()) dir=down;
            }
            
            if((yoff==0)||diagonalMovement)
            {
                if(DrunkLeft()) dir=left;
                
                if(DrunkRight()) dir=right;
            }
        }
        
        if(attacked && (charging==0 && spins<=5) && jumping<1 && !q30_is_side_swim())
        {
            q30_slide_on(push);
            return;
        }
        else if(!(attacked))
        {
            // Spin attack - change direction
            if(spins>1)
            {
                spins--;
                
                if(spins%5==0)
                {
                    const int q30_id = (q30_active() && q30_spin_scroll > -1) ? q30_spin_scroll
                                       : current_item_id(spins >5 ? itype_spinscroll2 : itype_spinscroll);

                    if(!q30_active() || q30_id > -1)
                        sfx(itemsbuf[q30_id].usesound,pan(int(x)));
                }
                    
                attackclk=1;
                
                switch(dir)
                {
                case up:
                    dir=left;
                    break;
                    
                case right:
                    dir=up;
                    break;
                    
                case down:
                    dir=right;
                    break;
                    
                case left:
                    dir=down;
                    break;
                }
                
                q30_slide_on(push);
                return;
            }
            else
            {
                spins=0;
            }
            
            action = q30_is_side_swim() ? swimming : none;
            attackclk=0;
            charging=0;
        }
    }

    if(action==walking) //still walking
    {
        if(!DrunkUp() && !DrunkDown() && !DrunkLeft() && !DrunkRight() && !autostep)
        {
            action=(attackclk>0 ? attacking : none);
            link_count=-1;

            if(q30_active())    // 2.55/3.0 ice: he slides on
                q30_ice_step(0, 0, push);

            return;
        }
        
        autostep=false;
        
        if(!diagonalMovement)
        {
            // 2.55/3.0 without qr_NEW_HERO_MOVEMENT: off the grid upstream looks ahead by
            // hero_newstep (1.5 to start; whole pixels as zfix's getInt), trying less where that's
            // blocked and keeping the step that fit; the step itself stays 2.53's
            if(q30_active() && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT) && !q30_is_side_swim()
               && ((yoff && (dir==up || dir==down)) || (xoff && (dir==left || dir==right))))
            {
                auto px = [](double v) { return (int)(v < 0 ? ceil(v - 0.5) : floor(v + 0.5)); };
                double ts = q30_hero_newstep, tx = double(x), ty = double(y);

                while(true)
                {
                    if(dir==up)
                    {
                        info = walkflag(px(tx), px(ty+(bigHitbox?0:8)-ts), 2, up);
                        if(blockmoving)
                            info = info || walkflagMBlock(px(tx+8), px(ty+(bigHitbox?0:8)-ts));
                    }
                    else if(dir==down)
                    {
                        info = walkflag(px(tx), px(ty+15+ts), 2, down);
                        if(blockmoving)
                            info = info || walkflagMBlock(px(tx+8), px(ty+15+ts));
                    }
                    else if(dir==left)
                        info = walkflag(px(tx-ts), px(ty+(bigHitbox?0:8)), 1, left) || walkflag(px(tx-ts), px(ty+8), 1, left);
                    else
                        info = walkflag(px(tx+15+ts), px(ty+(bigHitbox?0:8)), 1, right) || walkflag(px(tx+15+ts), px(ty+8), 1, right);

                    execute(info);

                    if(!info.isUnwalkable())
                    {
                        q30_hero_newstep = ts;
                        x = tx;
                        y = ty;
                        move(dir);
                        return;
                    }

                    double &tc = (dir==up || dir==down) ? ty : tx;

                    if(tc != (int)tc)
                        tc = floor(tc);
                    else if(ts > 1)
                        ts = (ts != (int)ts) ? floor(ts) : ts - 1;
                    else
                    {
                        action=none;
                        return;
                    }
                }
            }

            if(dir==up&&yoff)
            {
                info = walkflag(x,y+(bigHitbox?0:8)-int(lsteps[int(y)&7]),2,up);
                if(blockmoving)
                    info = info || walkflagMBlock(x+8,y+(bigHitbox?0:8)-int(lsteps[int(y)&7]));
                execute(info);
                
                if(!info.isUnwalkable())
                {
                    move(up);
                }
                else
                {
                    action=none;
                }
                
                return;
            }
            
            if(dir==down&&yoff)
            {
                info = walkflag(x,y+15+int(lsteps[int(y)&7]),2,down);
                if(blockmoving)
                    info = info || walkflagMBlock(x+8,y+15+int(lsteps[int(y)&7]));
                execute(info);
                
                if(!info.isUnwalkable())
                {
                    move(down);
                }
                else
                {
                    action=none;
                }
                
                return;
            }
            
            if(dir==left&&xoff)
            {
                info = walkflag(x-int(lsteps[int(x)&7]),y+(bigHitbox?0:8),1,left) || walkflag(x-int(lsteps[int(x)&7]),y+8,1,left);
                execute(info);
                
                if(!info.isUnwalkable())
                {
                    move(left);
                }
                else
                {
                    action=none;
                }
                
                return;
            }
            
            if(dir==right&&xoff)
            {
                info = walkflag(x+15+int(lsteps[int(x)&7]),y+(bigHitbox?0:8),1,right) || walkflag(x+15+int(lsteps[int(x)&7]),y+8,1,right);
                execute(info);
                
                if(!info.isUnwalkable())
                {
                    move(right);
                }
                else
                {
                    action=none;
                }
                
                return;
            }
        }
	
    } // endif (action==walking)
    
    if((action!=swimming)&&(action!=casting)&&(action!=drowning) && charging==0 && spins==0 && jumping<1 && !q30_is_side_swim())
    {
        action=none;
    }

    if(q30_is_side_swim())      // 2.55/3.0 sideview swimming
    {
        q30_side_swim_move(push);
        return;
    }

    // (with diagonal movement upstream's moveheroOld never looks at the gridlock rule, so
    // qr_NEW_HERO_MOVEMENT alone already means moveOld2's walk at the hero's step rate)
    // (upstream's movehero, or moveheroOld's moveOld2 under qr_NEW_HERO_MOVEMENT, takes a
    // swimming Link too; without either rule he swims as in 2.53)
    if((q30_no_gridlock() || (diagonalMovement && q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT)))
       && (action!=swimming || q30_new_hero_movement()) && action!=casting && action!=drowning && (!(ladderx+laddery) || q30_new_hero_movement()))
    {
        q30_free_walk(push);

        if(q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
            q30_conv_face();    // (upstream's newmove_slide)

        return;
    }

    if(diagonalMovement)
    {
        switch(holddir)
        {
        case up:
            if(!Up())
            {
                holddir=-1;
            }
            
            break;
            
        case down:
            if(!Down())
            {
                holddir=-1;
            }
            
            break;
            
        case left:
            if(!Left())
            {
                holddir=-1;
            }
            
            break;
            
        case right:
            if(!Right())
            {
                holddir=-1;
            }
            
            break;
            
        default:
            break;
        } //end switch
        
        if(DrunkUp()&&(holddir==-1||holddir==up))
        {
            if(isdungeon() && (x<=26 || x>=214) && !get_bit(quest_rules,qr_FREEFORM) && !toogam)
            {
            }
            else
            {
                if(charging==0 && spins==0)
                {
                    dir=up;
                }
                
                holddir=up;
                
                if(DrunkRight()&&shiftdir!=left)
                {
                    shiftdir=right;
                }
                else if(DrunkLeft()&&shiftdir!=right)
                {
                    shiftdir=left;
                }
                else
                {
                    shiftdir=-1;
                }
                
                //walkable if Ladder can be placed or is already placed vertically
                // (2.55/3.0: a ladder he only carries doesn't count, qr_OLD_LADDER_ITEM_SIDEVIEW off)
                if(isSideview() && !toogam && !((can_deploy_ladder() && (!q30_active() || q30_quest_rule(283))) || (ladderx && laddery && ladderdir==up)) && !q30_on_svladder)
                {
                    walkable=false;
                }
                else
                {
                    info = walkflag(x,y+(bigHitbox?0:8)-z3step,2,up);
                    
                    if(int(x) & 7)
                        info = info || walkflag(x+16,y+(bigHitbox?0:8)-z3step,1,up);
                    else if(blockmoving)
                        info = info || walkflagMBlock(x+16, y+(bigHitbox?0:8)-z3step);
                        
                    execute(info);
                    
                    if(info.isUnwalkable())
                    {
                        if(z3step==2)
                        {
                            z3step=1;
                            info = walkflag(x,y+(bigHitbox?0:8)-z3step,2,up);
                            
                            if(int(x)&7)
                                info = info || walkflag(x+16,y+(bigHitbox?0:8)-z3step,1,up);
                            else if(blockmoving)
                                info = info || walkflagMBlock(x+16, y+(bigHitbox?0:8)-z3step);
                                
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                walkable = false;
                            }
                            else
                            {
                                walkable=true;
                            }
                        }
                        else
                        {
                            walkable=false;
                        }
                    }
                    else
                    {
                        walkable = true;
                    }
                }
                
                int s=shiftdir;
                
                if(isdungeon() && (y<=26 || y>=134) && !get_bit(quest_rules,qr_FREEFORM))
                {
                    shiftdir=-1;
                }
                else
                {
                    if(s==left)
                    {
                        info = (walkflag(x-1,y+(bigHitbox?0:8),1,left)||walkflag(x-1,y+15,1,left));
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x-1,y+(bigHitbox?0:8)-1,1,left);
                            execute(info);
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                    else if(s==right)
                    {
                        info = walkflag(x+16,y+(bigHitbox?0:8),1,right)||walkflag(x+16,y+15,1,right);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x+16,y+(bigHitbox?0:8)-1,1,right);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                }
                
                move(up);
                shiftdir=s;
                
                if(!walkable)
                {
                    if(shiftdir==-1)
                    {
                        if(!_walkflag(x,   y+(bigHitbox?0:8)-1,1) &&
                                !_walkflag(x+8, y+(bigHitbox?0:8)-1,1) &&
                                _walkflag(x+15,y+(bigHitbox?0:8)-1,1))
                        {
                            if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x+15,y+(bigHitbox?0:8)-1))
                                sprite::move((fix)-1,(fix)0);
                        }
                        else
                        {
                            if(_walkflag(x,   y+(bigHitbox?0:8)-1,1) &&
                                    !_walkflag(x+7, y+(bigHitbox?0:8)-1,1) &&
                                    !_walkflag(x+15,y+(bigHitbox?0:8)-1,1))
                            {
                                if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x,y+(bigHitbox?0:8)-1))
                                    sprite::move((fix)1,(fix)0);
                            }
                            else
                            {
                                pushing=push+1;
                            }
                        }
                        
                        z3step=2;
                    }
                    else
                    {
                        pushing=push+1; // L: This makes solid damage combos and diagonal-triggered Armoses work.
                        z3step=2;
                    }
                }
                
                return;
            }
        }
        
        if(DrunkDown()&&(holddir==-1||holddir==down))
        {
            if(isdungeon() && (x<=26 || x>=214) && !get_bit(quest_rules,qr_FREEFORM) && !toogam)
            {
            }
            else
            {
                if(charging==0 && spins==0)
                {
                    dir=down;
                }
                
                holddir=down;
                
                if(DrunkRight()&&shiftdir!=left)
                {
                    shiftdir=right;
                }
                else if(DrunkLeft()&&shiftdir!=right)
                {
                    shiftdir=left;
                }
                else
                {
                    shiftdir=-1;
                }
                
                //bool walkable;
                if(isSideview() && !toogam && !q30_on_svladder)
                {
                    walkable=false;
                }
                else
                {
                    info = walkflag(x,y+15+z3step,2,down);
                    
                    if(int(x)&7)
                        info = info || walkflag(x+16,y+15+z3step,1,down);
                    else if(blockmoving)
                        info = info || walkflagMBlock(x+16, y+15+z3step);
                    
                    execute(info);
                    
                    if(info.isUnwalkable())
                    {
                        if(z3step==2)
                        {
                            z3step=1;
                            info = walkflag(x,y+15+z3step,2,down);
                            
                            if(int(x)&7)
                                info = info || walkflag(x+16,y+15+z3step,1,down);
                            else if(blockmoving)
                                info = info || walkflagMBlock(x+16, y+15+z3step);
                                
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                walkable = false;
                            }
                            else
                            {
                                walkable=true;
                            }
                        }
                        else
                        {
                            walkable=false;
                        }
                    }
                    else
                    {
                        walkable = true;
                    }
                }
                
                int s=shiftdir;
                
                if(isdungeon() && (y<=26 || y>=134) && !get_bit(quest_rules,qr_FREEFORM))
                {
                    shiftdir=-1;
                }
                else
                {
                    if(s==left)
                    {
                        info = walkflag(x-1,y+(bigHitbox?0:8),1,left)||walkflag(x-1,y+15,1,left);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x-1,y+16,1,left);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                    else if(s==right)
                    {
                        info = walkflag(x+16,y+(bigHitbox?0:8),1,right)||walkflag(x+16,y+15,1,right);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x+16,y+16,1,right);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                }
                
                move(down);
                shiftdir=s;
                
                if(!walkable)
                {
                    if(shiftdir==-1)
                    {
                        if(!_walkflag(x,   y+15+1,1)&&
                                !_walkflag(x+8, y+15+1,1)&&
                                _walkflag(x+15,y+15+1,1))
                        {
                            if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x+15,y+15+1))
                                sprite::move((fix)-1,(fix)0);
                        }
                        else if(_walkflag(x,   y+15+1,1)&&
                                !_walkflag(x+7, y+15+1,1)&&
                                !_walkflag(x+15,y+15+1,1))
                        {
                            if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x,y+15+1))
                                sprite::move((fix)1,(fix)0);
                        }
                        else //if(shiftdir==-1)
                        {
                            pushing=push+1;
                            
                            if(action!=swimming)
                            {
                            }
                        }
                        
                        z3step=2;
                    }
                    else
                    {
                        pushing=push+1; // L: This makes solid damage combos and diagonal-triggered Armoses work.
                        
                        if(action!=swimming)
                        {
                        }
                        
                        z3step=2;
                    }
                }
                
                return;
            }
        }
        
        if(DrunkLeft()&&(holddir==-1||holddir==left))
        {
            if(isdungeon() && (y<=26 || y>=134) && !get_bit(quest_rules,qr_FREEFORM) && !toogam)
            {
            }
            else
            {
                if(charging==0 && spins==0)
                {
                    dir=left;
                }
                
                holddir=left;
                
                if(DrunkUp()&&shiftdir!=down)
                {
                    shiftdir=up;
                }
                else if(DrunkDown()&&shiftdir!=up)
                {
                    shiftdir=down;
                }
                else
                {
                    shiftdir=-1;
                }
                
                //bool walkable;
                info = walkflag(x-z3step,y+(bigHitbox?0:8),1,left)||walkflag(x-z3step,y+8,1,left);
                
                if(int(y)&7)
                    info = info || walkflag(x-z3step,y+16,1,left);
                    
                execute(info);
                
                if(info.isUnwalkable())
                {
                    if(z3step==2)
                    {
                        z3step=1;
                        info = walkflag(x-z3step,y+(bigHitbox?0:8),1,left)||walkflag(x-z3step,y+8,1,left);
                        
                        if(int(y)&7)
                            info = info || walkflag(x-z3step,y+16,1,left);
                            
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            walkable = false;
                        }
                        else
                        {
                            walkable=true;
                        }
                    }
                    else
                    {
                        walkable=false;
                    }
                }
                else
                {
                    walkable = true;
                }
                
                int s=shiftdir;
                
                if((isdungeon() && (x<=26 || x>=214) && !get_bit(quest_rules,qr_FREEFORM)) || (isSideview() && !q30_on_svladder))
                {
                    shiftdir=-1;
                }
                else
                {
                    if(s==up)
                    {
                        info = walkflag(x,y+(bigHitbox?0:8)-1,2,up)||walkflag(x+15,y+(bigHitbox?0:8)-1,1,up);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x-1,y+(bigHitbox?0:8)-1,1,up);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                    else if(s==down)
                    {
                        info = walkflag(x,y+16,2,down)||walkflag(x+15,y+16,1,down);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x-1,y+16,1,down);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                }
                
                move(left);
                shiftdir=s;
                
                if(!walkable)
                {
                    if(shiftdir==-1)
                    {
                        int v1=bigHitbox?0:8;
                        int v2=bigHitbox?8:12;
                        
                        if(!_walkflag(x-1,y+v1,1)&&
                                !_walkflag(x-1,y+v2,1)&&
                                _walkflag(x-1,y+15,1))
                        {
                            if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x-1,y+15))
                                sprite::move((fix)0,(fix)-1);
                        }
                        else if(_walkflag(x-1,y+v1,  1)&&
                                !_walkflag(x-1,y+v2-1,1)&&
                                !_walkflag(x-1,y+15,  1))
                        {
                            if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x-1,y+v1))
                                sprite::move((fix)0,(fix)1);
                        }
                        else //if(shiftdir==-1)
                        {
                            pushing=push+1;
                            
                            if(action!=swimming)
                            {
                            }
                        }
                        
                        z3step=2;
                    }
                    else
                    {
                        pushing=push+1; // L: This makes solid damage combos and diagonal-triggered Armoses work.
                        
                        if(action!=swimming)
                        {
                        }
                        
                        z3step=2;
                    }
                }
                
                return;
            }
        }
        
        if(DrunkRight()&&(holddir==-1||holddir==right))
        {
            if(isdungeon() && (y<=26 || y>=134) && !get_bit(quest_rules,qr_FREEFORM) && !toogam)
            {
            }
            else
            {
                if(charging==0 && spins==0)
                {
                    dir=right;
                }
                
                holddir=right;
                
                if(DrunkUp()&&shiftdir!=down)
                {
                    shiftdir=up;
                }
                else if(DrunkDown()&&shiftdir!=up)
                {
                    shiftdir=down;
                }
                else
                {
                    shiftdir=-1;
                }
                
                //bool walkable;
                info = walkflag(x+15+z3step,y+(bigHitbox?0:8),1,right)||walkflag(x+15+z3step,y+8,1,right);
                
                if(int(y)&7)
                    info = info || walkflag(x+15+z3step,y+16,1,right);
                    
                execute(info);
                
                if(info.isUnwalkable())
                {
                    if(z3step==2)
                    {
                        z3step=1;
                        info = walkflag(x+15+z3step,y+(bigHitbox?0:8),1,right)||walkflag(x+15+z3step,y+8,1,right);
                        
                        if(int(y)&7)
                            info = info || walkflag(x+15+z3step,y+16,1,right);
                            
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            walkable = false;
                        }
                        else
                        {
                            walkable=true;
                        }
                    }
                    else
                    {
                        walkable=false;
                    }
                }
                else
                {
                    walkable = true;
                }
                
                int s=shiftdir;
                
                if((isdungeon() && (x<=26 || x>=214) && !get_bit(quest_rules,qr_FREEFORM)) || (isSideview() && !q30_on_svladder))
                {
                    shiftdir=-1;
                }
                else
                {
                    if(s==up)
                    {
                        info = walkflag(x,y+(bigHitbox?0:8)-1,2,up)||walkflag(x+15,y+(bigHitbox?0:8)-1,1,up);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x+16,y+(bigHitbox?0:8)-1,1,up);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                    else if(s==down)
                    {
                        info = walkflag(x,y+16,2,down)||walkflag(x+15,y+16,1,down);
                        execute(info);
                        
                        if(info.isUnwalkable())
                        {
                            shiftdir=-1;
                        }
                        else if(walkable)
                        {
                            info = walkflag(x+16,y+16,1,down);
                            execute(info);
                            
                            if(info.isUnwalkable())
                            {
                                shiftdir=-1;
                            }
                        }
                    }
                }
                
                move(right);
                shiftdir=s;
                
                if(!walkable)
                {
                    if(shiftdir==-1)
                    {
                        int v1=bigHitbox?0:8;
                        int v2=bigHitbox?8:12;
                        
                        info = !walkflag(x+16,y+v1,1,right)&&
                               !walkflag(x+16,y+v2,1,right)&&
                               walkflag(x+16,y+15,1,right);
                               
                        //do NOT execute these
                        if(info.isUnwalkable())
                        {
                            if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x+16,y+15))
                                sprite::move((fix)0,(fix)-1);
                        }
                        else
                        {
                            info = walkflag(x+16,y+v1,  1,right)&&
                                   !walkflag(x+16,y+v2-1,1,right)&&
                                   !walkflag(x+16,y+15,  1,right);
                                   
                            if(info.isUnwalkable())
                            {
                                if(hclk || (q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)) || !checkdamagecombos(x+16,y+v1))
                                    sprite::move((fix)0,(fix)1);
                            }
                            else //if(shiftdir==-1)
                            {
                                pushing=push+1;
                                z3step=2;
                                
                                if(action!=swimming)
                                {
                                }
                            }
                        }
                        
                        z3step=2;
                    }
                    else
                    {
                        pushing=push+1; // L: This makes solid damage combos and diagonal-triggered Armoses work.
                        
                        if(action!=swimming)
                        {
                        }
                        
                        z3step=2;
                    }
                }
                
                return;
            }
        }
        
        bool wtry  = iswater(MAPCOMBO(x,y+15));
        bool wtry8 = iswater(MAPCOMBO(x+15,y+15));
        bool wtrx = iswater(MAPCOMBO(x,y+(bigHitbox?0:8)));
        bool wtrx8 = iswater(MAPCOMBO(x+15,y+(bigHitbox?0:8)));
        
        if(can_use_item(itype_flippers,i_flippers)&&!(ladderx+laddery)&&q30_hz()==0)
        {
            if(wtrx&&wtrx8&&wtry&&wtry8 && !DRIEDLAKE)
            {
                //action=swimming;
                if(action !=none && action != swimming)
                {
                    hopclk = 0xFF;
                }
            }
        }
        
        return;
    } //endif (LTTPWALK)
    
    if(isdungeon() && (x<=26 || x>=214) && !get_bit(quest_rules,qr_FREEFORM) && !toogam)
    {
        goto LEFTRIGHT;
    }
    
    // make it easier to get in left & right doors
    
    //ignore ladder for this part. sigh sigh sigh -DD
    oldladderx = ladderx;
    oldladdery = laddery;
    info = walkflag(x-int(lsteps[int(x)&7]),y+(bigHitbox?0:8),1,left) ||
           walkflag(x-int(lsteps[int(x)&7]),y+8,1,left);
    
    if(isdungeon() && DrunkLeft() && x==32 && y==80 && !info.isUnwalkable())
    {
        //ONLY process the side-effects of the above walkflag if Link will actually move
        //sigh sigh sigh... walkflag is a horrible mess :-/ -DD
        execute(info);
        move(left);
        return;
    }
    
    info = walkflag(x+15+int(lsteps[int(x)&7]),y+(bigHitbox?0:8),1,right) ||
           walkflag(x+15+int(lsteps[int(x)&7]),y+8,1,right);
    
    if(isdungeon() && DrunkRight() && x==208 && y==80 && !info.isUnwalkable())
    {
        execute(info);
        move(right);
        return;
    }
    
    ladderx = oldladderx;
    laddery = oldladdery;
    
    if(DrunkUp())
    {
        if(xoff && !is_on_conveyor && action != swimming && jumping<1)
        {
            if(dir!=up && dir!=down)
            {
                if(xoff>2&&xoff<6)
                {
                    move(dir);
                }
                else if(xoff>=6)
                {
                    move(right);
                }
                else if(xoff>=1)
                {
                    move(left);
                }
            }
            else
            {
                if(xoff>=4)
                {
                    move(right);
                }
                else if(xoff<4)
                {
                    move(left);
                }
            }
        }
        else
        {
            if(action==swimming)
            {
                info = walkflag(x,y+(bigHitbox?0:8)-int(lsteps[int(y)&7]),2,up);
                
                if(_walkflag(x+15, y+(bigHitbox?0:8)-int(lsteps[int(y)&7]), 1) &&
                        !(iswater(MAPCOMBO(x, y+(bigHitbox?0:8)-int(lsteps[int(y)&7]))) &&
                          iswater(MAPCOMBO(x+15, y+(bigHitbox?0:8)-int(lsteps[int(y)&7])))))
                    info.setUnwalkable(true);
            }
            else
            {
                info = walkflag(x,y+(bigHitbox?0:8)-int(lsteps[int(y)&7]),2,up);
                if(blockmoving)
                    info = info || walkflagMBlock(x+8,y+(bigHitbox?0:8)-int(lsteps[int(y)&7]));
            }
            
            execute(info);
            
            if(!info.isUnwalkable())
            {
                move(up);
                return;
            }
            
            if(!DrunkLeft() && !DrunkRight())
            {
                pushing=push+1;
                
                if(charging==0 && spins==0)
                {
                    dir=up;
                }
                
                if(action!=swimming)
                {
                    linkstep();
                }
                
                return;
            }
            else
            {
                goto LEFTRIGHT;
            }
        }
        
        return;
    }
    
    if(DrunkDown())
    {
        if(xoff && !is_on_conveyor && action != swimming && jumping<1)
        {
            if(dir!=up && dir!=down)
            {
                if(xoff>2&&xoff<6)
                {
                    move(dir);
                }
                else if(xoff>=6)
                {
                    move(right);
                }
                else if(xoff>=1)
                {
                    move(left);
                }
            }
            else
            {
                if(xoff>=4)
                {
                    move(right);
                }
                else if(xoff<4)
                {
                    move(left);
                }
            }
        }
        else
        {
            if(action==swimming)
            {
                info=walkflag(x,y+15+int(lsteps[int(y)&7]),2,down);
                
                if(_walkflag(x+15, y+15+int(lsteps[int(y)&7]), 1) &&
                        !(iswater(MAPCOMBO(x, y+15+int(lsteps[int(y)&7]))) &&
                          iswater(MAPCOMBO(x+15, y+15+int(lsteps[int(y)&7])))))
                    info.setUnwalkable(true);
            }
            else
            {
                info=walkflag(x,y+15+int(lsteps[int(y)&7]),2,down);
                if(blockmoving)
                     info = info || walkflagMBlock(x+8,y+15+int(lsteps[int(y)&7]));
            }
            
            execute(info);
            
            if(!info.isUnwalkable())
            {
                move(down);
                return;
            }
            
            if(!DrunkLeft() && !DrunkRight())
            {
                pushing=push+1;
                
                if(charging==0 && spins==0)
                {
                    dir=down;
                }
                
                if(action!=swimming)
                {
                    linkstep();
                }
                
                return;
            }
            else goto LEFTRIGHT;
        }
        
        return;
    }
    
LEFTRIGHT:

    if(isdungeon() && (y<=26 || y>=134) && !get_bit(quest_rules,qr_FREEFORM) && !toogam)
    {
        return;
    }
    
    if(DrunkLeft())
    {
        if(yoff && !is_on_conveyor && action != swimming && jumping<1)
        {
            if(dir!=left && dir!=right)
            {
                if(yoff>2&&yoff<6)
                {
                    move(dir);
                }
                else if(yoff>=6)
                {
                    move(down);
                }
                else if(yoff>=1)
                {
                    move(up);
                }
            }
            else
            {
                if(yoff>=4)
                {
                    move(down);
                }
                else if(yoff<4)
                {
                    move(up);
                }
            }
        }
        else
        {
            info = walkflag(x-int(lsteps[int(x)&7]),y+(bigHitbox?0:8),1,left) ||
                   walkflag(x-int(lsteps[int(x)&7]),y+(isSideview() ?0:8), 1,left);
            execute(info);
            
            if(!info.isUnwalkable())
            {
                move(left);
                return;
            }
            
            if(!DrunkUp() && !DrunkDown())
            {
                pushing=push+1;
                
                if(charging==0 && spins==0)
                {
                    dir=left;
                }
                
                if(action!=swimming)
                {
                    linkstep();
                }
                
                return;
            }
        }
        
        return;
    }
    
    if(DrunkRight())
    {
        if(yoff && !is_on_conveyor && action != swimming && jumping<1)
        {
            if(dir!=left && dir!=right)
            {
                if(yoff>2&&yoff<6)
                {
                    move(dir);
                }
                else if(yoff>=6)
                {
                    move(down);
                }
                else if(yoff>=1)
                {
                    move(up);
                }
            }
            else
            {
                if(yoff>=4)
                {
                    move(down);
                }
                else if(yoff<4)
                {
                    move(up);
                }
            }
        }
        else
        {
            info = walkflag((int)x+15+(lsteps[int(x)&7]),y+(bigHitbox?0:8),1,right) || walkflag((int)x+15+(lsteps[int(x)&7]),y+(isSideview() ?0:8),             1,right);
            execute(info);
            
            if(!info.isUnwalkable())
            {
                move(right);
                return;
            }
            
            if(!DrunkUp() && !DrunkDown())
            {
                pushing=push+1;
                
                if(charging==0 && spins==0)
                {
                    dir=right;
                }
                
                if(action!=swimming)
                {
                    linkstep();
                }
                
                return;
            }
        }
    }
}

// ---- 2.55+ free movement ----------------------------------------------------------
//
// qr_NEW_HERO_MOVEMENT2 and qr_DISABLE_4WAY_GRIDLOCK: Link moves by fractions of a pixel
// with no half-tile grid, and is nudged round corners ("shoved"). This is upstream's
// movehero / movexy / scr_canmove for walking on land. Swimming and ladders stay on the
// 2.53 path, which is what deploys them: when a step is blocked, walkflag() is asked as
// well, so water and ladder entry keep working.

// upstream's zfix_round as scr_walkflag uses it: ROUND_TRUNC. Rounding to nearest made
// y+15.9999 land on the row below, so Link standing on a floor couldn't walk sideways.
static inline int q30_round(double v)
{
    return (int)(v + (v < 0 ? -0.00001 : 0.00001));
}

static bool q30_ffc_solid_at(int wx, int wy, int cnt);     // (with LinkClass::walkflag)

// what the stepladder may lie over at a point: water, a pit (its item's flag 1) or a ladder combo
static bool q30_ladder_wet(int px, int py)
{
    return q30_ss_water(px, py) != 0 || q30_pitfall_at(px, py) != 0;
}

bool LinkClass::q30_walk_solid(double wx, double wy, int d2, int *canladder)
{
    if(toogam)
        return false;

    int ix = q30_round(wx), iy = q30_round(wy);

    // (a "Cutscene Effects" combo walks him through anything; upstream still looks for the ladder)
    if(q30_aw_on)
    {
        if(action != swimming && !q30_is_side_swim())
            q30_ladder_look(ix, iy, d2, false, canladder);

        return false;
    }

    // (a 3.0 scrolling region: upstream's y is the region's, so only its top row of screens is blocked)
    if(blockpath && iy + q30_region_offset_y() < (bigHitbox ? 80 : 88))
        return true;

    if(blockmoving && mblock2.hit(ix, iy, 0, 1, 1, 1))
        return true;

    if(q30_ffc_solid_at(ix, iy, 1))     // solid FFCs (upstream's solid objects)
        return true;

    bool freeform = get_bit(quest_rules, qr_FREEFORM) != 0;

    if(isdungeon() && currscr < 128 && iy < (bigHitbox ? 32 : 40) && (x <= 112 || x >= 128 || _walkflag(120, 24, 2)) && !freeform)
        return true;

    bool solid = _walkflag(ix, iy, 1);

    if(isdungeon() && currscr < 128 && !freeform && iy < 40 && iy >= 32 &&
       ((ix >= 112 && ix < 120) || (ix >= 136 && ix < 144)))
        solid = true;

    // 2.55/3.0 top-down swimming under the new movement rules (upstream's scr_walkflag while
    // swimming): solid water lets Link through, dry ground stops him until he has pushed at it a
    // while (landswim; at once with qr_DROWN, qr_NO_HOPPING or 4-way movement), and with qr_DROWN
    // he walks out unless the 2.53 walkflag just saw him push at it
    if(action == swimming && !q30_is_side_swim())
    {
        const bool wet = q30_ss_water(ix, iy) != 0;

        if(solid)
            solid = !wet;
        else
        {
            const bool drown = get_bit(quest_rules, qr_DROWN) != 0;

            if(landswim < q30_hop_out_delay() && ix >= 0 && iy >= 0 && ix < 256 && iy < 176 && !(drown && !ilswim))
                solid = !wet;
        }
    }

    // 2.55/3.0 sideview swimming (upstream's scr_walkflag while swimming): solid water lets Link
    // through, and without qr_DROWN he can't leave the water
    if(q30_is_side_swim())
    {
        const bool wet = q30_ss_water(ix, iy) != 0;

        if(solid)
            solid = !wet;
        else if(landswim < q30_hop_out_delay() && ix >= 0 && iy >= 0 && ix < 256 && iy < 176 && !(get_bit(quest_rules, qr_DROWN) && !ilswim))
            solid = !wet;
    }

    if(action != swimming && !q30_is_side_swim() && q30_active())
        solid = q30_ladder_look(ix, iy, d2, solid, canladder);

    return solid;
}

// The stepladder's part of upstream's scr_walkflag: what it makes of a point that is solid or not. On the
// ladder, along it is open and (a level 1 ladder) off its side isn't; without one, canladder says
// whether it can come out here (qr_NEW_HERO_MOVEMENT2's walk; the older ones ask walkflag()).
bool LinkClass::q30_ladder_look(int ix, int iy, int d2, bool solid, int *canladder)
{
    const bool drown = get_bit(quest_rules, qr_DROWN) != 0;

    if(ladderx + laddery)
    {
        if(canladder)
            *canladder = 0;

        // (moveheroOld's walkflag: over water he could drown in, from where he is)
        if(!q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) && drown && iswater(MAPCOMBO(x + 4, y + 11)) && !_walkflag(x + 4, y + 11, 1))
        {
            ix = int(x);
            iy = int(y);
        }

        if(ladderdir == up)
        {
            if(abs(iy - (laddery + 8)) <= 8)
            {
                if(abs(ix - (ladderx + 8)) <= 8)
                    return false;

                if(current_item_power(itype_ladder) < 2 && (d2 == left || d2 == right) && !isSideview())
                    return true;
            }
        }
        else if(abs(ix - (ladderx + 8)) <= 8)
        {
            if(abs(iy - (laddery + (bigHitbox ? 8 : 12))) <= (bigHitbox ? 8 : 4))
                return false;

            if(current_item_power(itype_ladder) < 2 && (d2 == up || d2 == down))
                return true;

            if(abs(iy - laddery + 8) <= 8 && d2 <= down)
                return false;
        }

        return solid;
    }

    if(!canladder || !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) || !(solid || isSideview() || drown) || !can_deploy_ladder())
        return solid;

    const bool flippers = current_item(itype_flippers) != 0;
    const int water = q30_ss_water(ix, iy);
    bool unwalkable = drown ? !q30_ss_water(q30_round(double(x) + 4), q30_round(double(y) + 11)) : _walkflag(ix, iy, 1) != 0;

    // (water he can swim in isn't the ladder's)
    if(flippers && q30_hz() == 0 && water && !q30_ss_drowns(water))
        unwalkable = false;

    const bool pits = (q30_item_data(current_item_id(itype_ladder)).flags & ITEM_FLAG1) != 0;
    const bool bridge = q30_has_bridge_above(ix, iy, 0);
    bool over = water && !bridge;

    if(over)
    {
        if(isSideview())
            over = !_walkflag(ix, iy + 8, 1) && !_walkflag(ix, iy, 1) && dir != down;
        else if(!q30_quest_rule(276) && flippers)       // (qr_OLD_210_WATER)
            over = isstepable(MAPCOMBO(ix, iy)) && unwalkable;
    }
    else
    {
        if(pits)
        {
            const int pit = q30_pitfall_at(ix, iy);
            const Q30Combo *pc = pit ? q30_combo(pit) : NULL;
            over = pc && (pc->usrflags & 0x8);
        }

        if(!pits || !over || isSideview())
        {
            const int type = combobuf[MAPCOMBO(ix, iy)].type;
            over = type == cLADDERONLY || type == cLADDERHOOKSHOT;
        }
    }

    if(bridge)
        over = false;

    if(!over && solid)
        *canladder = 0;

    if(over && d2 == dir)
    {
        bool out = true;

        // (not where the whole of it would lie on water he can swim in)
        if(d2 >= left && flippers && q30_hz() == 0)
        {
            const int ofs = q30_region_offset_x(), lx = ((ix + ofs) & 0xF0) - ofs, iy0 = q30_ss_int(double(y));
            const int mid = q30_ss_water(lx + 8, iy0 + 8);
            const Q30Combo *mc = mid ? q30_combo(mid) : NULL;

            if(current_item(itype_flippers) >= (mc ? mc->attributes[8] / 10000 : 0))
                out = !(q30_ss_water(lx, iy0) && q30_ss_water(lx + 15, iy0) && q30_ss_water(lx, iy0 + 15) && q30_ss_water(lx + 15, iy0 + 15));
        }

        if(out && *canladder == -1)
            *canladder = 1;
    }

    if(solid && *canladder == 1)
        *canladder = 2;

    return solid;
}

// A step d goes through and the ladder may lie there (upstream's movexy, ladderstuff 1): it comes out at
// the half tile ahead of him, or the one after, where both his sides are over water or a pit
void LinkClass::q30_ladder_out(double d, bool horiz)
{
    const int first = d < 0 ? 15 : 0, more = d < 0 ? -8 : 8;

    if(horiz)
    {
        const int ahead = q30_ss_int(d < 0 ? double(x) + d : double(x) + 8 + d);
        const int y1 = q30_ss_int(double(y) + 9), y2 = q30_ss_int(double(y) + 15);
        ladderx = ahead & ~7;
        laddery = (int)double(y);

        if(!(q30_ladder_wet(ladderx + first, y1) && q30_ladder_wet(ladderx + first, y2)))
        {
            if(!(q30_ladder_wet(ladderx + first + more, y1) && q30_ladder_wet(ladderx + first + more, y2)))
            {
                ladderx = laddery = 0;
                return;
            }

            ladderx = (ahead + more) & ~7;
        }

        ladderdir = left;
    }
    else
    {
        const int ahead = q30_ss_int(d < 0 ? double(y) + (bigHitbox ? 0 : 8) + d : double(y) + 8 + d);
        const int x1 = q30_ss_int(double(x) + 4), x2 = q30_ss_int(double(x) + 11);
        ladderx = (int)double(x);
        laddery = ahead & ~7;

        if(!(q30_ladder_wet(x1, laddery + first) && q30_ladder_wet(x2, laddery + first)))
        {
            if(!(q30_ladder_wet(x1, laddery + first + more) && q30_ladder_wet(x2, laddery + first + more)))
            {
                ladderx = laddery = 0;
                return;
            }

            laddery = (ahead + more) & ~7;
        }

        ladderdir = up;
    }

    ladderstart = dir;
}

// A step d is blocked by what the ladder can lie over: it comes out just ahead of him and he steps on it
void LinkClass::q30_ladder_on(double d, bool horiz)
{
    if(horiz)
    {
        ladderx = q30_ss_int(d < 0 ? double(x) - 12 : double(x) + 20) & ~7;
        laddery = (int)double(y);
        ladderdir = left;
        x = fix(double(x) + d);
    }
    else
    {
        ladderx = (int)double(x);
        laddery = q30_ss_int(d < 0 ? double(y) - (bigHitbox ? 12 : 4) : double(y) + 20) & ~7;
        ladderdir = up;
        y = fix(double(y) + d);
    }

    ladderstart = dir;
}

// While a script moves Link: his CanMove functions only look (upstream's movexy with earlyret),
// and ignore_sideview lets him go up and down in a sideview screen
static bool q30_move_test = false, q30_move_ign_sv = false;

// Hero->CanMove: whether the whole move would go through, a step at a time with its corner
// shoves; Link stays where he is (upstream's handle_movestate)
bool LinkClass::q30_script_can_move(double dx, double dy, bool ign_sv, bool shove)
{
    const fix ox = x, oy = y;
    const int lx = ladderx, ly = laddery, ld = ladderdir, ls = ladderstart;
    q30_move_test = true;
    const bool ret = q30_script_move_xy(dx, dy, ign_sv, shove);
    q30_move_test = false;
    x = ox;
    y = oy;
    ladderx = lx;
    laddery = ly;
    ladderdir = ld;
    ladderstart = ls;
    return ret;
}

bool LinkClass::q30_script_move_xy(double dx, double dy, bool ign_sv, bool shove)
{
    q30_move_ign_sv = ign_sv;
    const bool ret = q30_move_xy(dx, dy, shove);
    q30_move_ign_sv = false;
    return ret;
}

bool LinkClass::q30_can_move(double dx, double dy, int *canladder)
{
    if(toogam || (dx == 0 && dy == 0))
        return true;

    bool ret = true;    // (with canladder every point is looked at)

    double bx = double(x), by = double(y) + (bigHitbox ? 0 : 8);
    double rx = double(x) + 15.9999, ry = double(y) + 15.9999;

    if(dx != 0)
    {
        double mx = dx < 0 ? bx + dx : rx + dx;
        int d2 = dx < 0 ? left : right;

        for(double t = 0; by + t < ry; t += 8)
            if(q30_walk_solid(mx, by + t, d2, canladder))
            {
                if(!canladder)
                    return false;

                ret = false;
            }

        return !q30_walk_solid(mx, ry, d2, canladder) && ret;
    }

    double my = dy < 0 ? by + dy : ry + dy;
    int d2 = dy < 0 ? up : down;

    for(double t = 0; bx + t < rx; t += 8)
        if(q30_walk_solid(bx + t, my, d2, canladder))
        {
            if(!canladder)
                return false;

            ret = false;
        }

    return !q30_walk_solid(rx, my, d2, canladder) && ret;
}

// The nearest clear coordinate from (tx,ty) in direction sdir, no further than earlyterm,
// given back as Link's own x or y. False if none, or if Link could not step from it.
// Upstream's get_solid_coord: a binary search in zfix steps (1/10000 pixel), so the edge it
// finds is exact. (Stepping a whole pixel at a time from a fractional start missed it: Link
// half a pixel off a 16-pixel corridor could never be shoved into it.)
bool LinkClass::q30_solid_coord(double tx, double ty, int sdir, int mdir, double earlyterm, double &out, bool doladder)
{
    const bool vert = (sdir == up || sdir == down);
    const bool toward_lower = (sdir == up || sdir == left);     // searching down from the start
    int b1 = (int)floor((vert ? ty : tx) * 10000 + 0.5), b2 = (int)floor(earlyterm * 10000 + 0.5);

    if(b2 < b1)
    {
        const int t = b1;
        b1 = b2;
        b2 = t;
    }

    int len = b2 - b1, ret = -9990000;
    bool running = true;

    while(running)      // (upstream's binary_search_zfix)
    {
        int val;

        if(len <= 0)
        {
            running = false;
            val = b1;
        }
        else
            val = b1 + len / 2;

        const double v = val / 10000.0;
        int ladder = -1;
        const bool solid = vert ? q30_walk_solid(tx, v, mdir, &ladder) : q30_walk_solid(v, ty, mdir, &ladder);
        const bool clear = !solid || (doladder && ladder > 0);

        if(clear)
            ret = val;

        if(toward_lower ? clear : !clear)     // on toward the higher end
        {
            if(b1 == val)
                break;

            b1 = val;
        }
        else
        {
            if(b2 == val)
                break;

            b2 = val;
        }

        len = b2 - b1;
    }

    double found = -999;

    if(ret > -9990000)
        found = ret / 10000.0 - (toward_lower ? 15.9999 : sdir == down ? (bigHitbox ? 0 : 8) : 0);

    if(found <= -999)
        return false;

    fix oldx = x, oldy = y;

    if(sdir == left || sdir == right)
        x = fix(found);
    else
        y = fix(found);

    double nudge = (mdir == left || mdir == up) ? -0.0001 : 0.0001;
    int ladder = -1;
    bool valid = (mdir == left || mdir == right) ? q30_can_move(nudge, 0, &ladder) : q30_can_move(0, nudge, &ladder);
    valid = valid || ladder > 0;
    x = oldx;
    y = oldy;

    if(valid)
        out = found;

    return valid;
}

// upstream's movexy when a step d (x if horiz, else y) is blocked: whole pixels while they
// are clear (a step over 1 pixel), then the largest clear part of the rest below 1 pixel, by
// its binary_search_zfix in 1/10000 pixel steps (none clear: Link stays)
void LinkClass::q30_stop_step(double d, bool horiz)
{
    const int sign = d < 0 ? -1 : 1;
    int dz = (int)floor(d * 10000 + 0.5);

    if(abs(dz) > 10000)
    {
        while(horiz ? q30_can_move(sign, 0) : q30_can_move(0, sign))
        {
            if(horiz)
                x = fix(double(x) + sign);
            else
                y = fix(double(y) + sign);

            dz -= sign * 10000;
        }
    }

    if(!dz)
        return;

    dz = vbound(dz, -9999, 9999);
    int b1 = dz < 0 ? dz : 1, b2 = dz < 0 ? -1 : dz;
    int len = b2 - b1, found = 0;

    for(bool running = true; running;)
    {
        int val;

        if(len <= 0)
        {
            running = false;
            val = b1;
        }
        else
            val = b1 + len / 2;

        const bool clear = horiz ? q30_can_move(val / 10000.0, 0) : q30_can_move(0, val / 10000.0);

        if(clear)
            found = val;

        if(clear == (val >= 0))     // on away from 0 when clear, toward it when not
        {
            if(b1 == val)
                break;

            b1 = val;
        }
        else
        {
            if(b2 == val)
                break;

            b2 = val;
        }

        len = b2 - b1;
    }

    if(horiz)
        x = fix(double(x) + found / 10000.0);
    else
        y = fix(double(y) + found / 10000.0);
}

// upstream's onWater(drownonly): the water Link stands in (and would drown in) (0 for none)
int LinkClass::q30_drown_water(bool drownonly)
{
    if(action == inwind || ladderx || laddery || hoverclk || action == rafting || inlikelike || DRIEDLAKE || q30_hz() != 0 || fall < 0 || fakefall < 0
       || (q30_has_platform() && !isSideview()))
        return 0;

    // (whole pixels as zfix's getInt: the nearest, halves away from 0)
    auto px_int = [](double v) { return (int)(v < 0 ? ceil(v - 0.5) : floor(v + 0.5)); };
    const int x1 = px_int(double(x) + 4), x2 = px_int(double(x) + 11);
    const int y1 = px_int(double(y) + 9), y2 = px_int(double(y) + 14);
    const int mx = (x1 + x2) / 2, my = (y1 + y2) / 2;
    int cid = 0;

    if(q30_quest_rule(217))     // qr_SMARTER_WATER
    {
        if(q30_ss_water(x1, y1) && q30_ss_water(x1, y2) && q30_ss_water(x2, y1) && q30_ss_water(x2, y2))
            cid = q30_ss_water(mx, my);
    }
    else
    {
        const int px[5] = { x1, x1, x2, x2, mx }, py[5] = { y1, y2, y1, y2, my };
        bool all = true;
        // (a 3.0 scrolling region: a point past the screen's edge reads the region's screen there)
        auto water = [](int qx, int qy, void *) -> int { return combo_class_buf[MAPFFCOMBO(qx, qy) ? FFCOMBOTYPE(qx, qy) : COMBOTYPE(qx, qy)].water != 0; };
        auto combo = [](int qx, int qy, void *) -> int { return MAPFFCOMBO(qx, qy) ? MAPFFCOMBO(qx, qy) : MAPCOMBO(qx, qy); };

        for(int i = 0; i < 5 && all; ++i)
            all = q30_region_at(px[i], py[i], water) != 0;

        if(all)
            cid = q30_region_at(mx, my, combo);
    }

    return cid > 0 && (!drownonly || q30_ss_drowns(cid)) ? cid : 0;
}

// q30_free_walk's step for upstream's moveheroOld (every walk but qr_NEW_HERO_MOVEMENT2's), which
// moves Link itself, not through movexy
static bool q30_old_walk_step = false;

// upstream's movexy check_drown_fall: off a ladder, on water Link would drown in or fully over
// pits (walking through walls never drowns, a97a39fb9)
bool LinkClass::q30_drown_fall()
{
    return !q30_old_walk_step && !ladderx && !laddery && (q30_pit_fully_over() || (!toogam && q30_drown_water() > 0));
}

bool LinkClass::q30_move_xy(double dx, double dy, bool shove)
{
    bool ret = true;

    // (no walking up or down in a sideview screen; swimming there goes every way)
    if(!q30_move_ign_sv && isSideview() && !(ladderx && laddery && ladderdir == up) && !q30_on_svladder
       && !(q30_is_side_swim() && (action == swimming || action == swimhit || action == attacking)))
        dy = 0;

    if(dx != 0 && dy != 0)
        shove = false;

    const double scl = 2;

    while(fabs(dx) > scl || fabs(dy) > scl)
    {
        if(fabs(dx) > fabs(dy))
        {
            double t = dx < 0 ? -scl : scl;

            if(q30_move_xy(t, 0, shove))
                dx -= t;
            else
            {
                dx = t;
                ret = false;
            }
        }
        else
        {
            double t = dy < 0 ? -scl : scl;

            if(q30_move_xy(0, t, shove))
                dy -= t;
            else
            {
                dy = t;
                ret = false;
            }
        }

        if(q30_drown_fall())
            return false;
    }

    const double shove_offset = q30_hero_shove / 10000.0;     // (Hero->ShoveOffset, upstream's 6.5 to start)
    bool sensitive = q30_quest_rule(Q30_QR_SENSITIVE_SOLID_DAMAGE);
    bool skipdmg = q30_move_test || hclk || (q30_hz() > 0 && !(tmpscr->flags2 & fAIRCOMBOS)) ||
                   q30_quest_rule(Q30_QR_LENIENT_SOLID_DAMAGE) || get_bit(quest_rules, qr_NOSOLIDDAMAGECOMBOS);

    int ladderstuff = -1;       // (upstream's; stays -1 or 0 without qr_NEW_HERO_MOVEMENT2)

    if(dx != 0)
    {
        if(q30_can_move(dx, 0, &ladderstuff))
        {
            if(ladderstuff == 1)
                q30_ladder_out(dx, true);

            x = fix(double(x) + dx);
        }
        else
        {
            bool stopped = true, shoved = false;

            if(shove)
            {
                double tx = dx < 0 ? double(x) - 4 : double(x) + 20;
                double ly = double(y) + (bigHitbox ? 0 : 8), ry = double(y) + 15.9999;
                int mdir = dx < 0 ? left : right;
                const bool on_ladder = ladderx + laddery && ladderdir != up;
                int on1 = -1, on2 = -1;
                bool top = q30_walk_solid(tx, ly, mdir, &on1), bottom = q30_walk_solid(tx, ry, mdir, &on2);

                // (a side the ladder would let him on isn't in the way, unless the other is clear anyway)
                if(on1 > 0 && on2 > 0)
                    top = bottom = false;
                else if(on1 > 0)
                    top = !bottom;
                else if(on2 > 0)
                    bottom = !top;

                if(top != bottom)
                {
                    double target;

                    if(on_ladder && !q30_walk_solid(tx, bottom ? double(y) + 9.9999 : ly + 6, mdir))     // back onto the ladder
                    {
                        y = fix(double(y) + (bottom ? -1 : 1));
                        shoved = true;
                    }
                    else if(bottom) // shove up
                    {
                        if((skipdmg || !checkdamagecombos(int(tx), int(y) + (sensitive ? 15 : 11))) &&
                           q30_solid_coord(tx, ry, up, mdir, ry - shove_offset, target, !(on2 > 0 && on1 <= 0)))
                        {
                            double d = target - double(y);

                            if(d < -1)
                                d = -1;

                            if(d != 0)
                            {
                                shoved = true;
                                q30_move_xy(0, d, false);
                            }
                        }
                    }
                    else if((skipdmg || !checkdamagecombos(int(tx), int(y) + (bigHitbox ? 0 : 8) + (sensitive ? 0 : 4))) &&
                            q30_solid_coord(tx, ly, down, mdir, ly + shove_offset, target, !(on1 > 0 && on2 <= 0))) // shove down
                    {
                        double d = target - double(y);

                        if(d > 1)
                            d = 1;

                        if(d != 0)
                        {
                            shoved = true;
                            q30_move_xy(0, d, false);
                        }
                    }

                    if(shoved && q30_can_move(dx, 0))
                    {
                        if(q30_drown_fall())
                            return false;

                        x = fix(double(x) + dx);
                        stopped = false;
                    }
                }
            }

            if(stopped && ladderstuff > 0 && !shoved)
                q30_ladder_on(dx, true);
            else if(stopped)
            {
                ret = false;
                q30_stop_step(dx, true);
            }
        }
    }

    // upstream's check_drown_fall: on water he would drown in, or fully over pits, Link takes no
    // step down or up (only across), and the drowning or the fall comes next
    if(q30_drown_fall())
        return false;

    ladderstuff = -1;

    if(dy != 0)
    {
        if(q30_can_move(0, dy, &ladderstuff))
        {
            if(ladderstuff == 1)
                q30_ladder_out(dy, false);

            y = fix(double(y) + dy);
        }
        else
        {
            bool stopped = true, shoved = false;

            if(shove)
            {
                double ty = dy < 0 ? double(y) + (bigHitbox ? 0 : 8) - 4 : double(y) + 20;
                double lx = double(x), rx = double(x) + 15.9999;
                int mdir = dy < 0 ? up : down;
                const bool on_ladder = ladderx + laddery && ladderdir == up;
                int on1 = -1, on2 = -1;
                bool lhit = q30_walk_solid(lx, ty, mdir, &on1), rhit = q30_walk_solid(rx, ty, mdir, &on2);

                if(on1 > 0 && on2 > 0)
                    lhit = rhit = false;
                else if(on1 > 0)
                    lhit = !rhit;
                else if(on2 > 0)
                    rhit = !lhit;

                if(lhit != rhit)
                {
                    double target;

                    if(on_ladder && !q30_walk_solid(rhit ? lx + 9.9999 : lx + 6, ty, mdir))      // back onto the ladder
                    {
                        x = fix(double(x) + (rhit ? -1 : 1));
                        shoved = true;
                    }
                    else if(rhit) // shove left
                    {
                        if((skipdmg || !checkdamagecombos(int(x) + (sensitive ? 15 : 11), int(ty))) &&
                           q30_solid_coord(rx, ty, left, mdir, rx - shove_offset, target, !(on2 > 0 && on1 <= 0)))
                        {
                            double d = target - double(x);

                            if(d < -1)
                                d = -1;

                            if(d != 0)
                            {
                                shoved = true;
                                q30_move_xy(d, 0, false);
                            }
                        }
                    }
                    else if((skipdmg || !checkdamagecombos(int(x) + (sensitive ? 0 : 4), int(ty))) &&
                            q30_solid_coord(lx, ty, right, mdir, lx + shove_offset, target, !(on1 > 0 && on2 <= 0))) // shove right
                    {
                        double d = target - double(x);

                        if(d > 1)
                            d = 1;

                        if(d != 0)
                        {
                            shoved = true;
                            q30_move_xy(d, 0, false);
                        }
                    }

                    if(shoved && q30_can_move(0, dy))
                    {
                        if(q30_drown_fall())
                            return false;

                        y = fix(double(y) + dy);
                        stopped = false;
                    }
                }
            }

            if(stopped && ladderstuff > 0 && !shoved)
                q30_ladder_on(dy, false);
            else if(stopped)
            {
                ret = false;
                q30_stop_step(dy, false);
            }
        }
    }

    return ret;
}

// upstream's moveheroOld walkflag checks before a moveOld2 step: walking way d by s ends in a
// wall at the side Link walks into (its two corners and its middle). With cd >= 0 only the one
// corner a diagonal step reaches, where Link would also have walked way cd by cs. (Its walkflag
// takes whole pixels: zfix's getInt, the nearest, halves away from 0, not cut off as
// scr_walkflag's; so x.5 looks at the pixel after.)
static inline double q30_walk_px(double v)
{
    return v < 0 ? ceil(v - 0.5) : floor(v + 0.5);
}

bool LinkClass::q30_step_blocked(int d, double s, int cd, double cs)
{
    const double bx = double(x), by = double(y), top = by + (bigHitbox ? 0 : 8);
    double hx = d == left ? -s : d == right ? s : 0, hy = d == up ? -s : d == down ? s : 0;

    if(cd >= 0)
    {
        hx += cd == left ? -cs : cd == right ? cs : 0;
        hy += cd == up ? -cs : cd == down ? cs : 0;
        const int h = (d == left || d == right) ? d : cd, v = (d == up || d == down) ? d : cd;
        return q30_walk_solid(q30_walk_px(bx + hx + (h == right ? 15 : 0)), q30_walk_px((v == up ? top : by + 15) + hy), d);
    }

    if(d == left || d == right)
    {
        const double ex = q30_walk_px(bx + hx + (d == right ? 15 : 0));
        return q30_walk_solid(ex, q30_walk_px(top), d) || q30_walk_solid(ex, q30_walk_px(by + 8), d) || q30_walk_solid(ex, q30_walk_px(by + 15), d);
    }

    const double ey = q30_walk_px((d == up ? top : by + 15) + hy);
    return q30_walk_solid(q30_walk_px(bx), ey, d) || q30_walk_solid(q30_walk_px(bx + 8), ey, d) || q30_walk_solid(q30_walk_px(bx + 15), ey, d);
}

// The step moveheroOld leaves moveOld2 for way d (hero_newstep, or hero_newstep_diag across):
// while it would end in a wall, Link's position on that axis is rounded (half away from 0, as
// zfix's doRound), then the step floored, then cut by a pixel while it is over 1. False if it
// is still blocked then (upstream drops a blocked shift, shiftdir -1).
bool LinkClass::q30_fit_step(int d, double &step, int cd, double cs)
{
    for(;;)
    {
        if(!q30_step_blocked(d, step, cd, cs))
            return true;

        fix &pos = (d == left || d == right) ? x : y;
        const double p = double(pos);

        if(p != floor(p))
            pos = fix(p < 0 ? ceil(p - 0.5) : floor(p + 0.5));
        else if(step > 1)
            step = step != floor(step) ? floor(step) : step - 1;
        else
            return false;
    }
}

// Swimming under qr_NEW_HERO_MOVEMENT's walk: what moveheroOld asks walkflag() about a step, way d by s (cd
// and cs: the way across it, already cleared), and does with the answer: he pushes against land, or hops out.
void LinkClass::q30_swim_step_info(int d, double s, int cd, double cs)
{
    const double bx = double(x), by = double(y), top = by + (bigHitbox ? 0 : 8);
    const bool horz = d == left || d == right;
    WalkflagInfo info;

    if(cd >= 0)     // (the corner both steps lead to)
    {
        const int h = horz ? d : cd, v = horz ? cd : d;
        const double hs = horz ? s : cs, vs = horz ? cs : s;
        info = walkflag(int(q30_walk_px(h == left ? bx - hs : bx + 15 + hs)), int(q30_walk_px(v == up ? top - vs : by + 15 + vs)), 1, d);
    }
    else if(horz)
    {
        const int ex = int(q30_walk_px(d == left ? bx - s : bx + 15 + s));
        info = walkflag(ex, int(q30_walk_px(top)), 1, d) || walkflag(ex, int(q30_walk_px(by + 8)), 1, d)
            || walkflag(ex, int(q30_walk_px(by + 15)), 1, d);
    }
    else
    {
        const int ey = int(q30_walk_px(d == up ? top - s : by + 15 + s));
        info = walkflag(int(q30_walk_px(bx)), ey, 2, d) || walkflag(int(q30_walk_px(bx + 15)), ey, 1, d);
    }

    execute(info);
}

bool q30_effect_square(int x, int y);     // (zc_sprite.cpp)

// How many frames Link pushes toward land before he can get out of the water (upstream's hop_out_delay).
int LinkClass::q30_hop_out_delay()
{
    return ((get_bit(quest_rules, qr_DROWN) && isSwimming()) || !diagonalMovement || q30_quest_rule(Q30_QR_NO_HOPPING)) ? 1 : 22;
}

// Upstream's newer_move_water_hop: what walkflag() does to hop into and out of water, for
// qr_NEW_HERO_MOVEMENT2's walk, unless qr_BROKEN_NEWER_MOVEMENT_WATER_HOPS (493) leaves it out. Pushing
// against solid water with the flippers hops Link in, pushing against land while he swims hops him out.
// True if it took this frame's movement (a hop starts, or he slides to line up with a gap).
bool LinkClass::q30_water_hop(double dx, double dy)
{
    if(toogam || q30_version_rule(493))
        return false;

    auto solid = [](int px, int py) { return _walkflag(px, py, 1); };
    auto water = [](int px, int py) { return q30_ss_water(px, py); };
    // solid things other than combos, which walkflag() also looks at before any water
    auto blocked = [&](int px, int py) {
        return (blockpath && py + q30_region_offset_y() < (bigHitbox ? 80 : 88))
            || (blockmoving && mblock2.hit(px, py, 0, 1, 1, 1))
            || q30_ffc_solid_at(px, py, 1);
    };

    const int ix = q30_ss_int(double(x)), iy = q30_ss_int(double(y));
    const int left_x = ix, right_x = ix + 15;
    const int top_y = iy + (bigHitbox ? 0 : 8), bottom_y = iy + 15;
    // the two rows walkflag() looks at in the middle of Link's left and right sides
    const int mid_y1 = iy + (bigHitbox ? 6 : 11), mid_y2 = iy + (bigHitbox ? 9 : 12);

    const bool in_water = action == swimming || q30_is_side_swim();

    if(in_water)
    {
        // with hopping off he walks out of walkable water, and only hops out of solid water
        const bool in_solid = solid(ix + 7, mid_y1) || solid(ix + 7, mid_y2) || solid(ix + 8, mid_y1) || solid(ix + 8, mid_y2);

        if(!in_solid && (q30_quest_rule(Q30_QR_NO_HOPPING) || q30_can_side_swim()))
            return false;
    }
    else if(!current_item(itype_flippers) || q30_hz() != 0 || ladderx || laddery)
        return false;

    int bl, bt, br, bb;
    q30_region_bounds(&bl, &bt, &br, &bb);      // 0, 0, 256, 176 outside regions

    if(!q30_show_bottom_8px())
        bb -= 8;

    int dirs[2], num_dirs = 0;

    if(dx != 0) dirs[num_dirs++] = dx < 0 ? left : right;
    if(dy != 0) dirs[num_dirs++] = dy < 0 ? up : down;

    for(int i = 0; i < num_dirs; ++i)
    {
        const int d2 = dirs[i];
        const bool vertical = d2 == up || d2 == down;
        // just past the edge of Link's hit box, that way
        const int edge_x = d2 == left ? left_x - 1 : right_x + 1;
        const int edge_y = d2 == up ? top_y - 1 : bottom_y + 1;

        if(in_water)
        {
            if(dir != d2 && shiftdir != d2)
                continue;

            // only the middle of the edge has to reach land: the hop sidesteps him the rest of the way
            auto land = [&](int px, int py) {
                return px >= bl && px < br && py >= bt && py < bb && !water(px, py) && !solid(px, py) && !blocked(px, py);
            };

            if(vertical ? !land(ix + 7, edge_y) || !land(ix + 8, edge_y) : !land(edge_x, mid_y1) || !land(edge_x, mid_y2))
                continue;

            // one corner against a wall: slide to the open side first, so the hop doesn't end with
            // him partly in the wall
            auto wall = [&](int px, int py) { return !water(px, py) && (solid(px, py) || blocked(px, py)); };
            const bool wall1 = vertical ? wall(left_x, edge_y) : wall(edge_x, top_y);
            const bool wall2 = vertical ? wall(right_x, edge_y) : wall(edge_x, bottom_y);

            if(wall1 && wall2)
                continue;   // the gap is too narrow for him

            if(wall1 || wall2)
            {
                const int step = wall1 ? 1 : -1;

                if(!q30_move_xy(vertical ? step : 0, vertical ? 0 : step, false))
                    continue;

                ilswim = true;
                return true;
            }

            if(landswim >= q30_hop_out_delay())
            {
                hopclk = 1;
                hopdir = d2;
                return true;
            }

            ilswim = true;
            return false;
        }

        // in sideview he can't sink into water he stands on, as with walkflag()
        if(dir != d2 || (vertical && isSideview()))
            continue;

        // in, if every point just past that edge is water he can swim in and some of it is solid
        // (walkable water he just walks into)
        const int px[3] = { vertical ? left_x : edge_x, vertical ? ix + 8 : edge_x, vertical ? right_x : edge_x };
        const int py[3] = { vertical ? edge_y : top_y, vertical ? edge_y : iy + 8, vertical ? edge_y : bottom_y };
        bool all_water = true, any_solid = false;

        for(int q = 0; q < 3 && all_water; ++q)
        {
            const int cid = water(px[q], py[q]);
            all_water = cid && !blocked(px[q], py[q]) && !q30_ss_drowns(cid);
            any_solid = any_solid || solid(px[q], py[q]);
        }

        if(!all_water || !any_solid)
            continue;

        if(landswim >= q30_hop_in_delay())
        {
            hopclk = 2;
            return true;
        }

        ilswim = true;
        return false;
    }

    return false;
}

// upstream's slow_movement combos (mod_steps, moveheroOld and moveOld2)
bool LinkClass::q30_slow_combo(bool new_movement)
{
    bool slowcombo = (combo_class_buf[combobuf[MAPCOMBO(x+7,y+8)].type].slow_movement && (q30_hz() == 0 || (tmpscr->flags2 & fAIRCOMBOS))) ||
                     (isSideview() && (ON_SIDEPLATFORM || q30_on_svladder) && combo_class_buf[combobuf[MAPCOMBO(x+7,y+8)].type].slow_movement);

    // (the new movement rules' walk, upstream's mod_steps and moveOld2: only on the combo's effect square)
    if(slowcombo && new_movement && !q30_effect_square(x+7, y+8))
        slowcombo = false;

    return slowcombo;
}

bool LinkClass::q30_slow_charge()
{
    return charging > 0 &&     // (2.55/3.0: the sword's flag 10)
        q30_slow_charging((directWpn>-1 && itemsbuf[directWpn].family==itype_sword) ? directWpn : current_item_id(itype_sword));
}

// upstream's mod_steps: the combos' speed modifiers first (only qr_NEW_HERO_MOVEMENT2's
// movehero reads them; moveheroOld, which every other quest uses, never does), then
// swimming's multiplier and divisor, or the slow combo / slow charge: pix / div * mult
double LinkClass::q30_mod_step(double step, bool swim, bool slowcombo, bool slowcharging)
{
    step = q30_walk_speed_scale(int(x), int(y), int(z), step);
    int mult = 1, div = 1;

    if(swim)
    {
        const bool fast = zinit.link_swim_speed > 60;   // (init data before v34)
        mult = q30_swim_mult >= 0 ? q30_swim_mult : fast ? 2 : 1;
        div = q30_swim_div >= 0 ? q30_swim_div : fast ? 3 : 2;
    }
    else if(slowcharging && slowcombo)
        div = 2;
    else if(slowcharging || slowcombo)
    {
        mult = 2;
        div = 3;
    }

    if(!div)
        div = 1;

    return mult != 1 || div != 1 ? step / div * mult : step;
}

// ---- 3.0: "Cutscene Effects" combos that walk Link somewhere -------------------------
// (upstream's start_auto_walk, autowalk_move and finish_auto_walk. He goes straight there, through
// walls, over water and pits; until then his own code sees no button, and nothing hits him. Only
// qr_NEW_HERO_MOVEMENT2's movement walks him: without it he just stands there, as in upstream.)
bool LinkClass::q30_autowalking() { return q30_aw_on; }

void LinkClass::q30_start_autowalk(int to_x, int to_y)
{
    reset_hookshot();
    q30_aw_x = to_x;
    q30_aw_y = to_y;
    q30_aw_on = true;
    q30_no_control = q30_in_animate;
}

void LinkClass::q30_finish_autowalk()
{
    static bool ending = false;     // (a trigger's warp ends it too)

    if(!q30_aw_on || ending)
        return;

    ending = true;
    q30_autowalk_causes();
    ending = false;
    q30_aw_on = q30_no_control = false;     // (after them: another walk they started is dropped, as in upstream)
}

// a frame of it; true: this was Link's movement
bool LinkClass::q30_autowalk_frame()
{
    if(!q30_aw_on || !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
        return false;

    pushing = 0;

    if(q30_pit_check_slide() > -1)
        q30_try_hover();

    q30_conv_face();
    const bool swim = action == swimming;

    if(!swim)
    {
        linkstep();

        if(charging == 0 && spins == 0 && q30_hz() == 0 && !(isSideview() && !ON_SIDEPLATFORM && !q30_on_svladder))
            action = walking;

        if(++link_count > (16 * link_animation_speed))
            link_count = 0;
    }
    else if(!(frame & 1))
        linkstep();

    const int ox = q30_region_offset_x() * 10000, oy = q30_region_offset_y() * 10000;
    const int fx = q30_raw(x) + ox, fy = q30_raw(y) + oy, gx = q30_aw_x, gy = q30_aw_y;

    if(fx == gx && fy == gy)
    {
        q30_finish_autowalk();
        return true;
    }

    int speed = q30_autowalk_speed();

    if(!speed)
    {
        const double own = q30_mod_step(q30_shield_step((q30_steprate + q30_step_boost) / 100.0), swim, q30_slow_combo(true), q30_slow_charge());
        speed = (int)(own * 10000);

        if(!speed)      // (or he'd never get there)
            speed = 10000;
    }

    // (upstream's numbers: the cosine and sine cut to four decimals first)
    const double angle = q30_atan2((gy - fy) / 10000.0, (gx - fx) / 10000.0);
    int dx = fx != gx ? (int)((int64_t)speed * (int)(q30_cos(angle) * 10000) / 10000) : 0;
    int dy = fy != gy ? (int)((int64_t)speed * (int)(q30_sin(angle) * 10000) / 10000) : 0;

    // reaching it, or going past it: just there
    if(q30_sign(gx - fx) != q30_sign(gx - fx - dx))
        dx = gx - fx;

    if(q30_sign(gy - fy) != q30_sign(gy - fy - dy))
        dy = gy - fy;

    // (upstream takes the step as a walk first, for what comes with one: the ladder)
    q30_move_ign_sv = q30_move_test = true;
    q30_move_xy(dx / 10000.0, dy / 10000.0, false);
    q30_move_ign_sv = q30_move_test = false;

    x = (fix)((fx + dx - ox) / 10000.0);
    y = (fix)((fy + dy - oy) / 10000.0);

    if(dx || dy)
    {
        if(abs(dx) > abs(dy))
            dir = dx < 0 ? left : right;
        else
            dir = dy < 0 ? up : down;
    }

    if(fx + dx == gx && fy + dy == gy)
        q30_finish_autowalk();

    return true;
}

// upstream's zfix::getInt: the nearest whole pixel, halves away from 0
static inline int q30_near(double v)
{
    return (int)(v < 0 ? ceil(v - 0.5) : floor(v + 0.5));
}

void LinkClass::q30_free_walk(int push)
{
    bool du = DrunkUp(), dd = DrunkDown(), dl = DrunkLeft(), dr = DrunkRight();
    bool freeform = get_bit(quest_rules, qr_FREEFORM) != 0;
    bool nohorz = isdungeon() && (y <= 26 || y >= 134) && !freeform && !toogam;
    bool novert = isdungeon() && (x <= 26 || x >= 214) && !freeform && !toogam;
    int movedir = -1;

    if(diagonalMovement)
    {
        if((holddir == up && !Up()) || (holddir == down && !Down()) ||
           (holddir == left && !Left()) || (holddir == right && !Right()))
            holddir = -1;

        bool can_turn = charging == 0 && spins == 0;

        if(du && (holddir == -1 || holddir == up) && !novert)
        {
            if(can_turn) dir = up;

            movedir = holddir = up;
            shiftdir = (dr && shiftdir != left && !nohorz) ? right : (dl && shiftdir != right && !nohorz) ? left : -1;
        }
        else if(dd && (holddir == -1 || holddir == down) && !novert)
        {
            if(can_turn) dir = down;

            movedir = holddir = down;
            shiftdir = (dr && shiftdir != left && !nohorz) ? right : (dl && shiftdir != right && !nohorz) ? left : -1;
        }
        else if(dl && (holddir == -1 || holddir == left) && !nohorz)
        {
            if(can_turn) dir = left;

            movedir = holddir = left;
            shiftdir = (du && shiftdir != down && !novert) ? up : (dd && shiftdir != up && !novert) ? down : -1;
        }
        else if(dr && (holddir == -1 || holddir == right) && !nohorz)
        {
            if(can_turn) dir = right;

            movedir = holddir = right;
            shiftdir = (du && shiftdir != down && !novert) ? up : (dd && shiftdir != up && !novert) ? down : -1;
        }
    }
    else
    {
        shiftdir = -1;
        holddir = -1;

        if(!novert && du) movedir = holddir = dir = up;
        else if(!novert && dd) movedir = holddir = dir = down;
        else if(!nohorz && dl) movedir = holddir = dir = left;
        else if(!nohorz && dr) movedir = holddir = dir = right;
    }

    if(movedir < 0 || inlikelike)
    {
        q30_ice_step(0, 0, push);
        return;
    }

    if(diagonalMovement && q30_new_hero_movement())    // (the way a sideview swim will face)
    {
        if(movedir == left || movedir == right)
            q30_ss_dir = movedir;
        else if(shiftdir == left || shiftdir == right)
            q30_ss_dir = shiftdir;
    }

    // Under the new movement rules Link walks (steprate + tmp_step_boost) / 100 pixels a frame
    // (upstream's moveOld2 and get_move); otherwise upstream's moveOld, about 1.5.
    const bool new_movement = q30_new_hero_movement();
    // (top-down swimming comes here only under the new movement rules: upstream's movehero, or
    // moveOld2)
    const bool swim = action == swimming;
    double step = new_movement ? q30_shield_step((q30_steprate + q30_step_boost) / 100.0) : 1.5;
    const bool slowcombo = q30_slow_combo(new_movement), slowcharging = q30_slow_charge();

    if(q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
        step = q30_mod_step(step, swim, slowcombo, slowcharging);
    else if(swim)   // (moveOld2: 2/3 with a swim speed over 60, else 1/2; no slow combos)
        step = zinit.link_swim_speed > 60 ? step / 3 * 2 : step / 2;
    else if(slowcombo && slowcharging)
        step /= 2;
    else if(slowcombo || slowcharging)
        step = step * 2 / 3;

    double diag = (diagonalMovement && shiftdir != -1) ? step * 0.7071 : step;
    double dx = 0, dy = 0;
    double side = diag;     // the step across movedir, when Link walks diagonally
    bool still = false;     // moveOld2 with nowhere to go: it returns before the walk animation

    // moveheroOld and moveOld2: the step is fitted to the walls first (q30_fit_step, with last
    // frame's hero_newstep), then hero_newstep (_diag) is capped at the full step,
    // (steprate + tmp_step_boost) / 100, neither part of the step goes past it, and it becomes
    // the full step again. A shift that can't clear is dropped (shiftdir -1), and then the
    // step along movedir isn't cut to a diagonal one.
    // (upstream's moveheroOld: in sideview, up or down off a sideview ladder isn't walkable at all)
    const bool sv_block = new_movement && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) && isSideview() && !toogam
                          && (movedir == up || movedir == down) && !q30_on_svladder && !(ladderx && laddery && ladderdir == up)
                          && !q30_is_side_swim();

    // upstream's moveheroOld with diagonal movement (moveOld2): blocked the way Link faces, he is
    // shoved round a corner by moveheroOld's own rule below, not movehero's shove (only
    // qr_NEW_HERO_MOVEMENT2's walk has that). Inside a 3.0 scrolling region as well.
    const bool q30_old_diag = diagonalMovement && new_movement && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2);
    bool q30_old_blocked = false;
    bool q30_old_unwalkable = false;    // (moveOld2: no step along movedir then, only the shift)

    // (the walks before qr_NEW_HERO_MOVEMENT2: upstream's moveheroOld asks walkflag ahead of him first,
    // which puts the ladder out)
    if(q30_active() && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) && !swim && !sv_block && !(ladderx + laddery) && can_deploy_ladder())
    {
        // (upstream's walkflag takes the nearest pixel)
        const double lx = double(x), ly = double(y), feet = ly + (bigHitbox ? 0 : 8);

        switch(movedir)
        {
        case up: walkflag(q30_near(lx), q30_near(feet - step), 2, up); break;
        case down: walkflag(q30_near(lx), q30_near(ly + 15 + step), 2, down); break;
        case left: walkflag(q30_near(lx - step), q30_near(feet), 1, left); break;
        default: walkflag(q30_near(lx + 15 + step), q30_near(feet), 1, right); break;
        }
    }

    if(new_movement && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
    {
        const double movepix = q30_shield_step((q30_steprate + q30_step_boost) / 100.0);
        const bool walkable = !sv_block && q30_fit_step(movedir, q30_hero_newstep, -1, 0);
        still = !walkable;

        if(swim)
            q30_swim_step_info(movedir, q30_hero_newstep, -1, 0);

        q30_old_blocked = !walkable && q30_old_diag && !sv_block;
        q30_old_unwalkable = !walkable;

        if(shiftdir >= 0 && diagonalMovement)
        {
            bool clear = q30_fit_step(shiftdir, q30_hero_newstep_diag, -1, 0);

            if(swim)
                q30_swim_step_info(shiftdir, q30_hero_newstep_diag, -1, 0);

            if(clear && walkable)
            {
                clear = q30_fit_step(shiftdir, q30_hero_newstep_diag, movedir, q30_hero_newstep);

                if(swim)
                    q30_swim_step_info(shiftdir, q30_hero_newstep_diag, movedir, q30_hero_newstep);
            }

            if(!clear)
            {
                side = 0;
                diag = step;
            }
            else
                still = false;
        }

        q30_hero_newstep = zc_min(q30_hero_newstep, movepix);
        q30_hero_newstep_diag = zc_min(q30_hero_newstep_diag, movepix);
        diag = zc_min(diag, q30_hero_newstep);
        side = zc_min(side, q30_hero_newstep_diag);
        q30_hero_newstep = q30_hero_newstep_diag = movepix;
    }

    switch(movedir)
    {
    case up: dy = -diag; break;
    case down: dy = diag; break;
    case left: dx = -diag; break;
    default: dx = diag; break;
    }

    // (upstream's moveOld2 takes the step along movedir only while moveheroOld found it walkable;
    // its walkflag can block where movexy's scr_walkflag wouldn't, e.g. a guy's room's top)
    if(q30_old_unwalkable && q30_active())
    {
        if(movedir == up || movedir == down)
            dy = 0;
        else
            dx = 0;
    }

    if(movedir == up || movedir == down)
    {
        if(shiftdir == left) dx = -side;
        else if(shiftdir == right) dx = side;
    }
    else
    {
        if(shiftdir == up) dy = -side;
        else if(shiftdir == down) dy = side;
    }

    if(q30_ice_step(dx, dy, push))      // (ice: he slides instead)
        return;

    // a step of 0 (Hero->Step = 0, or a combo that stops him) isn't walking: Link stands as he is
    // (upstream's new_engine_move and moveOld2 return at once)
    if(new_movement && !still && dx == 0 && dy == 0)
        return;

    if(q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) && q30_water_hop(dx, dy))
        return;

    if(swim)   // (upstream's new_engine_move: a swimming Link steps every other frame)
    {
        if(!(frame & 1) && !still && (dx != 0 || dy != 0))
            linkstep();
    }
    else if(!still)
    {
        linkstep();

        if(charging == 0 && spins == 0 && q30_hz() == 0 && !(isSideview() && !ON_SIDEPLATFORM && !q30_on_svladder))
            action = walking;

        if(++link_count > (16 * link_animation_speed))
            link_count = 0;
    }

    if(charging != 0 && attack == wHammer)
        return;

    static FILE *walk_dbg = getenv("ZC_WALK_DEBUG") ? fopen(getenv("ZC_WALK_DEBUG"), "w") : NULL;  // diagnostics

    if(walk_dbg)
    {
        const int py = movedir == up ? int(y) + 7 : movedir == down ? int(y) + 17 : int(y) + 8;
        const int px = movedir == left ? int(x) - 2 : movedir == right ? int(x) + 17 : int(x);
        fprintf(walk_dbg, "%d dir %d dx %.4f dy %.4f at %.4f,%.4f walkable %d gridlock %d diag %d drown %d oldwarp %d nhm2 %d smarter %d action %d | %d,%d:", frame, movedir, dx, dy, double(x), double(y), still ? 0 : 1,
                q30_no_gridlock() ? 0 : 1, diagonalMovement ? 1 : 0, get_bit(quest_rules, qr_DROWN) ? 1 : 0, get_bit(quest_rules, qr_OLDSTYLEWARP) ? 1 : 0,
                q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) ? 1 : 0, q30_quest_rule(217) ? 1 : 0, int(action), px, py);

        for(int i = 0; i < 3; ++i)
        {
            const int qx = (movedir == up || movedir == down) ? px + i * 8 - (i == 2 ? 1 : 0) : px, qy = (movedir == up || movedir == down) ? py : py + i * 4;

            if(qx >= 0 && qx < 256 && qy >= 0 && qy < 176)
            {
                const int cid = MAPCOMBO(qx, qy);
                const Q30Combo *qc = q30_combo(cid);
                fprintf(walk_dbg, " [%d,%d cid %d type %d walk %x usr %lx wf %d]", qx, qy, cid, combobuf[cid].type, qc ? qc->walk : combobuf[cid].walk,
                        qc ? (unsigned long)qc->usrflags : 0UL, _walkflag(qx, qy, 1) ? 1 : 0);
            }
        }

        fprintf(walk_dbg, " items ladder %d flippers %d\n", current_item(itype_ladder), current_item(itype_flippers));
        fflush(walk_dbg);
    }
    q30_old_walk_step = !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2);
    bool moved;

    // (upstream's moveOld2, qr_NEW_HERO_MOVEMENT's walk, moves Link by the fitted step itself,
    // sprite::move: moveheroOld's walkflag already said where he may go)
    if(q30_active() && new_movement && !q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) && !isSideview())
    {
        x = fix(double(x) + dx);
        y = fix(double(y) + dy);
        moved = !q30_old_unwalkable;

        // (moveOld2 then looks 4 pixels up from there, whichever way he went: he may hop in, or the ladder comes out)
        execute(walkflag(q30_near(double(x)), q30_near(double(y)) + (bigHitbox ? 0 : 8) - 4, 2, up));
    }
    else
        moved = q30_move_xy(dx, dy, !q30_old_diag) && !(q30_old_unwalkable && q30_active());   // (moveheroOld: !walkable)

    q30_old_walk_step = false;

    // upstream keeps Link's position in 1/10000 pixels (zfix); a 2.55 step doesn't fit 1/65536
    // pixels, so put him back on that grid each step, or the error grows until a position
    // upstream has at .5 lands under it (and rounds the other way, e.g. the camera)
    x = fix(floor(double(x) * 10000 + 0.5) / 10000);
    y = fix(floor(double(y) * 10000 + 0.5) / 10000);

    // upstream's corner-shove after an unwalkable step with diagonal movement: whole pixels, a
    // pixel round a corner he clips, else pushing (only the sideview case is upstream's here)
    if(sv_block)
    {
        if(diagonalMovement && shiftdir == -1)
            q30_side_swim_blocked(movedir, push, true);
        else if(diagonalMovement)
            pushing = push + 1;

        return;
    }

    if(q30_old_blocked && !moved)
        q30_side_swim_blocked(movedir, push, shiftdir == -1);  // (moveheroOld's corner-shove, else a push)
    else if(moved)
        return;
    else
        pushing = push + 1;

    // (qr_NEW_HERO_MOVEMENT2's walk has the ladder in q30_move_xy)
    if(q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
        return;

    // Blocked: let 2.53's walkflag start a hop into water or put the ladder down.
    int top = int(y) + (bigHitbox ? 0 : 8);
    WalkflagInfo info;

    switch(movedir)
    {
    case up: info = walkflag(int(x), top - 2, 2, up); break;
    case down: info = walkflag(int(x), int(y) + 17, 2, down); break;
    case left: info = walkflag(int(x) - 2, top, 1, left); break;
    default: info = walkflag(int(x) + 17, top, 1, right); break;
    }

    // (qr_NEW_HERO_MOVEMENT2's walk hops into and out of water by q30_water_hop alone, and a swimming
    // step of qr_NEW_HERO_MOVEMENT's has been seen to: q30_swim_step_info)
    if(!q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2) && !(swim && new_movement))
        execute(info);
}

// ---- 2.55/3.0 sideview swimming: each frame's upkeep and the movement ------------------
// (upstream's hero.cpp; the state and SetSwim are at the top of this file)

// zfix keeps four decimals, cut off: its products and quotients, for the swim steps
static inline double q30_ss_zfix(double v)
{
    return (v < 0 ? ceil(v * 10000) : floor(v * 10000)) / 10000;
}

// upstream keeps Link's position in 1/10000 pixels; put him back on that grid after a step
static inline fix q30_ss_grid(double v)
{
    return fix(floor(v * 10000 + 0.5) / 10000);
}

// Each frame Link swims, attacks or is hit in a sideview screen's water (animate's
// sideswimming, sideswimattacking and sideswimhit case): once any of his four points is out of
// the water he stops swimming, and gravity has him again.
void LinkClass::q30_side_swim_tick()
{
    if(DRIEDLAKE)
    {
        if(action != swimming)      // (the swimming case does this for itself)
        {
            action = none;
            hopclk = 0;
        }

        q30_ss = false;
        return;
    }

    if(action == attacking && (frame & 1))     // (so does it step)
        linkstep();

    const int ix = q30_ss_int(double(x)), iy = q30_ss_int(double(y));

    // in solid water Link hops out, as in any water
    if(_walkflag(x + 7, y + (bigHitbox ? 6 : 11), 1) || _walkflag(x + 7, y + (bigHitbox ? 9 : 12), 1) ||
       _walkflag(x + 8, y + (bigHitbox ? 6 : 11), 1) || _walkflag(x + 8, y + (bigHitbox ? 9 : 12), 1))
        return;

    // (y + 14 as the check that starts the swim, q30_drown_water: a pixel lower, he stopped and started
    // it again every frame at the water's bottom edge and couldn't swim out)
    if(!iswater(MAPCOMBO(ix + 4, iy + 9)) || !iswater(MAPCOMBO(ix + 4, iy + 14)) ||
       !iswater(MAPCOMBO(ix + 11, iy + 9)) || !iswater(MAPCOMBO(ix + 11, iy + 14)))
    {
        hopclk = 0;
        diveclk = 0;

        if(action != attacking)
            action = none;

        hopdir = -1;
        q30_ss = false;
    }
}

// Sideview gravity's part: no falling in the water. With no direction held Link drifts by the
// swim gravity (down when positive) while that way is open.
void LinkClass::q30_side_swim_float()
{
    fall = hoverclk = jumping = 0;
    q30_hover_rest = 0;
    q30_hover_out = false;      // (upstream's hoverflags: his boots work again when he jumps out)

    if(DrunkUp() || DrunkDown() || DrunkLeft() || DrunkRight() || autostep)
        return;

    const int ix = q30_ss_int(double(x));
    const int above = q30_ss_int(double(y) + (bigHitbox ? 0 : 8) - 2);
    WalkflagInfo info = q30_ss_grav < 0 ? walkflag(ix, above, 2, up) : walkflag(ix, q30_ss_int(double(y) + 15 + 2), 2, down);

    execute(info);

    if(!info.isUnwalkable() && (q30_ss_grav > 0 || iswater(MAPCOMBO(ix, above))))
        y = q30_ss_grid(double(y) + q30_ss_grav / 10000.0);
}

// The way Link faces after a swim step d2 (moveOld2's and get_move's): not turned by an attack,
// and under qr_SIDESWIMDIR only ever left or right.
void LinkClass::q30_side_swim_face(int d2)
{
    const bool swimdir = q30_quest_rule(245);
    const bool vert = d2 == up || d2 == down;

    if((charging == 0 || attack == wHammer) && spins == 0 && (attackclk != HAMMERCHARGEFRAME || q30_quest_rule(491))
       && action != attacking && !(swimdir && vert))
        dir = d2;
    else if(swimdir && vert && (shiftdir == left || shiftdir == right) && charging == 0 && spins == 0)
        dir = shiftdir;
}

// Swimming up through the surface: the init data's jump throws Link out of the water (he stops
// swimming); with none he is put back by the step dy he took.
void LinkClass::q30_side_swim_surface(double dy)
{
    if(q30_ss_jump != 0)
    {
        fall = fix(-(FEATHERJUMP * (q30_ss_jump / 10000.0)));
        sfx(WAV_ZN1SPLASH, int(x));
        hopclk = 0;
        action = (charging || spins) ? attacking : none;
        q30_ss = false;
    }
    else
        y = q30_ss_grid(double(y) - dy);
}

// upstream's moveOld2 for the sideview swimming actions: a step at the init data's up, side or
// down rate. d2 is the way; walkable and shiftdir are as moveheroOld left them.
void LinkClass::q30_side_swim_step(int d2)
{
    if(inlikelike)
        return;

    const double movepix = (q30_steprate + q30_step_boost) / 100.0;
    const int top = bigHitbox ? 0 : 8;
    double steps[4];    // up, down, left, right
    double dx = 0, dy = 0;
    bool checkladder = false;

    steps[up] = q30_ss_up / -100.0;
    steps[down] = q30_ss_down / 100.0;
    steps[left] = q30_ss_side / -100.0;
    steps[right] = q30_ss_side / 100.0;

    // (a top-down swim's 2/3 or 1/2 speed isn't this swim's; charging and slow combos still slow it)
    const bool slowcombo = (combo_class_buf[combobuf[MAPCOMBO(x+7,y+8)].type].slow_movement && (q30_hz() == 0 || (tmpscr->flags2 & fAIRCOMBOS))) ||
                           (isSideview() && (ON_SIDEPLATFORM || q30_on_svladder) && combo_class_buf[combobuf[MAPCOMBO(x+7,y+8)].type].slow_movement);
    const bool slowcharging = charging > 0 &&
        q30_slow_charging((directWpn>-1 && itemsbuf[directWpn].family==itype_sword) ? directWpn : current_item_id(itype_sword));

    for(int i = 0; i < 4; ++i)
    {
        if(slowcharging != slowcombo)
            steps[i] = q30_ss_zfix(q30_ss_zfix(steps[i] / 3.0) * 2);
        else if(slowcharging && slowcombo)
            steps[i] = q30_ss_zfix(steps[i] / 2);
    }

    if(diagonalMovement)
    {
        const bool vert = d2 == up || d2 == down;
        const bool across = vert ? (shiftdir == left || shiftdir == right) : (shiftdir == up || shiftdir == down);

        if(across && q30_hero_newstep > 0 && q30_hero_newstep_diag > 0)
            for(int i = 0; i < 4; ++i)
                steps[i] = q30_ss_zfix(steps[i] * 0.7071);

        const bool surface = !iswater(MAPCOMBO(q30_ss_int(double(x)), q30_ss_int(double(y) + top + floor(steps[up]))));

        if(vert)
        {
            if(across)
                dx = steps[shiftdir];

            if(walkable)
            {
                dy = steps[d2];
                checkladder = d2 == up && surface;
            }
        }
        else
        {
            if(across)
            {
                dy = steps[shiftdir];
                checkladder = shiftdir == up && surface;
            }

            if(walkable)
                dx = steps[d2];
        }
    }
    else if(d2 == up || d2 == down)
        dy = steps[d2];
    else
        dx = steps[d2];

    q30_hero_newstep = q30_hero_newstep_diag = movepix;
    q30_side_swim_face(d2);

    if(dx == 0 && dy == 0)
        return;

    if(!(frame & 1))
        linkstep();

    if(charging != 0 && attack == wHammer)
        return;

    x = q30_ss_grid(double(x) + dx);
    y = q30_ss_grid(double(y) + dy);

    const double head = double(y) + top - 4;
    WalkflagInfo info = walkflag(q30_ss_int(double(x)), q30_ss_int(head), 2, up);

    execute(info);

    if(checkladder && !info.isUnwalkable() && head > 0)
        q30_side_swim_surface(dy);
}

// moveheroOld's wall checks with diagonal movement: the step s the way d from where Link is,
// along his way (main) or across it.
LinkClass::WalkflagInfo LinkClass::q30_side_swim_probe(int d, double s, bool main)
{
    const double bx = double(x), by = double(y);
    const int top = bigHitbox ? 0 : 8;
    WalkflagInfo info;

    if(d == up)
    {
        const double ty = by - s;
        const int py = q30_ss_int(top + ty);

        info = walkflag(q30_ss_int(bx), py, 2, up) || walkflag(q30_ss_int(bx + 15), py, 1, up);

        if(ty < 0 && !bigHitbox)    // (the screen above)
        {
            info = info || walkflag(q30_ss_int(bx), 0, 2, up);
            info = info || walkflag(q30_ss_int(bx + 15), 0, 1, up);
        }

        info = info || walkflagMBlock(q30_ss_int(bx + 15), py);
    }
    else if(d == down)
    {
        const int py = q30_ss_int(15 + by + s);

        info = walkflag(q30_ss_int(bx), py, 2, down);

        if(int(floor(bx)) & 7)
            info = info || walkflag(q30_ss_int(bx + 15), py, 1, down);
        else
            info = info || walkflagMBlock(q30_ss_int(bx + 15), py);
    }
    else
    {
        const int px = q30_ss_int(d == left ? bx - s : bx + 15 + s);

        info = walkflag(px, q30_ss_int(by + top), 1, d);

        if(main)
            info = info || walkflag(px, q30_ss_int(by + 8), 1, d);

        info = info || walkflag(px, q30_ss_int(by + 15), 1, d);
    }

    return info;
}

// Blocked the way d with nothing held across it: Link is put on whole pixels and nudged round a
// corner he only clips, else he pushes. (With diagonal movement always; with four ways only
// off the half-tile grid, shove false otherwise.)
void LinkClass::q30_side_swim_blocked(int d, int push, bool shove)
{
    if(!shove)
    {
        pushing = push + 1;
        return;
    }

    x = q30_ss_int(double(x));
    y = q30_ss_int(double(y));

    const int ix = int(x), iy = int(y), top = bigHitbox ? 0 : 8;
    const bool sensitive = q30_quest_rule(Q30_QR_SENSITIVE_SOLID_DAMAGE);
    const bool no_damage = hclk || q30_quest_rule(Q30_QR_LENIENT_SOLID_DAMAGE) || get_bit(quest_rules, qr_NOSOLIDDAMAGECOMBOS) ||
                           (q30_hz() > 0 && !(tmpscr->flags2 & fAIRCOMBOS));

    if(d == up || d == down)
    {
        const int py = d == up ? iy + top - 1 : iy + 16;

        if(!_walkflag(ix, py, 1) && !_walkflag(ix + 8, py, 1) && _walkflag(ix + 15, py, 1))
        {
            if(no_damage || !checkdamagecombos(ix + (sensitive ? 15 : 11), py))
                x = ix - 1;
        }
        else if(_walkflag(ix, py, 1) && !_walkflag(ix + 7, py, 1) && !_walkflag(ix + 15, py, 1))
        {
            if(no_damage || !checkdamagecombos(ix + (sensitive ? 0 : 4), py))
                x = ix + 1;
        }
        else
            pushing = push + 1;
    }
    else
    {
        const int px = d == left ? ix - 1 : ix + 16, v2 = bigHitbox ? 8 : 12;

        if(!_walkflag(px, iy + top, 1) && !_walkflag(px, iy + v2, 1) && _walkflag(px, iy + 15, 1))
        {
            if(no_damage || !checkdamagecombos(px, iy + (sensitive ? 15 : 11)))
                y = iy - 1;
        }
        else if(_walkflag(px, iy + top, 1) && !_walkflag(px, iy + v2 - 1, 1) && !_walkflag(px, iy + 15, 1))
        {
            if(no_damage || !checkdamagecombos(px, iy + top + (sensitive ? 0 : 4)))
                y = iy + 1;
        }
        else
            pushing = push + 1;
    }
}

// Link's movement while he swims in a sideview screen's water: upstream's moveheroOld (its
// qr_NEW_HERO_MOVEMENT walk, which this swim always takes) or, under qr_NEW_HERO_MOVEMENT2,
// movehero with get_move and movexy.
void LinkClass::q30_side_swim_move(int push)
{
    const bool du = DrunkUp(), dd = DrunkDown(), dl = DrunkLeft(), dr = DrunkRight();
    const bool freeform = get_bit(quest_rules, qr_FREEFORM) != 0;
    const bool can_turn = charging == 0 && spins == 0;
    const bool swimdir = q30_quest_rule(245);       // qr_SIDESWIMDIR: Link only faces left or right
    const bool edge_x = isdungeon() && (x <= 26 || x >= 214) && !freeform;
    const bool edge_y = isdungeon() && (y <= 26 || y >= 134) && !freeform;
    const int top = bigHitbox ? 0 : 8;
    WalkflagInfo info;

    if(diagonalMovement && ((holddir == up && !Up()) || (holddir == down && !Down()) ||
                            (holddir == left && !Left()) || (holddir == right && !Right())))
        holddir = -1;

    const bool go_up = du && (holddir == -1 || holddir == up), go_down = dd && (holddir == -1 || holddir == down);
    const bool go_left = dl && (holddir == -1 || holddir == left), go_right = dr && (holddir == -1 || holddir == right);

    if(q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))
    {
        const bool nohorz = edge_y && !toogam, novert = edge_x && !toogam;
        int movedir = -1;

        if(!diagonalMovement)
        {
            shiftdir = holddir = -1;

            if(!novert && du) movedir = up;
            else if(!novert && dd) movedir = down;
            else if(!nohorz && dl) movedir = left;
            else if(!nohorz && dr) movedir = right;

            if(movedir >= 0)
                holddir = dir = movedir;
        }
        else if((go_up || go_down) && !novert)
        {
            movedir = holddir = go_up ? up : down;

            if(can_turn && action != attacking && !swimdir)
                dir = movedir;

            shiftdir = (dr && shiftdir != left && !nohorz) ? right : (dl && shiftdir != right && !nohorz) ? left : -1;

            if(shiftdir >= 0 && can_turn)
            {
                if(swimdir)
                    dir = shiftdir;

                q30_ss_dir = shiftdir;
            }
        }
        else if((go_left || go_right) && !nohorz)
        {
            movedir = holddir = go_left ? left : right;

            if(can_turn && action != attacking)
                dir = movedir;

            q30_ss_dir = movedir;
            shiftdir = (du && shiftdir != down && !novert) ? up : (dd && shiftdir != up && !novert) ? down : -1;
        }

        if(movedir < 0 || inlikelike)
            return;

        const bool vert = movedir == up || movedir == down;
        const double scale = (diagonalMovement && shiftdir >= 0) ? 0.7071 : 1;
        const double up_step = q30_ss_zfix(q30_ss_up / -100.0 * scale), down_step = q30_ss_zfix(q30_ss_down / 100.0 * scale);
        const double side_step = q30_ss_zfix(q30_ss_side / 100.0 * scale);
        const int hd = vert ? shiftdir : movedir, vd = vert ? movedir : shiftdir;
        const double dx = hd == left ? -side_step : hd == right ? side_step : 0;
        const double dy = vd == up ? up_step : vd == down ? down_step : 0;

        q30_side_swim_face(movedir);

        if(q30_water_hop(dx, dy))
            return;

        if(!(frame & 1))
            linkstep();

        if(charging != 0 && attack == wHammer)
            return;

        const bool moved = q30_move_xy(dx, dy, true);

        x = q30_ss_grid(double(x));
        y = q30_ss_grid(double(y));

        if(dy < 0 && !iswater(MAPCOMBO(q30_ss_int(double(x)), q30_ss_int(double(y) + top - 2)))
           && q30_can_move(0, -2) && double(y) + top - 4 > 0)
        {
            if(q30_ss_jump != 0)
                q30_side_swim_surface(0);
            else
                q30_move_xy(0, -dy, false);
        }

        if(!moved)
            pushing = push + 1;

        return;
    }

    if(diagonalMovement)
    {
        int d = -1;

        walkable = false;

        if(go_up && !(edge_x && !toogam)) d = up;
        else if(go_down && !(edge_x && !toogam)) d = down;
        else if(go_left && !(edge_y && !toogam)) d = left;
        else if(go_right && !(edge_y && !toogam)) d = right;

        if(d < 0)
            return;

        const bool vert = d == up || d == down;

        holddir = d;

        if(vert)
        {
            if(can_turn && action != attacking && !swimdir)
                dir = d;

            shiftdir = (dr && shiftdir != left) ? right : (dl && shiftdir != right) ? left : -1;

            if(shiftdir >= 0 && can_turn)
            {
                if(swimdir)
                    dir = shiftdir;

                q30_ss_dir = shiftdir;
            }
        }
        else
        {
            if(can_turn && action != attacking)
                dir = d;

            q30_ss_dir = d;
            shiftdir = (du && shiftdir != down) ? up : (dd && shiftdir != up) ? down : -1;
        }

        // the step along d: while it ends in a wall Link's position is rounded, then the step cut
        for(;;)
        {
            info = q30_side_swim_probe(d, q30_hero_newstep, true);
            execute(info);

            if(!info.isUnwalkable())
            {
                walkable = true;
                break;
            }

            fix &pos = vert ? y : x;
            const double p = double(pos);

            if(p != floor(p))
                pos = fix(p < 0 ? ceil(p - 0.5) : floor(p + 0.5));
            else if(q30_hero_newstep > 1)
                q30_hero_newstep = q30_hero_newstep != floor(q30_hero_newstep) ? floor(q30_hero_newstep) : q30_hero_newstep - 1;
            else
                break;
        }

        // the step across it, and the corner both lead to; a blocked one is dropped for this frame
        const int s = shiftdir;

        if(vert ? edge_y : edge_x)
            shiftdir = -1;

        while(shiftdir != -1)
        {
            info = q30_side_swim_probe(s, q30_hero_newstep_diag, false);
            execute(info);

            if(!info.isUnwalkable())
            {
                if(!walkable)
                    break;

                const double hs = vert ? q30_hero_newstep_diag : q30_hero_newstep, vs = vert ? q30_hero_newstep : q30_hero_newstep_diag;
                const int h = vert ? s : d, v = vert ? d : s;
                const int px = q30_ss_int(h == left ? double(x) - hs : double(x) + 15 + hs);
                const int py = q30_ss_int(v == up ? top + double(y) - vs : double(y) + 15 + vs);

                info = walkflag(px, py, 1, s);
                execute(info);

                if(!info.isUnwalkable())
                    break;
            }

            fix &pos = vert ? x : y;
            const double p = double(pos);

            if(p != floor(p))
                pos = fix(p < 0 ? ceil(p - 0.5) : floor(p + 0.5));
            else if(q30_hero_newstep_diag > 1)
                q30_hero_newstep_diag = q30_hero_newstep_diag != floor(q30_hero_newstep_diag) ? floor(q30_hero_newstep_diag) : q30_hero_newstep_diag - 1;
            else
                shiftdir = -1;
        }

        q30_side_swim_step(d);
        shiftdir = s;

        if(!walkable)
        {
            if(shiftdir == -1)
                q30_side_swim_blocked(d, push, true);
            else
                pushing = push + 1;
        }

        return;
    }

    // Four ways: up or down first, then left or right when that is blocked or not held.
    if(!(edge_x && !toogam) && (du || dd))
    {
        const int d = du ? up : down;
        double tx = double(x), ty = double(y), ts = q30_hero_newstep;

        for(;;)
        {
            const int py = q30_ss_int(d == up ? ty + top - ts : ty + 15 + ts);

            info = walkflag(q30_ss_int(tx), py, 2, d);

            // the far corner in a wall counts, unless both corners are (solid) water
            if(_walkflag(int(tx + 15), int(d == up ? ty + top - ts : ty + 15 + ts), 1) && !(iswater(MAPCOMBO(q30_ss_int(tx), py)) && iswater(MAPCOMBO(q30_ss_int(tx + 15), py))))
                info.setUnwalkable(true);

            if(!info.isUnwalkable())
                break;

            if(ty != floor(ty))
                ty = floor(ty);
            else if(ts > 1)
                ts = ts != floor(ts) ? floor(ts) : ts - 1;
            else
                break;
        }

        execute(info);

        if(!info.isUnwalkable())
        {
            x = fix(tx);
            y = fix(ty);
            q30_hero_newstep = ts;
            q30_side_swim_step(d);
            return;
        }

        if(!dl && !dr)
        {
            q30_side_swim_blocked(d, push, q30_no_gridlock());

            if(can_turn)
                dir = d;

            return;
        }
    }

    if(edge_y && !toogam)
        return;

    if(dl || dr)
    {
        const int d = dl ? left : right;
        double tx = double(x), ty = double(y), ts = q30_hero_newstep;

        for(;;)
        {
            const int px = q30_ss_int(d == left ? tx - ts : tx + 15 + ts);

            info = walkflag(px, q30_ss_int(ty + top), 1, d) || walkflag(px, q30_ss_int(ty), 1, d);

            if(q30_ss_int(double(y)) & 7)
                info = info || walkflag(px, q30_ss_int(ty + 16), 1, d);

            if(!info.isUnwalkable())
                break;

            if(tx != floor(tx))
                tx = floor(tx);
            else if(ts > 1)
                ts = ts != floor(ts) ? floor(ts) : ts - 1;
            else
                break;
        }

        execute(info);

        if(!info.isUnwalkable())
        {
            x = fix(tx);
            y = fix(ty);
            q30_hero_newstep = ts;
            q30_side_swim_step(d);
            return;
        }

        if(!du && !dd)
        {
            q30_side_swim_blocked(d, push, q30_no_gridlock());

            if(can_turn)
                dir = d;
        }
    }
}

// qr_BETTER_RAFT: a dock whose raft path doesn't lead the way Link faces can still start
// the raft along whichever direction does have a raft flag.
// ---- 2.55+ slopes: upstream's hero.cpp slope handling ------------------------------
// Every function returns at once on a screen without slopes, so 2.53 quests never get here.
// Positions are zfix raw values (1/10000 pixel), as in q30_triggers.cpp's slope code.

void LinkClass::q30_slope_box(int yofs, int &bx, int &by, int &bw, int &bh)
{
    bx = q30_raw(x);
    by = q30_raw(y) + (bigHitbox ? 0 : 80000) + yofs;
    bw = 160000;
    bh = bigHitbox ? 160000 : 80000;
}

// The start of Link's frame: upstream's old_x and old_y.
// Test aids for 2.55+ quests: ZC_SLOPE_TEST="dmap,screen,x,y" warps there on the first frame
// of play (the Goto cheat's way) and puts Link at x,y; ZC_SLOPE_TRACE=file logs Link on
// screens with slopes.
void LinkClass::q30_slopes_begin()
{
    static int test = -1, tdmap = 0, tscr = 0, tx = 0, ty = 0;

    q30_platformfell = false;

    if(!q30_active())
        return;

    if(test < 0)
    {
        const char *t = getenv("ZC_SLOPE_TEST");
        test = (t && sscanf(t, "%d,%d,%d,%d", &tdmap, &tscr, &tx, &ty) == 4) ? 1 : 0;

        if(test)
        {
            cheat_goto_dmap = tdmap;
            cheat_goto_screen = tscr;
            do_cheat_goto = true;
        }

        const char *tr = getenv("ZC_SLOPE_TRACE");
        q30_slope_trace = tr ? fopen(tr, "w") : NULL;
    }
    else if(test == 1 && currdmap == tdmap)
    {
        x = tx;
        y = ty;
        fall = 0;
        test = 2;

        // more test aids: ZC_TEST_ITEMS="id,id" gives items, ZC_TEST_BITEM=id puts one on B,
        // ZC_TEST_LIFE / ZC_TEST_RUPEES set those, ZC_TEST_BOTTLE="slot,type" fills a bottle slot
        if(const char *gi = getenv("ZC_TEST_ITEMS"))
            for(const char *p = gi; *p;)
            {
                int id = atoi(p);

                if(id > 0 && id < q30_items_end())
                    getitem(id, true);

                while(*p && *p != ',')
                    ++p;

                if(*p)
                    ++p;
            }

        if(const char *gb = getenv("ZC_TEST_BITEM"))
            Bwpn = directItemB = atoi(gb);

        if(const char *gl = getenv("ZC_TEST_LIFE"))
            game->set_life((word)atoi(gl));

        if(const char *gr = getenv("ZC_TEST_RUPEES"))
            game->set_rupies((word)atoi(gr));

        int bslot = 0, btype = 0, did = 0, dx = 0, dy = 0;

        if(const char *gd = getenv("ZC_TEST_DROP"))     // "id,x,y": an item on the ground
            if(sscanf(gd, "%d,%d,%d", &did, &dx, &dy) == 3 && did > 0 && did < q30_items_end())
                additem(dx, dy, did, 0);

        if(const char *gs = getenv("ZC_TEST_BOTTLE"))
            if(sscanf(gs, "%d,%d", &bslot, &btype) == 2)
                q30_set_bottle_slot(bslot, btype);

        // the screen's solidity by quarter tiles: # solid, / slope, . open
        for(int r = 0; q30_slope_trace && r < 22; ++r)
        {
            char row[33];

            for(int c = 0; c < 32; ++c)
            {
                bool sl = q30_check_slope((c * 8) * 10000, (r * 8) * 10000, 80000, 80000, false, false) != 0;
                row[c] = sl ? '/' : _walkflag(c * 8 + 4, r * 8 + 4, 1) ? '#' : '.';
            }

            row[32] = 0;
            fprintf(q30_slope_trace, "map %2d %s\n", r * 8, row);
        }
    }

    static FILE *link_trace = getenv("ZC_LINK_TRACE") ? fopen(getenv("ZC_LINK_TRACE"), "w") : NULL;  // diagnostics

    if(link_trace)
    {
        fprintf(link_trace, "%d scr %d x %.4f y %.4f dir %d action %d keys %d%d%d%d ctype %d conv %d\n", frame, currscr, double(x), double(y), dir, int(action),
                Up(), Down(), Left(), Right(), COMBOTYPE(x+7,y+(bigHitbox?8:12)), is_on_conveyor ? 1 : 0);
        fprintf(link_trace, "    lstep %d pushing %d attackclk %d link_count %d style %d\n", int(lstep), int(pushing), int(attackclk), int(link_count), int(zinit.linkanimationstyle));
        fflush(link_trace);
    }

    if(q30_slope_trace && getenv("ZC_TEST_ITEMS") && test == 2)
    {
        fprintf(q30_slope_trace, "%d scr %d x %.1f y %.1f life %d rupies %d action %d bottles %d %d %d %d B %d keys %d%d%d%d\n", frame, currscr, double(x), double(y),
                game->get_life(), game->get_rupies(), int(action), q30_bottle_slot(0), q30_bottle_slot(1), q30_bottle_slot(2), q30_bottle_slot(3), Bwpn,
                Up(), Down(), Left(), Right());
        fflush(q30_slope_trace);
    }
    else if(q30_slope_trace && q30_slopes_here())
    {
        fprintf(q30_slope_trace, "%d scr %d x %.4f y %.4f fall %d jump %d slopeid %d onplat %d action %d keys %d%d%d%d\n", frame, currscr,
                double(x), double(y), int(fall), jumping, q30_slopeid, q30_onplatid, int(action), Up(), Down(), Left(), Right());
        fflush(q30_slope_trace);
    }

    q30_slope_ox = q30_raw(x);
    q30_slope_oy = q30_raw(y) + (bigHitbox ? 0 : 80000);
}

// Standing on a slope in sideview (the slope test of upstream's on_sideview_solid_oldpos).
bool LinkClass::q30_slope_under(int yofs, bool fallthrough)
{
    if(!q30_slopes_here() || !isSideview())
        return false;

    int bx, by, bw, bh;
    q30_slope_box(yofs + 1, bx, by, bw, bh);
    return q30_check_new_slope(bx, by, bw, bh, q30_slope_ox, q30_slope_oy, fallthrough, true, q30_slopeid) < 0;
}

// upstream's platform_fallthrough
bool LinkClass::q30_fallthrough_input()
{
    if(!(q30_quest_rule(181) ? DrunkDown() : Down()))
        return false;

    if(q30_quest_rule(180))     // qr_DOWN_FALL_THROUGH_SIDEVIEW_PLATFORMS
        return true;

    if(jumping < 0 && q30_quest_rule(183))
        return true;

    // about to step onto a slope: a full 16x16 box at Link's own position
    int hx = q30_raw(x), hy = q30_raw(y), oy = q30_slope_oy - (bigHitbox ? 0 : 80000);

    if(q30_check_new_slope(hx, hy + 1, 160000, 160000, q30_slope_ox, oy, false, true, 0) < 0)
        return false;

    return q30_check_new_slope(hx, hy + 10001, 160000, 160000, q30_slope_ox, oy, false, true, 0) < 0
        || q30_check_new_slope(hx, hy + 20001, 160000, 160000, q30_slope_ox, oy, false, true, 0) < 0;
}

// upstream's on_sideview_solid_oldpos: misc 1 leaves slopes out, 2 tests only slopes, 3 lets
// slopes marked to fall through be fallen through.
bool LinkClass::q30_sideview_solid(int yofs, bool ignore_fallthrough, int misc)
{
    int bx, by, bw, bh;
    q30_slope_box(yofs + 1, bx, by, bw, bh);

    if(misc != 1 && q30_check_new_slope(bx, by, bw, bh, q30_slope_ox, q30_slope_oy, misc == 3, true, q30_slopeid) < 0)
        return true;

    if(misc == 2)
        return false;

    double fy = double(y) + yofs / 10000.0;
    int ix = q30_round(double(x)), iy = q30_round(fy);     // truncated, as upstream's zfix_round

    if(_walkflag(ix + 4, iy + 16, 1) || _walkflag(ix + 12, iy + 16, 1))
        return true;

    if(q30_solid_ffc_point(double(x) + 4, fy + 16) || q30_solid_ffc_point(double(x) + 12, fy + 16))     // (to the 1/10000 pixel)
        return true;

    if(fy >= 160 && currscr >= 0x70 && !(tmpscr->flags2 & wfDOWN))
        return true;

    if(!ignore_fallthrough && q30_fallthrough_input())
        return false;

    if(misc != 1 && q30_check_new_slope(bx, by, bw, bh, q30_slope_ox, q30_slope_oy, false, true, q30_slopeid) < 0)
        return true;

    // a sideview platform or a sideview ladder's top right under him, standing on the tile's edge
    // (upstream's checkSVLadderPlatform, which takes whole pixels as zfix's getInt: the nearest,
    // halves away from 0, not cut off as _walkflag's)
    const int rx = q30_ss_int(double(x)), ry = q30_ss_int(fy);
    return ry % 16 == 0 && (q30_sideview_platform_at(rx + 4, ry + 16) || q30_sideview_platform_at(rx + 12, ry + 16));
}

// upstream's isStanding(true) (Hero->Standing): on the ground, in sideview on something solid
// or a ladder (so not swimming in sideview water), not hovering, and not in an action that
// holds Link still (upstream's nomove_action; a pit's fall is a drowning here).
bool LinkClass::q30_is_standing()
{
    if(q30_hz() != 0)
        return false;

    if(isSideview() && !q30_sideview_solid(0, false, 0) && !ladderx && !laddery && !q30_on_svladder && !q30_on_platform())
        return false;

    if(hoverclk)
        return false;

    return !q30_nomove_action();
}

// upstream's nomove_action: an action that holds Link still
bool LinkClass::q30_nomove_action()
{
    switch(action)
    {
    case gothit: case drowning: case freeze: case scrolling: case casting: case landhold1: case landhold2:
    case waterhold1: case waterhold2: case hopping: case inwind:
        return true;

    default:
        return false;
    }
}

// upstream's set_dive(max(diveclk, 2)) under a "dive under" combo (q30_standing_update): the
// dive goes on while he is under it (here a dive is under water while diveclk is over 30).
void LinkClass::q30_keep_diving()
{
    if(diveclk < 32)
        diveclk = 32;
}

// 2.55/3.0 quests: upstream's set_dive and tick_diving. Upstream counts a dive's frames left
// (diveclk > 0), then its cool-down (diveclk < 0); here diveclk stays 2.53's: diving while it is
// over 30 (30 + the frames left), and 1..30 through the cool-down, whose frames left are in
// q30_dive_cool (it can be longer than 30).
static int q30_dive_cool = 0;

void LinkClass::q30_set_dive(int d)
{
    q30_dive_cool = d < 0 ? -d : 0;
    diveclk = d > 0 ? 30 + d : d < 0 ? zc_min(-d, 30) : 0;
}

// The flippers' attribute 3 holds the buttons that dive (button bits, A 1, B 2, L 4, R 8, Ex1-4
// 16-128), attribute 1 the dive's length and 2 the cool-down; flag 2 lets the button end a dive
// early. With no flippers a dive is 50 frames and the cool-down 30 (no button starts one then).
void LinkClass::q30_tick_diving()
{
    if(diveclk && q30_can_side_swim())
        diveclk = q30_dive_cool = 0;

    int d = diveclk > 30 ? diveclk - 30 : diveclk > 0 ? -(q30_dive_cool > 0 ? q30_dive_cool : diveclk) : 0;
    const int fid = current_item_id(itype_flippers);
    const byte btn = fid >= 0 ? byte(itemsbuf[fid].misc3 & 0xFF) : 0;
    const bool pressed = btn && q30_btn_pressed(btn);
    bool eat = false;

    if(d > 0)
    {
        --d;
        bool cool = d == 0;

        if(!cool && fid >= 0 && q30_item_flag(fid, ITEM_FLAG2) && pressed)    // ended by the button
            cool = eat = true;

        if(cool)
            d = fid >= 0 ? -itemsbuf[fid].misc2 : -30;
    }
    else if(d < 0)
        ++d;
    else if((action == swimming || action == hopping) && !q30_can_side_swim() && pressed
            && q30_no_diving() == ((tmpscr->flags5 & fTOGGLEDIVING) != 0))
    {
        d = fid < 0 ? 50 : itemsbuf[fid].misc1;
        eat = true;
    }

    if(eat)
        q30_btn_take(btn);

    q30_set_dive(d);
}

// ---- 2.55/3.0: sideview ladders (the "Sideview Ladder" flag, 161) ------------------------------
// Up or down where one is puts Link on it (upstream's movehero): no gravity there, and he walks
// up and down it as he walks along. He lets go once he can no longer hold it (off its side, or
// its top reached: the top is a platform), when he jumps, or a fall starts.

bool LinkClass::q30_sv_ladder() { return q30_on_svladder; }

// upstream's setOnSideviewLadder
void LinkClass::q30_set_sv_ladder(bool on)
{
    if(on)
        fall = hoverclk = jumping = 0;

    q30_on_svladder = on;
}

// upstream's canSideviewLadderRemote: x + 4 and + 12 are where sideview platforms are looked
// for under him, y + 0 / + 8 his top half (big / small hit box), y + 15 whether he is on one at
// all, y + 16 (going down) one he stands on
bool LinkClass::q30_can_sv_ladder_at(int wx, int wy, bool down)
{
    if(!isSideview() || jumping < 0 || !q30_active())
        return false;

    if(down && q30_quest_rule(182))     // qr_DOWN_DOESNT_GRAB_LADDERS
    {
        const bool solid = q30_sideview_solid(0, true, 0);
        return (q30_sideview_ladder_at(wx + 4, wy + 16) && (!q30_sideview_ladder_at(wx + 4, wy) || solid))
            || (q30_sideview_ladder_at(wx + 12, wy + 16) && (!q30_sideview_ladder_at(wx + 12, wy) || solid));
    }

    const int top = bigHitbox ? 0 : 8;
    return q30_sideview_ladder_at(wx + 4, wy + top) || q30_sideview_ladder_at(wx + 12, wy + top)
        || q30_sideview_ladder_at(wx + 4, wy + 15) || q30_sideview_ladder_at(wx + 12, wy + 15)
        || (down && (q30_sideview_ladder_at(wx + 4, wy + 16) || q30_sideview_ladder_at(wx + 12, wy + 16)));
}

// upstream's canSideviewLadder: the same where Link is, and not down onto a slope
bool LinkClass::q30_can_sv_ladder(bool down)
{
    if(!isSideview() || jumping < 0 || !q30_active())
        return false;

    if(down && q30_slopes_here()
       && q30_check_new_slope(q30_raw(x), q30_raw(y) + 1, 160000, 160000, q30_slope_ox, q30_slope_oy, true, false, 0) != 0)
        return false;

    return q30_can_sv_ladder_at(int(x), int(y), down);
}

// upstream's trySideviewLadder: after a warp, a scroll or a respawn, onto a ladder he is at
void LinkClass::q30_try_sv_ladder()
{
    if(q30_can_sv_ladder() && !q30_sideview_solid(0, false, 0))
        q30_set_sv_ladder(true);
}

// animate, before gravity and at the end: off it when he can't hold it or is falling or jumping;
// on it (with qr_SIDEVIEWLADDER_FACEUP) he faces up while he stands or walks
void LinkClass::q30_check_sv_ladder()
{
    if(!q30_on_svladder)
        return;

    if(!q30_can_sv_ladder() || jumping < 0 || fall != 0)
        q30_set_sv_ladder(false);
    else if(q30_quest_rule(Q30_QR_SIDEVIEWLADDER_FACEUP) && dir != up && (action == walking || action == none))
        dir = up;
}

// upstream's sprite::handle_termv, before and after the gravity step: a 2.55/3.0 quest without
// qr_OLD_TERMINAL_VELOCITY (463; compat rules before 87 turn it on) never falls faster than the
// terminal velocity, where the old way let one more step of gravity past it.
void LinkClass::q30_handle_termv()
{
    extern dword q255_compat_rule_version;

    if(!q30_active() || q30_quest_rule(463) || q255_compat_rule_version < 87)
        return;

    const int termv = q30_hero_terminalv();

    if(fall > termv)
        fall = termv;

    if(fakefall > long(termv) * 10000)
        fakefall = long(termv) * 10000;
}

// upstream's push_move: a pixel at a time, stopping at solid combos. Bit 1: x was blocked, 2: y.
int LinkClass::q30_push_move(int dx, int dy)
{
    int ret = 0;

    for(int guard = 0; (dx || dy) && guard < 4096; ++guard)
    {
        if(!q30_version_rule(586) && q30_pit_fully_over())      // (qr_BROKEN_PLAYER_SOLIDPUSH off)
            break;

        if(dy)
        {
            int cy = abs(dy) >= 10000 ? q30_sign(dy) * 10000 : dy;
            dy -= cy;

            if(q30_can_move(0, cy / 10000.0))
                y = fix(double(y) + cy / 10000.0);
            else
            {
                dy = 0;
                ret |= 2;
            }
        }

        if(dx)
        {
            int cx = abs(dx) >= 10000 ? q30_sign(dx) * 10000 : dx;
            dx -= cx;

            if(q30_can_move(cx / 10000.0, 0))
                x = fix(double(x) + cx / 10000.0);
            else
            {
                dx = 0;
                ret |= 1;
            }
        }
    }

    return ret;
}

// Sideview: a slope marked to fall through lets go when Down is held.
void LinkClass::q30_slope_fall_through()
{
    if(!q30_slopes_here() || toogam)
        return;

    if(q30_sideview_solid(0, true, 3) && !q30_sideview_solid(0, false, 3))
    {
        y += 1;

        if(fall < 0)
            fall = 0;

        if(jumping < 0)
            jumping = 0;

        q30_platformfell = true;
    }
}

// Sideview, after walking: follow a slope down rather than step off it into the air.
void LinkClass::q30_slopes_snap_down()
{
    if(!q30_slopes_here() || !isSideview() || !q30_slopeid || toogam || q30_aw_on)
        return;

    if(hoverclk >= 1 || fall != 0 || q30_sideview_solid(0, false, 0))
        return;

    int dy = 0;

    for(int q = 0; q <= 4; ++q)
        if(q30_sideview_solid(q * 10000, false, 0))
        {
            dy = q * 10000;
            break;
        }

    // upstream's binary_search_zfix for the nearest offset that stands
    int b1 = 0, b2 = dy, ret = 0, len = dy;

    for(bool running = true; running;)
    {
        int val = b1 + len / 2;

        if(len <= 0)
        {
            running = false;
            val = b1;
        }

        if(q30_sideview_solid(val, false, 0))
        {
            ret = val;

            if(b2 == val)
                break;

            b2 = val;
        }
        else
        {
            if(b1 == val)
                break;

            b1 = val;
        }

        len = b2 - b1;
    }

    if(ret)
        q30_push_move(0, ret);
}

// After moving: ride a moving or slippery slope, then get out of any slope Link walked into.
void LinkClass::q30_slopes_push()
{
    if(!q30_slopes_here() || q30_aw_on)
        return;

    bool sv = isSideview();
    int bx, by, bw, bh, dx = 0, dy = 0;

    if(sv && !toogam && !q30_sideview_solid(0, false, 1) && q30_sideview_solid(0, false, 2))
    {
        q30_slope_box(0, bx, by, bw, bh);

        if(q30_slide_slope(bx, by, bw, bh, dx, dy, q30_slopeid))
        {
            q30_onplatid = 1;

            if(dx || dy)
                q30_push_move(dx, dy);
        }
    }

    if(q30_onplatid <= 0)
        q30_slopeid = 0;
    else
        --q30_onplatid;

    if(toogam)
        return;

    bool onplatform = q30_sideview_solid(0, false, 1) && !Up();

    for(int q = 0; q < 2; ++q)
    {
        q30_slope_box(0, bx, by, bw, bh);

        if(!q30_check_new_slope(bx, by, bw, bh, q30_slope_ox, q30_slope_oy, false, false, 0))
            break;

        int slot = q30_get_new_slope(bx, by, bw, bh, q30_slope_ox, q30_slope_oy);
        int sl = q30_slope_value(slot);
        bool staircheck = (sl != q30_slopeid && q30_slopeid) || onplatform;
        dx = dy = 0;
        q30_slope_push(slot, bx, by, bw, bh, sv, dx, dy, staircheck, q30_platformfell);

        if(!dx && !dy)
            continue;

        if(q30_slope_trace)
            fprintf(q30_slope_trace, "  push slot %d dx %d dy %d\n", slot, dx, dy);

        // upstream's reset_hookshot leaves a walking Link walking; 2.53's doesn't
        actiontype was = action;
        reset_hookshot();

        if(was == walking)
            action = walking;

        int pushret = q30_push_move(dx, dy);
        onplatform = q30_sideview_solid(0, false, 1) && !Up();

        if(onplatform)
            staircheck = true;

        if(sv && q30_slopeid)
            q30_onplatid = 0;

        if(pushret == 1)
        {
            q30_slope_box(0, bx, by, bw, bh);
            dx = -10000;
            dy = 0;
            q30_slope_push(slot, bx, by, bw, bh, sv, dx, dy, staircheck, false);
            q30_push_move(0, dy);
        }

        if(pushret == 2)
        {
            q30_slope_box(0, bx, by, bw, bh);
            dx = 0;
            dy = -10000;
            q30_slope_push(slot, bx, by, bw, bh, sv, dx, dy, staircheck, false);
            q30_push_move(dx, 0);
        }
    }
}

// The sound of setting off on the raft: the screen's secret sound, or the raft's own (qr_RAFT_SOUND)
void q30_raft_sfx(int x)
{
    const int raft = q30_quest_rule(332) ? current_item_id(itype_raft) : -1;

    if(raft >= 0)
        sfx(itemsbuf[raft].usesound, pan(x));
    else
        sfx(tmpscr->secretsfx);
}

bool q30_just_landed(int x, int y)
{
    const bool low = q30_quest_rule(331);
    return g_raft_x != -1 && g_raft_y != -1 && x >= g_raft_x-8 && x <= g_raft_x+7
           && y >= g_raft_y-(low ? 12 : 8) && y <= g_raft_y+(low ? 3 : 7);
}

// qr_BETTER_RAFT_2: a dock counts by two points in the lower part of Link's box
void LinkClass::q30_dock(int tx, int ty)
{
    if(!current_item(itype_raft) || action==rafting || action==swimhit || action==gothit || q30_hz()!=0
            || (!combo_class_buf[COMBOTYPE(tx+8,ty+11)].dock && !combo_class_buf[combobuf[MAPFFCOMBO(tx+8,ty+11)].type].dock))
        return;

    const int f1[3] = { MAPFLAG(tx+6,ty+11), MAPCOMBOFLAG(tx+6,ty+11), MAPFFCOMBOFLAG(tx+6,ty+11) };
    const int f2[3] = { MAPFLAG(tx+9,ty+11), MAPCOMBOFLAG(tx+9,ty+11), MAPFFCOMBOFLAG(tx+9,ty+11) };

    for(int i=0; i<3 && action!=rafting; i++)
    {
        if(f1[i]!=f2[i] || (f1[i]!=mfRAFT && f1[i]!=mfRAFT_BRANCH))
            continue;

        if(isRaftFlag(nextflag(tx,ty+11,dir,false))||isRaftFlag(nextflag(tx,ty+11,dir,true)))
        {
            reset_swordcharge();
            action=rafting;
            q30_raft_clk=0;
            q30_raft_sfx(int(x));
        }
        else if(q30_quest_rule(Q30_QR_BETTER_RAFT))
            q30_board_raft(tx,ty+3);
    }
}

void LinkClass::q30_board_raft(int tx, int ty)
{
    if(q30_just_landed(int(x), int(y)))
        return;

    int cx = (tx+8)&0xF0, cy = (ty+8)&0xF0;

    for(int i=0; i<4; i++)
    {
        if(isRaftFlag(nextflag(cx,cy,i,false))||isRaftFlag(nextflag(cx,cy,i,true)))
        {
            reset_swordcharge();
            action=rafting;
            q30_raft_clk=0;
            q30_raft_sfx(int(x));
            dir=i;
            break;
        }
    }
}

// qr_BUSHESONLAYERS1AND2: the sword cuts bushes, flowers and grass on layers 1 and 2.
void LinkClass::q30_slash_layer(int bx, int by, int layer)
{
    if(!q30_quest_rule(Q30_QR_BUSHESONLAYERS1AND2) || attack != wSword)
        return;

    if(q30_hz() > 8 || attackclk == SWORDCHARGEFRAME || (attackclk > SWORDTAPFRAME && tapping))
        return;

    bx = vbound(bx, 0, 255);
    by = vbound(by, 0, 175);
    int fx = bx, fy = by;
    bx &= 0xF0;
    by &= 0xF0;

    mapscr *s = &tmpscr2[layer - 1];
    int i = (bx >> 4) + by;

    if(!s->valid || s->data.empty() || i > 175)
        return;

    int cid = s->data[i];
    int type = q30_cut_only_gentrig(cid) ? (int)cNONE : combobuf[cid].type;

    if(get_bit(q30_layer_grid[layer - 1], i) || !isCuttableType(type))
        return;

    if(!q30_cut_old_bridges() && q30_has_bridge_above(fx, fy, layer))
        return;

    int flag = s->sflag[i], flag2 = combobuf[cid].flag;

    if(!isTouchyType(type) && !q30_quest_rule(275))     // qr_CONT_SWORD_TRIGGERS
        set_bit(q30_layer_grid[layer - 1], i, 1);

    if(isCuttableNextType(type))
        s->data[i]++;
    else
    {
        s->data[i] = s->undercombo;
        s->cset[i] = s->undercset;
        s->sflag[i] = 0;
    }

    if((flag == mfARMOS_ITEM || flag2 == mfARMOS_ITEM) && (!getmapflag() || q30_below_returns()))
    {
        items.add(new item((fix)bx, (fix)by, (fix)0, tmpscr->catchall, (ipONETIME2 + ipBIGRANGE + ipHOLDUP) | q30_item_secret_flag(), 0));
        sfx(tmpscr->secretsfx);
    }
    else if(isCuttableItemType(type))
        q30_hero_cut_drop(cid, bx, by, false);      // the combo's own drop, sound and decoration

    q30_hero_cut_fx(cid, type, fx, fy, bx, bx, by);
}

// qr_POUNDLAYERS1AND2: the hammer pounds stakes on layers 1 and 2.
void LinkClass::q30_pound_layer(int bx, int by, int layer)
{
    if(!q30_quest_rule(Q30_QR_POUNDLAYERS1AND2) || q30_hz() > 8)
        return;

    bx = vbound(bx, 0, 255) & 0xF0;
    by = vbound(by, 0, 175) & 0xF0;

    mapscr *s = &tmpscr2[layer - 1];
    int i = (bx >> 4) + by;

    if(!s->valid || s->data.empty() || i > 175)
        return;

    if(combobuf[s->data[i]].type != cPOUND || get_bit(q30_layer_grid[layer - 1], i))
        return;

    set_bit(q30_layer_grid[layer - 1], i, 1);
    s->data[i]++;

    if(get_bit(quest_rules, qr_MORESOUNDS))
        sfx(WAV_ZN1HAMMERPOST, int(bx));
}

void LinkClass::move(int d2)
{
//al_trace("%s\n",d2==up?"up":d2==down?"down":d2==left?"left":d2==right?"right":"?");
    static bool totalskip = false;
    
    if(inlikelike)
        return;
        
    int dx=0,dy=0;
    int xstep=lsteps[int(x)&7];
    int ystep=lsteps[int(y)&7];
    int z3skip=0;
    int z3diagskip=0;
    bool slowcombo = (combo_class_buf[combobuf[MAPCOMBO(x+7,y+8)].type].slow_movement && (q30_hz()==0 || tmpscr->flags2&fAIRCOMBOS)) ||
                     (isSideview() && (ON_SIDEPLATFORM || q30_on_svladder) && combo_class_buf[combobuf[MAPCOMBO(x+7,y+8)].type].slow_movement);
    bool slowcharging = charging>0 &&       // (2.55/3.0: the sword's flag 10)
        q30_slow_charging((directWpn>-1 && itemsbuf[directWpn].family==itype_sword) ? directWpn : current_item_id(itype_sword));
    bool is_swimming = (action == swimming);
    
    //slow walk combo, or charging, moves at 2/3 speed
    if(
        (!is_swimming && (slowcharging ^ slowcombo))||
        (is_swimming && (zinit.link_swim_speed>60))
    )
    {
        totalskip = false;
        
        if(diagonalMovement)
        {
            skipstep=(skipstep+1)%6;
            
            if(skipstep%2==0) z3skip=1;
            else z3skip=0;
            
            if(skipstep%3==0) z3diagskip=1;
            else z3diagskip=0;
        }
        else
        {
            if(d2<left)
            {
                if(ystep>1)
                {
                    skipstep^=1;
                    ystep=skipstep;
                }
            }
            else
            {
                if(xstep>1)
                {
                    skipstep^=1;
                    xstep=skipstep;
                }
            }
        }
    }
//  else if(is_swimming || (slowcharging && slowcombo))
    else if(
        (is_swimming && (zinit.link_swim_speed<60))||
        (slowcharging && slowcombo)
    )
    {
        //swimming, or charging on a slow combo, moves at 1/2 speed
        totalskip = !totalskip;
        
        if(diagonalMovement)
        {
            skipstep=0;
        }
    }
    else
    {
        totalskip = false;
        
        if(diagonalMovement)
        {
            skipstep=0;
        }
    }
    
    if(!totalskip)
    {
        if(diagonalMovement)
        {
            switch(d2)
            {
            case up:
                if(shiftdir==left)
                {
                    if(walkable)
                    {
                        dy-=1-z3diagskip;
                        dx-=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dx-=1-z3diagskip;
                        z3step=2;
                    }
                }
                else if(shiftdir==right)
                {
                    if(walkable)
                    {
                        dy-=1-z3diagskip;
                        dx+=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dx+=1-z3diagskip;
                        z3step=2;
                    }
                }
                else
                {
                    if(walkable)
                    {
                        dy-=z3step-z3skip;
                        z3step=(z3step%2)+1;
                    }
                }
                
                break;
                
            case down:
                if(shiftdir==left)
                {
                    if(walkable)
                    {
                        dy+=1-z3diagskip;
                        dx-=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dx-=1-z3diagskip;
                        z3step=2;
                    }
                }
                else if(shiftdir==right)
                {
                    if(walkable)
                    {
                        dy+=1-z3diagskip;
                        dx+=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dx+=1-z3diagskip;
                        z3step=2;
                    }
                }
                else
                {
                    if(walkable)
                    {
                        dy+=z3step-z3skip;
                        z3step=(z3step%2)+1;
                    }
                }
                
                break;
                
            case right:
                if(shiftdir==up)
                {
                    if(walkable)
                    {
                        dy-=1-z3diagskip;
                        dx+=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dy-=1-z3diagskip;
                        z3step=2;
                    }
                }
                else if(shiftdir==down)
                {
                    if(walkable)
                    {
                        dy+=1-z3diagskip;
                        dx+=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dy+=1-z3diagskip;
                        z3step=2;
                    }
                }
                else
                {
                    if(walkable)
                    {
                        dx+=z3step-z3skip;
                        z3step=(z3step%2)+1;
                    }
                }
                
                break;
                
            case left:
                if(shiftdir==up)
                {
                    if(walkable)
                    {
                        dy-=1-z3diagskip;
                        dx-=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dy-=1-z3diagskip;
                        z3step=2;
                    }
                }
                else if(shiftdir==down)
                {
                    if(walkable)
                    {
                        dy+=1-z3diagskip;
                        dx-=1-z3diagskip;
                        z3step=2;
                    }
                    else
                    {
                        dy+=1-z3diagskip;
                        z3step=2;
                    }
                }
                else
                {
                    if(walkable)
                    {
                        dx-=z3step-z3skip;
                        z3step=(z3step%2)+1;
                    }
                }
                
                break;
            }
        }
        else
        {
            switch(d2)
            {
            case up:
                if(!isSideview() || (ladderx && laddery && ladderdir==up) || q30_on_svladder) dy-=ystep;
                
                break;
                
            case down:
                if(!isSideview() || (ladderx && laddery && ladderdir==up) || q30_on_svladder) dy+=ystep;
                
                break;
                
            case left:
                dx-=xstep;
                break;
                
            case right:
                dx+=xstep;
                break;
            }
        }
    }
    
    if((charging==0 || attack==wHammer) && spins==0 && attackclk!=HAMMERCHARGEFRAME)
    {
        dir=d2;
    }
    
    if(action != swimming)
    {
        linkstep();
        
        //ack... don't walk if in midair! -DD
        if(charging==0 && spins==0 && q30_hz()==0 && !(isSideview() && !ON_SIDEPLATFORM && !q30_on_svladder))
            action = walking;
            
        if(++link_count > (16*link_animation_speed))
            link_count=0;
    }
    else if(!(frame & 1))
    {
        linkstep();
    }
    
    // (2.55/3.0: upstream's moveOld doesn't read the combos' speed modifiers either; only
    // qr_NEW_HERO_MOVEMENT2's walk does, in q30_free_walk)
    if(charging==0 || attack!=wHammer)
    {
        sprite::move((fix)dx,(fix)dy);
    }
}

// 2.55/3.0: an FFC with the "solid" flag (upstream's ffc_solid; scripts set it with
// Flags[FFCF_SOLID]) stops Link like a wall, over its hit box, with or without a combo of its
// own (a script may draw it). Changers never are (upstream's ffcdata::setSolid). The points are
// walkflag's: cnt of them, 8 apart. Older quests never get here.
static bool q30_ffc_solid_at(int wx, int wy, int cnt)
{
    return quest_header_zelda_version >= 0x255 && q30_solid_ffc_box(wx, wy, (cnt - 1) * 8 + 1, 1);
}

LinkClass::WalkflagInfo LinkClass::walkflag(int wx,int wy,int cnt,byte d2)
{
    WalkflagInfo ret;

    if(toogam)
    {
        ret.setUnwalkable(false);
        return ret;
    }

    if(blockpath && wy + q30_region_offset_y() < (bigHitbox?80:88))   // (region y in a 3.0 scrolling region, as upstream)
    {
        ret.setUnwalkable(true);
        return ret;
    }

    if(blockmoving && mblock2.hit(wx,wy,0,1,1,1))
    {
        ret.setUnwalkable(true);
        return ret;
    }

    if(q30_ffc_solid_at(wx, wy, cnt))
    {
        ret.setUnwalkable(true);
        return ret;
    }

    if(isdungeon() && currscr<128 && wy<(bigHitbox?32:40) && (((diagonalMovement||q30_no_gridlock())?(x<=112||x>=128):x!=120) || _walkflag(120,24,2))
            && !get_bit(quest_rules,qr_FREEFORM))
    {
        ret.setUnwalkable(true);
        return ret;
    }
    
    bool wf = _walkflag(wx,wy,cnt);
    
    if(isdungeon() && currscr<128 && !get_bit(quest_rules,qr_FREEFORM))
    {
        if(diagonalMovement)
        {
            if(wx>=112&&wx<120&&wy<40&&wy>=32) wf=true;
            
            if(wx>=136&&wx<144&&wy<40&&wy>=32) wf=true;
        }
    }
    //All problems related to exiting water are probably here. -Z
    if(action==swimming || q30_is_side_swim())
    {
        // 2.55/3.0 sideview swimming, or qr_NO_HOPPING: Link never hops out, unless the water he
        // is in is solid
        const bool q30_no_hopping = q30_quest_rule(Q30_QR_NO_HOPPING);
        const bool q30_nohop = (q30_can_side_swim() || q30_no_hopping) &&
            !(_walkflag(x+7,y+(bigHitbox?6:11),1) || _walkflag(x+7,y+(bigHitbox?9:12),1) ||
              _walkflag(x+8,y+(bigHitbox?6:11),1) || _walkflag(x+8,y+(bigHitbox?9:12),1));

        if(!wf)
        {
            if(landswim>= (get_bit(quest_rules,qr_DROWN) && isSwimming() ? 1
                           : (!diagonalMovement) ? 1 : q30_no_hopping ? 1 : 22))
            {
                //Check for out of bounds for swimming
                bool changehop = true;
                
                if(diagonalMovement)
                {
                    if(wx<0||wy<0)
                        changehop = false;
                    else if(wx>248)
                        changehop = false;
                    else if(wx>240&&cnt==2)
                        changehop = false;
                    else if(wy>zc_field_h())
                        changehop = false;
                }
                //This may be where the hang-up for exiting water exists. -Z
                // hop out of the water
                if(changehop && !q30_nohop)
                    ret.setHopClk(1);
            }
            else
            {
                if(!q30_nohop && (dir==d2 || shiftdir==d2))
                {
                    //int vx=((int)x+4)&0xFFF8;
                    //int vy=((int)y+4)&0xFFF8;
                    if(d2==left)
                    {
                        if(!iswater(MAPCOMBO(x-1,y+(bigHitbox?6:11))) &&
                           !iswater(MAPCOMBO(x-1,y+(bigHitbox?9:12))) &&
                           !_walkflag(x-1,y+(bigHitbox?6:11),1) &&
                           !_walkflag(x-1,y+(bigHitbox?9:12),1))
                        {
                            ret.setHopDir(d2);
                            ret.setIlswim(true);
                        }
                        else ret.setIlswim(false);
                    }
                    else if(d2==right)
                    {
                        if(!iswater(MAPCOMBO(x+16,y+(bigHitbox?6:11))) &&
                           !iswater(MAPCOMBO(x+16,y+(bigHitbox?9:12))) &&
                           !_walkflag(x+16,y+(bigHitbox?6:11),1) &&
                           !_walkflag(x+16,y+(bigHitbox?9:12),1))
                        {
                            ret.setHopDir(d2);
                            ret.setIlswim(true);
                        }
                        else ret.setIlswim(false);
                    }
                    else if(d2==up)
                    {
                        if(!iswater(MAPCOMBO(x+7,y+(bigHitbox?0:8)-1)) &&
                           !iswater(MAPCOMBO(x+8,y+(bigHitbox?0:8)-1)) &&
                           !_walkflag(x+7,y+(bigHitbox?0:8)-1,1) &&
                           !_walkflag(x+8,y+(bigHitbox?0:8)-1,1))
                        {
                            ret.setHopDir(d2);
                            ret.setIlswim(true);
                        }
                        else ret.setIlswim(false);
                    }
                    else if(d2==down)
                    {
                        if(!iswater(MAPCOMBO(x+7,y+16)) &&
                           !iswater(MAPCOMBO(x+8,y+16)) &&
                           !_walkflag(x+7,y+16,1) &&
                           !_walkflag(x+8,y+16,1))
                        {
                            ret.setHopDir(d2);
                            ret.setIlswim(true);
                        }
                        else ret.setIlswim(false);
                    }
                }
                
                if(wx<0||wy<0);
                else if(wx>248);
                else if(wx>240&&cnt==2);
                else if(wy>zc_field_h());
                else if(get_bit(quest_rules, qr_DROWN) && !ilswim);
                else if(iswater(MAPCOMBO(wx,wy)) && iswater(MAPCOMBO(wx,wy)))
                {
                    ret.setUnwalkable(false);
                    return ret;
                }
                else
                {
                    ret.setUnwalkable(true);
                    return ret;
                }
            }
        }
        else
        {
            bool wtrx  = iswater(MAPCOMBO(wx,wy));
            bool wtrx8 = iswater(MAPCOMBO(x+8,wy));
            
            if(!q30_quest_rule(Q30_QR_NO_SOLID_SWIM) && ((d2>=left && wtrx) || (d2<=down && wtrx && wtrx8)))
            {
                ret.setUnwalkable(false);
                return ret;
            }
        }
    }
    else if(ladderx+laddery)                                  // ladder is being used
    {
        int lx = !(get_bit(quest_rules, qr_DROWN)&&iswater(MAPCOMBO(x+4,y+11))&&!_walkflag(x+4,y+11,1)) ? wx : x;
        int ly = !(get_bit(quest_rules, qr_DROWN)&&iswater(MAPCOMBO(x+4,y+11))&&!_walkflag(x+4,y+11,1)) ? wy : y;
        
        if(diagonalMovement)
        {
            if(ladderdir==up)
            {
                if(abs(ly-(laddery+8))<=8) // ly is between laddery (laddery+8-8) and laddery+16 (laddery+8+8)
                {
                    bool temp = false;
                    
                    if(!(abs(lx-(ladderx+8))<=8))
                        temp = true;
                        
                    if(cnt==2)
                        if(!(abs((lx+8)-(ladderx+8))<=8))
                            temp=true;
                            
                    if(!temp)
                    {
                        ret.setUnwalkable(false);
                        return ret;
                    }
                    
                    if(current_item_power(itype_ladder)<2 && (d2==left || d2==right) && !isSideview())
                    {
                        ret.setUnwalkable(true);
                        return ret;
                    }
                }
            }
            else
            {
                if(abs(lx-(ladderx+8))<=8)
                {
                    if(abs(ly-(laddery+(bigHitbox?8:12)))<=(bigHitbox?8:4))
                    {
                        ret.setUnwalkable(false);
                        return ret;
                    }
                    
                    if(current_item_power(itype_ladder)<2 && (d2==up || d2==down))
                    {
                        ret.setUnwalkable(true);
                        return ret;
                    }
                    
                    if((abs(ly-laddery+8)<=8) && d2<=down)
                    {
                        ret.setUnwalkable(false);
                        return ret;
                    }
                }
            }
        } // diagonalMovement
        else
        {
            if((d2&2)==ladderdir)                                    // same direction
            {
                switch(d2)
                {
                case up:
                    if(int(y)<=laddery)
                    {
                        ret.setUnwalkable(_walkflag(ladderx,laddery-8,1) ||
                                          _walkflag(ladderx+8,laddery-8,1));
                        return ret;
                        
                    }
                    
                    // no break
                case down:
                    if((wy&0xF0)==laddery)
                    {
                        ret.setUnwalkable(false);
                        return ret;
                    }
                    
                    break;
                    
                default:
                    if((wx&0xF0)==ladderx)
                    {
                        ret.setUnwalkable(false);
                        return ret;
                    }
                }
                
                if(d2<=down)
                {
                    ret.setUnwalkable(_walkflag(ladderx,wy,1) || _walkflag(ladderx+8,wy,1));
                    return ret;
                }
                
                ret.setUnwalkable(_walkflag((wx&0xF0),wy,1) || _walkflag((wx&0xF0)+8,wy,1));
                return ret;
            }
            
            // different dir
            if(current_item_power(itype_ladder)<2 && !(isSideview() && (d2==left || d2==right)))
            {
                ret.setUnwalkable(true);
                return ret;
            }
            
            if(wy>=laddery && wy<=laddery+16 && d2<=down)
            {
                ret.setUnwalkable(false);
                return ret;
            }
        }
    }
    else if(wf || isSideview() || get_bit(quest_rules, qr_DROWN))
    {
        // see if it's a good spot for the ladder or for swimming
        bool unwalkablex  = _walkflag(wx,wy,1); //will be used later for the ladder -DD
        bool unwalkablex8 = _walkflag(x+8,wy,1);
        
        if(get_bit(quest_rules, qr_DROWN))
        {
            // Drowning changes the following attributes:
            // * Dangerous water is also walkable, so ignore the previous
            // definitions of unwalkablex and unwalkablex8.
            // * Instead, prevent the ladder from being used in the
            // one frame where Link has landed on water before drowning.
            unwalkablex = unwalkablex8 = !iswater(MAPCOMBO(x+4,y+11));
        }
        
        // check if he can swim
        if(current_item(itype_flippers) && q30_hz()==0)
        {
            bool wtrx  = iswater(MAPCOMBO(wx,wy));
            bool wtrx8 = iswater(MAPCOMBO(x+8,wy));
            //ladder ignores water combos that are now walkable thanks to flippers -DD
            unwalkablex = unwalkablex && !wtrx;
            unwalkablex8 = unwalkablex8 && !wtrx8;
            
            if(landswim >= (wf ? q30_hop_in_delay() : 22))
            {
                ret.setHopClk(2);
                ret.setUnwalkable(false);
                return ret;
            }
            else if((d2>=left && wtrx) || (d2<=down && wtrx && wtrx8))
            {
                if(!diagonalMovement)
                {
                    ret.setHopClk(2);
                    
                    if(charging || spins>5)
                    {
                        //if Link is charging, he might be facing the wrong direction (we want him to
                        //hop into the water, not in the facing direction)
                        ret.setDir(d2);
                        //moreover Link can't charge in the water -DD
                        ret.setChargeAttack();
                    }
                    
                    ret.setUnwalkable(false);
                    return ret;
                }
                else if(dir==d2)
                {
                    ret.setIlswim(true);
                    ladderx = 0;
                    laddery = 0;
                }
            }
        }
        
        // check if he can use the ladder
        // "Allow Ladder Anywhere" is toggled by fLADDER
        if(can_deploy_ladder())
            // laddersetup
        {
            // Check if there's water to use the ladder over
            bool wtrx = iswater(MAPCOMBO(wx,wy));
            bool wtrx8 = iswater(MAPCOMBO(x+8,wy));
            // (2.55/3.0: not under a bridge, and over pits if the ladder's flag 1 says so)
            const bool q30_bridge = q30_active() && q30_has_bridge_above(wx, wy, 0), q30_bridge8 = q30_active() && q30_has_bridge_above(wx+8, wy, 0);
            const bool q30_pits = q30_active() && (q30_item_data(current_item_id(itype_ladder)).flags & ITEM_FLAG1);

            if(q30_bridge)
                wtrx = false;

            if(q30_bridge8)
                wtrx8 = false;
            
            if(wtrx || wtrx8)
            {
                if(isSideview())
                {
                    wtrx  = !_walkflag(wx, wy+8, 1) && !_walkflag(wx, wy, 1) && dir!=down;
                    wtrx8 = !_walkflag(wx+8, wy+8, 1) && !_walkflag(wx+8, wy, 1) && dir!=down;
                }
                // * walk on half-water using the ladder instead of using flippers.
                // * otherwise, walk on ladder(+hookshot) combos.
                else if(wtrx==wtrx8 && (isstepable(MAPCOMBO(wx, wy)) || isstepable(MAPCOMBO(wx+8,wy)) || wtrx==true))
                {
                    if(!q30_quest_rule(276))    // (qr_OLD_210_WATER)
                    {
                    //if Link could swim on a tile instead of using the ladder,
                    //refuse to use the ladder to step over that tile. -DD
                    wtrx  = isstepable(MAPCOMBO(wx, wy)) && unwalkablex;
                    wtrx8 = isstepable(MAPCOMBO(wx+8,wy)) && unwalkablex8;
                    }
                }
            }
            // No water; how about ladder combos?
            else
            {
                if(q30_pits)
                {
                    const Q30Combo *pc = q30_combo(q30_pitfall_at(wx, wy)), *pc8 = q30_combo(q30_pitfall_at(int(x)+8, wy));
                    wtrx = q30_pitfall_at(wx, wy) && pc && (pc->usrflags & 0x8);
                    wtrx8 = q30_pitfall_at(int(x)+8, wy) && pc8 && (pc8->usrflags & 0x8);
                }

                if(!q30_pits || !(wtrx || wtrx8) || isSideview())
                {
                int combo=combobuf[MAPCOMBO(wx, wy)].type;
                wtrx=(combo==cLADDERONLY || combo==cLADDERHOOKSHOT);
                combo=combobuf[MAPCOMBO(wx+8, wy)].type;
                wtrx8=(combo==cLADDERONLY || combo==cLADDERHOOKSHOT);
                }
            }

            if(q30_bridge)
                wtrx = false;

            if(q30_bridge8)
                wtrx8 = false;
            
            bool walkwater = get_bit(quest_rules, qr_DROWN) && !iswater(MAPCOMBO(wx,wy));
            
            if(diagonalMovement)
            {
                if(d2==dir)
                {
                    int c = walkwater ? 0:8;
                    int b = walkwater ? 8:0;
                    
                    if(d2>=left)
                    {
                        // If the difference between wy and y is small enough
                        if(abs((wy)-(int(y+c)))<=(b) && wtrx)
                        {
                            // Don't activate the ladder if it would be entirely
                            // over water and Link has the flippers. This isn't
                            // a good way to do this, but it's too risky
                            // to make big changes to this stuff.
                            bool deployLadder=true;
                            int lx=wx&0xF0;
                            if(current_item(itype_flippers) && q30_hz()==0)
                            {
                                if(iswater(MAPCOMBO(lx, y)) && iswater(MAPCOMBO(lx+15, y)) &&
                                  iswater(MAPCOMBO(lx, y+15)) && iswater(MAPCOMBO(lx+15, y+15)))
                                    deployLadder=false;
                            }
                            if(deployLadder)
                            {
                                ladderx = wx&0xF0;
                                laddery = y;
                                ladderdir = left;
                                ladderstart = d2;
                                ret.setUnwalkable(laddery!=int(y));
                                return ret;
                            }
                        }
                    }
                    else if(d2<=down)
                    {
                        // If the difference between wx and x is small enough
                        if(abs((wx)-(int(x+c)))<=(b) && wtrx)
                        {
                            ladderx = x;
                            laddery = wy&0xF0;
                            ladderdir = up;
                            ladderstart = d2;
                            ret.setUnwalkable(ladderx!=int(x));
                            return ret;
                        }
                        
                        if(cnt==2)
                        {
                            if(abs((wx+8)-(int(x+c)))<=(b) && wtrx8)
                            {
                                ladderx = x;
                                laddery = wy&0xF0;
                                ladderdir = up;
                                ladderstart = d2;
                                ret.setUnwalkable(ladderx!=int(x));
                                return ret;
                            }
                        }
                    }
                }
            }
            else
            {
                bool flgx  = _walkflag(wx,wy,1) && !wtrx; // Solid, and not steppable
                bool flgx8 = _walkflag(x+8,wy,1) && !wtrx8; // Solid, and not steppable
                
                if((d2>=left && wtrx)
                        // Deploy the ladder vertically even if Link is only half on water.
                        || (d2<=down && ((wtrx && !flgx8) || (wtrx8 && !flgx))))
                {
                    if(((int(y)+15) < wy) || ((int(y)+8) > wy))
                        ladderdir = up;
                    else
                        ladderdir = left;
                        
                    if(ladderdir==up)
                    {
                        ladderx = int(x)&0xF8;
                        laddery = wy&0xF0;
                    }
                    else
                    {
                        ladderx = wx&0xF0;
                        laddery = int(y)&0xF8;
                    }
                    
                    ret.setUnwalkable(false);
                    return ret;
                }
            }
        }
    }
    
    ret.setUnwalkable(wf);
    return ret;
}

// Only checks for moving blocks. Apparently this is a thing we need.
LinkClass::WalkflagInfo LinkClass::walkflagMBlock(int wx,int wy)
{
    WalkflagInfo ret;
    ret.setUnwalkable(blockmoving && mblock2.hit(wx,wy,0,1,1,1));
    return ret;
}

void LinkClass::checkpushblock()
{
    if(toogam) return;
    
    if(q30_hz()!=0) return;
    
    // Return early in some cases..
    bool earlyReturn=false;
    
    if(!(diagonalMovement||q30_no_gridlock()) || dir==left)
        if(int(x)&15) earlyReturn=true;
        
    // if(y<16) return;
    if(isSideview() && !ON_SIDEPLATFORM) return;
    
    int bx = int(x)&0xF0;
    int by = (int(y)&0xF0);
    
    switch(dir)
    {
    case up:
        if(y<16)
        {
            earlyReturn=true;
            break;
        }
        
        if(!((int)y&15)&&y!=0) by-=bigHitbox ? 16 : 0;
        
        if((int)x&8) bx+=16;
        
        break;
        
    case down:
        if(y>128)
        {
            earlyReturn=true;
            break;
        }
        else
        {
            by+=16;
            
            if((int)x&8) bx+=16;
        }
        
        break;
        
    case left:
        if(x<32)
        {
            earlyReturn=true;
            break;
        }
        else
        {
            bx-=16;
            
            if(int(y)&8)
            {
                by+=16;
            }
        }
        
        break;
        
    case right:
        if(x>208)
        {
            earlyReturn=true;
            break;
        }
        else
        {
            bx+=16;
            
            if(int(y)&8)
            {
                by+=16;
            }
        }
        
        break;
    }
    
    // In sideview, we still have to check for damage combos.
    if(earlyReturn && !isSideview())
        return;
    
    int f = MAPFLAG(bx,by);
    int f2 = MAPCOMBOFLAG(bx,by);
    int t = combobuf[MAPCOMBO(bx,by)].type;
    
    // Unlike push blocks, damage combos should be tested on layers 2 and under
    for(int i=(get_bit(quest_rules,qr_DMGCOMBOLAYERFIX) ? 2 : 0); i>=0; i--)
    {
        t = combobuf[i==0 ? MAPCOMBO(bx,by) : MAPCOMBO2(i-1,bx,by)].type;
        
        // Solid damage combos use pushing>0, hence the code is here.
        // (2.55+ with qr_LESS_AWFUL_SIDESPIKES: in sideview not down, nor up off a ladder; the spikes below are)
        if(combo_class_buf[t].modify_hp_amount && _walkflag(bx,by,1) && pushing>0 && hclk<1 && action!=casting && !get_bit(quest_rules, qr_NOSOLIDDAMAGECOMBOS)
           && !(q30_active() && q30_quest_rule(Q30_QR_LESS_AWFUL_SIDESPIKES) && isSideview() && (dir == down || (dir == up && !q30_on_svladder))))
        {
            // Bite Link
            checkdamagecombos(bx+8-(tmpscr->csensitive),
                              bx+8+(zc_max(tmpscr->csensitive-1,0)),
                              by+(bigHitbox?8:12)-(bigHitbox?tmpscr->csensitive:(tmpscr->csensitive+1)/2),
                              by+zc_max((bigHitbox?tmpscr->csensitive:(tmpscr->csensitive+1)/2)-1,0), i-1, true);
            return;
        }
        if(isSideview() && !(q30_active() && q30_quest_rule(361)) && // Check for sideview damage combos (2.55+: not with qr_NO_SIDEVIEW_SOLID_DAMAGE)
                hclk<1 && action!=casting) // ... but only if Link could be hurt
        {

		// 2.55/3.0 with qr_LESS_AWFUL_SIDESPIKES (upstream): spikes under Link hurt him only when
		// both his feet are on them (standing, and not on a sideview ladder unless pressing down),
		// and spikes his body overlaps do
		if(q30_active() && q30_quest_rule(Q30_QR_LESS_AWFUL_SIDESPIKES))
		{
			if(q30_sideview_solid(0, false, 0) && (!q30_on_svladder || DrunkDown()))
			{
				if(checkdamagecombos(x+4, x+4, y+16, y+18, i-1, false, false) && checkdamagecombos(x+12, x+12, y+16, y+18, i-1, false, false))
				{
					if(checkdamagecombos(x+4, x+12, y+16, y+18, i-1))
						return;
				}
			}

			if(checkdamagecombos(x+4, x+12, y+8, y+15, i-1))
				return;
		}
		//old 2.50.2-ish code for 2.50.0 sideview quests for er_OLDSIDEVIEWSPIKES
		else if ( get_bit(quest_rules, qr_OLDSIDEVIEWSPIKES ) )
		{
			checkdamagecombos(x+8-(fix)(tmpscr->csensitive),
                                         x+8+(zc_max(tmpscr->csensitive-1,0)),
                                         y+17-(get_bit(quest_rules,qr_LTTPCOLLISION)?tmpscr->csensitive:(tmpscr->csensitive+1)/2),
                                         y+17+zc_max((get_bit(quest_rules,qr_LTTPCOLLISION)?tmpscr->csensitive:(tmpscr->csensitive+1)/2)-1,0), i-1, true);
			return;
		}
		else //2.50.1 and later
		{
			if(checkdamagecombos(x+4, x+12, y+16, y+24))
				return;		
		}
            
        }
    }
    
    if(earlyReturn)
        return;

    // 2.55+: push blocks on layers 2 to 0. A bracelet with flag 1 moves as many blocks on a screen as its
    // attribute 3 says, at least one (upstream's usecounts, cleared where didstuff is)
    if(q30_active())
    {
        static std::map<int, int> uses;

        if(!(didstuff&did_glove))
            uses.clear();

        const int glove = current_item_id(itype_bracelet);
        const bool limited = glove>=0 && (itemsbuf[glove].flags & ITEM_FLAG1);
        const bool spent = limited && uses[glove] >= zc_max(1, (int)itemsbuf[glove].misc3);

        if(q30_push_blocks(bx,by,dir,pushing,glove,spent,int(x)) && limited)
        {
            didstuff|=did_glove;
            ++uses[glove];
        }

        return;
    }

    int itemid=current_item_id(itype_bracelet);
    
    if((t==cPUSH_WAIT || t==cPUSH_HW || t==cPUSH_HW2) && (pushing<16 || hasMainGuy())) return;
    
    if((t==cPUSH_HW || t==cPUSH_HEAVY || t==cPUSH_HEAVY2 || t==cPUSH_HW2)
            && (itemid<0 || itemsbuf[itemid].power<((t==cPUSH_HEAVY2 || t==cPUSH_HW2)?2:1) ||
                ((itemid>=0 && itemsbuf[itemid].flags & ITEM_FLAG1) && (didstuff&did_glove)))) return;
                
    if(get_bit(quest_rules,qr_HESITANTPUSHBLOCKS)&&(pushing<4)) return;
    
    bool doit=false;
    bool changeflag=false;
    bool changecombo=false;
    
    if(((f==mfPUSHUD || f==mfPUSHUDNS|| f==mfPUSHUDINS) && dir<=down) ||
            ((f==mfPUSHLR || f==mfPUSHLRNS|| f==mfPUSHLRINS) && dir>=left) ||
            ((f==mfPUSHU || f==mfPUSHUNS || f==mfPUSHUINS) && dir==up) ||
            ((f==mfPUSHD || f==mfPUSHDNS || f==mfPUSHDINS) && dir==down) ||
            ((f==mfPUSHL || f==mfPUSHLNS || f==mfPUSHLINS) && dir==left) ||
            ((f==mfPUSHR || f==mfPUSHRNS || f==mfPUSHRINS) && dir==right) ||
            f==mfPUSH4 || f==mfPUSH4NS || f==mfPUSH4INS)
    {
        changeflag=true;
        doit=true;
    }
    
    if((((f2==mfPUSHUD || f2==mfPUSHUDNS|| f2==mfPUSHUDINS) && dir<=down) ||
            ((f2==mfPUSHLR || f2==mfPUSHLRNS|| f2==mfPUSHLRINS) && dir>=left) ||
            ((f2==mfPUSHU || f2==mfPUSHUNS || f2==mfPUSHUINS) && dir==up) ||
            ((f2==mfPUSHD || f2==mfPUSHDNS || f2==mfPUSHDINS) && dir==down) ||
            ((f2==mfPUSHL || f2==mfPUSHLNS || f2==mfPUSHLINS) && dir==left) ||
            ((f2==mfPUSHR || f2==mfPUSHRNS || f2==mfPUSHRINS) && dir==right) ||
            f2==mfPUSH4 || f2==mfPUSH4NS || f2==mfPUSH4INS)&&(f!=mfPUSHED))
    {
        changecombo=true;
        doit=true;
    }

    if(get_bit(quest_rules,qr_SOLIDBLK))
    {
        switch(dir)
        {
        case up:
            if(_walkflag(bx,by-8,2)&&!(MAPFLAG(bx,by-8)==mfBLOCKHOLE||MAPCOMBOFLAG(bx,by-8)==mfBLOCKHOLE))    doit=false;
            
            break;
            
        case down:
            if(_walkflag(bx,by+24,2)&&!(MAPFLAG(bx,by+24)==mfBLOCKHOLE||MAPCOMBOFLAG(bx,by+24)==mfBLOCKHOLE))   doit=false;
            
            break;
            
        case left:
            if(_walkflag(bx-16,by+8,2)&&!(MAPFLAG(bx-16,by+8)==mfBLOCKHOLE||MAPCOMBOFLAG(bx-16,by+8)==mfBLOCKHOLE)) doit=false;
            
            break;
            
        case right:
            if(_walkflag(bx+16,by+8,2)&&!(MAPFLAG(bx+16,by+8)==mfBLOCKHOLE||MAPCOMBOFLAG(bx+16,by+8)==mfBLOCKHOLE)) doit=false;
            
            break;
        }
    }
    
    switch(dir)
    {
    case up:
        if((MAPFLAG(bx,by-8)==mfNOBLOCKS||MAPCOMBOFLAG(bx,by-8)==mfNOBLOCKS))       doit=false;
        
        break;
        
    case down:
        if((MAPFLAG(bx,by+24)==mfNOBLOCKS||MAPCOMBOFLAG(bx,by+24)==mfNOBLOCKS))     doit=false;
        
        break;
        
    case left:
        if((MAPFLAG(bx-16,by+8)==mfNOBLOCKS||MAPCOMBOFLAG(bx-16,by+8)==mfNOBLOCKS)) doit=false;
        
        break;
        
    case right:
        if((MAPFLAG(bx+16,by+8)==mfNOBLOCKS||MAPCOMBOFLAG(bx+16,by+8)==mfNOBLOCKS)) doit=false;
        
        break;
    }
    
    if(doit)
    {
        if(itemid>=0 && itemsbuf[itemid].flags & ITEM_FLAG1) didstuff|=did_glove;
        
        //   for(int i=0; i<1; i++)
        if(!blockmoving)
        {
            if(changeflag)
            {
                tmpscr->sflag[(by&0xF0)+(bx>>4)]=0;
            }
            
            //if (changecombo)
            //{
            //++tmpscr->data[(by&0xF0)+(bx>>4)];
            //}
            if(mblock2.clk<=0)
            {
                mblock2.push((fix)bx,(fix)by,dir,f);
                
                if(get_bit(quest_rules,qr_MORESOUNDS))
                    sfx(WAV_ZN1PUSHBLOCK,(int)x);
                    
                //       break;
            }
        }
    }
}

// 2.55/3.0: the lock block combo in front of Link: layer 0's (unless a locked door is over it), then
// layers 1 and 2's, the left or upper one first
bool islockeddoor(int x, int y, int lock);

static int q30_front_lock(int bx, int bx2, int by, int type, int door)
{
    const int c1 = MAPCOMBO(bx,by), c2 = MAPCOMBO(bx2,by);

    if(combobuf[c1].type==type && !(isdungeon() && islockeddoor(bx,by,door))) return c1;
    if(combobuf[c2].type==type && !(isdungeon() && islockeddoor(bx2,by,door))) return c2;

    for(int i=0; i<2; i++)
    {
        const int l1 = MAPCOMBO2(i,bx,by), l2 = MAPCOMBO2(i,bx2,by);

        if(combobuf[l1].type==type) return l1;
        if(combobuf[l2].type==type) return l2;
    }

    return c1;
}

bool usekey()
{
    int itemid = current_item_id(itype_magickey);
    
    if(itemid<0 ||
            (itemsbuf[itemid].flags & ITEM_FLAG1 ? itemsbuf[itemid].power<dlevel
             : itemsbuf[itemid].power!=dlevel))
    {
        if(game->lvlkeys[dlevel]!=0)
        {
            game->lvlkeys[dlevel]--;
            return true;
        }
        
        if(game->get_keys()==0)
            return false;
            
        game->change_keys(-1);
    }
    
    return true;
}

bool islockeddoor(int x, int y, int lock)
{
    int mc = (y&0xF0)+(x>>4);
    bool ret = (((mc==7||mc==8||mc==23||mc==24) && tmpscr->door[up]==lock)
                || ((mc==151||mc==152||mc==167||mc==168) && tmpscr->door[down]==lock)
                || ((mc==64||mc==65||mc==80||mc==81) && tmpscr->door[left]==lock)
                || ((mc==78||mc==79||mc==94||mc==95) && tmpscr->door[right]==lock));
    return ret;
}

bool q30_new_lockblocks();                                      // q30_triggers.cpp
bool q30_open_old_lockblock(int cid, int first, bool boss);

void LinkClass::checklockblock()
{
    if(toogam) return;
    if(q30_new_lockblocks()) return;    // (2.55/3.0: upstream's collision, in q30_trig_buttons)
    
    int bx = int(x)&0xF0;
    int bx2 = int(x+8)&0xF0;
    int by = int(y)&0xF0;
    
    switch(dir)
    {
    case up:
        if(!((int)y&15)&&y!=0) by-=bigHitbox ? 16 : 0;
        
        break;
        
    case down:
        by+=16;
        break;
        
    case left:
        if((((int)x)&0x0F)<8)
            bx-=16;
        
        if(int(y)&8)
        {
            by+=16;
        }
        
        bx2=bx;
        break;
        
    case right:
        bx+=16;
        
        if(int(y)&8)
        {
            by+=16;
        }
        
        bx2=bx;
        break;
    }
    
    bool found=false;
    
    // Layer 0 is overridden by Locked Doors
    if((combobuf[MAPCOMBO(bx,by)].type==cLOCKBLOCK && !islockeddoor(bx,by,dLOCKED))||
            (combobuf[MAPCOMBO(bx2,by)].type==cLOCKBLOCK && !islockeddoor(bx2,by,dLOCKED)))
    {
        found=true;
    }
    
    // Layers
    if(!found)
    {
        for(int i=0; i<2; i++)
        {
            if((combobuf[MAPCOMBO2(i,bx,by)].type==cLOCKBLOCK)||
                    (combobuf[MAPCOMBO2(i,bx2,by)].type==cLOCKBLOCK))
            {
                found=true;
                break;
            }
        }
    }
    
    if(!found || pushing<8)
    {
        return;
    }
    
    if(q30_active())    // 2.55/3.0: the lock is the combo's own
    {
        q30_open_old_lockblock(q30_front_lock(bx, bx2, by, cLOCKBLOCK, dLOCKED), MAPCOMBO(bx,by), false);
        return;
    }

    if(!usekey()) return;
    
    setmapflag(mLOCKBLOCK);
    remove_lockblocks((currscr>=128)?1:0);
    sfx(WAV_DOOR);
}

void LinkClass::checkbosslockblock()
{
    if(toogam) return;
    if(q30_new_lockblocks()) return;
    
    int bx = int(x)&0xF0;
    int bx2 = int(x+8)&0xF0;
    int by = int(y)&0xF0;
    
    switch(dir)
    {
    case up:
        if(!((int)y&15)&&y!=0) by-=bigHitbox ? 16 : 0;
        
        break;
        
    case down:
        by+=16;
        break;
        
    case left:
        if((((int)x)&0x0F)<8)
            bx-=16;
        
        if(int(y)&8)
        {
            by+=16;
        }
        
        bx2=bx;
        break;
        
    case right:
        bx+=16;
        
        if(int(y)&8)
        {
            by+=16;
        }
        
        bx2=bx;
        break;
    }
    
    bool found=false;
    
    if((combobuf[MAPCOMBO(bx,by)].type==cBOSSLOCKBLOCK && !islockeddoor(bx,by,dBOSS))||
            (combobuf[MAPCOMBO(bx2,by)].type==cBOSSLOCKBLOCK && !islockeddoor(bx,by,dBOSS)))
    {
        found=true;
    }
    
    if(!found)
    {
        for(int i=0; i<2; i++)
        {
            if((combobuf[MAPCOMBO2(i,bx,by)].type==cBOSSLOCKBLOCK)||
                    (combobuf[MAPCOMBO2(i,bx2,by)].type==cBOSSLOCKBLOCK))
            {
                found=true;
                break;
            }
        }
    }
    
    if(!found || pushing<8)
    {
        return;
    }
    
    if(q30_active())
    {
        q30_open_old_lockblock(q30_front_lock(bx, bx2, by, cBOSSLOCKBLOCK, dBOSS), MAPCOMBO(bx,by), true);
        return;
    }

    if(!(game->lvlitems[dlevel]&liBOSSKEY)) return;
    
    setmapflag(mBOSSLOCKBLOCK);
    remove_bosslockblocks((currscr>=128)?1:0);
    sfx(WAV_DOOR);
}

void LinkClass::checkchest(int type)
{
    // chests aren't affected by tmpscr->flags2&fAIRCOMBOS
    if(toogam || q30_hz()>0) return;
    if(q30_new_chests()) return;    // (2.55/3.0: upstream's collision, in q30_trig_buttons)
    
    int bx = int(x)&0xF0;
    int bx2 = int(x+8)&0xF0;
    int by = int(y)&0xF0;
    
    switch(dir)
    {
    case up:
        if(isSideview()) return;
        
        if(!((int)y&15)&&y!=0) by-=bigHitbox ? 16 : 0;
        
        break;
        
    case left:
    case right:
        if(isSideview()) break;
        
    case down:
        return;
    }
    
    bool found=false;
    bool itemflag=false;
    
    if((combobuf[MAPCOMBO(bx,by)].type==type)||
            (combobuf[MAPCOMBO(bx2,by)].type==type))
    {
        found=true;
    }
    
    if(!found)
    {
        for(int i=0; i<2; i++)
        {
            if((combobuf[MAPCOMBO2(i,bx,by)].type==type)||
                    (combobuf[MAPCOMBO2(i,bx2,by)].type==type))
            {
                found=true;
                break;
            }
        }
    }
    
    if(!found || pushing<8)
    {
        return;
    }
    
    switch(type)
    {
    case cLOCKEDCHEST:
        if(!usekey()) return;
        
        setmapflag(mLOCKEDCHEST);
        break;
        
    case cCHEST:
        setmapflag(mCHEST);
        break;
        
    case cBOSSCHEST:
        if(!(game->lvlitems[dlevel]&liBOSSKEY)) return;
        
        setmapflag(mBOSSCHEST);
        break;
    }
    
    itemflag |= MAPCOMBOFLAG(bx,by)==mfARMOS_ITEM;
    itemflag |= MAPCOMBOFLAG(bx2,by)==mfARMOS_ITEM;
    itemflag |= MAPFLAG(bx,by)==mfARMOS_ITEM;
    itemflag |= MAPFLAG(bx2,by)==mfARMOS_ITEM;
    itemflag |= MAPCOMBOFLAG(bx,by)==mfARMOS_ITEM;
    itemflag |= MAPCOMBOFLAG(bx2,by)==mfARMOS_ITEM;
    
    if(!itemflag)
    {
        for(int i=0; i<2; i++)
        {
            itemflag |= MAPFLAG2(i,bx,by)==mfARMOS_ITEM;
            itemflag |= MAPFLAG2(i,bx2,by)==mfARMOS_ITEM;
            itemflag |= MAPCOMBOFLAG2(i,bx,by)==mfARMOS_ITEM;
            itemflag |= MAPCOMBOFLAG2(i,bx2,by)==mfARMOS_ITEM;
        }
    }
    
    if(itemflag && (!getmapflag() || q30_below_returns()))
    {
        items.add(new item(x, y,(fix)0, tmpscr->catchall, (ipONETIME2 + ipBIGRANGE + ipHOLDUP) | q30_item_secret_flag(), 0));
    }
}

void LinkClass::checklocked()
{
    if(toogam) return; //Walk through walls. 
    
    if(!isdungeon()) return;
    
    if( !diagonalMovement && !q30_no_gridlock() && pushing!=8) return;
	/*This is required to allow the player to open a door, while sliding along a wall (pressing in the direction of the door, and sliding left or right)
	*/
	if ( (diagonalMovement||q30_no_gridlock()) && pushing < 8 ) return; //Allow wall walking Should I add a quest rule for this? -Z
    
	
	bool found = false;
	for ( int q = 0; q < 4; q++ ) {
		if ( tmpscr->door[q] == dLOCKED || tmpscr->door[q] == dBOSS ) { found = true; }
	}
	
    if ( !found ) return;
    
    int si = (currmap<<7) + currscr;
    int di;
    
    
	
	if ( diagonalMovement || q30_no_gridlock() ) 
	{
		//Up door
		if ( y <= 32 && x >= 112 && x <= 128 )
		{
			if (
				dir == up || dir == l_up || dir == r_up //|| Up() || ( Up()&&Left()) || ( Up()&&Right()) 
				
			)
			{
				di = nextscr(up);
				if(tmpscr->door[0]==dLOCKED)
				{
				    if(usekey())
				    {
					putdoor(scrollbuf,0,up,dUNLOCKED);
					tmpscr->door[0]=dUNLOCKED;
					setmapflag(si, mDOOR_UP);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_DOWN);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
				else if(tmpscr->door[0]==dBOSS)
				{
				    if(game->lvlitems[dlevel]&liBOSSKEY)
				    {
					putdoor(scrollbuf,0,up,dOPENBOSS);
					tmpscr->door[0]=dOPENBOSS;
					setmapflag(si, mDOOR_UP);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_DOWN);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;

				}
					
			}
		}
		//Down
		if ( y >= 128 && x >= 112 && x <= 128 ) 
		{
			if ( dir == down || dir == l_down || dir == r_down ) //|| Down() || ( Down()&&Left()) || ( Down()&&Right()))
			{
				di = nextscr(down);
				if(tmpscr->door[1]==dLOCKED)
				{
				    if(usekey())
				    {
					putdoor(scrollbuf,0,down,dUNLOCKED);
					tmpscr->door[1]=dUNLOCKED;
					setmapflag(si, mDOOR_DOWN);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_UP);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
				else if(tmpscr->door[1]==dBOSS)
				{
				    if(game->lvlitems[dlevel]&liBOSSKEY)
				    {
					putdoor(scrollbuf,0,down,dOPENBOSS);
					tmpscr->door[1]=dOPENBOSS;
					setmapflag(si, mDOOR_DOWN);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_UP);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
			}
		}
		//left
		if ( y > 72 && y < 88 && x <= 32 )
		{
			if ( dir == left || dir == l_up || dir == l_down )//|| Left()  || ( Up()&&Left()) || ( Down()&&Left() ) )
			{
				di = nextscr(left);
				if(tmpscr->door[2]==dLOCKED)
				{
				    if(usekey())
				    {
					putdoor(scrollbuf,0,left,dUNLOCKED);
					tmpscr->door[2]=dUNLOCKED;
					setmapflag(si, mDOOR_LEFT);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_RIGHT);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
				else if(tmpscr->door[2]==dBOSS)
				{
				    if(game->lvlitems[dlevel]&liBOSSKEY)
				    {
					putdoor(scrollbuf,0,left,dOPENBOSS);
					tmpscr->door[2]=dOPENBOSS;
					setmapflag(si, mDOOR_LEFT);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_RIGHT);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
			}
		}
		
		
		//right
		if ( ( y > 72 && y < 88 ) && x >= 208 )
			//!( (y<=72||y>=88) && x<206 ) )
			//y<=72||y>=88):y!=80) || x<208)
		{
			if ( dir == right || dir == r_up || dir == r_down ) //|| Right()  || ( Down()&&Right() ) || ( Up()&&Right()))
			{
				di  = nextscr(right);
				if(tmpscr->door[right]==dLOCKED)
				{
				    if(usekey())
				    {
					putdoor(scrollbuf,0,right,dUNLOCKED);
					tmpscr->door[3]=dUNLOCKED;
					setmapflag(si, mDOOR_RIGHT);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_LEFT);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
				else if(tmpscr->door[right]==dBOSS)
				{
				    if(game->lvlitems[dlevel]&liBOSSKEY)
				    {
					putdoor(scrollbuf,0,right,dOPENBOSS);
					tmpscr->door[3]=dOPENBOSS;
					setmapflag(si, mDOOR_RIGHT);
					
					if(di != 0xFFFF)
					    setmapflag(di, mDOOR_LEFT);
					sfx(WAV_DOOR);
					markBmap(-1);
				    }
				    else return;
				}
			
			}
		}
	}
	else
	{
		//orthogonal movement
		//Up door
		if ( y<=32 && x == 120 )
			//!( y>32 && (x!=120) ))
		{
			switch ( dir ) 
			{
				case up:
				case r_up:
				case l_up:
				{
					di  = nextscr(up);
					if(tmpscr->door[0]==dLOCKED)
					{
					    if(usekey())
					    {
						putdoor(scrollbuf,0,up,dUNLOCKED);
						tmpscr->door[0]=dUNLOCKED;
						setmapflag(si, mDOOR_UP);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_DOWN);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					else if(tmpscr->door[0]==dBOSS)
					{
					    if(game->lvlitems[dlevel]&liBOSSKEY)
					    {
						putdoor(scrollbuf,0,up,dOPENBOSS);
						tmpscr->door[0]=dOPENBOSS;
						setmapflag(si, mDOOR_UP);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_DOWN);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					break;
				}
				default: break;
					
			}
		}
		//Down
		if ( y >= 128 && x == 120 )
			//!(y<128 && (x!=120) ) )
		{
			switch(dir)
			{
				case down:
				case l_down:
				case r_down:
				{
					di  = nextscr(down);
					
					if(tmpscr->door[1]==dLOCKED)
					{
					    if(usekey())
					    {
						putdoor(scrollbuf,0,down,dUNLOCKED);
						tmpscr->door[1]=dUNLOCKED;
						setmapflag(si, mDOOR_DOWN);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_UP);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					else if(tmpscr->door[1]==dBOSS)
					{
					    if(game->lvlitems[dlevel]&liBOSSKEY)
					    {
						putdoor(scrollbuf,0,down,dOPENBOSS);
						tmpscr->door[1]=dOPENBOSS;
						setmapflag(si, mDOOR_DOWN);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_UP);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					break;
				}
				default: break;
			}
		}
		//left
		if ( y == 80 && x <= 32 )
			//!( (y!=80) && x>32 ) )
		{
			switch(dir)
			{
				case left:
				case l_up:
				case l_down:
				{
					di  = nextscr(left);
					if(tmpscr->door[2]==dLOCKED)
					{
					    if(usekey())
					    {
						putdoor(scrollbuf,0,left,dUNLOCKED);
						tmpscr->door[2]=dUNLOCKED;
						setmapflag(si, mDOOR_LEFT);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_RIGHT);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					else if(tmpscr->door[2]==dBOSS)
					{
					    if(game->lvlitems[dlevel]&liBOSSKEY)
					    {
						putdoor(scrollbuf,0,left,dOPENBOSS);
						tmpscr->door[2]=dOPENBOSS;
						setmapflag(si, mDOOR_LEFT);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_RIGHT);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					
					break;	
					
				}
				default: break;
			}
		}
		//right
		if ( y == 80 && x >= 208 )
			//!((y!=80) && x<208 ) )
		{
			switch(dir)
			{
				case right:
				case r_down:
				case r_up:
				{
					di  = nextscr(right);
					if(tmpscr->door[3]==dLOCKED)
					{
					    if(usekey())
					    {
						putdoor(scrollbuf,0,right,dUNLOCKED);
						tmpscr->door[3]=dUNLOCKED;
						setmapflag(si, mDOOR_RIGHT);
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_LEFT);
						sfx(WAV_DOOR);
						markBmap(-1);
					    }
					    else return;
					}
					else if(tmpscr->door[3]==dBOSS)
					{
					    if(game->lvlitems[dlevel]&liBOSSKEY)
					    {
						putdoor(scrollbuf,0,right,dOPENBOSS);
						tmpscr->door[3]=dOPENBOSS;
						setmapflag(si, mDOOR_RIGHT);
						
						
						if(di != 0xFFFF)
						    setmapflag(di, mDOOR_LEFT);
						sfx(WAV_DOOR);
						markBmap(-1);

					    }
					    else return;
					}
					
					
					break;
				}
				default: break;
				
			}
		}
	}
	
	
		

    
    
}

void LinkClass::checkswordtap()
{
    if(attack!=wSword || charging<=0 || pushing<8) return;
    
    int bx=x;
    int by=y+8;
    
    switch(dir)
    {
    case up:
        if(!Up()) return;
        
        by-=16;
        break;
        
    case down:
        if(!Down()) return;
        
        by+=16;
        bx+=8;
        break;
        
    case left:
        if(!Left()) return;
        
        bx-=16;
        by+=8;
        break;
        
    case right:
        if(!Right()) return;
        
        bx+=16;
        by+=8;
        break;
    }
    
    if(!_walkflag(bx,by,0)) return;
    
    attackclk=SWORDTAPFRAME;
    pushing=-8; //16 frames between taps
    tapping=true;
    
    int type = COMBOTYPE(bx,by);
    
    if(!isCuttableType(type))
    {
        bool hollow = (MAPFLAG(bx,by) == mfBOMB || MAPCOMBOFLAG(bx,by) == mfBOMB ||
                       MAPFLAG(bx,by) == mfSBOMB || MAPCOMBOFLAG(bx,by) == mfSBOMB);
                       
        // Layers
        for(int i=0; i < 6; i++)
            hollow = (hollow || MAPFLAG2(i,bx,by) == mfBOMB || MAPCOMBOFLAG2(i,bx,by) == mfBOMB ||
                      MAPFLAG2(i,bx,by) == mfSBOMB || MAPCOMBOFLAG2(i,bx,by) == mfSBOMB);
                      
        for(int i=0; i<4; i++)
            if(tmpscr->door[i]==dBOMB && i==dir)
                switch(i)
                {
                case up:
                case down:
                    if(bx>=112 && bx<144 && (by>=144 || by<=32)) hollow=true;
                    
                    break;
                    
                case left:
                case right:
                    if(by>=72 && by<104 && (bx>=224 || bx<=32)) hollow=true;
                    
                    break;
                }
                
        int tap = 0;

        // 2.55/3.0: a combo's own tapping sound, the top layer's first
        for(int i=6; q30_active() && i>=0 && !tap; i--)
        {
            const Q30Combo *c = q30_combo(i ? MAPCOMBO2(i-1,bx,by) : MAPCOMBO(bx,by));
            tap = c ? c->sfx_tap : 0;
        }

        if(tap)
            sfx(tap,pan(int(x)));
        else    // (qr_SEPARATE_BOMBABLE_TAPPING_SFX off: nothing sounds hollow)
            sfx(hollow && q30_version_rule(432) ? WAV_ZN1TAP2 : WAV_ZN1TAP,pan(int(x)));
    }
    
}

void LinkClass::fairycircle(int type)
{
    if(fairyclk==0)
    {
        switch(type)
        {
        case REFILL_LIFE:
            if(didstuff&did_fairy) return;
            
            didstuff|=did_fairy;
            break;
            
        case REFILL_MAGIC:
            if(didstuff&did_magic) return;
            
            didstuff|=did_magic;
            break;
            
        case REFILL_ALL:
            if(didstuff&did_all) return;
            
            didstuff|=did_all;
        }
        
        refill_what=type;
        refill_why=REFILL_FAIRY;
        StartRefill(type);
        action=freeze;
        holdclk=0;
        hopclk=0;
    }
    
    ++fairyclk;
    
    if(refilling!=REFILL_FAIRYDONE)
    {
        if(!refill())
            refilling=REFILL_FAIRYDONE;
    }
    
    else if(++holdclk>80)
    {
        reset_swordcharge();
        attackclk=0;
        action=none;
        fairyclk=0;
        holdclk=0;
        refill_why = 0;
        refilling=REFILL_NONE;
        map_bkgsfx(true);
    }
}

int touchcombo(int x,int y)
{
    // (2.55/3.0: not one that only triggers use, nor one under a bridge)
    if(q30_active() && (q30_only_gentrig(MAPCOMBO(x,y)) || q30_has_bridge_at(x,y,1) || q30_has_bridge_at(x,y,2)))
        return 0;

    switch(combobuf[MAPCOMBO(x,y)].type)
    {
    case cBSGRAVE:
    case cGRAVE:
        if(MAPFLAG(x,y)||MAPCOMBOFLAG(x,y))
        {
            break;
        }
        
        // fall through
    case cARMOS:
    {
        return combobuf[MAPCOMBO(x,y)].type;
    }
    }
    
    return 0;
}

void LinkClass::checktouchblk()
{
    if(toogam) return;
    
    if(!pushing)
        return;
        
    int tdir = dir; //Bad hack #2. _L_, your welcome to fix this properly. ;)
    
    if(charging > 0 || spins > 0) //if not I probably will at some point...
    {
        if(Up()&&Left())tdir = (charging%2)*2;
        else if(Up()&&Right())tdir = (charging%2)*3;
        else if(Down()&&Left())tdir = 1+(charging%2)*1;
        else if(Down()&&Right())tdir = 1+(charging%2)*2;
        else
        {
            if(Up())tdir=0;
            else if(Down())tdir=1;
            else if(Left())tdir=2;
            else if(Right())tdir=3;
        }
    }
    
    int tx=0,ty=-1;
    // 2.55/3.0 without qr_BROKEN_ARMOS_GRAVE_BIGHITBOX_COLLISION: with the large hitbox the combo above
    // his head counts, and both of those beside him
    const bool q30_big = bigHitbox && !q30_version_rule(467);
    const int topofs = q30_big ? -1 : (bigHitbox?0:7);

    if(q30_active())
    {
        if(getAction() == hopping && !isSideview())
            return;

        int xs[2], ys[2], n = 2;

        if(tdir == up || tdir == down)
        {
            xs[0] = x;
            xs[1] = x + 8;
            ys[0] = ys[1] = tdir == up ? int(y) + topofs : int(y) + 16;
        }
        else if(tdir == left || tdir == right)
        {
            xs[0] = xs[1] = tdir == left ? int(x) - 1 : int(x) + 16;
            ys[0] = y + 15;
            ys[1] = y + 7;
            n = q30_big ? 2 : 1;
        }
        else
            return;

        q30_touch_armos(xs, ys, n, tdir);
        return;
    }
    
    switch(tdir)
    {
    case up:
        if(touchcombo(x,y+topofs))
        {
            tx=x;
            ty=y+topofs;
        }
        else if(touchcombo(x+8,y+topofs))
        {
            tx=x+8;
            ty=y+topofs;
        }
        
        break;
        
    case down:
        if(touchcombo(x,y+16))
        {
            tx=x;
            ty=y+16;
        }
        else if(touchcombo(x+8,y+16))
        {
            tx=x+8;
            ty=y+16;
        }
        
        break;
        
    case left:
        if(touchcombo(x-1,y+15))
        {
            tx=x-1;
            ty=y+15;
        }
        else if(q30_big && touchcombo(x-1,y+7))
        {
            tx=x-1;
            ty=y+7;
        }
        
        break;
        
    case right:
        if(touchcombo(x+16,y+15))
        {
            tx=x+16;
            ty=y+15;
        }
        else if(q30_big && touchcombo(x+16,y+7))
        {
            tx=x+16;
            ty=y+7;
        }
        
        break;
    }
    
    if(ty>=0)
    {
        ty&=0xF0;
        tx&=0xF0;
        int di = ty+(tx>>4);
        int gc=0;
        int eclk=-14;
        
        for(int i=0; i<guys.Count(); ++i)
        {
            if(((enemy*)guys.spr(i))->mainguy)
            {
                ++gc;
            }
        }
        
        if(di<176 && !guygrid[di] && gc<11)
        {
            if((getAction() != hopping || isSideview()))
            {
                guygrid[di]=61; //Note: not 60.
                int id2=0;
                const bool q30_armos = combobuf[MAPCOMBO(tx,ty)].type==cARMOS;
                const int q30_own = q30_armos_enemy(MAPCOMBO(tx,ty));   // (2.55/3.0: the combo's own enemy, else -1)
                
                switch(combobuf[MAPCOMBO(tx,ty)].type)
                {
                case cARMOS: //id2=eARMOS; break;
                    for(int i=0; i<eMAXGUYS; i++)
                    {
                        if(guysbuf[i].flags2&cmbflag_armos)
                        {
                            id2=i;
                            
                            // This is mostly for backwards-compatability
                            if(guysbuf[i].family==eeWALK && guysbuf[i].misc9==e9tARMOS)
                            {
                                eclk=0;
                            }
                            
                            break;
                        }
                    }
                    
                    break;
                    
                case cBSGRAVE:
                    tmpscr->data[di]++;
                    
                    //fall through
                case cGRAVE:
                    for(int i=0; i<eMAXGUYS; i++)
                    {
                        if(guysbuf[i].flags2&cmbflag_ghini)
                        {
                            id2=i;
                            eclk=0; // This is mostly for backwards-compatability
                            break;
                        }
                    }
                    
                    //id2=eGHINI2;
                    break;
                }
                
                if(q30_own>=0)
                {
                    id2=q30_own<eMAXGUYS ? q30_own : 0;
                    eclk=-14;
                }

                if(!addenemy(tx,ty+3,id2,eclk) && q30_active())
                    return;

                ((enemy*)guys.spr(guys.Count()-1))->did_armos=false;

                if(q30_active() && q30_armos)   // (it takes the armos away, whatever enemy it is)
                    ((enemy*)guys.spr(guys.Count()-1))->flags2|=cmbflag_armos;
            }
        }
    }
}

// A position on the screen next to Link's, toward cdir, whose coordinate along cdir is already
// on that screen: a 3.0 quest keeps the other coordinate on the screen too (upstream ad25219,
// 350e7cdfc and 6fc5c5906's next_screen_xy). Link straddling two screens of a scrolling region
// (or put off the screen by a script) read the wrong side of the next screen, or outside it.
// Link's coordinates here are already those of the screen under his centre (the region
// hand-off goes by it). 2.55 quests only stop at a position before the first combo (2.55.18
// d3d3c07b9); 2.53 quests are as they always were.
void next_screen_xy(int &cx, int &cy, int cdir)
{
    if(!q30_active() || q255_header_version[0] < 3)
        return;

    if(cdir == up || cdir == down)
        cx = zc_max(0, zc_min(cx, 255));
    else
        cy = zc_max(0, zc_min(cy, 175));
}

int LinkClass::nextcombo(int cx, int cy, int cdir)
{
    switch(cdir)
    {
    case up:
        cy-=16;
        break;
        
    case down:
        cy+=16;
        break;
        
    case left:
        cx-=16;
        break;
        
    case right:
        cx+=16;
        break;
    }
    
    // off the screen
    if(cx<0 || cy<0 || cx>255 || cy>175)
    {
        int ns = nextscr(cdir);
        
        if(ns==0xFFFF) return 0;
        
        // want actual screen index, not game->maps[] index
        ns = (ns&127) + (ns>>7)*MAPSCRS;
        
        switch(cdir)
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
        
        next_screen_xy(cx, cy, cdir);

        // from MAPCOMBO()
        int cmb = (cy&0xF0)+(cx>>4);
        
        if(cmb>175 || (cmb<0 && q30_active()))
            return 0;
            
        return TheMaps[ns].data[cmb];                           // entire combo code
    }
    
    return MAPCOMBO(cx,cy);
}

int LinkClass::nextflag(int cx, int cy, int cdir, bool comboflag)
{
    switch(cdir)
    {
    case up:
        cy-=16;
        break;
        
    case down:
        cy+=16;
        break;
        
    case left:
        cx-=16;
        break;
        
    case right:
        cx+=16;
        break;
    }
    
    // off the screen
    if(cx<0 || cy<0 || cx>255 || cy>175)
    {
        int ns = nextscr(cdir);
        
        if(ns==0xFFFF) return 0;
        
        // want actual screen index, not game->maps[] index
        ns = (ns&127) + (ns>>7)*MAPSCRS;
        
        switch(cdir)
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
        
        next_screen_xy(cx, cy, cdir);

        // from MAPCOMBO()
        int cmb = (cy&0xF0)+(cx>>4);
        
        if(cmb>175 || (cmb<0 && q30_active()))
            return 0;
            
        if(!comboflag)
        {
            return TheMaps[ns].sflag[cmb];                          // flag
        }
        else
        {
            return combobuf[TheMaps[ns].data[cmb]].flag;                          // flag
        }
    }
    
    if(comboflag)
    {
        return MAPCOMBOFLAG(cx,cy);
    }
    
    return MAPFLAG(cx,cy);
}

// ---- 2.55/3.0 conveyors (upstream HeroClass::check_conveyor) ------------------------------------------
// Custom speeds (fractional, every attribute-8th frame of newconveyorclk), flag 1 stuns Link while it moves
// him, flag 3 turns him its way, flag 5 lets the heavy boots stand still on it, flag 7 moves him in the
// air; upstream's is_on_conveyor counts the custom rate down (2.53's flag is true while it does).
bool q30_heavy_boots()
{
    for(int q = 0; q < MAXITEMS; ++q)
        if(game->get_item(q) && itemsbuf[q].family == itype_boots && (itemsbuf[q].flags & ITEM_FLAG2))
            return true;

    return false;
}

// zfix's getInt (rounds half away from zero), as upstream's hookshot start takes a step
static int q30_conv_round(fix f)
{
    const double d = double(f);
    return (int)(d < 0 ? d - 0.5 : d + 0.5);
}

void LinkClass::q30_check_conveyor()
{
    ++q30_newconveyorclk;

    if(q30_conveyor_stun > 0)
        --q30_conveyor_stun;

    if(q30_conv_on > 0 && !--q30_conv_on)
        q30_conv_forcedir = -1;

    is_on_conveyor = q30_conv_on != 0;

    if((action == rafting && !q30_quest_rule(692)) || action == casting || action == drowning)    // qr_BROKEN_CONVEYORS
    {
        q30_conveyor_stun = 0;
        return;
    }

    if(inlikelike || pull_link || toogam || q30_aw_on)     // (upstream: and the walk-through-walls cheat, and autowalking)
    {
        q30_conveyor_stun = 0;
        return;
    }

    const int py = int(y) + (bigHitbox ? 8 : 12);
    int cid = q30_get_conveyor(int(x) + 7, py, true);

    if(cid < 0 && !q30_quest_rule(576) && isSideview() && ON_SIDEPLATFORM)  // qr_BROKEN_SV_SOLID_CONVEYORS
        for(int xo = 0; xo < 16 && cid < 0; xo += 4)
            cid = q30_get_conveyor(int(x) + xo, int(y) + 16, true);

    if(cid < 0)
    {
        if(conveyclk <= 0 && q30_conv_on < 0)
        {
            q30_conv_on = 0;
            q30_conv_forcedir = -1;
            q30_conveyor_stun = 0;
        }

        is_on_conveyor = q30_conv_on != 0;
        return;
    }

    const Q30Combo *qc = q30_combo(cid);
    dword usr = qc ? qc->usrflags : 0;

    if(q30_hz() > 0 && !((tmpscr->flags2 & fAIRCOMBOS) || (usr & 0x40)))
    {
        q30_conv_on = 0;
        q30_conv_forcedir = -1;
        q30_conveyor_stun = 0;
        is_on_conveyor = false;
        return;
    }

    bool custom_spd = (usr & 0x2) != 0;
    fix deltax, deltay;

    if(custom_spd)
    {
        deltax = fix(qc->attributes[0] / 10000.0);
        deltay = fix(qc->attributes[1] / 10000.0);
    }
    else
    {
        deltax = combo_class_buf[combobuf[cid].type].conveyor_x_speed;
        deltay = combo_class_buf[combobuf[cid].type].conveyor_y_speed;
    }

    if(deltax == 0 && deltay == 0 && q30_quest_rule(576) && isSideview() && ON_SIDEPLATFORM)
    {
        cid = q30_get_conveyor(int(x) + 8, int(y) + 16, true);

        if(cid < 0)
            return;

        qc = q30_combo(cid);
        usr = qc ? qc->usrflags : 0;
        custom_spd = (usr & 0x2) != 0;

        if(custom_spd)
        {
            deltax = fix(qc->attributes[0] / 10000.0);
            deltay = fix(qc->attributes[1] / 10000.0);
        }
        else
        {
            deltax = combo_class_buf[combobuf[cid].type].conveyor_x_speed;
            deltay = combo_class_buf[combobuf[cid].type].conveyor_y_speed;
        }
    }

    if(deltax == 0 && deltay == 0)
        return;

    if((usr & 0x10) && q30_heavy_boots())
        return;

    const int rate = custom_spd ? zc_max((int)(qc->attributes[8] / 10000), 1) : 3;

    if(custom_spd ? (q30_newconveyorclk % rate) != 0 : conveyclk > 0)
        return;

    q30_conv_on = custom_spd ? rate : -1;
    is_on_conveyor = true;
    q30_conv_forcedir = -1;
    q30_conveyor_stun = 0;

    if((usr & 0x20) && q30_quest_rule(Q30_QR_NEW_HERO_MOVEMENT2))     // flag 6: the conveyor walks Link
    {
        q30_conveyor_stun = rate;

        if(usr & 0x4)
        {
            const fix ady0 = deltay < 0 ? -deltay : deltay, adx0 = deltax < 0 ? -deltax : deltax;
            q30_conv_forcedir = dir = (adx0 > ady0) ? ((deltax > 0) ? right : left) : ((deltay > 0) ? down : up);
        }

        q30_convey_forcex = double(deltax);
        q30_convey_forcey = double(deltay);
        return;
    }

    bool movedx = false, movedy = false;
    WalkflagInfo info;
    const fix ady = deltay < 0 ? -deltay : deltay, adx = deltax < 0 ? -deltax : deltax;
    const bool gridfree = diagonalMovement || q30_no_gridlock();

    // flag 4, smart corners: a push one way that is blocked lines Link up with the conveyor's row
    // (column), a pixel a frame, when he could go on from there (upstream's scr_canmove test after
    // the blocked try; the plain move then tries again)
    if(usr & 0x8)
    {
        const int cx = (int(x) + 7) & ~15, cy = (int(y) + (bigHitbox ? 8 : 12)) & ~15;

        if(deltax != 0 && deltay == 0)
        {
            const int d = deltax > 0 ? right : left;
            const int px = deltax > 0 ? int(x) + 15 + 2 : int(x) - int(lsteps[int(x) & 7]);

            if(walkflag(px, y + 8 - (bigHitbox ? 8 : 0), 1, d).isUnwalkable())
            {
                const fix oy = y;
                y = fix(cy);
                const bool validpush = !walkflag(px, y + 8 - (bigHitbox ? 8 : 0), 1, d).isUnwalkable();
                y = oy;

                if(validpush)
                    y = (y <= fix(cy - 1)) ? y + 1 : (y >= fix(cy + 1)) ? y - 1 : fix(cy);
            }
        }

        if(deltay != 0 && deltax == 0)
        {
            const int d = deltay > 0 ? down : up;
            const fix py2 = deltay > 0 ? y + 15 + 2 : y + 8 - (bigHitbox * 8) - 2;

            if(walkflag(x, py2, 2, d).isUnwalkable())
            {
                const fix ox = x;
                x = fix(cx);
                const bool validpush = !walkflag(x, py2, 2, d).isUnwalkable();
                x = ox;

                if(validpush)
                    x = (x <= fix(cx - 1)) ? x + 1 : (x >= fix(cx + 1)) ? x - 1 : fix(cx);
            }
        }
    }

    if(deltay < 0)
    {
        info = walkflag(x, y + 8 - (bigHitbox * 8) - 2, 2, up);
        execute(info);

        if(!info.isUnwalkable())
        {
            movedy = true;
            fix step = fix(0);

            if((DrunkRight() || DrunkLeft()) && dir != left && dir != right && !gridfree)
                while(step < ady * (isSideview() ? 2 : 1) && ((int(y - step)) & 7))
                    step += 1;
            else
                step = ady;

            y = y - step;
            hs_starty -= q30_conv_round(step);

            for(int j = 0; j < chainlinks.Count(); j++)
                chainlinks.spr(j)->y -= step;

            if(Lwpns.idFirst(wHookshot) > -1)
                Lwpns.spr(Lwpns.idFirst(wHookshot))->y -= step;

            if(Lwpns.idFirst(wHSHandle) > -1)
                Lwpns.spr(Lwpns.idFirst(wHSHandle))->y -= step;
        }
        else checkdamagecombos(x, y + 8 - (bigHitbox ? 8 : 0) - 2);
    }
    else if(deltay > 0)
    {
        info = walkflag(x, y + 15 + 2, 2, down);
        execute(info);

        if(!info.isUnwalkable())
        {
            movedy = true;
            fix step = fix(0);

            if((DrunkRight() || DrunkLeft()) && dir != left && dir != right && !gridfree)
                while(step < ady && ((int(y + step)) & 7))
                    step += 1;
            else
                step = ady;

            y = y + step;
            hs_starty += q30_conv_round(step);

            for(int j = 0; j < chainlinks.Count(); j++)
                chainlinks.spr(j)->y += step;

            if(Lwpns.idFirst(wHookshot) > -1)
                Lwpns.spr(Lwpns.idFirst(wHookshot))->y += step;

            if(Lwpns.idFirst(wHSHandle) > -1)
                Lwpns.spr(Lwpns.idFirst(wHSHandle))->y += step;
        }
        else checkdamagecombos(x, y + 15);
    }

    if(deltax < 0)
    {
        info = walkflag(x - int(lsteps[int(x) & 7]), y + 8 - (bigHitbox ? 8 : 0), 1, left);
        execute(info);

        if(!info.isUnwalkable())
        {
            movedx = true;
            fix step = fix(0);

            if((DrunkUp() || DrunkDown()) && dir != up && dir != down && !gridfree)
                while(step < adx && ((int(x - step)) & 7))
                    step += 1;
            else
                step = adx;

            x = x - step;
            hs_startx -= q30_conv_round(step);

            for(int j = 0; j < chainlinks.Count(); j++)
                chainlinks.spr(j)->x -= step;

            if(Lwpns.idFirst(wHookshot) > -1)
                Lwpns.spr(Lwpns.idFirst(wHookshot))->x -= step;

            if(Lwpns.idFirst(wHSHandle) > -1)
                Lwpns.spr(Lwpns.idFirst(wHSHandle))->x -= step;
        }
        else checkdamagecombos(x - int(lsteps[int(x) & 7]), y + 8 - (bigHitbox ? 8 : 0));
    }
    else if(deltax > 0)
    {
        info = walkflag(x + 15 + 2, y + 8 - (bigHitbox ? 8 : 0), 1, right);
        execute(info);

        if(!info.isUnwalkable())
        {
            movedx = true;
            fix step = fix(0);

            if((DrunkUp() || DrunkDown()) && dir != up && dir != down && !gridfree)
                while(step < adx && ((int(x + step)) & 7))
                    step += 1;
            else
                step = adx;

            x = x + step;
            hs_startx += q30_conv_round(step);

            for(int j = 0; j < chainlinks.Count(); j++)
                chainlinks.spr(j)->x += step;

            if(Lwpns.idFirst(wHookshot) > -1)
                Lwpns.spr(Lwpns.idFirst(wHookshot))->x += step;

            if(Lwpns.idFirst(wHSHandle) > -1)
                Lwpns.spr(Lwpns.idFirst(wHSHandle))->x += step;
        }
        else checkdamagecombos(x + 15 + 2, y + 8 - (bigHitbox ? 8 : 0));
    }

    if(movedx || movedy)
    {
        if(usr & 0x1)       // stunned while moving
            q30_conveyor_stun = rate;

        if(usr & 0x4)       // force direction (upstream's conv_forcedir: kept while he walks on it)
        {
            if(adx > ady)
                q30_conv_forcedir = dir = (deltax > 0) ? right : left;
            else
                q30_conv_forcedir = dir = (deltay > 0) ? down : up;
        }
    }
}

// upstream's premove / movehero: the facing a flag 3 conveyor forces while it has Link
void LinkClass::q30_conv_face()
{
    if(q30_active() && q30_conv_forcedir > -1 && !spins)
        dir = q30_conv_forcedir;
}

// flag 6 under qr_NEW_HERO_MOVEMENT2 (upstream's movehero with is_conveyor_stunned): the conveyor's
// push this frame is Link's walk (dx, dy), each part fitted to the walls, with the walk animation
bool LinkClass::q30_conv_walk()
{
    if(!q30_active() || q30_conveyor_stun <= 0 || (q30_convey_forcex == 0 && q30_convey_forcey == 0))
        return false;

    const double dx = q30_convey_forcex, dy = q30_convey_forcey;
    q30_convey_forcex = q30_convey_forcey = 0;

    if(dy != 0)
    {
        double s = dy < 0 ? -dy : dy;
        if(q30_fit_step(dy < 0 ? up : down, s, -1, 0))
            y = y + fix(dy < 0 ? -s : s);
    }

    if(dx != 0)
    {
        double s = dx < 0 ? -dx : dx;
        if(q30_fit_step(dx < 0 ? left : right, s, -1, 0))
            x = x + fix(dx < 0 ? -s : s);
    }

    if(action != walking)
        action = walking;

    q30_conv_face();
    return true;
}

void LinkClass::check_conveyor()
{
    if(q30_active())
    {
        q30_check_conveyor();
        return;
    }

    if(action==casting||action==drowning||inlikelike||pull_link||(q30_hz()>0 && !(tmpscr->flags2&fAIRCOMBOS)))
    {
        return;
    }
    
    WalkflagInfo info;
    int xoff,yoff;
    int deltax=0, deltay=0;
    
    if(conveyclk<=0)
    {
        is_on_conveyor=false;
        int ctype;
        ctype=(combobuf[MAPCOMBO(x+7,y+(bigHitbox?8:12))].type);
        for(int q30l = q30_quest_rule(Q30_QR_CONVEYORS_ALL_LAYERS) ? 6 : (q30_quest_rule(Q30_QR_CONVEYORS_L1_L2) ? 2 : 0); q30l > 0; --q30l)
        {
            int q30t = combobuf[MAPCOMBO2(q30l-1,x+7,y+(bigHitbox?8:12))].type;
            if(combo_class_buf[q30t].conveyor_x_speed || combo_class_buf[q30t].conveyor_y_speed) { ctype = q30t; break; }
        }
        deltax=combo_class_buf[ctype].conveyor_x_speed;
        deltay=combo_class_buf[ctype].conveyor_y_speed;
        
        if((deltax==0&&deltay==0)&&(isSideview() && ON_SIDEPLATFORM))
        {
            ctype=(combobuf[MAPCOMBO(x+8,y+16)].type);
            deltax=combo_class_buf[ctype].conveyor_x_speed;
            deltay=combo_class_buf[ctype].conveyor_y_speed;
        }
        
        if(deltax!=0||deltay!=0)
        {
            is_on_conveyor=true;
        }
        
        if(deltay<0)
        {
            info = walkflag(x,y+8-(bigHitbox*8)-2,2,up);
            execute(info);
            
            if(!info.isUnwalkable())
            {
                int step=0;
                
                if((DrunkRight()||DrunkLeft())&&dir!=left&&dir!=right&&!diagonalMovement)
                {
                    while(step<(abs(deltay)*(isSideview()?2:1)))
                    {
                        yoff=((int)y-step)&7;
                        
                        if(!yoff) break;
                        
                        step++;
                    }
                }
                else
                {
                    step=abs(deltay);
                }
                
                y=y-step;
                hs_starty-=step;
                
                for(int j=0; j<chainlinks.Count(); j++)
                {
                    chainlinks.spr(j)->y-=step;
                }
                
                if(Lwpns.idFirst(wHookshot)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHookshot))->y-=step;
                }
                
                if(Lwpns.idFirst(wHSHandle)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHSHandle))->y-=step;
                }
            }
            else checkdamagecombos(x,y+8-(bigHitbox ? 8 : 0)-2);
        }
        else if(deltay>0)
        {
            info = walkflag(x,y+15+2,2,down);
            execute(info);
            
            if(!info.isUnwalkable())
            {
                int step=0;
                
                if((DrunkRight()||DrunkLeft())&&dir!=left&&dir!=right&&!diagonalMovement)
                {
                    while(step<abs(deltay))
                    {
                        yoff=((int)y+step)&7;
                        
                        if(!yoff) break;
                        
                        step++;
                    }
                }
                else
                {
                    step=abs(deltay);
                }
                
                y=y+step;
                hs_starty+=step;
                
                for(int j=0; j<chainlinks.Count(); j++)
                {
                    chainlinks.spr(j)->y+=step;
                }
                
                if(Lwpns.idFirst(wHookshot)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHookshot))->y+=step;
                }
                
                if(Lwpns.idFirst(wHSHandle)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHSHandle))->y+=step;
                }
            }
            else checkdamagecombos(x,y+15);
        }
        
        if(deltax<0)
        {
            info = walkflag(x-int(lsteps[int(x)&7]),y+8-(bigHitbox ? 8 : 0),1,left);
            execute(info);
            
            if(!info.isUnwalkable())
            {
                int step=0;
                
                if((DrunkUp()||DrunkDown())&&dir!=up&&dir!=down&&!diagonalMovement)
                {
                    while(step<abs(deltax))
                    {
                        xoff=((int)x-step)&7;
                        
                        if(!xoff) break;
                        
                        step++;
                    }
                }
                else
                {
                    step=abs(deltax);
                }
                
                x=x-step;
                hs_startx-=step;
                
                for(int j=0; j<chainlinks.Count(); j++)
                {
                    chainlinks.spr(j)->x-=step;
                }
                
                if(Lwpns.idFirst(wHookshot)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHookshot))->x-=step;
                }
                
                if(Lwpns.idFirst(wHSHandle)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHSHandle))->x-=step;
                }
            }
            else checkdamagecombos(x-int(lsteps[int(x)&7]),y+8-(bigHitbox ? 8 : 0));
        }
        else if(deltax>0)
        {
            info = walkflag(x+15+2,y+8-(bigHitbox ? 8 : 0),1,right);
            execute(info);
            
            if(!info.isUnwalkable())
            {
                int step=0;
                
                if((DrunkUp()||DrunkDown())&&dir!=up&&dir!=down&&!diagonalMovement)
                {
                    while(step<abs(deltax))
                    {
                        xoff=((int)x+step)&7;
                        
                        if(!xoff) break;
                        
                        step++;
                    }
                }
                else
                {
                    step=abs(deltax);
                }
                
                x=x+step;
                hs_startx+=step;
                
                for(int j=0; j<chainlinks.Count(); j++)
                {
                    chainlinks.spr(j)->x+=step;
                }
                
                if(Lwpns.idFirst(wHookshot)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHookshot))->x+=step;
                }
                
                if(Lwpns.idFirst(wHSHandle)>-1)
                {
                    Lwpns.spr(Lwpns.idFirst(wHSHandle))->x+=step;
                }
            }
            else checkdamagecombos(x+15+2,y+8-(bigHitbox ? 8 : 0));
        }
    }
}
