//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  link_draw.cpp
//
//  Drawing Link: what lies under him, his sword and shield, his flicker.
//  (part of link.cpp until X.18)
//
//--------------------------------------------------------

#include "link_local.h"

void LinkClass::draw_under(BITMAP* dest)
{
    int c_raft=current_item_id(itype_raft);
    int c_ladder=current_item_id(itype_ladder);
    // (a 3.0 scrolling region's camera moves them as it moves Link; both 0 otherwise)
    const int camx = q30_draw_cam_x, camy = q30_draw_cam_y;
    
    if(action==rafting && c_raft >-1)
    {
        if(((dir==left) || (dir==right)) && (get_bit(quest_rules,qr_RLFIX)))
        {
            overtile16(dest, itemsbuf[c_raft].tile, x-camx, y+playing_field_offset+4-camy,
                       itemsbuf[c_raft].csets&15, rotate_value((itemsbuf[c_raft].misc>>2)&3)^3);
        }
        else
        {
            overtile16(dest, itemsbuf[c_raft].tile, x-camx, y+playing_field_offset+4-camy,
                       itemsbuf[c_raft].csets&15, (itemsbuf[c_raft].misc>>2)&3);
        }
    }
    
    if(ladderx+laddery && c_ladder >-1)
    {
        if((ladderdir>=left) && (get_bit(quest_rules,qr_RLFIX)))
        {
            overtile16(dest, itemsbuf[c_ladder].tile, ladderx-camx, laddery+playing_field_offset-camy,
                       itemsbuf[c_ladder].csets&15, rotate_value((itemsbuf[iRaft].misc>>2)&3)^3);
        }
        else
        {
            overtile16(dest, itemsbuf[c_ladder].tile, ladderx-camx, laddery+playing_field_offset-camy,
                       itemsbuf[c_ladder].csets&15, (itemsbuf[c_ladder].misc>>2)&3);
        }
    }
}

void LinkClass::drawshadow(BITMAP* dest, bool translucent)
{
    int tempy=yofs;
    yofs+=8;
    shadowtile = wpnsbuf[iwShadow].tile;
    sprite::drawshadow(dest,translucent);
    yofs=tempy;
}

// Must only be called once per frame!
void LinkClass::positionSword(weapon *w, int itemid)
{
    itemid=vbound(itemid, 0, q30_items_end()-1);
    // Place a sword weapon at the right spot.
    int wy=1;
    int wx=1;
    int f=0,t,cs2;
    
    t = w->o_tile;
    cs2 = w->o_cset;
    slashxofs=0;
    slashyofs=0;
    
    switch(dir)
    {
    case up:
        wx=-1;
        wy=-12;
        
        if(game->get_canslash() && w->id==wSword && itemsbuf[itemid].flags & ITEM_FLAG4 && charging==0)
        {
            if(attackclk>10) //extended stab
            {
                slashyofs-=3;
                wy-=2;
            }
            
            if(attackclk>=14) //retracting stab
            {
                slashyofs+=3;
                wy+=2;
            }
        }
        else
        {
            if(attackclk==SWORDCHARGEFRAME)
            {
                wy+=4;
            }
            else if(attackclk==13)
            {
                wy+=4;
            }
            else if(attackclk==14)
            {
                wy+=8;
            }
        }
        
        break;
        
    case down:
        f=get_bit(quest_rules,qr_SWORDWANDFLIPFIX)?3:2;
        wy=11;
        
        if(game->get_canslash() && w->id==wSword && itemsbuf[itemid].flags & ITEM_FLAG4 && charging==0)
        {
            if(attackclk>10) //extended stab
            {
                slashyofs+=3;
                wy+=2;
            }
            
            if(attackclk>=14) //retracting stab
            {
                slashyofs-=3;
                wy-=2;
            }
        }
        else
        {
            if(attackclk==SWORDCHARGEFRAME)
            {
                wy-=2;
            }
            else if(attackclk==13)
            {
                wy-=4;
            }
            else if(attackclk==14)
            {
                wy-=8;
            }
        }
        
        break;
        
    case left:
        f=1;
        wx=-11;
        ++t;
        
        if(game->get_canslash() && w->id==wSword && itemsbuf[itemid].flags & ITEM_FLAG4 && charging==0)
        {
            if(attackclk>10)  //extended stab
            {
                slashxofs-=4;
                wx-=7;
            }
            
            if(attackclk>=14) //retracting stab
            {
                slashxofs+=3;
                wx+=7;
            }
        }
        else
        {
            if(attackclk==SWORDCHARGEFRAME)
            {
                wx+=2;
            }
            else if(attackclk==13)
            {
                wx+=4;
            }
            else if(attackclk==14)
            {
                wx+=8;
            }
        }
        
        break;
        
    case right:
        wx=11;
        ++t;
        
        if(game->get_canslash() && w->id==wSword && itemsbuf[itemid].flags & ITEM_FLAG4 && charging==0)
        {
            if(attackclk>10) //extended stab
            {
                slashxofs+=4;
                wx+=7;
            }
            
            if(attackclk>=14) //retracting stab
            {
                slashxofs-=3;
                wx-=7;
            }
        }
        else
        {
            if(attackclk==SWORDCHARGEFRAME)
            {
                wx-=2;
            }
            else if(attackclk==13)
            {
                wx-=4;
            }
            else if(attackclk==14)
            {
                wx-=8;
            }
        }
        
        break;
    }
    
    if(game->get_canslash() && itemsbuf[itemid].flags & ITEM_FLAG4 && attackclk<11)
    {
        int wpn2=itemsbuf[itemid].wpn2;
        wpn2=vbound(wpn2, 0, MAXWPNS);
        
        //slashing tiles
        switch(dir)
        {
        case up:
            wx=15;
            wy=-3;
            ++t;
            f=0;                                     //starts pointing right
            
            if(attackclk>=7)
            {
                wy-=9;
                wx-=3;
                t = wpnsbuf[wpn2].tile;
                cs2 = wpnsbuf[wpn2].csets&15;
                f=0;
            }
            
            break;
            
        case down:
            wx=-13;
            wy=-1;
            ++t;
            f=1;                                     //starts pointing left
            
            if(attackclk>=7)
            {
                wy+=15;
                wx+=2;
                t = wpnsbuf[wpn2].tile;
                cs2 = wpnsbuf[wpn2].csets&15;
                ++t;
                f=0;
            }
            
            break;
            
        case left:
            wx=3;
            wy=-15;
            --t;
            f=0;                                     //starts pointing up
            
            if(attackclk>=7)
            {
                wx-=15;
                wy+=3;
                slashxofs-=1;
                t = wpnsbuf[wpn2].tile;
                cs2 = wpnsbuf[wpn2].csets&15;
                t+=2;
                f=0;
            }
            
            break;
            
        case right:
            --t;
            
            if(spins>0 || q30_slash_flip(itemid))     // (2.55/3.0: the item's flag 8)
            {
                wx=1;
                wy=13;
                f=2;
            }
            else
            {
                wx=3;
                wy=-15;
                f=0;
            }
            
            if(attackclk>=7)
            {
                wx+=15;
                slashxofs+=1;
                t = wpnsbuf[wpn2].tile;
                cs2 = wpnsbuf[wpn2].csets&15;
                
                if(spins>0 || q30_slash_flip(itemid))     // (2.55/3.0: the item's flag 8)
                {
                    wx-=1;
                    wy-=2;
                }
                else
                {
                    t+=3;
                    f=0;
                    wy+=3;
                }
            }
            
            break;
        }
    }
    
    int itemid2 = current_item_id(itype_chargering);
    
    if(charging>(itemid2>=0 ? itemsbuf[itemid2].misc1 : 64))
    {
        cs2=(BSZ ? (frame&3)+6 : ((frame>>2)&1)+7);
    }
    
    /*if(BSZ || ((isdungeon() && currscr<128) && !get_bit(quest_rules,qr_LINKDUNGEONPOSFIX)))
    {
      wy+=2;
    }*/
    w->x = x+wx;
    w->y = y+wy-(original_playing_field_offset-2-(yofs+slashyofs))-q30_fz();  // (54 but in a 2.55/3.0 extended height view, upstream)
    w->z = (z+zofs);
    w->tile = t;
    w->flip = f;
    w->power = weaponattackpower();
    w->dir = dir;
    q30_weapon_turn(w, true, false);
}

// 2.55/3.0 scripts' drawing just under Link and just over him (upstream SPLAYER_UNDER_PLAYER_DRAW
// and SPLAYER_PLAYER_DRAW, drawn however HeroClass::draw ends). Nothing for 2.53 quests.
struct Q30LinkDrawLayers
{
    BITMAP *dest;

    explicit Q30LinkDrawLayers(BITMAP *d) : dest(d) { q30_draw_script_layer(dest, Q30_SPLAYER_UNDER_PLAYER_DRAW); }
    ~Q30LinkDrawLayers() { q30_draw_script_layer(dest, Q30_SPLAYER_PLAYER_DRAW); }
};

// The tile of the state draw() last gave Link, before any animation frame (for q30_hero_script_look)
static int q30_state_tile = 0;

// 2.55/3.0 quests: upstream's newer hero sprite sets (herotile's ls_drown, ls_lavadrown,
// ls_falling, ls_lifting, ls_liftwalk and ls_revslash), as the quest's hero sprites hold them.
static void q255_herotile(int *tile, int *flip, int *extend, int set, int dir)
{
    const int *s = q255_hero_sprite(set, dir);

    if(s)
    {
        *tile = s[spr_tile];
        *flip = s[spr_flip];
        *extend = s[spr_extend];
    }

    q30_state_tile = *tile;
}

// Drowning: upstream draws the drowning sprites (or the lava ones) where 2.53 draws diving.
static void q255_drowntile(int *tile, int *flip, int *extend, int drownclk, int dir)
{
    if(q30_ss_drown && q30_active() && !q30_lava_drowning())    // upstream's sidedrowning
        q255_herotile(tile, flip, extend, Q255HS_SIDEDROWN, up);
    else if(drownclk > 60 || !q30_active())
        linktile(tile, flip, extend, (drownclk > 60) ? ls_float : ls_dive, dir, zinit.linkanimationstyle);
    else
        q255_herotile(tile, flip, extend, q30_lava_drowning() ? Q255HS_LAVADROWN : Q255HS_DROWN, dir);

    q30_state_tile = *tile;
}

// Walking: carrying a lifted object, upstream draws the lift-walk sprites (unless qr_NO_LIFT_SPRITE).
static void q255_walktile(int *tile, int *flip, int *extend, int dir)
{
    if(q30_ss_draw)     // sideview swimming (upstream's sideswimfreeze and the like)
        q255_herotile(tile, flip, extend, Q255HS_SIDESWIM, dir);
    else if(q30_lifting() && !q30_quest_rule(351))
        q255_herotile(tile, flip, extend, Q255HS_LIFTWALK, dir);
    else
        linktile(tile, flip, extend, ls_walk, dir, zinit.linkanimationstyle);

    q30_state_tile = *tile;
}

// 2.55/3.0 sideview swimming: while Link swims that way, draw() takes his stab, slash, pound,
// charge and item-hold sprites from the sideswim sets (upstream's ls_sideswimstab and the rest).
static void q30_ss_linktile(int *tile, int *flip, int *extend, int state, int dir, int style)
{
    int set = -1, d = dir;

    if(q30_ss_draw)
    {
        switch(state)
        {
        case ls_stab: set = Q255HS_SIDESWIMSTAB; break;
        case ls_slash: set = Q255HS_SIDESWIMSLASH; break;
        case ls_pound: set = Q255HS_SIDESWIMPOUND; break;
        case ls_charge: set = Q255HS_SIDESWIMCHARGE; break;
        case ls_waterhold1: set = Q255HS_SIDESWIMHOLD; d = 0; break;
        case ls_waterhold2: set = Q255HS_SIDESWIMHOLD; d = 1; break;
        default: break;
        }
    }

    if(set >= 0)
        q255_herotile(tile, flip, extend, set, d);
    else
        linktile(tile, flip, extend, state, dir, style);

    q30_state_tile = *tile;
}

// Hero->Kill(): 1 he dies, 2 past the bottles and the last frame (upstream's dying_flags); Hero->NoStepForward
int q30_hero_kill = 0;
bool q30_hero_nostep = false;

// ---- 2.55/3.0: the hit flicker (init data: speed, colour, transparency passes) -------------------
static int q30_flicker_speed = 1, q30_flicker_color = 0, q30_flicker_transp = 0;
static int q30_flicker_now = 0, q30_flicker_passes = 0;     // what q30_flicker_end uses
int q30_own_flicker(enemy *e, bool transp);                 // q30_scripts_live.h: a script's, for an enemy or Link (NULL); -1 none
static BITMAP *q30_flicker_bmp = NULL;

void q30_set_sprite_flicker(int speed, int color, int transp)
{
    q30_flicker_speed = speed;
    q30_flicker_color = color;
    q30_flicker_transp = transp;
}

// the part of the flicker's period a hurt Link (its second half) or enemy (its first) is hidden in
bool q30_flicker_phase(bool hero)
{
    const int fr = q30_flicker_speed;
    return !fr || (frame % (fr * 2) >= fr) == hero;
}

// How a hurt (or invincible) Link or enemy is drawn this frame under qr_HEROFLICKER /
// qr_ENEMIESFLICKER: 0 as ever, 1 not at all, 2 in the flicker colour. 2.53 hides every other
// frame; a newer quest flickers at its flicker speed (upstream's is_hitflickerframe: Link on the
// second half of each period, enemies on the first), to its flicker colour if it has one.
int q30_hit_flicker(bool hero, bool alive, enemy *e)
{
    if(!q30_active())
        return (frame & 1) == (hero ? 1 : 0) ? 1 : 0;

    if(!q30_flicker_phase(hero) || (hero && !q30_hero_can_flicker()))      // (Hero->CanFlicker off: drawn as ever)
        return 0;

    // (its own colour and passes, where a script set them; colour 0 once the sprite is dead: drawn as ever)
    const int own = q30_own_flicker(e, false), passes = q30_own_flicker(e, true);
    q30_flicker_now = !alive ? 0 : own < 0 ? q30_flicker_color : own;
    q30_flicker_passes = passes < 0 ? q30_flicker_transp : passes;

    if(q30_flicker_now)
        return 2;

    return q30_flicker_color ? 0 : 1;
}

// The flicker colour's drawing: the sprite goes onto a cleared bitmap the size of dest, then every
// pixel it covers becomes the colour (or the colour blended into it, transparency passes times
// through trans_table2: upstream's monocolor) on dest.
BITMAP *q30_flicker_begin(BITMAP *dest)
{
    if(!q30_flicker_bmp || q30_flicker_bmp->w != dest->w || q30_flicker_bmp->h != dest->h)
    {
        if(q30_flicker_bmp)
            destroy_bitmap(q30_flicker_bmp);

        q30_flicker_bmp = create_bitmap_ex(8, dest->w, dest->h);
    }

    if(q30_flicker_bmp)
        clear_bitmap(q30_flicker_bmp);

    return q30_flicker_bmp ? q30_flicker_bmp : dest;
}

void q30_flicker_end(BITMAP *dest)
{
    if(!q30_flicker_bmp || q30_flicker_bmp->w != dest->w || q30_flicker_bmp->h != dest->h)
        return;

    const int x0 = dest->clip ? dest->cl : 0, x1 = dest->clip ? dest->cr : dest->w;
    const int y0 = dest->clip ? dest->ct : 0, y1 = dest->clip ? dest->cb : dest->h;

    for(int y = y0; y < y1; ++y)
    {
        const byte *src = (const byte *)q30_flicker_bmp->line[y];
        byte *dst = (byte *)dest->line[y];

        for(int x = x0; x < x1; ++x)
        {
            byte c = src[x];

            if(!c)
                continue;

            if(q30_flicker_passes)
                for(int q = 0; q < q30_flicker_passes; ++q)
                    c = trans_table2.data[c][q30_flicker_now];
            else
                c = (byte)q30_flicker_now;

            dst[x] = c;
        }
    }
}

#define linktile q30_ss_linktile    // (LinkClass::draw only; undone after it)

void LinkClass::draw(BITMAP* dest)
{
    Q30LinkDrawLayers q30_layers(dest);

    q30_ss_draw = q30_is_side_swim();

    const int q30_start[3] = { tile, flip, extend };    // (for q30_hero_script_look)
    q30_state_tile = tile;
/*{
    	char buf[36];
    	//sprintf(buf,"%d %d %d %d %d %d %d",dir, action, attack, attackclk, charging, spins, tapping);
    	textout_shadowed_ex(framebuf,font, buf, 2,72,WHITE,BLACK,-1);
    }*/
    int oxofs, oyofs;
    bool shieldModify = false;
    
    bool invisible=dontdraw || (tmpscr->flags3&fINVISLINK) || q30_switchhook_hide_link();

    if(action==dying)
    {
        if(!invisible)
        {
            cs = q30_hero_cset_base(cs);
            sprite::draw(dest);
        }

        return;
    }

    bool useltm=(get_bit(quest_rules,qr_EXPANDEDLTM) != 0);
    
    oxofs=xofs;
    oyofs=yofs;

    if(!invisible)
        yofs = oyofs-((!BSZ && isdungeon() && currscr<128 && !get_bit(quest_rules,qr_LINKDUNGEONPOSFIX)) ? 2 : 0)-q30_switchhook_rise();

    // Stone of Agony
    bool agony=false;
    int agonyid = current_item_id(itype_agony);
    
    if(invisible)
        goto attack;
        
    if(agonyid>-1)
    {
        int power=itemsbuf[agonyid].power;
        int left=static_cast<int>(x+8-power)&0xF0; // Check top-left pixel of each tile
        int right=(static_cast<int>(x+8+power)&0xF0)+16;
        int top=static_cast<int>(y+(bigHitbox ? 8 : 12)-power)&0xF0;
        int bottom=(static_cast<int>(y+(bigHitbox ? 8 : 12)+power)&0xF0)+16;
        
        for(int x=left; x<right; x+=16)
        {
            for(int y=top; y<bottom; y+=16)
            {
                if(agonyflag(MAPFLAG(x, y)) || agonyflag(MAPCOMBOFLAG(x, y)))
                {
                    agony=true;
                    x=right; // Break out of outer loop
                    break;
                }
            }
        }
    }
    
    cs = q30_hero_cset_base(6);

    if(!get_bit(quest_rules,qr_LINKFLICKER) && (!q30_active() || q30_hero_can_flicker()))
    {
        if(superman)
        {
            cs += (((~frame)>>1)&3);
        }
        else if(hclk&&!q30_invincible(false))
        {
            cs += ((hclk>>1)&3);
        }
    }
    
attack:

    if(attackclk || action==attacking)
    {
        /* Spaghetti code constants!
        * - Link.attack contains a weapon type...
        * - which must be converted to an itype...
        * - which must be converted to an item ID...
        * - which is used to acquire a wpn ID! Aack!
        */
        int itype = (attack==wFire ? itype_candle : attack==wCByrna ? itype_cbyrna : attack==wWand ? itype_wand : attack==wHammer ? itype_hammer : itype_sword);
        int itemid = (directWpn>-1 && itemsbuf[directWpn].family==itype) ? directWpn : current_item_id(itype);
        itemid=vbound(itemid, 0, q30_items_end()-1);
        
        if(attackclk>4||(attack==wSword&&game->get_canslash()))
        {
            if((attack==wSword || attack==wWand || ((attack==wFire || attack==wCByrna) && itemsbuf[itemid].wpn)) && wpnsbuf[itemsbuf[itemid].wpn].tile)
            {
                // Create a sword weapon at the right spot.
                weapon *w=NULL;
                bool found = false;
                
                // Look for pre-existing sword
                for(int i=0; i<Lwpns.Count(); i++)
                {
                    w = (weapon*)Lwpns.spr(i);
                    
                    if(w->id == (attack==wSword ? wSword : wWand))
                    {
                        found = true;
                        break;
                    }
                }
                
                if(!found)  // Create one if sword nonexistant
                {
                    Lwpns.add(new weapon((fix)0,(fix)0,(fix)0,(attack==wSword ? wSword : wWand),0,0,dir,itemid,getUID()));
                    w = (weapon*)Lwpns.spr(Lwpns.Count()-1);
                    
                    positionSword(w,itemid);
                    
                    // Stone of Agony
                    if(agony)
                    {
                        w->y-=!(frame%zc_max(60-itemsbuf[agonyid].misc1,2));
                    }
                }
                
                // These are set by positionSword(), above or in checkstab()
                yofs += slashyofs;
                xofs += slashxofs;
                slashyofs = slashxofs = 0;
            }
        }
        
        // 2.55/3.0 (upstream's FIXED_Z3_ANIMATION): with a Zelda 3 animation style the stab and slash
        // tiles step through their frames with the attack clock, unless qr_BROKEN_Z3_ANIMATION (314,
        // which upstream sets for quests from before compat rule version 15)
        extern dword q255_compat_rule_version;
        const bool fixed_z3 = q30_active() && (zinit.linkanimationstyle==las_zelda3 || zinit.linkanimationstyle==las_zelda3slow)
                              && !q30_quest_rule(314) && q255_compat_rule_version >= 15;

        if(attackclk<7
                || (attack==wSword &&
                    (attackclk<(game->get_canslash()?15:13) || (fixed_z3 && attackclk<(game->get_canslash()?16:12))
                     || (charging>0 && attackclk!=SWORDCHARGEFRAME)))
                || ((attack==wWand || attack==wFire || attack==wCByrna) && attackclk<13)
                || (attack==wHammer && attackclk<=30)
                || (attack==Q30W_BUGNET && attackclk<24))
        {
            if(!invisible)
            {
                linktile(&tile, &flip, &extend, ls_stab, dir, zinit.linkanimationstyle);

                if(fixed_z3)
                {
                    if(attackclk >= 2) tile += (extend==2?2:1);
                    if(attackclk >= 13) tile += (extend==2?2:1);
                }

                // 2.55/3.0 bug net (without qr_OLD_BUG_NET): a slash at one end of the swing and
                // a reverse slash at the other, the way round its flag 2 and the direction say
                if(attack==Q30W_BUGNET && !q30_quest_rule(327) && (attackclk<9 || attackclk>15))
                {
                    const bool rev_first = (dir==right) == ((itemsbuf[itemid].flags & ITEM_FLAG2) != 0);

                    if((attackclk<9) == rev_first)
                        q255_herotile(&tile, &flip, &extend, Q255HS_REVSLASH, dir);
                    else
                        linktile(&tile, &flip, &extend, ls_slash, dir, zinit.linkanimationstyle);
                }
                
                if((game->get_canslash() && (attack==wSword || attack==wWand || attack==wFire || attack==wCByrna)) && itemsbuf[itemid].flags&ITEM_FLAG4 && (attackclk<7 || (fixed_z3 && attackclk<16)))
                {
                    linktile(&tile, &flip, &extend, ls_slash, dir, zinit.linkanimationstyle);

                    if(fixed_z3)
                    {
                        if(attackclk >= 7) tile += (extend==2?2:1);
                        if(attackclk >= 11) tile += (extend==2?2:1);
                        if(attackclk >= 14) tile += (extend==2?2:1);
                    }
                }
                
                if((attack==wHammer) && (attackclk<13))
                {
                    linktile(&tile, &flip, &extend, ls_pound, dir, zinit.linkanimationstyle);
                }
                
                const int q30_step = tile - q30_state_tile;     // (the fixed Z3 swing's frame)
                if(useltm)
                {
                    tile+=item_tile_mod(shieldModify);
                }

                tile+=dmap_tile_mod();
                tile+=q30_bunny_tile_mod();   // 2.55/3.0: Link as a bunny
                q30_hero_script_look(&tile, &flip, &extend, q30_start, q30_state_tile, q30_step);  // 2.55/3.0: Hero->ScriptTile, Animation
                
                // Stone of Agony
                if(agony)
                {
                    yofs-=!(frame%zc_max(60-itemsbuf[agonyid].misc1,3));
                }
                
                const int q30_fl = (get_bit(quest_rules,qr_LINKFLICKER)&&(superman||hclk)) ? q30_hit_flicker(true, game->get_life() > 0) : 0;
                if(q30_fl == 0)
                    masked_draw(dest);
                else if(q30_fl == 2 && !superman)   // (2.55/3.0: the flicker colour)
                {
                    masked_draw(q30_flicker_begin(dest));
                    q30_flicker_end(dest);
                    q30_draw_prompt(dest, int(x+xofs), int(y+yofs)-int(z+zofs));
                }
            }
            
            if(attack!=wHammer)
            {
                xofs=oxofs;
                yofs=oyofs;
                return;
            }
        }
        
        if(attack==wHammer) // To do: possibly abstract this out to a positionHammer routine?
        {
            int wy=1;
            int wx=1;
            int f=0,t,cs2;
            weapon *w=NULL;
            bool found = false;
            
            for(int i=0; i<Lwpns.Count(); i++)
            {
                w = (weapon*)Lwpns.spr(i);
                
                if(w->id == wHammer)
                {
                    found = true;
                    break;
                }
            }
            
            if(!found)
            {
                Lwpns.add(new weapon((fix)0,(fix)0,(fix)0,wHammer,0,0,dir,itemid,getUID()));
                w = (weapon*)Lwpns.spr(Lwpns.Count()-1);
                found = true;
            }
            
            t = w->o_tile;
            cs2 = w->o_cset;
            
            switch(dir)
            {
            case up:
                wx=-1;
                wy=-15;
                
                if(attackclk>=13)
                {
                    wx-=1;
                    wy+=1;
                    ++t;
                }
                
                if(attackclk>=15)
                {
                    ++t;
                }
                
                break;
                
            case down:
                wx=3;
                wy=-14;
                t+=3;
                
                if(attackclk>=13)
                {
                    wy+=16;
                    ++t;
                }
                
                if(attackclk>=15)
                {
                    wx-=1;
                    wy+=12;
                    ++t;
                }
                
                break;
                
            case left:
                wx=0;
                wy=-14;
                t+=6;
                f=1;
                
                if(attackclk>=13)
                {
                    wx-=7;
                    wy+=8;
                    ++t;
                }
                
                if(attackclk>=15)
                {
                    wx-=8;
                    wy+=8;
                    ++t;
                }
                
                break;
                
            case right:
                wx=0;
                wy=-14;
                t+=6;
                
                if(attackclk>=13)
                {
                    wx+=7;
                    wy+=8;
                    ++t;
                }
                
                if(attackclk>=15)
                {
                    wx+=8;
                    wy+=8;
                    ++t;
                }
                
                break;
            }

            if(q30_ss_draw && attackclk<15)     // sideview swimming: upstream's hammeroffsets
                wy += (int)q255_hero_hammer_swim_offset(dir);
            
            if(BSZ || ((isdungeon() && currscr<128) && !get_bit(quest_rules,qr_LINKDUNGEONPOSFIX)))
            {
                wy+=2;
            }
            
            // Stone of Agony
            if(agony)
            {
                wy-=!(frame%zc_max(60-itemsbuf[agonyid].misc1,3));
            }
            
            w->x = x+wx;
            w->y = y+wy-(original_playing_field_offset-2-yofs)-q30_fz();   // (54 but in an extended height view)
            w->z = (z+zofs);
            w->tile = t;
            w->flip = f;
            w->hxsz=20;
            w->hysz=20;
            
            if(dir>down)
            {
                w->hysz-=6;
            }
            else
            {
                w->hxsz-=6;
                w->hyofs=4;
            }
            
            w->power = weaponattackpower();
            
            if(attackclk==15 && q30_hz()==0 && (sideviewhammerpound() || !isSideview()))
            {
                sfx(((iswater(MAPCOMBO(x+wx+8,y+wy)) || COMBOTYPE(x+wx+8,y+wy)==cSHALLOWWATER) && get_bit(quest_rules,qr_MORESOUNDS)) ? WAV_ZN1SPLASH : itemsbuf[itemid].usesound,pan(int(x)));
            }
            
            xofs=oxofs;
            yofs=oyofs;
            return;
        }
    }
    else if(!charging && !spins)  // remove the sword
    {
        for(int i=0; i<Lwpns.Count(); i++)
        {
            weapon *w = (weapon*)Lwpns.spr(i);
            
            if(w->id == wSword || w->id == wHammer || w->id==wWand)
                w->dead=1;
        }
    }
    
    if(invisible)
    {
        xofs=oxofs;
        yofs=oyofs;
        return;
    }
    
    if(action != casting)
    {
        // Keep this consistent with checkspecial2, line 7800-ish...
        bool inwater = iswater(MAPCOMBO(x+4,y+9))  && iswater(MAPCOMBO(x+4,y+15)) &&  iswater(MAPCOMBO(x+11,y+9)) && iswater(MAPCOMBO(x+11,y+15));
        
        if(q30_active())    // 2.55/3.0: upstream's iswaterex_z3 at y+9 and y+14 (water on layers 1 and 2, bridges, ...)
        {
            const int wx = int(x), wy = int(y);
            q30_water_nohero = true;
            inwater = q30_ss_water(wx+4,wy+9) && q30_ss_water(wx+4,wy+14) && q30_ss_water(wx+11,wy+9) && q30_ss_water(wx+11,wy+14);
            q30_water_nohero = false;
        }

        int jumping2 = int(jumping*(q30_hero_gravity(double(fall))/16.0));

        // 2.55/3.0, qr_BETTER_PLAYER_JUMP_ANIM: the jump's three frames go round for as long as
        // he is in the air, six ticks each
        if(q30_active() && q30_quest_rule(464))
            jumping2 = jumping ? ((jumping/6)%3)*8+1 : 0;
        
        //if (jumping!=0) al_trace("%d %d %f %d\n",jumping,q30_link_gravity(),q30_link_gravity()/16.0,jumping2);
        int q30_liftclk = 0, q30_tliftclk = 0;

        // 2.55/3.0: a pit's fall (played here as a drowning, 70 frames as upstream's) and the
        // lift animation, as every style of upstream's hero drawing has them
        if(q30_ss_draw && (action==swimming || action==swimhit))
        {
            // sideview swimming (upstream's sideswimming and sideswimhit), each style's own steps
            q255_herotile(&tile, &flip, &extend, Q255HS_SIDESWIM, dir);

            if(zinit.linkanimationstyle != las_original)
                tile += anim_3_4(lstep,7)*(extend==2?2:1);
            else if(lstep>=6)
            {
                if(dir==up)
                    ++flip;
                else
                    extend==2?tile+=2:++tile;
            }
        }
        else if(q30_pit_falling() || q30_dead_fall)
        {
            // (upstream draws the falling sprite while its fallclk runs, whatever the action)
            const int fclk = q30_pit_falling() ? (int)drownclk : q30_dead_fall;
            q255_herotile(&tile, &flip, &extend, Q255HS_FALLING, dir);
            tile += (zc_max(0, 70 - fclk) / 10) * (extend == 2 ? 2 : 1);
        }
        else if(!q30_quest_rule(351) && q30_lift_anim(&q30_liftclk, &q30_tliftclk)
                && !((q30_hz() > 0 || isSideview()) && jumping2 > 0 && jumping2 < 24 && game->get_life() > 0))
        {
            q255_herotile(&tile, &flip, &extend, Q255HS_LIFTING, dir);
            const int frames = q255_hero_lift_frames(dir);
            const int speed = zc_max(1, q30_tliftclk / frames);
            const int curframe = q30_tliftclk ? (q30_tliftclk - q30_liftclk) / speed : frames - 1;

            if(curframe >= 0 && curframe < frames)
                tile += curframe * (extend == 2 ? 2 : 1);
        }
        else switch(zinit.linkanimationstyle)
        {
        case las_original:                                               //normal
            if(action==drowning)
            {
                if(inwater || q30_lava_drowning() || q30_ss_drown)
                {
                    q255_drowntile(&tile, &flip, &extend, drownclk, dir);
                    tile+=((frame>>3) & 1)*(extend==2?2:1);
                }
                else
                {
                    xofs=oxofs;
                    yofs=oyofs;
                    return;
                }
            }
            else if(action==swimming || action==swimhit || hopclk==0xFF)
            {
		    if ( (emulation_patches[emuCOPYSWIMSPRITES] || q30_quest_rule(278)) ) 
		    {
			linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		    }
		    else
			linktile(&tile, &flip, &extend, is_moving()?ls_swim:ls_float, dir, zinit.linkanimationstyle);
                
                if(lstep>=6)
                {
                    if(dir==up)
                    {
                        ++flip;
                    }
                    else
                    {
                        extend==2?tile+=2:++tile;
                    }
                }
                
                if(diveclk>30)
                {
		    if ( (emulation_patches[emuCOPYSWIMSPRITES] || q30_quest_rule(278)) ) 
		    {
			linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		    }
		    else
		    {
			linktile(&tile, &flip, &extend, ls_dive, dir, zinit.linkanimationstyle);
		    }
                    tile+=((frame>>3) & 1)*(extend==2?2:1);
                }
            }
            else if(charging > 0 && attack != wHammer)
            {
                linktile(&tile, &flip, &extend, ls_charge, dir, zinit.linkanimationstyle);
                
                if(lstep>=6)
                {
                    if(dir==up)
                    {
                        ++flip;
                    }
                    else
                    {
                        extend==2?tile+=2:++tile;
                    }
                }
            }
            else if((q30_hz()>0 || isSideview()) && jumping2>0 && jumping2<24 && game->get_life()>0 && action!=rafting)
            {
                linktile(&tile, &flip, &extend, ls_jump, dir, zinit.linkanimationstyle);
                tile+=((int)jumping2/8)*(extend==2?2:1);
            }
            else
            {
                q255_walktile(&tile, &flip, &extend, dir);
                
                if(dir>up)
                {
                    useltm=true;
                    shieldModify=true;
                }
                
                if(lstep>=6)
                {
                    if(dir==up)
                    {
                        ++flip;
                    }
                    else
                    {
                        extend==2?tile+=2:++tile;
                    }
                }
            }
            
            break;
            
        case las_bszelda:                                               //BS
            if(action==drowning)
            {
                if(inwater || q30_lava_drowning() || q30_ss_drown)
                { //Not sure if drowning should use the walking sprites in 1.90, BS ANim, too. -Z (22-Jan-2019)
		    //if ( emulation_patches[emuCOPYSWIMSPRITES] ) 
		    //{
		//	linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		  //  }
		    //else
		    //{
			q255_drowntile(&tile, &flip, &extend, drownclk, dir);
                    //}
		    tile += anim_3_4(lstep,7)*(extend==2?2:1);
                }
                else
                {
                    xofs=oxofs;
                    yofs=oyofs;
                    return;
                }
            }
            else if(action==swimming || action==swimhit || hopclk==0xFF)
            {
		    if ( (emulation_patches[emuCOPYSWIMSPRITES] || q30_quest_rule(278)) ) 
		    {
			linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		    }
		    else
		    {
			linktile(&tile, &flip, &extend, is_moving()?ls_swim:ls_float, dir, zinit.linkanimationstyle);
		    }
		    tile += anim_3_4(lstep,7)*(extend==2?2:1);
                
                if(diveclk>30)
                {
		    if ( (emulation_patches[emuCOPYSWIMSPRITES] || q30_quest_rule(278)) ) 
		    {
			linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		    }
		    else
		    {
			linktile(&tile, &flip, &extend, ls_dive, dir, zinit.linkanimationstyle);
		    }
                    tile += anim_3_4(lstep,7)*(extend==2?2:1);
                }
            }
            else if(charging > 0 && attack != wHammer)
            {
                linktile(&tile, &flip, &extend, ls_charge, dir, zinit.linkanimationstyle);
                tile += anim_3_4(lstep,7)*(extend==2?2:1);
            }
            else if((q30_hz()>0 || isSideview()) && jumping2>0 && jumping2<24 && game->get_life()>0)
            {
                linktile(&tile, &flip, &extend, ls_jump, dir, zinit.linkanimationstyle);
                tile+=((int)jumping2/8)*(extend==2?2:1);
            }
            else
            {
                q255_walktile(&tile, &flip, &extend, dir);
                
                if(dir>up)
                {
                    useltm=true;
                    shieldModify=true;
                }
                
                /*
                else if (dir==up)
                {
                useltm=true;
                }
                */
                tile += anim_3_4(lstep,7)*(extend==2?2:1);
            }
            
            break;
            
        case las_zelda3slow:                                           //8-frame Zelda 3 (slow)
        case las_zelda3:                                               //8-frame Zelda 3
            if(action == drowning)
            {
                if(inwater || q30_lava_drowning() || q30_ss_drown)
                {
                    q255_drowntile(&tile, &flip, &extend, drownclk, dir);
                    tile += anim_3_4(lstep,7)*(extend==2?2:1);
                }
                else
                {
                    xofs=oxofs;
                    yofs=oyofs;
                    return;
                }
            }
            else if(action == swimming || action==swimhit || hopclk==0xFF)
            {
		    if ( (emulation_patches[emuCOPYSWIMSPRITES] || q30_quest_rule(278)) ) 
		    {
			linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		    }
		    else
		    {
			linktile(&tile, &flip, &extend, is_moving()?ls_swim:ls_float, dir, zinit.linkanimationstyle);
		    }
		    tile += anim_3_4(lstep,7)*(extend==2?2:1);
                
                if(diveclk>30)
                {
		    if ( (emulation_patches[emuCOPYSWIMSPRITES] || q30_quest_rule(278)) ) 
		    {
			linktile(&tile, &flip, &extend, ls_walk, dir, zinit.linkanimationstyle);
		    }
		    else
		    {
			linktile(&tile, &flip, &extend, ls_dive, dir, zinit.linkanimationstyle);
		    }
                    tile += anim_3_4(lstep,7)*(extend==2?2:1);
                }
            }
            else if(charging > 0 && attack != wHammer)
            {
                linktile(&tile, &flip, &extend, ls_charge, dir, zinit.linkanimationstyle);
                tile+=(extend==2?2:1);
//          int l=link_count/link_animation_speed;
                int l=(link_count/link_animation_speed)&15;
                //int l=((p[lt_clock]/link_animation_speed)&15);
                l-=((l>3)?1:0)+((l>12)?1:0);
                tile+=(l/2)*(extend==2?2:1);
            }
            else if((q30_hz()>0 || isSideview()) && jumping2>0 && jumping2<24 && game->get_life()>0)
            {
                linktile(&tile, &flip, &extend, ls_jump, dir, zinit.linkanimationstyle);
                tile+=((int)jumping2/8)*(extend==2?2:1);
            }
            else
            {
                q255_walktile(&tile, &flip, &extend, dir);
                
                if(action == walking || action == climbcoverbottom || action == climbcovertop)
                {
                    tile += (extend == 2 ? 2 : 1);
                }
                
                if(dir>up)
                {
                    useltm=true;
                    shieldModify=true;
                }
                
                if(action == walking || action == hopping || action == climbcoverbottom || action == climbcovertop)
                {
                    //tile+=(extend==2?2:1);
                    //tile+=(((active_count>>2)%8)*(extend==2?2:1));
                    int l = link_count / link_animation_speed;
                    l -= ((l > 3) ? 1 : 0) + ((l > 12) ? 1 : 0);
                    tile += (l / 2) * (extend == 2 ? 2 : 1);
                }
            }
            
            break;
            
        default:
            break;
        }
    }
    
    yofs = oyofs-((!BSZ && isdungeon() && currscr<128 && !get_bit(quest_rules,qr_LINKDUNGEONPOSFIX)) ? 2 : 0);
    
    if(action==won)
    {
        yofs=playing_field_offset - 2;
    }
    
    if(action==landhold1 || action==landhold2)
    {
        useltm=(get_bit(quest_rules,qr_EXPANDEDLTM) != 0);
        yofs = oyofs-((!BSZ && isdungeon() && currscr<128 && !get_bit(quest_rules,qr_LINKDUNGEONPOSFIX)) ? 2 : 0);
        linktile(&tile, &flip, &extend, (action==landhold1)?ls_landhold1:ls_landhold2, dir, zinit.linkanimationstyle);
    }
    else if(action==waterhold1 || action==waterhold2)
    {
        useltm=(get_bit(quest_rules,qr_EXPANDEDLTM) != 0);
        linktile(&tile, &flip, &extend, (action==waterhold1)?ls_waterhold1:ls_waterhold2, dir, zinit.linkanimationstyle);
    }
    
    if(action!=casting)
    {
        if(useltm)
        {
            tile+=item_tile_mod(shieldModify);
        }
    }

    tile+=dmap_tile_mod();
    tile+=q30_bunny_tile_mod();   // 2.55/3.0: Link as a bunny
    q30_hero_script_look(&tile, &flip, &extend, q30_start, q30_state_tile, 0);  // 2.55/3.0: Hero->ScriptTile, Animation

    // Stone of Agony
    if(agony)
    {
        yofs-=!(frame%zc_max(60-itemsbuf[agonyid].misc1,3));
    }
    
    const int q30_fl = (get_bit(quest_rules,qr_LINKFLICKER)&&(superman||hclk)) ? q30_hit_flicker(true, game->get_life() > 0) : 0;
    if(q30_fl == 0)
        masked_draw(dest);
    else if(q30_fl == 2 && !superman)   // (2.55/3.0: the flicker colour)
    {
        masked_draw(q30_flicker_begin(dest));
        q30_flicker_end(dest);
        q30_draw_prompt(dest, int(x+xofs), int(y+yofs)-int(z+zofs));
    }
    
    //draw held items after Link so they don't go behind his head
    if(action==landhold1 || action==landhold2)
    {
        if(holditem > -1)
        {
            if(get_bit(quest_rules,qr_HOLDITEMANIMATION))
            {
                putitem2(dest,x-((action==landhold1)?4:0),y+yofs-16-(get_bit(quest_rules, qr_NOITEMOFFSET))-q30_fz_px(),holditem,lens_hint_item[holditem][0], lens_hint_item[holditem][1], 0);
            }
            else
            {
                putitem(dest,x-((action==landhold1)?4:0),y+yofs-16-(get_bit(quest_rules, qr_NOITEMOFFSET))-q30_fz_px(),holditem);
            }
        }
    }
    else if(action==waterhold1 || action==waterhold2)
    {
        if(holditem > -1)
        {
            if(get_bit(quest_rules,qr_HOLDITEMANIMATION))
            {
                putitem2(dest,x-((action==waterhold1)?4:0),y+yofs-(q30_ss_draw?16:12)-(get_bit(quest_rules, qr_NOITEMOFFSET)),holditem,lens_hint_item[holditem][0], lens_hint_item[holditem][1], 0);
            }
            else
            {
                putitem(dest,x-((action==waterhold1)?4:0),y+yofs-(q30_ss_draw?16:12)-(get_bit(quest_rules, qr_NOITEMOFFSET)),holditem);
            }
        }
    }
    
    if(fairyclk==0||(get_bit(quest_rules,qr_NOHEARTRING)))
    {
        xofs=oxofs;
        yofs=oyofs;
        return;
    }
    
    double a2 = fairyclk*2*PI/80 + (PI/2);
    double a2d = fairyclk*4.5 + 90;     // 2.55/3.0: upstream's angle, in degrees
    int hearts=0;
    //  int htile = QHeader.dat_flags[ZQ_TILES] ? 2 : 0;
    int htile = 2;
    
    do
    {
        int nx=125;
        
        if(get_bit(quest_rules,qr_HEARTRINGFIX))
        {
            nx=x;
        }
        
        int ny=88;
        
        if(get_bit(quest_rules,qr_HEARTRINGFIX))
        {
            ny=y;
        }
        
        double tx, ty;

        if(zc_rng_upstream)
        {
            // 2.55/3.0: upstream's CosD/SinD take whole degrees (an int16) through its deterministic trig
            tx = int(zc_cos(int16_t(a2d)*PI/180)*53 + nx);
            ty = int(-zc_sin(int16_t(a2d)*PI/180)*53 + ny+playing_field_offset);
        }
        else
        {
            tx = cos(a2)*53  +nx;
            ty = -sin(a2)*53 +ny+playing_field_offset;
        }

        overtile8(dest,htile,int(tx),int(ty),1,0);
        a2-=PI/4;
        a2d-=45;
        ++hearts;
    }
    while((zc_rng_upstream ? a2d>90 : a2>PI/2) && hearts<8);
    
    xofs=oxofs;
    yofs=oyofs;
}

#undef linktile

void LinkClass::masked_draw(BITMAP* dest)
{
    if(isdungeon() && currscr<128 && (x<16 || x>224 || y<18 || y>146) && !get_bit(quest_rules,qr_FREEFORM))
    {
        // clip under doorways
        BITMAP *sub=create_sub_bitmap(dest,16,playing_field_offset+16,224,144);
        
        if(sub!=NULL)
        {
            yofs -= (playing_field_offset+16);
            xofs -= 16;
            sprite::draw(sub);

            if(dest != q30_flicker_bmp)     // (2.55/3.0: the button prompt over Link, as upstream)
                q30_draw_prompt(sub, int(x+xofs), int(y+yofs)-int(z+zofs));

            xofs=0;
            yofs += (playing_field_offset+16);
            destroy_bitmap(sub);
        }
    }
    else
    {
        sprite::draw(dest);

        if(dest != q30_flicker_bmp)
            q30_draw_prompt(dest, int(x+xofs), int(y+yofs)-int(z+zofs));
    }
    
    return;
}
