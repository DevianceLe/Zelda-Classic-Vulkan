//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  guys_defend.cpp
//
//  What an enemy does about a hit: shields, defenses, damage and what follows from it.
//  (part of guys.cpp until X.18)
//
//--------------------------------------------------------

#include "guys_local.h"

// Hit the shield(s)?
// Apparently, this function is only used for hookshots...
bool enemy::hitshield(int wpnx, int wpny, int xdir)
{
    if(!(family==eeWALK || family==eeFIRE || family==eeOTHER))
        return false;
        
    bool ret = false;
    
    // TODO: There must be some bitwise operations that can simplify this...
    if(wpny > y) ret = ((flags&inv_front && xdir==down) || (flags&inv_back && xdir==up) || (flags&inv_left && xdir==left) || (flags&inv_right && xdir==right));
    else if(wpny < y) ret = ((flags&inv_front && xdir==up) || (flags&inv_back && xdir==down) || (flags&inv_left && xdir==right) || (flags&inv_right && xdir==left));
    
    // (2.55/3.0: with the hookshot to its left or right, upstream has the side shields the other way round)
    if(q30_active() && wpnx != x)
    {
        const bool l = wpnx < x;
        ret = ret || ((flags&inv_front && xdir==(l ? left : right)) || (flags&inv_back && xdir==(l ? right : left))
                      || (flags&inv_left && xdir==(l ? down : up)) || (flags&inv_right && xdir==(l ? up : down)));
    }
    else if(wpnx < x) ret = ret || ((flags&inv_front && xdir==left) || (flags&inv_back && xdir==right) || (flags&inv_left && xdir==up) || (flags&inv_right && xdir==down));
    else if(wpnx > x) ret = ret || ((flags&inv_front && xdir==right) || (flags&inv_back && xdir==left) || (flags&inv_left && xdir==down) || (flags&inv_right && xdir==up));
    
    return ret;
}

// 2.55/3.0: upstream's conv_edef_unblockable: a weapon's flags for enemies that would block it
// (Q30_UNB_BLOCK) or ignore it (Q30_UNB_IGNR) make those outcomes normal damage, or a plain stun
static int q30_unblocked(int outcome, int unblockable)
{
    switch(outcome)
    {
    case edIGNORE: case edIGNOREL1:
        return (unblockable & Q30_UNB_IGNR) ? int(edNORMAL) : outcome;

    case edSTUNORIGNORE:
        return (unblockable & Q30_UNB_IGNR) ? int(edSTUNONLY) : outcome;

    case edSTUNORCHINK:
        return (unblockable & Q30_UNB_BLOCK) ? int(edSTUNONLY) : outcome;

    case edCHINK: case edCHINKL1: case edCHINKL2: case edCHINKL4: case edCHINKL6: case edCHINKL8:
    case 15:                                        // edCHINKL10
    case 28: case 29: case 30: case 31:             // edLEVELCHINK2-5
        return (unblockable & Q30_UNB_BLOCK) ? int(edNORMAL) : outcome;
    }

    return outcome;
}

// Check defenses without actually acting on them.
bool enemy::candamage(int power, int edef, int unblockable)
{
    const int def = defense[edef];

    // (2.55/3.0: a weapon the defence can't block or ignore gets through; unblockable is 0 for 2.53)
    if(def != edSTUNONLY && q30_unblocked(def, unblockable) != def)
        return true;

    switch(def)
    {
    case edSTUNORCHINK:
    case edSTUNORIGNORE:
    case edSTUNONLY:
    case edCHINK:
    case edIGNORE:
        return false;
        
    case edIGNOREL1:
    case edCHINKL1:
        return power >= 1*zc_hero_dmgmult();
        
    case edCHINKL2:
        return power >= 2*zc_hero_dmgmult();
        
    case edCHINKL4:
        return power >= 4*zc_hero_dmgmult();
        
    case edCHINKL6:
        return power >= 6*zc_hero_dmgmult();
        
    case edCHINKL8:
        return power >= 8*zc_hero_dmgmult();
    }
    
    return true;
}

void q30_enemy_explode(sprite *s, int type);         // q30_scripts_live.h: upstream's sprite::explode
void q30_transform_copy_state(long from, long to);   // q30_scripts_live.h: Rotation and Scale

// 2.55/3.0 quests: upstream's 'Transform' defense (enemy::defendNew, edREPLACE, as of 5b68b5dc6, with
// 01000a268 and the Nov 23 fixes). The enemy turns into attribute 16's enemy (0: the next one), which
// is stunned and flashes for attribute 17's frames (0: 90), and shows attribute 15's effect: a sprite
// (1-255) as big as the enemy, an explosion (-1 to -3), a bomb or super bomb blast for show (-5, -4) or
// one with the enemy's weapon damage (-7, -6). It drops nothing, and the screen's enemy count keeps it.
// A segment or head of the new enemy that can't be made cancels it.
int enemy::q30_transform(int *power)
{
    sclk = 0;
    int new_id = q30_dmisc[0] > 0 ? (int)q30_dmisc[0] : id + 1;

    if(new_id < 0 || new_id >= MAXGUYS)
        new_id = id;

    const int delay_timer = q30_dmisc[1] > 0 ? (int)q30_dmisc[1] : 90;
    int effect_type = (int)dmisc15;
    const int fam = guysbuf[new_id & 0xFFF].family;

    if(fam == eeGLEEOK)
        *power = 0;

    // upstream makes the classes addenemy makes, but nothing for a "None" enemy
    const int first = guys.Count();
    const int made = fam == eeNONE ? 0 : addenemy(int(x), int(y), new_id, clk);

    switch(fam)
    {
    case eeMOLD: case eeLANM: case eeMANHAN: case eeGLEEOK: case eePATRA:
        if(!made)
            return 0;
    }

    if(made)
    {
        enemy *e = (enemy *)guys.spr(first);

        switch(fam)
        {
        case eeGLEEOK:      // (it places itself)
            break;

        case eeWALK: case eeLEV: case eeTEK: case eePEAHAT: case eeZORA: case eeGHINI: case eeKEESE:
        case eeWIZZ: case eePROJECTILE: case eeWALLM: case eeGUY:
            // (made where the old enemy is, which upstream passes on unrounded)
            if(e->x == fix(int(x)))
                e->x = x;

            if(e->y == fix(int(y)))
                e->y = y;

            break;

        default:            // (upstream puts these where the old enemy is after making them)
            e->x = x;
            e->y = y;
        }
    }

    // the new enemy takes over: a Gleeok's heads come after its body, which is the one (01000a268)
    enemy *spawned = NULL;

    if(fam == eeGLEEOK)
    {
        spawned = (enemy *)guys.spr(first);

        for(int i = first; i < guys.Count(); ++i)
            ((enemy *)guys.spr(i))->hclk = delay_timer;
    }
    else if(guys.Count() > 0)
        spawned = (enemy *)guys.spr(guys.Count() - 1);

    if(spawned)
    {
        spawned->count_enemy = true;
        spawned->stunclk = delay_timer;
        spawned->dir = dir;
        q30_transform_copy_state(getUID(), spawned->getUID());
        spawned->angular = angular;
        spawned->angle = angle;
        spawned->itemguy = itemguy;
        spawned->leader = leader;
        spawned->hclk = delay_timer;
        spawned->script_spawned = script_spawned;
        spawned->sclk = 0;
    }

    item_set = 0;   // no drop
    const int fz = q30_fz_px();

    switch(effect_type)
    {
    case -7:
        Lwpns.add(new weapon(x, y - fz, z, wBomb, 0, wdp, 0, -1, getUID(), false));
        break;

    case -6:
        Lwpns.add(new weapon(x, y - fz, z, wSBomb, 0, wdp, 0, -1, getUID(), false));
        break;

    // a blast for show: no power and no item, and not from this enemy (594382d59)
    case -5:
        Lwpns.add(new weapon(x, y - fz, z, wBomb, 0, 0, 0, -1, Link.getUID(), true));
        break;

    case -4:
        Lwpns.add(new weapon(x, y - fz, z, wSBomb, 0, 0, 0, -1, Link.getUID(), true));
        break;

    case -3:
        q30_enemy_explode(this, 1);
        break;

    case -2:
        q30_enemy_explode(this, 2);
        break;

    case -1:
        q30_enemy_explode(this, 0);
        break;

    case 0:
        break;

    default:
    {
        // upstream's dummy weapon: a sparkle of that sprite as big as the enemy (89ac95143), with no
        // hitbox and nothing left unset (e8ffee53a)
        if(effect_type > 255)
            effect_type = 0;

        weapon *w = new weapon(x, y - fz, z, wSSparkle, effect_type, 0, 0, -1, Link.getUID(), true);

        if(!effect_type)
            w->LOADGFX(0);

        w->type = 0;
        w->txsz = txsz > 0 ? txsz : 1;
        w->tysz = tysz > 0 ? tysz : 1;
        w->hyofs = -32768;
        w->ignoreLink = true;
        Lwpns.add(w);
        break;
    }
    }

    yofs = -32768;

    if(fam == eeGLEEOK)
    {
        // (a Gleeok head also takes its Gleeok with it, upstream's parentCore)
        hp = -999;

        if(family == eeGLEEOK && (id & 0xF000))
        {
            sprite *core = ((esGleeok *)this)->parent;

            for(int i = 0; i < guys.Count(); ++i)
            {
                if(guys.spr(i) == core)
                {
                    ((enemy *)core)->hp = -999;
                    break;
                }
            }
        }
    }
    else
        hp = -1000;

    if(currscr < 128)
    {
        const int from = q30_region_sprite_screen(getUID());
        ++game->guys[(currmap<<7)+(from >= 0 ? from : currscr)];
    }

    return 1;
}

// addenemy for enemies another one makes: they belong to its screen (upstream's screen_spawned)
static void q30_add_from(enemy *e, int x, int y, int id, int clk)
{
    const int first = guys.Count(), home = q30_region_sprite_screen(e->getUID());
    addenemy(x, y, id, clk);

    for(int i = first; home >= 0 && i < guys.Count(); ++i)
        q30_region_sprite_set_screen(guys.spr(i)->getUID(), home);
}

// 2.55/3.0: the outcome of a defence as upstream looks it up: edef is a slot by upstream's numbers
// (0-17 are 2.53's, 19 Quake, 20-29 Custom Weapon 1-10, 30-40 Ice to Reflected Fire 2), or, when
// negative, an outcome itself (a weapon's default defence, or a script's in ENEMY_HIT1)
int enemy::q30_outcome(int edef)
{
    if(edef < 0)
        return -edef;

    return edef <= edefSCRIPT ? int(defense[edef]) : q30_npc_slot_defense(getUID(), id & 0xFFF, edef);
}

// 2.55/3.0: upstream's resolveEnemyDefence: the slot of the weapon (or the one it imitates), the
// weapon's own default defence where the enemy has none in it; a weapon without either meets slot 0
int enemy::q30_weapon_edef(weapon *w)
{
    const int imitated = q30_weapon_imitates(w), usedef = q30_weapon_usedefense(w);
    int slot = q30_weapon_defense_slot(imitated ? imitated : w->id);

    if(slot == edefHOOKSHOT && q30_weapon_is_switchhook(w))
        slot = 36;      // edefSwitchHook

    if(usedef > 0 && (slot < 0 || q30_outcome(slot) == edNORMAL))
        return -usedef;

    return slot < 0 ? 0 : slot;
}

// 2.55/3.0's rules against stunning a stunned enemy again (or hitting it with no damage): 0 ignored
// (qr_NO_STUNLOCK_IGNORE, 458), 1 blocked with a clink (qr_NO_STUNLOCK_BLOCK, 209), -1 neither
static int q30_no_stunlock(enemy *e)
{
    if(!e->stunclk)
        return -1;

    if(q30_quest_rule(458))
        return 0;

    if(!q30_quest_rule(209))
        return -1;

    sfx(WAV_CHINK,pan(int(e->x)));
    return 1;
}

bool q30_region_trigger_secrets(int scr);       // q30_regions.cpp

// 2.55/3.0: upstream's enemy::defendNew, with every outcome it has. Returns as defend().
int enemy::q30_defend(int wpnId, int *power, int edef, int unblockable)
{
    const int outcome = q30_unblocked(q30_outcome(edef), unblockable);

    if(shieldCanBlock && !(unblockable & Q30_UNB_SHLD))
    {
        if(outcome == edIGNORE || ((outcome == edIGNOREL1 || outcome == edSTUNORIGNORE) && *power <= 0))
            return 0;

        sfx(WAV_CHINK,pan(int(x)));
        return 1;
    }

    switch(outcome)
    {
    case edNORMAL:
        if(edef != 36 && *power == 0)       // (edefSwitchHook)
        {
            const int r = q30_no_stunlock(this);

            if(r >= 0)
                return r;
        }

        return -1;

    case edSTUNORCHINK:
    case edSTUNORIGNORE:
        if(*power <= 0)
        {
            if(outcome == edSTUNORIGNORE)
                return 0;

            sfx(WAV_CHINK,pan(int(x)));
            return 1;
        }

        //fallthrough
    case edSTUNONLY:
    {
        // (the stun-only outcome looks at the weapon before the rules, the others after)
        const bool chain = (wpnId==wFire || wpnId==wBomb || wpnId==wSBomb || wpnId==wHookshot || wpnId==wSword) && stunclk>=159;

        if(outcome == edSTUNONLY && chain)
            return 1;

        const int r = q30_no_stunlock(this);

        if(r >= 0)
            return r;

        if(chain)
            return 1;

        stunclk=160;
        sfx(WAV_EHIT,pan(int(x)));
        return 1;
    }

    case edCHINKL1: case edCHINKL2: case edCHINKL4: case edCHINKL6: case edCHINKL8:
    case 15:            // edCHINKL10
    case edCHINK:
    {
        // (as in 2.53, each level goes on to the next ones: only the lowest counts)
        const int level = outcome == edCHINKL1 ? 1 : outcome == edCHINKL2 ? 2 : outcome == edCHINKL4 ? 4
                          : outcome == edCHINKL6 ? 6 : outcome == edCHINKL8 ? 8 : 10;

        if(outcome != edCHINK && *power >= level*zc_hero_dmgmult())
            return -1;

        sfx(WAV_CHINK,pan(int(x)));
        return 1;
    }

    case edIGNOREL1:
        return *power > 0 ? -1 : 0;

    case edIGNORE:
        return 0;

    case ed1HKO:
        *power = hp;
        return -2;

    case edQUARTDAMAGE:
        *power = zc_max(1,*power/2);

        //fallthrough
    case edHALFDAMAGE:
        *power = zc_max(1,*power/2);
        return -1;

    case 16: case 17: case 18:      // ed2x, ed3x, ed4x
        *power = zc_max(1, *power*(outcome - 14));
        return -1;

    case 19:            // edHEAL: the hit gives HP (takehit subtracts the power)
        *power = zc_min(0, -*power);
        return -1;

    case 20:            // edTRIGGERSECRETS: its screen's secrets, and the damage
    {
        const int home = q30_region_sprite_screen(getUID());

        if(home < 0 || home == currscr)
            hidden_entrance(0, true, false, -4);
        else
            q30_region_trigger_secrets(home);

        return -1;
    }

    case 26:            // edSPLIT: attribute 4's number of attribute 3's enemies take its place; no item
        for(int q = 0; q < dmisc4; ++q)
            q30_add_from(this, int(x), int(y), dmisc3+0x1000, -15);

        item_set = 0;
        hp = -1000;
        return -1;

    // 'Transform' (edREPLACE)
    case 27:
        return q30_transform(power);

    // 'Explode' (edEXPLODESMALL 33, edEXPLODELARGE 34, edEXPLODEHARMLESS 41): the enemy dies in a bomb
    // (33) or super bomb (34, 41) blast of attribute 4's power, which stays where it is (462b08918) and
    // goes off with the bomb sound (5b96cb2ad); the harmless one starts with no hit box. Only the super
    // bomb one can drop an item.
    case 33: case 34: case 41:
    {
        weapon *ew = new weapon(x, y - q30_fz_px(), z, outcome == 33 ? ewBomb : ewSBomb, 0, dmisc4, dir, -1, getUID(), false);
        Ewpns.add(ew);

        if(outcome == 41)
            ew->hyofs = -32768;

        if(outcome != 34)
            item_set = 0;

        hp = -1000;
        return -1;
    }

    case 46:            // edSUMMON: up to attribute 4 of attribute 3's enemies about the screen, and the damage
    {
        const int r = zc_game_rand(), n = (dmisc4 ? int(r % dmisc4) : 0) + 1;

        for(int q = 0; q < n; ++q)
        {
            const int x2 = 16*((zc_game_rand()%12)+2);
            const int y2 = 16*((zc_game_rand()%7)+2);
            q30_add_from(this, x2, y2, dmisc3+0x1000, -15);
        }

        sfx(get_bit(quest_rules,qr_MORESOUNDS) ? WAV_ZN1SUMMON : WAV_FIRE,pan(int(x)));
        return -1;
    }

    case 51:            // edSWITCH
        return q30_switch_with_enemy(this) ? 1 : 0;
    }

    return -1;          // (the outcomes upstream has names for and does nothing with, Freeze among them)
}

// Do we do damage?
// 0: takehit returns 0
// 1: takehit returns 1
// -1: do damage
int enemy::defend(int wpnId, int *power, int edef, int unblockable)
{
    if(q30_active())
        return q30_defend(wpnId, power, edef, unblockable);

    if(shieldCanBlock)
    {
        switch(defense[edef])
        {
        case edIGNORE:
            return 0;
        case edIGNOREL1:
        case edSTUNORIGNORE:
            if(*power <= 0)
                return 0;
        }
        
        sfx(WAV_CHINK,pan(int(x)));
        return 1;
    }
    
    switch(defense[edef])
    {
    case edSTUNORCHINK:
        if(*power <= 0)
        {
            sfx(WAV_CHINK,pan(int(x)));
            return 1;
        }
        
    case edSTUNORIGNORE:
        if(*power <= 0)
            return 0;
            
    case edSTUNONLY:
        if((wpnId==wFire || wpnId==wBomb || wpnId==wSBomb || wpnId==wHookshot || wpnId==wSword) && stunclk>=159)
            return 1;
            
        stunclk=160;
        sfx(WAV_EHIT,pan(int(x)));
        return 1;
        
    case edCHINKL1:
        if(*power >= 1*zc_hero_dmgmult()) break;
        
    case edCHINKL2:
        if(*power >= 2*zc_hero_dmgmult()) break;
        
    case edCHINKL4:
        if(*power >= 4*zc_hero_dmgmult()) break;
        
    case edCHINKL6:
        if(*power >= 6*zc_hero_dmgmult()) break;
        
    case edCHINKL8:
        if(*power >= 8*zc_hero_dmgmult()) break;
        
    case edCHINK:
        sfx(WAV_CHINK,pan(int(x)));
        return 1;
        
    case edIGNOREL1:
        if(*power > 0)  break;
        
    case edIGNORE:
        return 0;
        
    case ed1HKO:
        *power = hp;
        return -2;
        
    case edQUARTDAMAGE:
        *power = zc_max(1,*power/2);
        
        //fallthrough
    case edHALFDAMAGE:
        *power = zc_max(1,*power/2);
        break;
    }
    
    return -1;
}

// Defend against a particular item class.
int enemy::defenditemclass(int wpnId, int *power)
{
    int def=-1;
    
    switch(wpnId)
    {
        // These first 2 are only used by Gohma... enemy::takehit() has complicated stun-calculation code for these.
    case wBrang:
        def = defend(wpnId, power, edefBRANG);
        break;
        
    case wHookshot:
        def = defend(wpnId, power, edefHOOKSHOT);
        break;
        
        // Anyway...
    case wBomb:
        def = defend(wpnId, power, edefBOMB);
        break;
        
    case wSBomb:
        def = defend(wpnId, power, edefSBOMB);
        break;
        
    case wArrow:
        def = defend(wpnId, power, edefARROW);
        break;
        
    case wFire:
        def = defend(wpnId, power, edefFIRE);
        break;
        
    case wWand:
        def = defend(wpnId, power, edefWAND);
        break;
        
    case wMagic:
        def = defend(wpnId, power, edefMAGIC);
        break;
        
    case wHammer:
        def = defend(wpnId, power, edefHAMMER);
        break;
        
    case wSword:
        def = defend(wpnId, power, edefSWORD);
        break;
        
    case wBeam:
        def = defend(wpnId, power, edefBEAM);
        break;
        
    case wRefBeam:
        def = defend(wpnId, power, edefREFBEAM);
        break;
        
    case wRefMagic:
        def = defend(wpnId, power, edefREFMAGIC);
        break;
        
    case wRefFireball:
        def = defend(wpnId, power, edefREFBALL);
        break;
        
    case wRefRock:
        def = defend(wpnId, power, edefREFROCK);
        break;
        
    case wStomp:
        def = defend(wpnId, power, edefSTOMP);
        break;
        
    case wCByrna:
        def = defend(wpnId, power, edefBYRNA);
        break;
        
    default:
        if(wpnId>=wScript1 && wpnId<=wScript10)
        {
            def = defend(wpnId, power, edefSCRIPT);
        }
        
        break;
    }
    
    return def;
}

// 2.55/3.0 quests (upstream enemy::defendNewInt): ENEMY_HIT1 comes before the defence, and its
// script may change the damage, the defence, the unblockable flags, the weapon type or cancel the hit;
// ENEMY_HIT2 comes after a defence that lets damage through, and may change the damage or cancel it.
// Game->EventData: damage, defence (a slot 0-40, or minus an outcome), unblockable, weapon type,
// nullify, the enemy, the weapon.
int enemy::q30_defend_events(int wpnId, int *power, int edef, weapon *w)
{
    int unblockable = q30_weapon_unblockable(w);

    if(!q30_generic_listening(Z30EV_ENEMY_HIT1) && !q30_generic_listening(Z30EV_ENEMY_HIT2))
        return defend(wpnId, power, edef, unblockable);

    const long uid = getUID(), wuid = w ? w->getUID() : 0;
    long ev[7] = { *power * 10000L, edef * 10000L, unblockable * 10000L, wpnId * 10000L, 0, uid, wuid };
    q30_throw_generic_event(Z30EV_ENEMY_HIT1, ev, 7);
    *power = int(ev[0] / 10000);
    edef = int(ev[1] / 10000);
    unblockable = int(ev[2] / 10000) & 0xFF;
    wpnId = int(ev[3] / 10000);

    if(ev[4] || edef > 40)      // (upstream: a slot past the last one, edefLAST255, cancels it too)
        return 0;

    const int ret = defend(wpnId, power, edef, unblockable);

    if(ret < 0)
    {
        long ev2[7] = { *power * 10000L, edef * 10000L, unblockable * 10000L, wpnId * 10000L, 0, uid, wuid };
        q30_throw_generic_event(Z30EV_ENEMY_HIT2, ev2, 7);
        *power = int(ev2[0] / 10000);

        if(ev2[4])
            return 0;
    }

    return ret;
}

// take damage or ignore it
// -1: damage (if any) dealt
// 1: blocked
// 0: weapon passes through unhindered
int enemy::takehit(weapon *w)
{
    int wpnId = w->id;

    // 2.55/3.0: a weapon imitating another (upstream's useweapon) hits as that one
    if(const int imitated = q30_weapon_imitates(w))
        wpnId = imitated;

    const int q30_wid = wpnId;                          // (the type its defence goes by)
    const int unblockable = q30_weapon_unblockable(w);  // (0 for 2.53 quests)
    int power = w->power;
    int wpnx = w->x;
    int wpny = w->y;
    int enemyHitWeapon = w->parentitem;
    int wpnDir;
    
    // If it's a boomerang that just bounced, use the opposite direction;
    // otherwise, it might bypass a shield. This probably won't handle
    // every case correctly, but it's better than having shields simply
    // not work against boomerangs.
    if(w->id==wBrang && w->misc==1 && w->clk2>=256 && w->clk2<264)
        // (2.55/3.0: a script can give a weapon any direction; one that isn't a direction has no
        // opposite, as upstream 2.55.18, where this read past the table. 2.53 quests: as before.)
        wpnDir = (q30_active() && (w->dir < 0 || w->dir > 7)) ? -1 : oppositeDir[w->dir];
    else
        wpnDir = w->dir;
        
    if(dying || clk<0 || hclk>0 || superman)
    {
        return 0;
    }
    
    int ret = -1;
    
    // This obscure quest rule...
    if(get_bit(quest_rules,qr_BOMBDARKNUTFIX) && (wpnId==wBomb || wpnId==wSBomb))
    {
        double ddir=zc_atan2(double(wpny-y),double(x-wpnx));
        wpnDir=zc_game_rand()&3;
        
        if((ddir<=(((-1)*PI)/4))&&(ddir>(((-3)*PI)/4)))
        {
            wpnDir=down;
        }
        else if((ddir<=(((1)*PI)/4))&&(ddir>(((-1)*PI)/4)))
        {
            wpnDir=right;
        }
        else if((ddir<=(((3)*PI)/4))&&(ddir>(((1)*PI)/4)))
        {
            wpnDir=up;
        }
        else
        {
            wpnDir=left;
        }
    }
    
    int xdir = dir;
    shieldCanBlock=false;
    
    //if (family==eeFLOAT && flags&(inv_front|inv_back_inv_left|inv_right)) xdir=down;
    // (2.55/3.0: a weapon with the flag for it passes enemy shields, and an enemy facing left or right has
    // its left and right shields the other way round, upstream's xdir^(xdir&2?right:left))
    const int q30_turned = (q30_active() && (xdir&2)) ? 1 : 0;

    if(!(unblockable & Q30_UNB_SHLD) && ((wpnId==wHookshot && hitshield(wpnx, wpny, xdir))
            || ((flags&inv_front && wpnDir==(xdir^down)) || (flags&inv_back && wpnDir==(xdir^up)) || (flags&inv_left && wpnDir==(xdir^left^q30_turned)) || (flags&inv_right && wpnDir==(xdir^right^q30_turned))))
      )
        // The hammer should already be dealt with by subclasses (Walker etc.)
    {
        switch(wpnId)
        {
            // Weapons which shields protect against
        case wSword:
        case wWand:
            if(Link.getCharging()>0)
                Link.setAttackClk(Link.getAttackClk()+1); //Cancel charging
                
            //fallthrough
        case wHookshot:
        case wHSHandle:
        case wBrang:
            shieldCanBlock=true;
            break;
            
        case wBeam:
        case wRefBeam:
            // Mirror shielded enemies!
#if 0
            if(false /*flags2&guy_mirror*/ && !get_bit(quest_rules,qr_SWORDMIRROR))
            {
                if(wpnId>wEnemyWeapons)
                    return 0;
                    
                sfx(WAV_CHINK,pan(int(x)));
                return 1;
            }
            
#endif
            
            //fallthrough
        case wRefRock:
        case wRefFireball:
        case wMagic:
#if 0
            if(false /*flags2&guy_mirror*/ && (wpnId!=wRefRock || get_bit(quest_rules,qr_REFLECTROCKS)))
            {
                sfx(WAV_CHINK,pan(int(x)));
                return 3;
            }
            
#endif
            
            if(wpnId>wEnemyWeapons)
                return 0;
                
            //fallthrough
        default:
            // (2.55/3.0: fire sent back burns past an enemy's shield as Link's own does)
            shieldCanBlock=!q30_active() || (wpnId!=Q30W_REFFIRE && wpnId!=Q30W_REFFIRE2);
            break;
            
            // Bombs
        case wSBomb:
        case wBomb:
            // 2.55/3.0: qr_TRUEFIXEDBOMBSHIELD (234), and qr_BOMBSPIERCESHIELD (235)
            if(!q30_quest_rule(234))
                goto hitclock;

            if(!q30_quest_rule(235))
            {
                sfx(WAV_CHINK,pan(int(x)));
                return 0;
            }

            break;
            
            // Weapons which ignore shields
        case wWhistle:
        case wHammer:
            break;
            
            // Weapons which shouldn't be removed by shields
        case wLitBomb:
        case wLitSBomb:
        case wWind:
        case wPhantom:
        case wSSparkle:
        case wBait:
            return 0;
            
        case wFire:
#if 0
            if(false /*flags2&guy_mirror*/)
            {
                sfx(WAV_CHINK,pan(int(x)));
                return 1;
            }
            
#endif
            ;
        }
    }
    
    switch(wpnId)
    {
    case wWhistle:
        // 2.55/3.0: a whistle whose item has flag 2 hits with the item's attribute 5 as its power
        if(q30_active() && enemyHitWeapon > -1 && q30_item_flag(enemyHitWeapon, ITEM_FLAG2))
        {
            w->power = power = itemsbuf[enemyHitWeapon].misc5;
            goto fsparkle;
        }

        return 0;
        
    case wPhantom:
        return 0;
        
    case wLitBomb:
    case wLitSBomb:
    case wBait:
    case wWind:
    case wSSparkle:
        return 0;
        
    case wFSparkle:
    
        // Only take sparkle damage if the sparkle's parent item is not
        // defended against.
        if(enemyHitWeapon > -1)
        {
            int p = 0;
            int f = itemsbuf[enemyHitWeapon].family;
            
            switch(f)
            {
            case itype_arrow:
                if(!candamage(p, edefARROW, unblockable)) return 0;
                
                break;
                
            case itype_cbyrna:
                if(!candamage(p, edefBYRNA, unblockable)) return 0;
                
                break;
                
            case itype_brang:
                if(!candamage(p, edefBRANG, unblockable)) return 0;
                
                break;
                
            default:
                return 0;
            }
        }
        
        wpnId = wSword;
        power = zc_hero_dmgmult()>>1;
        goto fsparkle;
        break;
        
    case wBrang:
    {
        // (defend(), with newer quests' hit events and defences)
        int def = q30_defend_events(wpnId, &power, q30_active() ? q30_weapon_edef(w) : edefBRANG, w);
        
        if(def >= 0) return def;
        
        // Not hurt by 0-damage weapons
        if(!(flags & guy_bhit))
        {
            stunclk=160;

            // 2.55/3.0 without qr_BROKEN_0_DAMAGE_BRANG_HSHOT: the damage its defence left, not the item's
            if(!q30_version_rule(572))
            {
                if(!power)
                    break;

                hp -= power;
                goto hitclock;
            }
            
            if(enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_brang))
            {
                hp -= (enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_brang))*zc_hero_dmgmult();
                goto hitclock;
            }
            
            break;
        }
        
        if(!power)
            hp-=(enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].fam_type : current_item(itype_brang))*zc_hero_dmgmult();
        else
            hp-=power;
            
        goto hitclock;
    }
    
    case wHookshot:
    {
        int def = q30_defend_events(wpnId, &power, q30_active() ? q30_weapon_edef(w) : edefHOOKSHOT, w);
        
        if(def >= 0) return def;

        const bool q30_sw = q30_weapon_is_switchhook(w);    // (2.55/3.0: a switch hook doesn't stun)
        
        if(q30_sw || !(flags & guy_bhit))
        {
            if(!q30_sw)
                stunclk=160;

            if(!q30_version_rule(572))      // (as the boomerang's)
            {
                if(!power)
                    break;

                hp -= power;
                goto hitclock;
            }
            
            if(enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_hookshot))
            {
                hp -= (enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_hookshot))*zc_hero_dmgmult();
                goto hitclock;
            }
            
            break;
        }
        
        if(!power) hp-=(enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].fam_type : current_item(itype_hookshot))*zc_hero_dmgmult();
        else
            hp-=power;
            
        goto hitclock;
    }
    break;
    
    case wHSHandle:
    {
        if(q30_item_data(enemyHitWeapon>-1 ? enemyHitWeapon : current_item_id(itype_hookshot)).flags & ITEM_FLAG1)
            return 0;
            
        bool ignorehookshot = ((defense[edefHOOKSHOT] == edIGNORE) || ((defense[edefHOOKSHOT] == edIGNOREL1 || defense[edefHOOKSHOT] == edSTUNORIGNORE)
                               && (enemyHitWeapon>-1 ? itemsbuf[enemyHitWeapon].power : current_item_power(itype_hookshot)) <= 0));
                               
        // Peahats, Darknuts, Aquamentuses, Pols Voices, Wizzrobes, Manhandlas
        if(!(family==eePEAHAT || family==eeAQUA || family==eeMANHAN || (family==eeWIZZ && !ignorehookshot)
                || (family==eeWALK && dmisc9==e9tPOLSVOICE) || (family==eeWALK && flags&(inv_back|inv_front|inv_left|inv_right))))
            return 0;
            
        power = zc_hero_dmgmult();
        //fallthrough
    }
    
fsparkle:

    default:
        // Work out the defenses! (newer quests: between the ENEMY_HIT generic script events)
    {
        int def = q30_active() ? q30_defend_events(q30_wid, &power, q30_weapon_edef(w), w) : defenditemclass(wpnId, &power);
        
        if(def >= 0)
            return def;
        else if(def == -2)
        {
            ret = 0;
        }
    }
    
    if(!power)
    {
        if(flags & guy_bhit)
            hp-=1;
        else
        {
            // Don't make a long chain of 'stun' hits
            if((wpnId==wFire || wpnId==wBomb || wpnId==wSBomb || wpnId==wSword) && stunclk>0)
                return 1;
                
            stunclk=160;
            break;
        }
    }
    else hp-=power;
    
hitclock:
    hclk=33;
    
    // Use w->dir instead of wpnDir to make sure boomerangs don't push enemies the wrong way
    if((dir&2)==(w->dir&2))
    {
        sclk=(w->dir<<8)+16;
    }
    }
    
    if(((wpnId==wBrang) || (get_bit(quest_rules,qr_NOFLASHDEATH))) && q30_out_of_hp(this))
    {
        fading=fade_blue_poof;
    }
    if ( quest_header_zelda_version >= 0x250 && quest_header_zelda_build > 31 ) //2.53 Gamma 2 and later
    {
	    if( hitsfx > 0 ) //user-set hit sound. 
	    {
		    if (!dying) //don't play the hit sound on death! -Z
			sfx(hitsfx, pan(int(x)));
	    }
	    else sfx(WAV_EHIT, pan(int(x))); //Don't play the hardcoded sound if the user sets a custom one. 
    }
    else //2.50.2 or earlier
    {
	sfx(WAV_EHIT, pan(int(x)));
	sfx(hitsfx, pan(int(x)));
    }
	    
        
    if(family==eeGUY)
        sfx(WAV_EDEAD, pan(int(x)));
        
    // Penetrating weapons
    if((wpnId==wArrow || wpnId==wBeam) && !cannotpenetrate())
    {
        int item=enemyHitWeapon;
        
        if(q30_active())
        {
            // 2.55/3.0: only by the flag of the arrow (1) or sword (3) that made it, or for all of them by
            // qr_ARROWS_ALWAYS_PENETRATE (214) or qr_SWORDBEAMS_ALWAYS_PENETRATE (215)
            const bool arrow = wpnId==wArrow;

            if((item>=0 && q30_item_family(item)==(arrow ? itype_arrow : itype_sword) && q30_item_flag(item, arrow ? ITEM_FLAG1 : ITEM_FLAG3))
                    || q30_quest_rule(arrow ? 214 : 215))
                return 0;
        }
        else if(wpnId==wArrow)
        {
            if(item<0)
                item=current_item_id(itype_arrow);
                
            if(item>=0 && (itemsbuf[item].flags&ITEM_FLAG1))
                return 0;
        }
        
        else
        {
            if(item<0)
                item=current_item_id(itype_sword);
                
            if(item>=0 && (itemsbuf[item].flags&ITEM_FLAG3))
                return 0;
        }
    }
    
    return ret;
}
