//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  guys_spawn.cpp
//
//  How enemies come into a room: adding, loading, placing and counting them.
//  (part of guys.cpp until X.18)
//
//--------------------------------------------------------

#include "guys_local.h"

namespace
{
    int trapConstantHorizontalID;
    int trapConstantVerticalID;
    int trapLOSHorizontalID;
    int trapLOSVerticalID;
    int trapLOS4WayID;
    
    int cornerTrapID;
    int centerTrapID;
    
    int rockID;
    int zoraID;
    int statueID;
}

void identifyCFEnemies()
{
    trapConstantHorizontalID=-1;
    trapConstantVerticalID=-1;
    trapLOSHorizontalID=-1;
    trapLOSVerticalID=-1;
    trapLOS4WayID=-1;
    cornerTrapID=-1;
    centerTrapID=-1;
    rockID=-1;
    zoraID=-1;
    statueID=-1;
    
    for(int i=0; i<eMAXGUYS; i++)
    {
        if((guysbuf[i].flags2&cmbflag_trph) && trapLOSHorizontalID==-1)
            trapLOSHorizontalID=i;
        if((guysbuf[i].flags2&cmbflag_trpv) && trapLOSVerticalID==-1)
            trapLOSVerticalID=i;
        if((guysbuf[i].flags2&cmbflag_trp4) && trapLOS4WayID==-1)
            trapLOS4WayID=i;
        if((guysbuf[i].flags2&cmbflag_trplr) && trapConstantHorizontalID==-1)
            trapConstantHorizontalID=i;
        if((guysbuf[i].flags2&cmbflag_trpud) && trapConstantVerticalID==-1)
            trapConstantVerticalID=i;
        
        if((guysbuf[i].flags2&eneflag_trap) && cornerTrapID==-1)
            cornerTrapID=i;
        if((guysbuf[i].flags2&eneflag_trp2) && centerTrapID==-1)
            centerTrapID=i;
        
        if((guysbuf[i].flags2&eneflag_rock) && rockID==-1)
            rockID=i;
        if((guysbuf[i].flags2&eneflag_zora) && zoraID==-1)
            zoraID=i;
        
        if((guysbuf[i].flags2 & eneflag_fire) && statueID==-1)
            statueID=i;
    }
}

// (a 3.0 scrolling region: the screen of the enemy that summons, when it isn't the current one)
static mapscr *q30_layer_scr = NULL;

struct Q30LayerScr
{
    Q30LayerScr(long uid) { int ox, oy; q30_layer_scr = q30_region_sprite_home(uid, &ox, &oy); }
    ~Q30LayerScr() { q30_layer_scr = NULL; }
};

int random_layer_enemy()
{
    mapscr *tmpscr = q30_layer_scr ? q30_layer_scr : ::tmpscr;
    int cnt=count_layer_enemies();
    
    if(cnt==0)
    {
        return eNONE;
    }
    
    int ret=zc_game_rand()%cnt;
    cnt=0;
    
    for(int i=0; i<6; ++i)
    {
        if(tmpscr->layermap[i]!=0)
        {
            mapscr *layerscreen=&TheMaps[(tmpscr->layermap[i]-1)*MAPSCRS]+tmpscr->layerscreen[i];
            
            for(int j=0; j<10; ++j)
            {
                if(layerscreen->enemy[j]!=0)
                {
                    if(cnt==ret)
                    {
                        return layerscreen->enemy[j];
                    }
                    
                    ++cnt;
                }
            }
        }
    }
    
    return eNONE;
}

int count_layer_enemies()
{
    mapscr *tmpscr = q30_layer_scr ? q30_layer_scr : ::tmpscr;
    int cnt=0;
    
    for(int i=0; i<6; ++i)
    {
        if(tmpscr->layermap[i]!=0)
        {
            mapscr *layerscreen=&TheMaps[(tmpscr->layermap[i]-1)*MAPSCRS]+tmpscr->layerscreen[i];
            
            for(int j=0; j<10; ++j)
            {
                if(layerscreen->enemy[j]!=0)
                {
                    ++cnt;
                }
            }
        }
    }
    
    return cnt;
}

// 2.55/3.0: an enemy's living minions, those it summoned itself (upstream's summoner_children)
static int q30_minion_count(enemy *e)
{
    const long uid = e->getUID();
    int n = 0;

    for(int i = 0; i < guys.Count(); ++i)
        if(((enemy*)guys.spr(i))->q30_summoner == uid)
            ++n;

    return n;
}

// the "Kill Summoned Enemies" flag, as the summoner is gone for good (upstream's ondeath_cleanup)
void q30_kill_minions(enemy *e)
{
    if(!q30_active() || !(e->flags2 & Q30_GUY2_KILL_MINIONS))
        return;

    const long uid = e->getUID();

    for(int i = 0; i < guys.Count(); ++i)
        if(((enemy*)guys.spr(i))->q30_summoner == uid)
            ((enemy*)guys.spr(i))->hp = -1000;
}

// Upstream's enemy::summon_enemy: count enemies (1 to count when random_count) where the summoner is,
// not counted for the screen's enemies and belonging to the summoner's screen. The limit is for the
// summoner's own minions, or under qr_OLD_SUMMONER_COUNTS (598) for all the enemies of that kind,
// looked at only before the first. The number made.
int q30_summon_enemy(enemy *e, int id, int count, int limit, bool random_count)
{
    if(count <= 0)
        return 0;

    const bool old_counts = q30_version_rule(598);
    int existing = 0, ret = 0;

    if(old_counts)
    {
        for(int i = 0; i < guys.Count(); ++i)
            if(((enemy*)guys.spr(i))->id == id)
                ++existing;
    }
    else
        existing = q30_minion_count(e);

    if(limit > 0 && existing >= limit)
        return 0;

    const int n = random_count ? (zc_game_rand() % count) + 1 : count;
    const int home = q30_region_sprite_screen(e->getUID());

    for(int i = 0; i < n; ++i)
    {
        if(addenemy(int(e->x), int(e->y), id, -10))
        {
            enemy *m = (enemy*)guys.spr(guys.Count()-1);
            m->count_enemy = false;
            m->q30_summoner = e->getUID();

            if(home >= 0)
                q30_region_sprite_set_screen(m->getUID(), home);

            ++existing;
            ++ret;
        }

        if(!old_counts && existing >= limit)
            break;
    }

    return ret;
}

// the enemy editor's "Use FakeZ instead of Real Z" (upstream's move_use_fake_z): its flying and jumping
bool q30_uses_fakez(enemy *e)
{
    return q30_active() && (q30_npc_moveflags(e) & 0x400);
}

// Upstream's enemy::summon_layered_enemies, the same with enemies from the layers of the summoner's
// own screen, about the screen (the old rule counts every enemy)
int q30_summon_layered_enemies(enemy *e, int count, int limit, bool random_count)
{
    if(count <= 0)
        return 0;

    Q30LayerScr own_screen(e->getUID());

    if(count_layer_enemies() == 0)
        return 0;

    const bool old_counts = q30_version_rule(598);
    int existing = old_counts ? guys.Count() : q30_minion_count(e), ret = 0;

    if(limit > 0 && existing >= limit)
        return 0;

    const int n = random_count ? (zc_game_rand() % count) + 1 : count;

    for(int i = 0; i < n; ++i)
    {
        int id2 = vbound(random_layer_enemy(), eSTART, eMAXGUYS-1);

        for(int k = 0; k < 20; ++k)
        {
            // (a 3.0 scrolling region: upstream places them on its top-left screen)
            int x2 = 16*((zc_game_rand()%12)+2) - q30_region_offset_x();
            int y2 = 16*((zc_game_rand()%7)+2) - q30_region_offset_y();

            if((!e->m_walkflag(x2,y2,0)) && ((abs(x2-Link.getX())>=32) || (abs(y2-Link.getY())>=32)))
            {
                if(addenemy(x2,y2,get_bit(quest_rules,qr_ENEMIESZAXIS) ? 64 : 0,id2,-10))
                {
                    enemy *m = (enemy*)guys.spr(guys.Count()-1);
                    m->count_enemy = false;
                    m->q30_summoner = e->getUID();

                    if(get_bit(quest_rules,qr_ENEMIESZAXIS) && q30_uses_fakez(m))
                    {
                        m->fakez = 640000;
                        m->z = 0;
                    }

                    ++existing;
                    ++ret;
                }
                break;
            }
        }

        if(!old_counts && existing >= limit)
            break;
    }

    return ret;
}


/**********************************/
/**********  Misc Code  ***********/
/**********************************/

void addEwpn(int x,int y,int z,int id,int type,int power,int dir, int parentid, int fakez)
{
    if(id>wEnemyWeapons || (id >= wScript1 && id <= wScript10))
        Ewpns.add(new weapon((fix)x,(fix)y,(fix)z,id,type,power,dir, -1, parentid));

    if(fakez > 0 && Ewpns.Count() > 0)
        Ewpns.spr(Ewpns.Count()-1)->fakez = long(fakez) * 10000;
}

int hit_enemy(int index, int wpnId,int power,int wpnx,int wpny,int dir, int enemyHitWeapon)
{
    // Kludge
    weapon *w = new weapon((fix)wpnx,(fix)wpny,(fix)0,wpnId,0,power,dir,enemyHitWeapon,-1,false);
    int ret= ((enemy*)guys.spr(index))->takehit(w);
    delete w;
    return ret;
}

void enemy_scored(int index)
{
    ((enemy*)guys.spr(index))->scored=true;
}

void addguy(int x,int y,int id,int clk,bool mainguy)
{
    guy *g = new guy((fix)x,(fix)(y+(isdungeon()?1:0)),id,get_bit(quest_rules,qr_NOGUYPOOF)?0:clk,mainguy);
    guys.add(g);
}

void additem(int x,int y,int id,int pickup)
{
    item *i = new item(fix(x), fix(y - get_bit(quest_rules, qr_NOITEMOFFSET)), fix(0), id, pickup, 0);
    items.add(i);
}

void additem(int x,int y,int id,int pickup,int clk)
{
    item *i = new item((fix)x,(fix)y-(get_bit(quest_rules, qr_NOITEMOFFSET)),(fix)0,id,pickup,clk);
    items.add(i);
}

void kill_em_all()
{
    for(int i=0; i<guys.Count(); i++)
    {
        enemy *e = ((enemy*)guys.spr(i));
        
        if(e->flags&(1<<3) && !(e->family == eeGHINI && e->dmisc1 == 1)) continue;
        
        e->kickbucket();
    }
}

bool q30_can_kill_em_all()
{
    for(int i=0; i<guys.Count(); i++)
    {
        enemy *e = ((enemy*)guys.spr(i));

        if((e->flags&(1<<3)) && !(e->family == eeGHINI && e->dmisc1 == 1)) continue;

        if(!e->superman)
            return true;
    }

    return false;
}

// For Link's hit detection. Don't count them if they are stunned or are guys.
int GuyHit(int tx,int ty,int tz,int txsz,int tysz,int tzsz)
{
    for(int i=0; i<guys.Count(); i++)
    {
        if(guys.spr(i)->hit(tx,ty,tz,txsz,tysz,tzsz))
        {
	    if(((enemy*)guys.spr(i))->stunclk==0 && ((enemy*)guys.spr(i))->q30_frozenclock==0     // (2.55/3.0: nor frozen)
                    && (!get_bit(quest_rules, qr_SAFEENEMYFADE) || ((enemy*)guys.spr(i))->fading != fade_flicker)
                    &&(((enemy*)guys.spr(i))->d->family != eeGUY || ((enemy*)guys.spr(i))->dmisc1)
                    && !(q30_active() && (((enemy*)guys.spr(i))->flags & Q30_GUY_NO_CONTACT)))     // (2.55/3.0: "No Contact Damage")
            {
                return i;
            }
        }
    }
    
    return -1;
}

// For Link's hit detection. Count them if they are dying. //This needs a quest rule, or enemy flag, Dying Enemy Doesn't  Hurt Link
int GuyHit(int index,int tx,int ty,int tz,int txsz,int tysz,int tzsz)
{
    enemy *e = (enemy*)guys.spr(index);
    
    if(e->hp > 0)
        return -1;
        
    bool d = e->dying;
    int hc = e->hclk;
    e->dying = false;
    e->hclk = 0;
    bool hit = e->hit(tx,ty,tz,txsz,tysz,tzsz);
    e->dying = d;
    e->hclk = hc;
    
    return hit ? index : -1;
}

bool hasMainGuy()
{
    for(int i=0; i<guys.Count(); i++)
    {
        if(((enemy*)guys.spr(i))->mainguy)
        {
            // (a 3.0 scrolling region: another screen's enemies don't keep this one's room shut)
            const int scr = q30_region_sprite_screen(guys.spr(i)->getUID());

            if(scr >= 0 && scr != currscr)
                continue;

            return true;
        }
    }
    
    return false;
}

void EatLink(int index)
{
    ((eStalfos*)guys.spr(index))->eatlink();
}

void GrabLink(int index)
{
    ((eWallM*)guys.spr(index))->grablink();
}

bool CarryLink()
{
    for(int i=0; i<guys.Count(); i++)
    {
        if(((guy*)(guys.spr(i)))->family==eeWALLM)
        {
            if(((eWallM*)guys.spr(i))->haslink)
            {
                Link.x=guys.spr(i)->x;
                Link.y=guys.spr(i)->y;
                return ((eWallM*)guys.spr(i))->misc > 0;
            }
        }
        
        // Like Likes currently can't carry Link.
        /*
        if(((guy*)(guys.spr(i)))->family==eeLIKE)
        {
          if(((eLikeLike*)guys.spr(i))->haslink)
          {
            Link.x=guys.spr(i)->x;
            Link.y=guys.spr(i)->y;
            return (true);
          }
        }*/
    }
    
    return false;
}

// Move item with guy
void movefairy(fix &x,fix &y,int misc)
{
    int i = guys.idFirst(eITEMFAIRY+0x1000*misc);
    
    if(i!=-1)
    {
        x = guys.spr(i)->x;
        y = guys.spr(i)->y;
    }
}

// Move guy with item (used by FFC scripts and hookshot-dragged fairies)
void movefairy2(fix x,fix y,int misc)
{
    int i = guys.idFirst(eITEMFAIRY+0x1000*misc);
    
    if(i!=-1)
    {
        guys.spr(i)->x = x;
        guys.spr(i)->y = y;
    }
}

void killfairy(int misc)
{
    int i = guys.idFirst(eITEMFAIRY+0x1000*misc);
    guys.del(i);
}

int addenemy(int x,int y,int id,int clk)
{
    return addenemy(x,y,0,id,clk);
}

// Returns number of enemies/segments created
int addenemy(int x,int y,int z,int id,int clk)
{
    if(id <= 0) return 0;
    
    int ret = 0;
    sprite *e=NULL;
    
    switch(guysbuf[id&0xFFF].family)
    {
        //Fixme: possible enemy memory leak. (minor)
    case eeWALK:
        e = new eStalfos((fix)x,(fix)y,id,clk);
        break;
        
    case eeLEV:
        e = new eLeever((fix)x,(fix)y,id,clk);
        break;
        
    case eeTEK:
        e = new eTektite((fix)x,(fix)y,id,clk);
        break;
        
    case eePEAHAT:
        e = new ePeahat((fix)x,(fix)y,id,clk);
        break;
        
    case eeZORA:
        e = new eZora((fix)x,(fix)y,id,clk);
        break;
        
    case eeGHINI:
        e = new eGhini((fix)x,(fix)y,id,clk);
        break;
        
    case eeKEESE:
        e = new eKeese((fix)x,(fix)y,id,clk);
        break;
        
    case eeWIZZ:
        e = new eWizzrobe((fix)x,(fix)y,id,clk);
        break;
        
    case eePROJECTILE:
        e = new eProjectile((fix)x,(fix)y,id,clk);
        break;
        
    case eeWALLM:
        e = new eWallM((fix)x,(fix)y,id,clk);
        break;
        
    case eeAQUA:
        e = new eAquamentus((fix)x,(fix)y,id,clk);
        break;
        
    case eeMOLD:
        e = new eMoldorm((fix)x,(fix)y,id,zc_max(1,zc_min(254,guysbuf[id&0xFFF].misc1)));
        break;
        
    case eeMANHAN:
        e = new eManhandla((fix)x,(fix)y,id,clk);
        break;
        
    case eeGLEEOK:
        e = new eGleeok((fix)x,(fix)y,id,zc_max(1,zc_min(254,guysbuf[id&0xFFF].misc1)));
        break;
        
    case eeGHOMA:
        e = new eGohma((fix)x,(fix)y,id,clk);
        break;
        
    case eeLANM:
        e = new eLanmola((fix)x,(fix)y,id,zc_max(1,zc_min(253,guysbuf[id&0xFFF].misc1)));
        break;
        
    case eeGANON:
        e = new eGanon((fix)x,(fix)y,id,clk);
        break;
        
    case eeFAIRY:
        e = new eItemFairy((fix)x,(fix)y,id+0x1000*clk,clk);
        break;
        
    case eeFIRE:
        e = new eFire((fix)x,(fix)y,id,clk);
        break;
        
    case eeOTHER:
        e = new eOther((fix)x,(fix)y,id,clk);
        break;
        
    case eeSPINTILE:
        e = new eSpinTile((fix)x,(fix)y,id,clk);
        break;
        
        // and these enemies use the misc10/misc2 value
    case eeROCK:
    {
        switch(guysbuf[id&0xFFF].misc10)
        {
        case 1:
            e = new eBoulder((fix)x,(fix)y,id,clk);
            break;
            
        case 0:
        default:
            e = new eRock((fix)x,(fix)y,id,clk);
            break;
        }
        
        break;
    }
    
    case eeTRAP:
    {
        switch(guysbuf[id&0xFFF].misc2)
        {
        case 1:
            e = new eTrap2((fix)x,(fix)y,id,clk);
            break;
            
        case 0:
        default:
            e = new eTrap((fix)x,(fix)y,id,clk);
            break;
        }
        
        break;
    }
    
    case eeDONGO:
    {
        switch(guysbuf[id&0xFFF].misc10)
        {
        case 1:
            e = new eDodongo2((fix)x,(fix)y,id,clk);
            break;
            
        case 0:
        default:
            e = new eDodongo((fix)x,(fix)y,id,clk);
            break;
        }
        
        break;
    }
    
    case eeDIG:
    {
        switch(guysbuf[id&0xFFF].misc10)
        {
        case 1:
            e = new eLilDig((fix)x,(fix)y,id,clk);
            break;
            
        case 0:
        default:
            e = new eBigDig((fix)x,(fix)y,id,clk);
            break;
        }
        
        break;
    }
    
    case eePATRA:
    {
        switch(guysbuf[id&0xFFF].misc10)
        {
        case 1:
            if(q30_patra_reworked(id))  // (2.55/3.0 without qr_HARDCODED_BS_PATRA: upstream's ePatra)
            {
                e = new ePatra30((fix)x,(fix)y,id,clk);
                break;
            }

            e = new ePatraBS((fix)x,(fix)y,id,clk);
            break;
            
        case 0:
        default:
            if(q30_patra_reworked(id))
                e = new ePatra30((fix)x,(fix)y,id,clk);
            else
                e = new ePatra((fix)x,(fix)y,id,clk);
            break;
        }
        
        break;
    }
    
    case eeGUY:
    {
        switch(guysbuf[id&0xFFF].misc10)
        {
        case 1:
            e = new eTrigger((fix)x,(fix)y,id,clk);
            break;
            
        case 0:
        default:
            e = new eNPC((fix)x,(fix)y,id,clk);
            break;
        }
        
        break;
    }
    
    case eeNONE:
        if(guysbuf[id&0xFFF].misc10 ==1)
        {
            e = new eTrigger((fix)x,(fix)y,id,clk);
            break;
            break;
        }
        
    default:
        // 2.55/3.0 quests: the Script 01-20 and Friendly 01-10 enemy families (43-72), which do
        // nothing of their own and are built as upstream's eScript and eFriendly are, the same
        // way as eOther; a friendly one starts with no hitbox. Not with the rule that turns them
        // off (qr_SCRIPT_FRIENDLY_ENEMY_TYPES), which upstream's loader also sets for quests saved
        // by 2.55 builds before 46.
        if(quest_header_zelda_version >= 0x255 && guysbuf[id&0xFFF].family >= 43 && guysbuf[id&0xFFF].family <= 72
           && !q30_quest_rule(Q30_QR_SCRIPT_FRIENDLY_ENEMY_TYPES)
           && !(quest_header_zelda_version == 0x255 && q255_header_build < 46))
        {
            e = new eOther((fix)x,(fix)y,id,clk);
    
            if(guysbuf[id&0xFFF].family >= 63)
                e->hyofs = -32768;

            break;
        }

        // diagnostics (newer quests): an enemy no class is made for, which upstream's addenemy
        // refuses too (a "None" family one whose attribute 10 isn't 1, say)
        if(quest_header_zelda_version >= 0x255 && getenv("ZC_Q30_TRACE"))
            al_trace("q30: addenemy makes nothing for enemy %d (family %d, attribute 10 = %ld)\n", id&0xFFF,
                     (int)guysbuf[id&0xFFF].family, (long)guysbuf[id&0xFFF].misc10);

        return 0;
    }
    
    ret++; // Made one enemy.
    
    if(z && canfall(id))
    {
        e->z = (fix)z;
    }
    
    ((enemy*)e)->ceiling = (z && canfall(id));

    // 2.55/3.0: upstream's class constructors apply the size tab again over their own sizes
    // (init_size_flags), all but Ganon's, Moldorm's, Lanmola's, Gleeok's and Patra's
    if(((enemy*)e)->q30_sizeflags)
    {
        switch(guysbuf[id&0xFFF].family)
        {
        case eeGANON: case eeMOLD: case eeLANM: case eeGLEEOK: case eePATRA:
            break;

        default:
            ((enemy*)e)->q30_init_size_flags();
        }
    }
    
    if(!guys.add(e))
    {
        return 0;
    }
    
    // add segments of segmented enemies
    int c=0;
    
    switch(guysbuf[id&0xFFF].family)
    {
    case eeMOLD:
    {
        byte is=((enemy*)guys.spr(guys.Count()-1))->item_set;
        id &= 0xFFF;
        
        for(int i=0; i<zc_max(1,zc_min(254,guysbuf[id].misc1)); i++)
        {
            //christ this is messy -DD
            int segclk = -i*((int)(8.0/(fix(guysbuf[id&0xFFF].step/100.0))));
            
            if(!guys.add(new esMoldorm((fix)x,(fix)y,id+0x1000,segclk)))
            {
                al_trace("Moldorm segment %d could not be created!\n",i+1);
                
                for(int j=0; j<i+1; j++)
                    guys.del(guys.Count()-1);
                    
                return 0;
            }
            
            if(i>0)
                ((enemy*)guys.spr(guys.Count()-1))->item_set=is;
                
            ret++;
        }
        
        break;
    }
    
    case eeLANM:
    {
        id &= 0xFFF;
        int shft = guysbuf[id].misc2;
        byte is=((enemy*)guys.spr(guys.Count()-1))->item_set;
        
        if(!guys.add(new esLanmola((fix)x,(fix)y,id+0x1000,0)))
        {
            al_trace("Lanmola segment 1 could not be created!\n");
            guys.del(guys.Count()-1);
            return 0;
        }
        
        ret++;
        
        for(int i=1; i<zc_max(1,zc_min(253,guysbuf[id&0xFFF].misc1)); i++)
        {
            if(!guys.add(new esLanmola((fix)x,(fix)y,id+0x2000,-(i<<shft))))
            {
                al_trace("Lanmola segment %d could not be created!\n",i+1);
                
                for(int j=0; j<i+1; j++)
                    guys.del(guys.Count()-1);
                    
                return 0;
            }
            
            ((enemy*)guys.spr(guys.Count()-1))->item_set=is;
            ret++;
        }
    }
    break;
    
    case eeMANHAN:
        id &= 0xFFF;
        
        for(int i=0; i<((!(guysbuf[id].misc2))?4:8); i++)
        {
            enemy *head = new esManhandla((fix)x,(fix)y,id+0x1000,i);
            head->q30_init_size_flags();    // (2.55/3.0: as upstream's esManhandla constructor)

            if(!guys.add(head))
            {
                al_trace("Manhandla head %d could not be created!\n",i+1);
                
                for(int j=0; j<i+1; j++)
                {
                    guys.del(guys.Count()-1);
                }
                
                return 0;
            }
            
            ret++;
            ((enemy*)guys.spr(guys.Count()-1))->frate=guysbuf[id].misc1;
        }
        
        break;
        
    case eeGLEEOK:
    {
        id &= 0xFFF;
        
        for(int i=0; i<zc_max(1,zc_min(254,guysbuf[id&0xFFF].misc1)); i++)
        {
            if(!guys.add(new esGleeok((fix)x,(fix)y,id+0x1000,c, e)))
            {
                al_trace("Gleeok head %d could not be created!\n",i+1);
                
                for(int j=0; j<i+1; j++)
                {
                    guys.del(guys.Count()-1);
                }
                
                return false;
            }
            
            c-=guysbuf[id].misc4;
            ret++;
        }
    }
    break;
    
    
    case eePATRA:
    {
        id &= 0xFFF;
        int outeyes = 0;
        q30_patra_parent = (enemy*)e;
        const bool q30_reworked = q30_patra_reworked(id);   // (its orbiters: upstream's esPatra)

        for(int i=0; i<zc_min(254,guysbuf[id&0xFFF].misc1); i++)
        {
            if(!(q30_reworked?guys.add(new esPatra30((fix)x,(fix)y,id+0x1000,i)):guysbuf[id].misc10?guys.add(new esPatraBS((fix)x,(fix)y,id+0x1000,i)):guys.add(new esPatra((fix)x,(fix)y,id+0x1000,i))))
            {
                al_trace("Patra outer eye %d could not be created!\n",i+1);
                q30_patra_parent = NULL;

                for(int j=0; j<i+1; j++)
                    guys.del(guys.Count()-1);
                    
                return 0;
            }
            else
                outeyes++;

            ret++;
        }

        q30_patra_parent = NULL;

        for(int i=0; i<zc_min(254,guysbuf[id&0xFFF].misc2); i++)
        {
            if(!(q30_reworked?guys.add(new esPatra30((fix)x,(fix)y,id+0x1000,i)):guys.add(new esPatra((fix)x,(fix)y,id+0x1000,i))))
            {
                al_trace("Patra inner eye %d could not be created!\n",i+1);
                
                for(int j=0; j<i+1+zc_min(254,outeyes); j++)
                    guys.del(guys.Count()-1);
                    
                return 0;
            }
            
            ret++;
        }
        
        break;
    }
    }
    
    return ret;
}

bool isjumper(int id)
{
    switch(guysbuf[id&0xFFF].family)
    {
    case eeROCK:
    case eeTEK:
        return true;
        
    case eeWALK:
        if(guysbuf[id&0xFFF].misc9==e9tVIRE || guysbuf[id&0xFFF].misc9==e9tPOLSVOICE) return true;
    }
    
    return false;
}


bool isfixedtogrid(int id)
{
    switch(guysbuf[id&0xFFF].family)
    {
    case eeWALK:
    case eeLEV:
    case eeZORA:
    case eeDONGO:
    case eeGANON:
    case eeROCK:
    case eeGLEEOK:
    case eeAQUA:
    case eeLANM:
        return true;
    }
    
    return false;
}

// Can't fall, can have Z value.
bool isflier(int id)
{
    switch(guysbuf[id&0xFFF].family) //id&0x0FFF)
    {
    case eePEAHAT:
    case eeKEESE:
    case eePATRA:
    case eeFAIRY:
    case eeGHINI:
    
        // Could theoretically have their Z set by a script
    case eeFIRE:
        return true;
        break;
    }
    
    return false;
}

// Can't have Z position
bool never_in_air(int id)
{
    switch(guysbuf[id&0xFFF].family)
    {
    case eeMANHAN:
    case eeMOLD:
    case eeLANM:
    case eeGLEEOK:
    case eeZORA:
    case eeLEV:
    case eeAQUA:
    case eeROCK:
    case eeGANON:
    case eeTRAP:
    case eePROJECTILE:
    case eeSPINTILE:
        return true;
    }
    
    return false;
}

bool canfall(int id)
{
    switch(guysbuf[id&0xFFF].family)
    {
    case eeGUY:
    {
        if(id < eOCTO1S)
            return false;
            
        switch(guysbuf[id&0xFFF].misc10)
        {
        case 1:
        case 2:
            return true;
            
        case 0:
        case 3:
        default:
            return false;
        }
        
        case eeGHOMA:
        case eeDIG:
            return false;
        }
    }
    
    return !never_in_air(id) && !isflier(id) && !isjumper(id);
}

void addfires()
{
    if(!get_bit(quest_rules,qr_NOGUYFIRES))
    {
        int bs = get_bit(quest_rules,qr_BSZELDA);
        // (a 3.0 scrolling region: upstream puts them on the region's top-left screen, cur_screen,
        // whichever screen's guy came out)
        const int ox = q30_region_offset_x(), oy = q30_region_offset_y();
        addguy((bs? 64: 72)-ox,64-oy,gFIRE,-17,false);
        addguy((bs?176:168)-ox,64-oy,gFIRE,-18,false);
    }
}

// 2.55/3.0 (upstream's addguy with a parent screen): the screen's guy tile and cset replace
// the look of the guy just added; tile -1 keeps the enemy's own.
static void q30_guy_look(bool use, long tile, int cs)
{
    if(!use || tile < 0 || guys.Count() == 0)
        return;

    enemy *g = (enemy*)guys.spr(guys.Count() - 1);
    g->o_tile = (int)tile;

    if(tile != 0)
        g->flags &= ~guy_invisible;

    g->cs = cs;
}

void loadguys()
{
    if(loaded_guys)
        return;

    // a 3.0 scrolling region: every screen's, as upstream (it calls back here for each)
    if(q30_region_loadguys())
        return;
        
    loaded_guys=true;
    
    byte Guy=0;
    // When in caves/item rooms, use mBELOW and ipONETIME2
    // Else use mITEM and ipONETIME
    int mf = (currscr>=128) ? mBELOW : mITEM;
    int onetime = (currscr>=128) ? ipONETIME2 : ipONETIME;
    
    repaircharge=0;
    adjustmagic=false;
    learnslash=false;
    
    for(int i=0; i<3; i++)
    {
        prices[i]=0;
    }
    
    hasitem=0;
    
    int guy_screen = currscr;   // the screen the Guy comes from (2.55/3.0 guy look)

    if(currscr>=128 && DMaps[currdmap].flags&dmfGUYCAVES)
    {
        if(DMaps[currdmap].flags&dmfCAVES)
        {
            Guy=tmpscr[1].guy;
            guy_screen=homescr;
        }
    }
    else
    {
        Guy=tmpscr->guy;
        
        // (2.55/3.0: upstream's mark_visited marks every screen unless qr_ONLY_MARK_SCREENS_VISITED_IF_MAP_VIEWABLE)
        if((DMaps[currdmap].flags&dmfVIEWMAP) || (q30_active() && !q30_compat_rule(475)))
            game->maps[(currmap*MAPSCRSNORMAL)+currscr] |= mVISITED;          // mark as visited

        // 2.55/3.0, a scrolling region under REGION_MAPPING_FULL: upstream's loadguys runs for each
        // of its screens as it loads, and each is marked visited and charted
        if(q30_active() && q255_region_mapping == 0 && q30_region_on())
        {
            const int org = q30_region_origin();

            for(int sy = 0; sy < q30_region_screens_high(); ++sy)
                for(int sx = 0; sx < q30_region_screens_wide(); ++sx)
                    q30_mark_visited(org + sx + sy * 16);
        }
    }

    // 2.55/3.0 screens (MAP v27+, without qr_OLD_GUY_HANDLING) say themselves whether the Guy
    // has fires and whether it appears outside caves, and may give it another look (upstream's
    // loadguys). False for 2.53 quests, which keep the checks below.
    long q30_gtile = -1;
    int q30_gcs = 0, q30_rflags = 0;
    const bool q30_guy = q30_screen_guy(currmap*MAPSCRS + guy_screen, &q30_gtile, &q30_gcs, &q30_rflags);
    const bool guyfires = q30_guy ? (q30_rflags & 2) != 0 : (Guy!=gFAIRY || !get_bit(quest_rules,qr_NOFAIRYGUYFIRES));

    // The Guy appears if 'Link is in cave' equals 'Guy is in cave'.
    if(Guy && ((currscr>=128) == !!(DMaps[currdmap].flags&dmfGUYCAVES)))
    {
        if(tmpscr->room==rZELDA)
        {
            addguy(120,72,Guy,-15,true);
            q30_guy_look(q30_guy, q30_gtile, q30_gcs);
            guys.spr(0)->hxofs=1000;
            addenemy(128,96,eFIRE,-15);
            addenemy(112,96,eFIRE,-15);
            addenemy(96,120,eFIRE,-15);
            addenemy(144,120,eFIRE,-15);
            return;
        }
        
        if(guyfires)
            addfires();
            
        if(currscr>=128)
            if(getmapflag() && !q30_below_returns())
                Guy=0;

        switch(tmpscr->room)
        {
        case rSP_ITEM:
        case rGRUMBLE:
        case rBOMBS:
        case rARROWS:
        case rSWINDLE:
        case rMUPGRADE:
        case rLEARNSLASH:
        case rTAKEONE:
            if(getmapflag() && !q30_below_returns())
                Guy=0;

            break;

        case rMONEY:
        case rREPAIR:
        case rRP_HC:
            // Before 2.11 these rooms only went away in caves (handled above); on other
            // screens Door Repair charged on every visit and the money or potion/heart
            // container guy came back.
            // (2.55/3.0: qr_OLD_SECRETMONEY, qr_OLD_DOORREPAIR and qr_OLD_POTION_OR_HC)
            if(q30_quest_rule(tmpscr->room==rMONEY ? 284 : tmpscr->room==rREPAIR ? 285 : 286))
                break;

            if(getmapflag() && !(quest_header_zelda_version < 0x211 && currscr<128) && !q30_below_returns())
                Guy=0;

            break;
            
        case rTRIFORCE:
        {
            int tc = TriforceCount();
            
            if(get_bit(quest_rules,qr_4TRI))
            {
                if((get_bit(quest_rules,qr_3TRI) && tc>=3) || tc>=4)
                    Guy=0;
            }
            else
            {
                if((get_bit(quest_rules,qr_3TRI) && tc>=6) || tc>=8)
                    Guy=0;
            }
        }
        break;
        }
        
        if(Guy)
        {
            if(guyfires)
                blockpath=true;
                
            if(currscr<128)
                sfx(WAV_SCALE);
                
            addguy(120,64,Guy, (dlevel||BSZ)?-15:startguy[zc_game_rand()&7], true);
            q30_guy_look(q30_guy, q30_gtile, q30_gcs);
            Link.Freeze();
        }
    }
    else if(q30_guy ? (Guy && (q30_rflags & 1)) : Guy==gFAIRY)  // The only Guy that somewhat ignores the "Guys In Caves Only" DMap flag (2.55/3.0: RFL_ALWAYS_GUY)
    {
        sfx(WAV_SCALE);
        addguy(120,62,gFAIRY,-14,false);
        q30_guy_look(q30_guy, q30_gtile, q30_gcs);
    }
    
    loaditem();
    
    // Collecting a rupee in a '10 Rupees' screen sets the mITEM screen state if
    // it doesn't appear in a Cave/Item Cellar, and the mBELOW screen state if it does.
    if(tmpscr->room==r10RUPIES && !getmapflag(mf))
    {
        //setmapflag();
        for(int i=0; i<10; i++)
            additem(ten_rupies_x[i],ten_rupies_y[i],0,ipBIGRANGE+onetime,-14);
    }
}

void loaditem()
{
    int Item = 0;   // (2.53 kept it in a byte; the catchall below still is, for 2.53 quests)
    
    if(currscr<128)
    {
        Item=mapscr_item(tmpscr);   // (256 and up in a 2.55/3.0 quest)

        if((!getmapflag(mITEM) || q30_item_returns()) && (tmpscr->hasitem != 0))
        {
            if(q30_active() && (tmpscr->flags8 & 0x40))     // 2.55/3.0 fSECRETITEM: appears with the secrets
                hasitem=8;
            else if(tmpscr->flags&fITEM)
                hasitem=1;
            else if(tmpscr->enemyflags&efCARRYITEM)
                hasitem=4; // Will be set to 2 by roaming_item
            else
                items.add(new item((fix)tmpscr->itemx,
                                   (tmpscr->flags7&fITEMFALLS && q30_sideview_gravity(tmpscr)) ? (fix)-170 : (fix)tmpscr->itemy+(get_bit(quest_rules, qr_NOITEMOFFSET)?0:1),
                                   (tmpscr->flags7&fITEMFALLS && !(q30_sideview_gravity(tmpscr))) ? (fix)170 : (fix)0,
                                   Item,ipONETIME+ipBIGRANGE+((itemsbuf[Item].family==itype_triforcepiece ||
                                           (tmpscr->flags3&fHOLDITEM)) ? ipHOLDUP : 0) | q30_item_secret_flag(),0));
        }
    }
    else if(!(DMaps[currdmap].flags&dmfCAVES))
    {
        if((!getmapflag() || q30_below_returns(1)) && tmpscr[1].room==rSP_ITEM
                && (currscr==128 || !get_bit(quest_rules,qr_ITEMSINPASSAGEWAYS)))
        {
            Item=q30_active() ? tmpscr[1].catchall : (byte)tmpscr[1].catchall;    // (a newer quest's items past 255)
            
            if(Item)
                items.add(new item((fix)tmpscr->itemx,
                                   (tmpscr->flags7&fITEMFALLS && q30_sideview_gravity(tmpscr)) ? (fix)-170 : (fix)tmpscr->itemy+(get_bit(quest_rules, qr_NOITEMOFFSET)?0:1),
                                   (tmpscr->flags7&fITEMFALLS && !(q30_sideview_gravity(tmpscr))) ? (fix)170 : (fix)0,
                                   Item,(ipONETIME2|ipBIGRANGE|ipHOLDUP) | q30_item_secret_flag(),0));
        }
    }
}

void never_return(int index)
{
    if(!get_bit(quest_rules,qr_KILLALL))
        goto doit;
        
    for(int i=0; i<guys.Count(); i++)
        if(((((enemy*)guys.spr(i))->d->flags)&guy_neverret) && i!=index)
        {
            goto dontdoit;
        }
        
doit:
    setmapflag(mNEVERRET);
dontdoit:
    return;
}

bool slowguy(int id)
{
//return (guysbuf[id].step<100);
    switch(id)
    {
    case eOCTO1S:
    case eOCTO2S:
    case eOCTO1F:
    case eOCTO2F:
    case eLEV1:
    case eLEV2:
    case eROCK:
    case eBOULDER:
        return true;
    }
    
    return false;
}

bool countguy(int id)
{
    id=id; //This is here to prevent a compiler warning.
    //The only argument this ever receives is tmpscr->enemy[i], which means
    // an entry in the screen's enemy list. Thus, it should always be counted. Right? - L.
    return true;
}

bool ok2add(int id)
{
    if(getmapflag(mNEVERRET) && (guysbuf[id].flags & guy_neverret))
        return false;
        
    switch(guysbuf[id].family)
    {
        // I added a special case for shooters because having traps on the same screen
        // was preventing them from spawning due to TMPNORET. This means they will
        // never stay dead, though, so it may not be the best solution. - Saf
    case eePROJECTILE:
        return true;
        
    case eeGANON:
    case eeTRAP:
        // 2.55/3.0: the screen places them with qr_CAN_PLACE_GANON / qr_CAN_PLACE_TRAPS (upstream's ok2add)
        if(!q30_quest_rule(guysbuf[id].family == eeGANON ? 292 : 293))
            return false;

        break;
        
    case eeDIG:
    {
        switch(guysbuf[id].misc10)
        {
        case 1:
            if(!get_bit(quest_rules,qr_NOTMPNORET))
                return !getmapflag(mTMPNORET);
                
            return true;
            
        case 0:
        default:
            return true;
        }
    }
    }
    
    if(q30_active() && (guysbuf[id].flags2 & 0x10000))     // (2.55/3.0: the enemy's "ignore tmpnr" flag)
        return true;

    if(!get_bit(quest_rules,qr_NOTMPNORET))
        return !getmapflag(mTMPNORET);
        
    return true;
}

void activate_fireball_statue(int pos)
{
    if(!(tmpscr->enemyflags&efFIREBALLS) || statueID<0)
    {
        return;
    }
    
    int cx=-1000, cy=-1000;
    int x = (pos&15)<<4;
    int y = pos&0xF0;
    
    int ctype = combobuf[MAPCOMBO(x,y)].type;
    
    if(!isfixedtogrid(statueID))
    {
        if(ctype==cL_STATUE)
        {
            cx=x+4;
            cy=y+7;
        }
        else if(ctype==cR_STATUE)
        {
            cx=x-8;
            cy=y-1;
        }
        else if(ctype==cC_STATUE)
        {
            cx=x;
            cy=y;
        }
    }
    else if(ctype==cL_STATUE || ctype==cR_STATUE || ctype==cC_STATUE)
    {
        cx=x;
        cy=y;
    }
    
    if(cx!=-1000)  // No point creating it if this is false
    {
        for(int j=0; j<guys.Count(); j++)
        {
            if((int(guys.spr(j)->x)==cx)&&(int(guys.spr(j)->y)==cy))
            {
                if((guys.spr(j)->id&0xFFF) == statueID)  // There's already a matching enemy here!
                    return; // No point deleting it. A script might be toying with it in some way.
                else
                    guys.del(j);
            }
        }
        
        addenemy(cx, cy, statueID, !isfixedtogrid(statueID) ? 24 : 0);
    }
}

void activate_fireball_statues()
{
    if(!(tmpscr->enemyflags&efFIREBALLS))
    {
        return;
    }
    
    for(int i=0; i<176; i++)
    {
        activate_fireball_statue(i);
    }
}

void load_default_enemies()
{
    wallm_load_clk=frame-80;
    int Id=0;
    
    if(tmpscr->enemyflags&efZORA)
    {
        if(zoraID>=0)
            addenemy(-16, -16, zoraID, 0);
    }
    
    if(tmpscr->enemyflags&efTRAP4)
    {
        if(cornerTrapID>=0)
        {
            addenemy(32, 32, cornerTrapID, -14);
            addenemy(208, 32, cornerTrapID, -14);
            addenemy(32, 128, cornerTrapID, -14);
            addenemy(208, 128, cornerTrapID, -14);
        }
    }
    
    for(int y=0; y<176; y+=16)
    {
        for(int x=0; x<256; x+=16)
        {
            int ctype = combobuf[MAPCOMBO(x,y)].type;
            int cflag = MAPFLAG(x, y);
            int cflag2 = MAPCOMBOFLAG(x, y);
            
            if(ctype==cTRAP_H || cflag==mfTRAP_H || cflag2==mfTRAP_H)
            {
                if(trapLOSHorizontalID>=0)
                    addenemy(x, y, trapLOSHorizontalID, -14);
            }
            else if(ctype==cTRAP_V || cflag==mfTRAP_V || cflag2==mfTRAP_V)
            {
                if(trapLOSVerticalID>=0)
                    addenemy(x, y, trapLOSVerticalID, -14);
            }
            else if(ctype==cTRAP_4 || cflag==mfTRAP_4 || cflag2==mfTRAP_4)
            {
                if(trapLOS4WayID>=0)
                {
                    if(addenemy(x, y, trapLOS4WayID, -14))
                        guys.spr(guys.Count()-1)->dummy_int[1]=2;
                }
            }
            
            else if(ctype==cTRAP_LR || cflag==mfTRAP_LR || cflag2==mfTRAP_LR)
            {
                if(trapConstantHorizontalID>=0)
                    addenemy(x, y, trapConstantHorizontalID, -14);
            }
            else if(ctype==cTRAP_UD || cflag==mfTRAP_UD || cflag2==mfTRAP_UD)
            {
                if(trapConstantVerticalID>=0)
                    addenemy(x, y, trapConstantVerticalID, -14);
            }
            
            if(ctype==cSPINTILE1)
            {
                // Awaken spinning tile
                awaken_spinning_tile(tmpscr,COMBOPOS(x,y));
            }
        }
    }
    
    if(tmpscr->enemyflags&efTRAP2)
    {
        if(centerTrapID>=-1)
        {
            if(addenemy(64, 80, centerTrapID, -14))
                guys.spr(guys.Count()-1)->dummy_int[1]=1;
            
            if(addenemy(176, 80, centerTrapID, -14))
                guys.spr(guys.Count()-1)->dummy_int[1]=1;
        }
    }
    
    if(tmpscr->enemyflags&efROCKS)
    {
        if(rockID>=0)
        {
            addenemy(zc_game_rand()&0xF0, 0, rockID, 0);
            addenemy(zc_game_rand()&0xF0, 0, rockID, 0);
            addenemy(zc_game_rand()&0xF0, 0, rockID, 0);
        }
    }
    
    activate_fireball_statues();
}


// Everything that must be done before we change a screen's combo to another combo, or a combo's type to another type.
// There's 2 routines because it's unclear if combobuf or tmpscr->data gets modified. -L
void screen_combo_modify_preroutine(mapscr *s, int pos)
{
    delete_fireball_shooter(s, pos);
}

// Everything that must be done after we change a screen's combo to another combo. -L
void screen_combo_modify_postroutine(mapscr *s, int pos)
{
    activate_fireball_statue(pos);
    
    if(combobuf[s->data[pos]].type==cSPINTILE1)
    {
        // Awaken spinning tile
        awaken_spinning_tile(s,pos);
    }
}

void awaken_spinning_tile(mapscr *s, int pos)
{
    addenemy((pos&15)<<4,pos&0xF0,(s->cset[pos]<<12)+eSPINTILE1,animated_combo_table[s->data[pos]][1]+zc_max(1,combobuf[s->data[pos]].frames));

    // 2.55/3.0: the next combo takes its place (qr_BROKEN_SPINTILE_COMBO_CHANGE off)
    if(q30_active() && !q30_version_rule(574))
        s->data[pos]++;
}


// It stands for next_side_pos
void nsp(bool random)
// moves sle_x and sle_y to the next position
{
    if(random)
    {
        if(zc_game_rand()%2)
        {
            sle_x = (zc_game_rand()%2) ? 0 : 240;
            sle_y = (zc_game_rand()%10)*16;
        }
        else
        {
            sle_y = (zc_game_rand()%2) ? 0 : 160;
            sle_x = (zc_game_rand()%15)*16;
        }
        
        return;
    }
    
    if(sle_x==0)
    {
        if(sle_y<160)
            sle_y+=16;
        else
            sle_x+=16;
    }
    else if(sle_y==160)
    {
        if(sle_x<240)
            sle_x+=16;
        else
            sle_y-=16;
    }
    else if(sle_x==240)
    {
        if(sle_y>0)
            sle_y-=16;
        else
            sle_x-=16;
    }
    else if(sle_y==0)
    {
        if(sle_x>0)
            sle_x-=16;
        else
            sle_y+=16;
    }
}

int next_side_pos(bool random)
// moves sle_x and sle_y to the next available position
// returns the direction the enemy should face
{
    bool blocked;
    int c=0;
    
    do
    {
        nsp(c>35 ? false : random);
        blocked = _walkflag(sle_x,sle_y,2) || _walkflag(sle_x,sle_y+8,2) ||
                  (combo_class_buf[COMBOTYPE(sle_x,sle_y)].block_enemies ||
                   MAPFLAG(sle_x,sle_y) == mfNOENEMY || MAPCOMBOFLAG(sle_x,sle_y)==mfNOENEMY ||
                   MAPFLAG(sle_x,sle_y) == mfNOGROUNDENEMY || MAPCOMBOFLAG(sle_x,sle_y)==mfNOGROUNDENEMY ||
                   iswater(MAPCOMBO(sle_x,sle_y)));
                   
        if(++c>50)
            return -1;
    }
    while(blocked);
    
    int dir=0;
    
    if(sle_x==0)    dir=right;
    
    if(sle_y==0)    dir=down;
    
    if(sle_x==240)  dir=left;
    
    if(sle_y==168)  dir=up;
    
    return dir;
}

bool can_side_load(int id)
{
    switch(guysbuf[id].family) //id&0x0FFF)
    {
        //case eTEK1:
        //case eTEK2:
        //case eTEK3:
        //case eLEV1:
        //case eLEV2:
        //case eLEV3:
        //case eRAQUAM:
        //case eLAQUAM:
        //case eDODONGO:
        //case eMANHAN:
        //case eGLEEOK1:
        //case eGLEEOK2:
        //case eGLEEOK3:
        //case eGLEEOK4:
        //case eDIG1:
        //case eDIG3:
        //case eGOHMA1:
        //case eGOHMA2:
        //case eCENT1:
        //case eCENT2:
        //case ePATRA1:
        //case ePATRA2:
        //case eGANON:
        //case eMANHAN2:
        //case eCEILINGM: later
        //case eFLOORM: later
        //case ePATRABS:
        //case ePATRAL2:
        //case ePATRAL3:
        //case eGLEEOK1F:
        //case eGLEEOK2F:
        //case eGLEEOK3F:
        //case eGLEEOK4F:
        //case eDODONGOBS:
        //case eDODONGOF:
        //case eGOHMA3:
        //case eGOHMA4:
        //case eSHOOTMAGIC:
        //case eSHOOTROCK:
        //case eSHOOTSPEAR:
        //case eSHOOTSWORD:
        //case eSHOOTFLAME:
        //case eSHOOTFLAME2:
        //case eSHOOTFBALL:
    case eeTEK:
    case eeLEV:
    case eeAQUA:
    case eeDONGO:
    case eeMANHAN:
    case eeGLEEOK:
    case eeDIG:
    case eeGHOMA:
    case eeLANM:
    case eePATRA:
    case eeGANON:
    case eePROJECTILE:
        return false;
        break;
    }
    
    return true;
}


// diagnostics (ZC_ENEMY_TRACE=<file>): the enemies after each frame's animate and the side loader's steps
FILE *q31_enemy_trace_file()
{
    static FILE *f = getenv("ZC_ENEMY_TRACE") ? fopen(getenv("ZC_ENEMY_TRACE"), "w") : NULL;
    return (f && frame <= 420) ? f : NULL;
}

void q31_enemy_watch(int stage)  // the frame stage where an enemy's x, y or dir changed
{
    FILE *f = q31_enemy_trace_file();

    if(!f)
        return;

    static std::map<long, int> last;

    for(int i = 0; i < guys.Count(); i++)
    {
        enemy *e = (enemy*)guys.spr(i);
        const int key = (int(e->x) & 0x3FF) | ((int(e->y) & 0x3FF) << 10) | ((e->dir & 0xFF) << 20);
        std::map<long, int>::iterator it = last.find(e->getUID());

        if(it != last.end() && it->second != key)
            fprintf(f, "  watch stage %d: %d x %d y %d dir %d\n", stage, i, int(e->x), int(e->y), e->dir);

        last[e->getUID()] = key;
    }
}

void q31_enemy_trace_pre()     // the same before guys.animate (one line per enemy)
{
    FILE *f = q31_enemy_trace_file();

    if(!f)
        return;

    for(int i = 0; i < guys.Count(); i++)
    {
        enemy *e = (enemy*)guys.spr(i);
        fprintf(f, "  pre %d id %d x %d y %d dir %d clk %d\n", i, e->id & 0xFFF, int(e->x), int(e->y), e->dir, e->clk);
    }
}

void q31_enemy_trace_frame()
{
    FILE *f = q31_enemy_trace_file();

    if(!f)
        return;

    fprintf(f, "%d scr %d n %d le %d pat %d\n", frame, currscr, guys.Count(), loaded_enemies ? 1 : 0, tmpscr->pattern);

    for(int i = 0; i < guys.Count(); i++)
    {
        enemy *e = (enemy*)guys.spr(i);
        fprintf(f, "  %d id %d fam %d x %d y %d clk %d sspr %d sclk %d sfrm %d fad %d dir %d hx %d tile %d cs %d anim %d\n", i, e->id & 0xFFF, e->family,
                int(e->x), int(e->y), e->clk, e->q30_spawn_spr, e->q30_spawn_clk, e->q30_spawn_frm, e->fading, e->dir, int(e->hxofs),
                e->tile, e->cs, e->anim);
    }

    fflush(f);
}

// 2.55/3.0: do all a screen's enemies come back once it has been left long enough, though some were
// left alive (qr_NO_LEAVE_ONE_ENEMY_ALIVE_TRICK, 312) or only ones that can't be beaten were
// (qr_UNBEATABLES_DONT_KEEP_DEAD, 311)?
static bool q30_all_enemies_return(bool beenhere, int count)
{
    if(beenhere || !q30_active())
        return false;

    if(q30_quest_rule(312))
        return true;

    if(!q30_quest_rule(311))
        return false;

    for(int i=0; i<count && i<10 && tmpscr->enemy[i]>0; i++)
        if(!(guysbuf[tmpscr->enemy[i]].flags & guy_doesntcount))
            return false;

    return true;
}

void side_load_enemies()
{
    if(sle_clk==0)
    {
        sle_cnt = 0;
        int guycnt = 0;
        short s = (currmap<<7)+currscr;
        bool beenhere=false;
        bool reload=true;
        bool reloadspecial = false;
        
        load_default_enemies();
        
        for(int i=0; i<6; i++)
            if(visited[i]==s)
                beenhere=true;
                
        if(!beenhere)
        {
            visited[vhead]=s;
            vhead = (vhead+1)%6;
        }
        else if(game->guys[s]==0)
        {
            sle_cnt=0;
            reload=false;
            reloadspecial = true;
        }
        
        if(reload)
        {
            sle_cnt = game->guys[s];
            
            if(sle_cnt==0 || q30_all_enemies_return(beenhere, sle_cnt))
            {
                while(sle_cnt<10 && tmpscr->enemy[sle_cnt]!=0)
                    ++sle_cnt;
            }
            else
                reloadspecial = true;
        }
        
        if((get_bit(quest_rules,qr_ALWAYSRET)) || (tmpscr->flags3&fENEMIESRETURN))
        {
            sle_cnt = 0;
            reloadspecial = false;
            
            while(sle_cnt<10 && tmpscr->enemy[sle_cnt]!=0)
                ++sle_cnt;
        }
        
        if(reloadspecial)
        {
            for(int i=0; !countguy(tmpscr->enemy[i]) && sle_cnt<10; i++)
                ++sle_cnt;
        }
        
        for(int i=0; i<sle_cnt; i++)
            if(countguy(tmpscr->enemy[i]))
                ++guycnt;
                
        game->guys[s] = guycnt;
    }
    
    if((++sle_clk+8)%24 == 0)
    {
        int dir = next_side_pos(tmpscr->pattern==pSIDESR);
        
        if(FILE *tf = q31_enemy_trace_file())
            fprintf(tf, "%d sle clk %d cnt %d dir %d at %d,%d close %d\n", frame, sle_clk, sle_cnt, dir, sle_x, sle_y, tooclose(sle_x,sle_y,32) ? 1 : 0);

        if(dir==-1 || tooclose(sle_x,sle_y,32))
        {
            return;
        }
        
        int enemy_slot=guys.Count();
        
        while(sle_cnt > 0 && !ok2add(tmpscr->enemy[sle_cnt-1]))
            sle_cnt--;
            
        if(sle_cnt > 0)
        {
            if(addenemy(sle_x,sle_y,tmpscr->enemy[--sle_cnt],0))
            {
                guys.spr(enemy_slot)->dir = dir;
                q30_npc_spawn_script(guys.spr(enemy_slot));   // (2.55/3.0 only)
            }
        }
    }
    
    if(sle_cnt<=0)
        loaded_enemies=true;
}

dword q30_guy_moveflags(int guy);       // an enemy's move flags in the quest

bool is_starting_pos(int i, int x, int y, int t)
{
    // No corner enemies
    if((x==0 || x==240) && (y==0 || y==160))
        return false;
        
    // 2.55/3.0: a "No Enemy Spawn" combo or screen flag
    {
        bool q30_no_enemy_spawn_at(int x, int y);   // q30_triggers.cpp

        if(q30_no_enemy_spawn_at(x+8, y+8))
            return false;
    }
        
    // No enemies in dungeon walls
    if(isdungeon() && (x<32 || x>=224 || y<32 || y>=144))
        return false;
        
    // Too close
    if(tooclose(x,y,40) && t<11)
        return false;
        
    // Can't fly onto it?
    if(isflier(tmpscr->enemy[i])&&
            ((q30_active() ? q30_flyerblocked(q30_guy_moveflags(tmpscr->enemy[i]) & ~0x1000, x+8, y+8, spw_floater, false) : flyerblocked(x+8,y+8,spw_floater))||
             (_walkflag(x,y+8,2)&&!get_bit(quest_rules,qr_WALLFLIERS))))
        return false;
        
    // Can't jump onto it?
    if(guysbuf[tmpscr->enemy[i]].family==eeTEK &&
            (COMBOTYPE(x+8,y+8)==cNOJUMPZONE||
             COMBOTYPE(x+8,y+8)==cNOENEMY||
             MAPFLAG(x+8,y+8)==mfNOENEMY||
             MAPCOMBOFLAG(x+8,y+8)==mfNOENEMY))
        return false;
        
    // 2.55+ quests (upstream is_starting_pos and enemy::groundblocked): no jumper starts over a
    // pitfall, nor a walker whose move flags don't let it walk on pits (4, 0x80)
    {
        if(q30_active() && !isflier(tmpscr->enemy[i]) && guysbuf[tmpscr->enemy[i]].family!=eeZORA && q30_pitfall_at(x+8,y+8)
                && (guysbuf[tmpscr->enemy[i]].family==eeTEK || !(q30_guy_moveflags(tmpscr->enemy[i]) & 0x84)))
            return false;
    }
        
    // Other off-limit combos
    const Q30Ask q30_ask(q30_active() ? q30_guy_moveflags(tmpscr->enemy[i]) & 0x10 : 0, false);     // (one that walks on water starts there)

    if((!isflier(tmpscr->enemy[i])&& guysbuf[tmpscr->enemy[i]].family!=eeTEK &&
            (_walkflag(x,y+8,2) || groundblocked(x+8,y+8))) &&
            guysbuf[tmpscr->enemy[i]].family!=eeZORA)
        return false;
        
    // Don't ever generate enemies on these combos!
    if(COMBOTYPE(x+8,y+8)==cARMOS||COMBOTYPE(x+8,y+8)==cBSGRAVE)
        return false;
        
    //BS Dodongos need at least 2 spaces.
    if((guysbuf[tmpscr->enemy[i]].family==eeDONGO)&&(guysbuf[tmpscr->enemy[i]].misc10==1))
    {
        if(((x<16) ||_walkflag(x-16,y+8, 2))&&
                ((x>224)||_walkflag(x+16,y+8, 2))&&
                ((y<16) ||_walkflag(x,   y-8, 2))&&
                ((y>144)||_walkflag(x,   y+24,2)))
        {
            return false;
        }
    }
    
    return true;
}

bool is_ceiling_pattern(int i)
{
    return (i==pCEILING || i==pCEILINGR);
}

int placeenemy(int i)
{
    std::map<int, int> freeposcache;
    int frees = 0;
    
    for(int y=0; y<176; y+=16)
    {
        for(int x=0; x<256; x+=16)
        {
            if(is_starting_pos(i,x,y,0))
            {
                freeposcache[frees++] = (y&0xF0)+(x>>4);
            }
        }
    }
    
    if(frees > 0)
        return freeposcache[zc_game_rand()%frees];
        
    return -1;
}

dword q30_screen_states(int mi);        // q30_triggers.cpp: with 3.0's 17th state, mNO_ENEMIES_RETURN

void loadenemies()
{
    if(loaded_enemies)
        return;
        
    // 2.55/3.0: a screen whose enemies stay dead (its flag, a script or a string set the state)
    if(q30_active() && (q30_screen_states((currmap<<7) + (currscr >= 128 ? homescr : currscr)) & 0x10000))
    {
        loaded_enemies = true;
        return;
    }

    // check if it's the dungeon boss and it has been beaten before
    if(tmpscr->enemyflags&efBOSS && game->lvlitems[dlevel]&liBOSS)
    {
        loaded_enemies = true;
        return;
    }
    
    if(tmpscr->pattern==pSIDES || tmpscr->pattern==pSIDESR)
    {
        side_load_enemies();
        return;
    }
    
    loaded_enemies=true;
    
    // do enemies that are always loaded
    load_default_enemies();
    
    // dungeon basements
    
    static byte dngn_enemy_x[4] = {32,96,144,208};
    
    if(currscr>=128)
    {
        if(DMaps[currdmap].flags&dmfCAVES) return;
        
        // 2.55/3.0's "New Cellar Enemies" (dmfNEWCELLARENEMIES): the screen's own ten, and none where it has none
        if(q30_active() && (DMaps[currdmap].flags & 0x080000))
        {
            for(int i=0; i<10; i++)
            {
                if(!tmpscr->enemy[i])
                    continue;

                const int pre = guys.Count();
                addenemy(dngn_enemy_x[i%4],96,tmpscr->enemy[i],-14-i);

                if(guys.Count() > pre)
                    q30_npc_spawn_script(guys.spr(guys.Count()-1));
            }

            return;
        }

        for(int i=0; i<4; i++)
        {
            const int pre = guys.Count();
            addenemy(dngn_enemy_x[i],96,tmpscr->enemy[i]?tmpscr->enemy[i]:(int)eKEESE1,-14-i);

            if(guys.Count() > pre)
                q30_npc_spawn_script(guys.spr(guys.Count()-1));   // (2.55/3.0 only)
        }
            
        return;
    }
    
    // check if it's been long enough to reload all enemies
    
    int loadcnt = 10;
    short s = (currmap<<7)+currscr;
    bool beenhere = false;
    bool reload = true;
    
    for(int i=0; i<6; i++)
        if(visited[i]==s)
            beenhere = true;
            
    if(!beenhere)
    {
        visited[vhead]=s;
        vhead = (vhead+1)%6;
    }
    else if(game->guys[s]==0)
    {
        loadcnt = 0;
        reload  = false;
    }
    
    if(reload)
    {
        loadcnt = game->guys[s];
        
        if(loadcnt==0 || q30_all_enemies_return(beenhere, loadcnt))
            loadcnt = 10;
    }
    
    if((get_bit(quest_rules,qr_ALWAYSRET)) || (tmpscr->flags3&fENEMIESRETURN))
        loadcnt = 10;
        
    for(int i=0; !countguy(tmpscr->enemy[i]) && loadcnt<10; i++)
        ++loadcnt;
        
    // load enemies
    
    //if(true)                    // enemies appear at random places
    //{
    //int set=loadside*9;
    int pos=zc_game_rand()%9;
    int clk=-15,x=0,y=0,fastguys=0;
    int i=0,guycnt=0;
    
    if(FILE *tf = q31_enemy_trace_file())   // diagnostics (ZC_ENEMY_TRACE): the screen's enemies and spawn flags
    {
        fprintf(tf, "%d loadenemies loadcnt %d pos %d pattern %d enemies", frame, loadcnt, pos, tmpscr->pattern);
        for(int k = 0; k < 10; ++k)
            fprintf(tf, " %d", tmpscr->enemy[k]);
        fprintf(tf, "\n");
        for(int sy = 0; sy < 176; sy += 16)
            for(int sx = 0; sx < 256; sx += 16)
            {
                const int f1 = MAPFLAG(sx, sy), f2 = MAPCOMBOFLAG(sx, sy);
                if((f1 >= mfENEMY0 && f1 <= mfENEMY0 + 9) || (f2 >= mfENEMY0 && f2 <= mfENEMY0 + 9) || f1 == 164 || f2 == 164)
                    fprintf(tf, "  flag at %d,%d screen %d combo %d\n", sx, sy, f1, f2);
            }
    }
    
    for(; i<loadcnt && tmpscr->enemy[i]>0; i++)             /* i=0 */
    {
        bool placed=false;
        int t=-1;
        const int preguycount = guys.Count();
        
        // First: enemy combo flags
        const bool q30_flag_all = q30_active();    // 2.55/3.0: the "Enemy (All)" flag (mfENEMYALL, 164) takes any of them
        
        for(int sy=0; sy<176; sy+=16)
        {
            for(int sx=0; sx<256; sx+=16)
            {
                int cflag = MAPFLAG(sx, sy);
                int cflag2 = MAPCOMBOFLAG(sx, sy);
                
                if(((q30_flag_all && (cflag==164 || cflag2==164))||(cflag==mfENEMY0+i)||(cflag2==mfENEMY0+i)) && (!placed))
                {
                    if(!ok2add(tmpscr->enemy[i]))
                        ++loadcnt;
                    else
                    {
                        addenemy(sx,
                                 (is_ceiling_pattern(tmpscr->pattern) && q30_sideview_gravity(tmpscr)) ? -(150+50*guycnt) : sy,
                                 (is_ceiling_pattern(tmpscr->pattern) && !(q30_sideview_gravity(tmpscr))) ? 150+50*guycnt : 0,tmpscr->enemy[i],-15);
                                 
                        if(countguy(tmpscr->enemy[i]))
                            ++guycnt;
                            
                        placed=true;
                        goto placed_enemy;
                    }
                }
            }
        }
        
        // Next: enemy pattern
        if((tmpscr->pattern==pRANDOM || tmpscr->pattern==pCEILING) && !(q30_sideview_gravity(tmpscr)))
        {
            do
            {
                // NES positions
                pos%=9;
                x=stx[loadside][pos];
                y=sty[loadside][pos];
                ++pos;
                ++t;
            }
            while((t< 20) && !is_starting_pos(i,x,y,t));
        }
        
        if(t<0 || t >= 20) // above enemy pattern failed
        {
            // Final chance: find a random position anywhere onscreen
            int randpos = placeenemy(i);
            
            if(randpos>-1)
            {
                x=(randpos&15)<<4;
                y= randpos&0xF0;
            }
            else // All opportunities failed - abort
            {
                --clk;
                continue;
            }
        }
        
        {
            int c=0;
            c=clk;
            
            if(!slowguy(tmpscr->enemy[i]))
                ++fastguys;
            else if(fastguys>0)
                c=-15*(i-fastguys+2);
            else
                c=-15*(i+1);
                
            if(BSZ)
            {
                // Special case for blue leevers
                if(guysbuf[tmpscr->enemy[i]].family==eeLEV && guysbuf[tmpscr->enemy[i]].misc1==1)
                    c=-15*(i+1);
                else
                    c=-15;
            }
            
            if(!ok2add(tmpscr->enemy[i]))
                ++loadcnt;
            else
            {
                addenemy(x,(is_ceiling_pattern(tmpscr->pattern) && q30_sideview_gravity(tmpscr)) ? -(150+50*guycnt) : y,
                         (is_ceiling_pattern(tmpscr->pattern) && !(q30_sideview_gravity(tmpscr))) ? 150+50*guycnt : 0,tmpscr->enemy[i],c);
                         
                if(countguy(tmpscr->enemy[i]))
                    ++guycnt;
            }
            
            placed=true;
        }                                                     // if(t < 20)
        
placed_enemy:
        
        // I don't like this, but it seems to work...
        static bool foundCarrier;
        
        if(i==0)
            foundCarrier=false;
        
        if(placed)
        {
            if(i==0 && tmpscr->enemyflags&efLEADER)
            {
                int index = guys.idFirst(tmpscr->enemy[i],0xFFF);

                // 2.55/3.0: a Lanmola's second segment leads (it dies last), unless qr_NO_LANMOLA_RINGLEADER
                if(index!=-1 && !q30_version_rule(287) && ((enemy*)guys.spr(index))->family == eeLANM)
                {
                    int n = 2;
                    index = -1;

                    for(int g=0; g<guys.Count(); g++)
                        if((guys.spr(g)->id&0xFFF)==(tmpscr->enemy[i]&0xFFF) && !--n)
                        {
                            index = g;
                            break;
                        }
                }
                
                if(index!=-1)
                {
                    ((enemy*)guys.spr(index))->leader = true;
                }
            }
            
            if(!foundCarrier && (hasitem&(4|2)))     // (2.55: a bit test, as hasitem 8 now exists)
            {
                int index = guys.idFirst(tmpscr->enemy[i],0xFFF);
                
                if(index!=-1 && (((enemy*)guys.spr(index))->flags&guy_doesntcount)==0)
                {
                    ((enemy*)guys.spr(index))->itemguy = true;
                    foundCarrier=true;
                }
            }
        }
        
        if(guys.Count() > preguycount)
        {
            if(FILE *tf = q31_enemy_trace_file())
                fprintf(tf, "  placed %d id %d at %d,%d clk %d\n", i, tmpscr->enemy[i], int(guys.spr(guys.Count()-1)->x), int(guys.spr(guys.Count()-1)->y), ((enemy*)guys.spr(guys.Count()-1))->clk);
            q30_npc_spawn_script(guys.spr(guys.Count()-1));   // (2.55/3.0 only)
        }

        --clk;
    }                                                       // for
    
    game->guys[s] = guycnt;
    //} //if(true)
}
