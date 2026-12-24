// Script registers and commands of things alive in play, for 2.55/3.0 quests: live enemies
// (npc->), weapons (lweapon->, eweapon->), the Hero, Game-> globals and the ownership of script
// objects (sprite->OwnBitmap() and friends). Ported from upstream 3.0 (ffscript.cpp and
// scripting/types/{npc,lweapon,eweapon,hero,game}.cpp), on the sprite and LinkClass members this
// engine has. Included by ffscript.cpp after q30_scripts_cmds.h; nothing here runs for a 2.53
// quest (its scripts never use these numbers).

#ifndef ZC_Q30_SCRIPTS_LIVE_H
#define ZC_Q30_SCRIPTS_LIVE_H

#include "particles.h"
#include "tiles.h"

int q30_pit_combo();                    // q30_triggers.cpp: the pit Link fell in (upstream's fallCombo)
int q30_drown_combo();                  // and the water he drowns in
void q30_set_drown_combo(int cid);
void q30_set_pit_combo(int cid);
void q30_set_item_slot(int itm, int slot, int force);  // link.cpp: Hero->SetItemSlot()
long q30_item_cooldown(int itm);                       // link.cpp: an item's cooldown (Hero->ItemCooldown[])
void q30_set_item_cooldown(int itm, long v);
long q30_live_state(int what, bool write, long value);  // q30_triggers.cpp: the Hero state kept there (Z30LS_*)
long q30_jump_state(int what, bool write, long value);  // link.cpp: 0 jumps made in the air, 1 coyote time
int q30_guy_defense(int guy, int slot);                // q30_triggers.cpp: an enemy's defense as stored, 0 if none
bool joybtn(int b);                                    // zc_sys.cpp
extern bool button_hold[18];                           // zc_sys.cpp
extern byte lsteps[8];                                 // link.cpp: Link's steps through each 8 pixels (Hero->Steps[])
extern long q30_hero_shove;                            // link.cpp: Hero->ShoveOffset (1/10000ths, upstream's 6.5 to start)
extern long q30_init_shove;                            // q255_init.cpp: the quest's init data shove offset
extern word q30_sprite_z_thresholds[5];                // q255_init.cpp: init data sprite Z thresholds (Game->LayerZThreshold[])
extern long q30_zscript_last_compiled;                 // q255_basic.cpp: the ZScript version its scripts were compiled in

// ---- state upstream's sprites and game keep that 2.53's have no room for --------------------------

static bool zasm30_skip_credits = false;            // Game->SkipCredits (upstream's skip_ending_credits)
static long zasm30_air_drag = 100;                  // Game->Gravity[3] (zinit.air_drag, 0.01 as upstream's default)
// Game->Gravity[0] as written: upstream's zinit.gravity is a long in 1/10000ths, 2.53's a byte in
// 1/100ths (what the physics here use); the script reads back what it wrote while that still holds
static long zasm30_gravity_written = 0;
static bool zasm30_gravity_set = false;
static std::map<long, long> zasm30_ewpn_parent;     // eweapon uid -> parent sprite uid (upstream's sprite::parent)
struct Zasm30ScriptKb { int clk, speed; };          // a script's npc->Knockback() (script_knockback_clk/_speed)
static std::map<long, Zasm30ScriptKb> zasm30_script_kb;
// Objects a sprite owns (sprite->OwnBitmap(), OwnArray() ...): the value a script holds -> the sprite's uid
static std::map<long, long> zasm30_owned;
static BITMAP *zasm30_custom_cursor = NULL;         // Game->SetCustomCursor(): kept (no pointer is shown in play here)
static int zasm30_custom_cursor_fx = 0, zasm30_custom_cursor_fy = 0;
// Fields of live objects 2.53's have no room for, by sprite uid, then register and index (r16, below)
static std::map<long, std::map<long, long> > zasm30_live_fields;
static bool z30_items_overridden = false;           // a script wrote Game->OverrideItems[] (current_item_id asks often)

bool q30_skip_credits() { return zasm30_ffscript_version && zasm30_skip_credits; }

// Every game start, any quest (q30_game_init): Link's steps as 2.53's, whatever a newer quest's
// script wrote to Hero->Steps[] before
static void zasm30_live_game_init()
{
    static const byte steps[8] = { 1, 1, 2, 1, 1, 2, 1, 1 };
    memcpy(lsteps, steps, sizeof(steps));
}
void q30_clear_skip_credits() { zasm30_skip_credits = false; }

static void zasm30_live_reset()
{
    zasm30_skip_credits = false;
    zasm30_air_drag = q30_init_air_drag();
    zasm30_gravity_written = q30_init_gravity();
    zasm30_gravity_set = true;
    zasm30_ewpn_parent.clear();
    zasm30_script_kb.clear();
    zasm30_owned.clear();
    zasm30_live_fields.clear();
    z30_items_overridden = false;
    zasm30_npc_weapdata.clear();
    q30_hero_shove = q30_init_shove;  // (upstream's HeroClass::init)
    q30_set_pit_combo(0);       // (upstream's HeroClass::init)

    if(zasm30_custom_cursor)
        destroy_bitmap(zasm30_custom_cursor);

    zasm30_custom_cursor = NULL;
}

// ---- sprite->Explode() (upstream's sprite::explode and HeroClass::explode) ------------------------

static void z30_explode(sprite *s, int type, bool hero)
{
    // Scripts can set any tile. Like drawing it, exploding one that doesn't exist does nothing.
    if((unsigned)s->tile >= (unsigned)NEWMAXTILES)
        return;

    byte buf[256];
    unpack_tile(newtilebuf, s->tile, s->flip, true);
    memcpy(buf, unpackbuf, 256);

    const int bx = int(s->x), by = int(s->y) - int(s->z) - s->q30_fz_px();
    // (upstream's layer 6, over everything: this engine's particles go up to layer 5)
    const int layer = 5;

    for(int i = 0; i < 16; ++i)
    {
        for(int j = 0; j < 16; ++j)
        {
            if(!buf[i * 16 + j])
                continue;

            particle *p;

            if(type == 0)       // Twilight
            {
                particles.add(new pTwilight(fix(bx + j), fix(by + i), layer, 0, 0, (zc_game_rand() % 8) + i * 4));
                p = (particle *)particles.spr(particles.Count() - 1);
                p->step = 3;

                if(!hero)
                {
                    p->cset = s->cs;
                    p->color = zc_game_rand() % 4 + 1;
                }
            }
            else if(type == 1)  // Sands of Hours
            {
                particles.add(new pTwilight(fix(bx + j), fix(by + i), layer, 1, 2, (zc_game_rand() % 16) + i * 2));
                p = (particle *)particles.spr(particles.Count() - 1);
                p->step = 4;

                if(zc_game_rand() % 10 < 2)
                {
                    p->color = hero ? 1 : zc_game_rand() % 4 + 1;
                    p->cset = hero ? 0 : s->cs;
                }
            }
            else                // explode
            {
                particles.add(new pFaroresWindDust(fix(bx + j), fix(by + i), layer, 6, buf[i * 16 + j], zc_game_rand() % 96));
                p = (particle *)particles.spr(particles.Count() - 1);
                p->angular = true;
                p->angle = zc_game_rand();
                p->step = (((double)j) / 8);
                p->yofs = s->yofs;

                if(!hero)
                {
                    p->color = zc_game_rand() % 4 + 1;
                    p->cset = s->cs;
                }
            }
        }
    }
}

static void z30_explode_command(sprite *s, const char *what, bool hero)
{
    const long mode = get_register(sarg1) / 10000;

    if((unsigned long)mode > 2)
        Z_scripterrlog("Invalid mode (%ld) passed to %s->Explode(int32_t mode)\n", mode, what);
    else if(s)
        z30_explode(s, (int)mode, hero);
}

// guys.cpp's 'Transform' defense (upstream's edREPLACE): its explosions, the old enemy's FakeZ, and
// the Rotation and Scale the new enemy takes over
void q30_enemy_explode(sprite *s, int type)
{
    z30_explode(s, type, false);
}

void q30_transform_copy_state(long from, long to)
{
    const Zasm30SpriteState *a = zasm30_sprite_state_if(from);

    if(a && (a->rotation || a->scale != 100))
    {
        Zasm30SpriteState &b = zasm30_sprite_state(to);
        b.rotation = a->rotation;
        b.scale = a->scale;
    }
}

// ---- npc-> movement (upstream's do_npc_* in scripting/types/npc.cpp) ------------------------------

// The enemy members these need are protected.
class q30_live_enemy_access : public enemy
{
public:
    void var_walk(int r, int h, int s) { variable_walk(r, h, s); }
    void var_walk8(int r, int h, int c, int s) { variable_walk_8(r, h, c, s); }
    void var_walk8(int r, int h, int c, int s, int a, int b, int d, int e) { variable_walk_8(r, h, c, s, a, b, d, e); }
    void halt_walk(int r, int h, int s, int hr, int hc) { halting_walk(r, h, s, hr, hc); }
    void halt_walk8(int r, int h, int c, int s, int hr, int hc) { halting_walk_8(r, h, c, s, hr, hc); }
    void float_walk(int r, int c, fix s) { floater_walk(r, c, s); }
    void float_walk(int r, int c, fix ms, fix ss, int s, int p, int g) { floater_walk(r, c, ms, ss, s, p, g); }
    void fire_breath(bool seek) { FireBreath(seek); }
    bool can_move(int d) { return canmove(d); }
    bool can_move(int d, int special) { return canmove(d, special); }
    bool can_move(int d, fix s, int special) { return canmove(d, s, special); }
    bool can_move(int d, fix s, int special, int a, int b, int c, int e) { return canmove(d, s, special, a, b, c, e); }
    bool walkflag(int dx, int dy, int special) { return m_walkflag(dx, dy, special, -1000, -1000); }
    int get_sclk() { return sclk; }
    void set_sclk(int v) { sclk = v; }
    int get_starting_hp() { return starting_hp; }
    void set_starting_hp(int v) { starting_hp = v; }
};

static q30_live_enemy_access *z30_live_npc(const char *what)
{
    if(GuyH::loadNPC(ri->guyref, what) != SH::_NoError)
        return NULL;

    return (q30_live_enemy_access *)GuyH::getNPC();
}

// The array a movement command takes, or NULL (upstream's ArrayManager am(arrayptr); am.invalid()).
static ZScriptArray *z30_live_array(long ptr)
{
    ZScriptArray &a = ArrayH::getArray(zasm30_aptr(ptr));
    return &a == &INVALIDARRAY ? NULL : &a;
}

// upstream's enemy::scr_canplace on this engine's walkability: every 8 pixels of the hit box
// (with the size given, -1 for its own) and its far edges
static bool z30_npc_canplace(q30_live_enemy_access *e, fix dx, fix dy, int special, int nw, int nh)
{
    const int w = nw > -1 ? nw : e->hxsz, h = nh > -1 ? nh : e->hysz;
    const int bx = int(dx) + e->hxofs, by = int(dy) + e->hyofs;
    const int rx = bx + w - 1, ry = by + h - 1;

    for(int ty = 0; by + ty < ry; ty += 8)
    {
        for(int tx = 0; bx + tx < rx; tx += 8)
            if(e->walkflag(bx + tx, by + ty, special))
                return false;

        if(e->walkflag(rx, by + ty, special))
            return false;
    }

    for(int tx = 0; bx + tx < rx; tx += 8)
        if(e->walkflag(bx + tx, ry, special))
            return false;

    return !e->walkflag(rx, ry, special);
}

// Each frame of an enemy's animation (enemy::animate): a script's knockback moves it (upstream's
// enemy::runKnockback, called at the same point there).
void q30_npc_run_knockback(enemy *en)
{
    if(zasm30_script_kb.empty())
        return;

    std::map<long, Zasm30ScriptKb>::iterator it = zasm30_script_kb.find(en->getUID());

    if(it == zasm30_script_kb.end())
        return;

    Zasm30ScriptKb &kb = it->second;

    if((kb.clk & 0xFF) == 0)
    {
        zasm30_script_kb.erase(it);
        return;
    }

    if(zasm30_npc_state(en)->no_script_kb)
        return;

    q30_live_enemy_access *e = (q30_live_enemy_access *)en;
    const bool old = q30_quest_rule(336);   // qr_OLD_SCRIPTED_KNOCKBACK
    int move = kb.speed;
    const int kb_dir = kb.clk >> 8;
    --kb.clk;

    while(move > 0)
    {
        const int thismove = zc_min(old ? 8 : 4, move);
        move -= thismove;

        if(kb_dir == r_up || kb_dir == l_up || kb_dir == up) e->y -= thismove;
        else if(kb_dir == r_down || kb_dir == l_down || kb_dir == down) e->y += thismove;

        if(kb_dir == l_up || kb_dir == l_down || kb_dir == left) e->x -= thismove;
        else if(kb_dir == r_up || kb_dir == r_down || kb_dir == right) e->x += thismove;

        if(old ? !e->can_move(kb_dir, fix(0), 0) : !z30_npc_canplace(e, e->x, e->y, 0, -1, -1))
        {
            kb.clk = 0;
            e->clk3 = 0;

            // fix to the grid
            if(kb_dir != up && kb_dir != down)
            {
                if(e->x < 0) e->x = 0;
                else if((int(e->x) & 15) > 7) e->x = (int(e->x) & ~15) + 16;
                else e->x = int(e->x) & ~15;
            }

            if(kb_dir != left && kb_dir != right)
            {
                if(e->y < 0) e->y = 0;
                else if((int(e->y) & 15) > 7) e->y = (int(e->y) & ~15) + 16;
                else e->y = int(e->y) & ~15;
            }

            break;
        }
    }
}

// ---- script object ownership (OBJ_OWN_*: sprite->OwnBitmap() and friends) -------------------------
//
// Upstream gives the object to the sprite: from ZScript version 25 (gc) it holds a reference
// until the sprite goes, before that the object is deleted with the sprite. Here an owned object
// is one more root of the collector (zasm30_collect) while its sprite lives; a quest from before
// version 25 (whose bitmaps, files and so on the collector never frees) loses it with the
// sprite, and a local array of a quest from before version 28 (freed at the end of its scope)
// is kept until then. Paldata and RNG objects are never collected here, so owning one changes
// nothing but its end, which they don't have.

static void z30_own_value(long v, long type)
{
    const long uid = zasm30_own_sprite_uid(type);

    if(uid)
    {
        if(!zasm30_owned.count(v))
            zasm30_ref_inc(v);      // (counted, version 28 on)

        zasm30_owned[v] = uid;
    }
}

static void zasm30_own_array(long ptr, long type)
{
    const long p = zasm30_aptr(ptr);

    if(p >= MAX_ZCARRAY_SIZE && p < MAX_ZCARRAY_SIZE * 2)
        return;     // a global array: ignored, as upstream's

    if(!ArrayH::isValid(p))
    {
        Z_scripterrlog("Tried to 'OwnArray()' an invalid array '%ld'\n", p);
        return;
    }

    const long uid = zasm30_own_sprite_uid(type);

    if(!uid)
        return;

    if(!zasm30_owned.count(ptr))
        zasm30_ref_inc(ptr);

    zasm30_owned[ptr] = uid;

    if(zasm30_zscript_version < 28 && p > 0 && p < MAX_ZCARRAY_SIZE)
    {
        zasm30_array_owned[p] = true;      // the end of its scope leaves it (upstream's specOwned)
        zasm30_array_destroyed[p] = false;
    }
}

// deallocateArray: the end of a scope leaves an array a living sprite owns
bool zasm30_live_array_owned(long ptr)
{
    if(zasm30_owned.empty() || zasm30_zscript_version >= 28)
        return false;

    std::map<long, long>::const_iterator it = zasm30_owned.find(ptr * 10000);
    return it != zasm30_owned.end() && z30_sprite(it->second).s != NULL;
}

// zasm30_collect: what living sprites own
void zasm30_mark_owned(std::vector<long> &work)
{
    for(std::map<long, long>::iterator it = zasm30_owned.begin(); it != zasm30_owned.end(); ++it)
        if(z30_sprite(it->second).s)
            zasm30_mark(it->first, work);
}

void zasm30_live_owned_released(long uid);

// A sprite is gone (q30_sprite_destroyed): what it owned is no longer held; before version 25 it
// goes with it, as do the local arrays of a quest from before version 28.
void zasm30_live_sprite_released(long uid)
{
    zasm30_script_kb.erase(uid);
    zasm30_ewpn_parent.erase(uid);
    zasm30_live_fields.erase(uid);
    z30d_npc_weapdata_released(uid);
    zasm30_live_owned_released(uid);
}

// What sprites own now (zasm30_exact_roots).
static void zasm30_owned_ids(std::vector<long> &ids)
{
    for(std::map<long, long>::const_iterator it = zasm30_owned.begin(); it != zasm30_owned.end(); ++it)
        ids.push_back(it->first);
}

// The objects and arrays a sprite owned, released as above; also when an eweapon becomes Link's
// and the script that owned them ends (q30_weapon_left_ewpn_script).
void zasm30_live_owned_released(long uid)
{
    std::vector<long> gone;

    for(std::map<long, long>::iterator it = zasm30_owned.begin(); it != zasm30_owned.end(); )
    {
        if(it->second != uid)
        {
            ++it;
            continue;
        }

        const long v = it->first;
        zasm30_owned.erase(it++);

        if(zasm30_gc_arrays())
        {
            gone.push_back(v);
            continue;
        }

        if(v > 0 && v % 10000 == 0 && (v / 10000 < MAX_ZCARRAY_SIZE || zasm30_heap_slot(v / 10000)))
        {
            const long p = v / 10000;

            if(zasm30_zscript_version < 28)
            {
                if(p < MAX_ZCARRAY_SIZE)
                {
                    zasm30_array_owned[p] = false;

                    if(localRAM[p].Size() != 0)
                        deallocateArray(p);
                }
                else if(zasm30_array_live(p))
                    zasm30_free_array(p);
            }
        }
        else if(!z30_counted())
        {
            if(z30_bitmap_peek(v) && v >= 1000)
                z30_free_bitmap(v);
            else if(Z30File *f = z30_file(v, false))
                z30_file_release(f);
            else if(Z30Dir *d = z30_dir(v))
                z30_dir_release(d);
            else
                zasm30_stacks.erase(v);
        }
    }

    for(size_t n = 0; n < gone.size(); ++n)     // (version 28 on: each owner's reference goes)
        zasm30_ref_dec(gone[n]);
}

// Auto-rotating weapons (lweapon->AutoRotate, eweapon->AutoRotate): their Rotation is set to their
// angle or direction as they turn (upstream's weapon::doAutoRotate, called where upstream calls it:
// a mirror that sends one straight back doesn't turn it, and a Rotation a script writes stays till then).
static double z30_dir_degrees(int d)
{
    static const short deg[8] = { 270, 90, 180, 0, 225, 315, 135, 45 };
    return (d >= 0 && d < 8) ? deg[d] : 0;
}

void q30_weapon_turn(weapon *w, bool by_dir, bool both)
{
    Zasm30SpriteState *st = w ? zasm30_sprite_state_if(w->getUID()) : NULL;

    if(!st || !st->auto_rotate)
        return;

    if(w->angular && (!by_dir || both))
        st->rotation = (long)(int)(w->angle * (180.0 / PI));
    else if(by_dir || both)
        st->rotation = (long)z30_dir_degrees(w->dir);
}

// A shooter combo's auto-rotating weapon (upstream's fire_shooter_wpn), once it is in its list
void q30_weapon_autorotate(sprite *s)
{
    zasm30_sprite_state(s->getUID()).auto_rotate = true;
    q30_weapon_turn((weapon *)s, false, true);
}

// lweapon->Vx / Vy (upstream's LWPNVX / LWPNVY)
static long z30_wpn_v(weapon *w, bool vx)
{
    const long step = (long)floor(double(w->step) * 10000.0 + 0.5);

    if(w->angular)
    {
        // (upstream's zfix product, made a whole number by zfix's int conversion, which rounds)
        const int64_t v = step * int64_t((vx ? zc_cos(w->angle) : zc_sin(w->angle)) * 10000.0 * 10000.0) / 10000;
        return (long)(v / 10000 + (v % 10000) / 5000);
    }

    static const signed char nd[16] = { up, down, left, right, l_up, r_up, l_down, r_down,
                                        up, r_up, right, r_down, down, l_down, left, l_up };
    const int d = (w->dir >= 0 && w->dir < 16) ? nd[w->dir] : -1;

    if(vx)
    {
        if(d == l_up || d == l_down || d == left) return -step;
        if(d == r_down || d == r_up || d == right) return step;
        return 0;
    }

    if(d == l_up || d == r_up || d == up) return -step;
    if(d == l_down || d == r_down || d == down) return step;
    return 0;
}

static void z30_wpn_set_v(weapon *w, bool vx, long value)
{
    const double v = zc_script_num(value);
    double other = z30_wpn_v(w, !vx) / 10000.0;

    if(w->angular)      // (the trig value and the product each cut to 1/10000ths: upstream's zfix)
        other = double(int64_t(floor(double(w->step) * 10000.0 + 0.5)) * int64_t((vx ? zc_sin(w->angle) : zc_cos(w->angle)) * 10000.0) / 10000) / 10000.0;

    const double nvx = vx ? v : other, nvy = vx ? other : v;
    w->angular = true;
    w->angle = zc_atan2(nvy, nvx);
    volatile double xx = nvx * nvx, yy = nvy * nvy;     // (upstream's Distance(), in 1/10000ths)
    w->step = fix(int(sqrt((xx + yy) * 1000000.0) * 10) / 10000.0);

    q30_weapon_turn(w, false, false);
}

// a weapon's FallClk / Drowning write (upstream's: the tile and CSet it had come back as it ends)
static void z30_wpn_clk_write(weapon *w, long &clk, long value)
{
    if(clk != 0 && value == 0)
    {
        w->cs = w->o_cset;
        w->tile = w->o_tile;
    }
    else if(clk == 0 && value != 0)
        w->o_cset = w->cs;

    clk = vbound(value / 10000, 0, 70);
}

// ---- Hero->GetOriginalTile() (upstream's FFScript::getHeroOTile) ----------------------------------

static long z30_hero_otile(long set, long dir)
{
    if(dir < 0 || dir > 3)
    {
        Z_scripterrlog("Invalid direction %ld passed to Hero->GetOriginalTile()\n", dir);
        return 0;
    }

    const int *q = NULL;
    long t = 0;

    switch(set)
    {
    case 0:  t = walkspr[dir][0]; break;
    case 1:  t = stabspr[dir][0]; break;
    case 2:  t = slashspr[dir][0]; break;
    case 3:  t = floatspr[dir][0]; break;
    case 4:  t = swimspr[dir][0]; break;
    case 5:  t = divespr[dir][0]; break;
    case 6:  t = poundspr[dir][0]; break;
    case 7:  t = jumpspr[dir][0]; break;
    case 8:  t = chargespr[dir][0]; break;
    case 9:  t = castingspr[0]; break;
    case 10: t = holdspr[0][0][0]; break;
    case 11: t = holdspr[0][1][0]; break;
    case 12: t = holdspr[1][0][0]; break;
    case 13: t = holdspr[1][1][0]; break;
    case 14: q = q255_hero_sprite(Q255HS_DROWN, dir); break;
    case 15: q = q255_hero_sprite(Q255HS_LAVADROWN, dir); break;
    case 16: q = q255_hero_sprite(Q255HS_SIDESWIM, dir); break;
    case 17: q = q255_hero_sprite(Q255HS_SIDESWIMSLASH, dir); break;
    case 18: q = q255_hero_sprite(Q255HS_SIDESWIMSTAB, dir); break;
    case 19: q = q255_hero_sprite(Q255HS_SIDESWIMPOUND, dir); break;
    case 20: q = q255_hero_sprite(Q255HS_SIDESWIMCHARGE, dir); break;
    case 21: q = q255_hero_sprite(Q255HS_SIDESWIMHOLD, 0); break;      // one hand
    case 22: q = q255_hero_sprite(Q255HS_SIDESWIMHOLD, 1); break;      // two hands
    case 23: q = q255_hero_sprite(Q255HS_SIDESWIMCAST, 0); break;
    case 24: q = q255_hero_sprite(Q255HS_SIDEDROWN, dir); break;
    case 25: q = q255_hero_sprite(Q255HS_REVSLASH, dir); break;
    default: t = 0; break;
    }

    if(q)
        t = q[0];

    return t * 10000;
}

// ---- r16: the rest of the live objects' registers (upstream's eweapon.cpp, lweapon.cpp,
// itemsprite.cpp, npc.cpp, hero.cpp, game.cpp and their arrays) --------------------------------------
//
// Fields upstream's weapons, items, enemies, Hero and game have and 2.53's don't: what a script
// wrote, by sprite uid, register and index. A field never written reads upstream's starting value
// (weapon::weapon, item::item, enemy::enemy, HeroClass::init, zinit).

enum { Z30LF_HERO = -1, Z30LF_GAME = -2 };      // (keys of the Hero's and the game's own)

static long z30_lf_get(long uid, long reg, long idx, long dflt)
{
    std::map<long, std::map<long, long> >::const_iterator s = zasm30_live_fields.find(uid);

    if(s == zasm30_live_fields.end())
        return dflt;

    std::map<long, long>::const_iterator f = s->second.find(reg * 8192 + idx);
    return f == s->second.end() ? dflt : f->second;
}

static void z30_lf_set(long uid, long reg, long idx, long v)
{
    zasm30_live_fields[uid][reg * 8192 + idx] = v;
}

// An enemy's defence 20 to 40 (upstream's edefSCRIPT01 to edefREFFIRE2) as npc->Defense[] and
// ScriptDefense[] have it: a script's, else its data's, as stored. guys.cpp's enemy::defend uses it.
int q30_npc_defense_raw(enemy *e, int slot)
{
    const bool scr = slot >= 20 && slot < 30;
    return (int)(byte)z30_lf_get(e->q30_uid(), scr ? Z30R_NPCSCRDEFENSED : Z30R_NPCDEFENSED, scr ? slot - 20 : slot,
                                 q30_guy_defense(e->id & 0xFFF, slot));
}

// qr_250WRITEEDEFSCRIPT (665): a script's npc->Defense[NPCD_SCRIPT] sets those of all ten script weapons
void q30_npc_script_defenses(enemy *e, int value)
{
    if(!q30_quest_rule(665))
        return;

    for(int n = 0; n < 10; ++n)
        z30_lf_set(e->getUID(), Z30R_NPCSCRDEFENSED, n, (byte)vbound(value, 0, 255));
}

// The playing field's top for draw offsets (qr_OLD_DRAWOFFSET, 319)
static int z30_pfo() { return q30_quest_rule(319) ? playing_field_offset : original_playing_field_offset; }

// what the switch hook's Rise style lifts a sprite being switched (upstream's TotalDyOffs part)
static int z30_hook_rise(sprite *s) { return (s && q30_switch_hooked(s, -1)) ? -q30_switchhook_rise() : 0; }

// An array register's index in [0, size), or false (the read gives 0, the write does nothing).
static bool z30_live_idx(long size, long &n)
{
    n = Z30_INDEX;
    return n >= 0 && n < size;
}

// an item's FallClk / Drowning write (upstream's: its tile and CSet come back as it ends)
static void z30_item_clk_write(item *it, long &clk, long value)
{
    if(clk != 0 && value == 0)
    {
        it->cs = it->o_cset;
        it->tile = it->o_tile;
    }
    else if(clk == 0 && value != 0)
        it->o_cset = it->cs;

    clk = vbound(value / 10000, 0, 70);
}

// lweapon-> and eweapon-> (the same field of each, upstream's weapon members)
enum
{
    Z30W_DROPSET, Z30W_IPICKUP, Z30W_DITEM, Z30W_DSFX, Z30W_DSPR, Z30W_DROWNCMB, Z30W_FALLCMB, Z30W_LIFTH,
    Z30W_LIFTL, Z30W_LIFTT, Z30W_PIERCE, Z30W_SPRITES, Z30W_LRAD, Z30W_LOFS, Z30W_DY, Z30W_BMULT, Z30W_BADD,
    Z30W_NOTRIG, Z30W_HOOKED, Z30W_SPECIAL, Z30W_DROWNCLK, Z30W_VX, Z30W_VY
};

static bool z30_sprite_sink(const Z30Sprite &r, bool water, bool combo, bool write, long value, long &ret)
{
    if(!r.s || (r.kind != Z30S_NPC && r.kind != Z30S_LWPN && r.kind != Z30S_EWPN && r.kind != Z30S_ITEM))
        return false;

    const long uid = r.s->getUID();

    if(r.kind == Z30S_NPC)
    {
        enemy *e = (enemy *)r.s;
        const long reg = water ? Z30R_NPCDROWNCMB : Z30R_NPCFALLCMB;
        const int own = (int)z30_lf_get(uid, reg, 0, 0);

        if(combo && write)
        {
            z30_lf_set(uid, reg, 0, vbound(value / 10000, 0, MAXCOMBOS - 1));
            q30_enemy_set_sink_combo(uid, water, vbound(value / 10000, 0, MAXCOMBOS - 1));
        }
        else if(combo)
            ret = q30_enemy_sink_combo(uid, water, own) * 10000;
        else if(write)
            q30_enemy_set_sink(e, water, vbound(value / 10000, 0, 70), own);
        else
            ret = (water ? q30_enemy_drown_clk(uid) : q30_enemy_fall_clk(uid)) * 10000;

        return true;
    }

    const bool is_item = r.kind == Z30S_ITEM;

    if(combo)
    {
        const long reg = is_item ? (water ? Z30R_ITEMDROWNCMB : Z30R_ITEMFALLCMB) : 1 + (water ? Z30W_DROWNCMB : Z30W_FALLCMB);

        if(write)
            z30_lf_set(uid, reg, 0, vbound(value / 10000, 0, MAXCOMBOS - 1));
        else
            ret = z30_lf_get(uid, reg, 0, 0) * 10000;

        return true;
    }

    Zasm30SpriteState *st = z30_state_of(r.s);
    long &clk = water ? st->drown_clk : st->fall_clk;

    if(!write)
        ret = clk * 10000;
    else if(is_item)
        z30_item_clk_write((item *)r.s, clk, value);
    else
        z30_wpn_clk_write((weapon *)r.s, clk, value);

    return true;
}

// the drop set an enemy's item comes from (itemsprite->DroppedBy)
void q30_note_drop_set(long uid, int set)
{
    z30_lf_set(uid, Z30R_ITEMDROPPEDBY, 0, set);
}

void q30_combo_sprite_at(int x, int y, int spr);   // q30_triggers.cpp: upstream's comboSprite, or clippings (-2 to -4)

// upstream weapon::do_death_fx: what a script set a weapon to leave as it dies (DeathItem,
// DeathDropset, DeathItemPFlags, DeathSprite, DeathSFX), once, as weapon::animate says it's gone
void q30_weapon_death_fx(weapon *w)
{
    const long uid = w->getUID();

    if(zasm30_live_fields.find(uid) == zasm30_live_fields.end())
        return;

    const int x = (int)w->x, y = (int)w->y, z = (int)w->z;
    const long ditem = z30_lf_get(uid, 1 + Z30W_DITEM, 0, -1), dset = z30_lf_get(uid, 1 + Z30W_DROPSET, 0, -1);
    const long pflags = z30_lf_get(uid, 1 + Z30W_IPICKUP, 0, 0), dspr = z30_lf_get(uid, 1 + Z30W_DSPR, 0, -1);
    const long dsfx = z30_lf_get(uid, 1 + Z30W_DSFX, 0, 0);

    if(ditem >= 0 && ditem < q30_items_end())
    {
        item *it = new item(w->x, w->y, w->z, (int)ditem, (int)pflags, 0);
        it->fakez = w->fakez;
        items.add(it);
    }

    if(dset > -1)
    {
        const int itid = select_dropitem((int)dset, x, y);

        if(itid >= 0 && itid < q30_items_end())
        {
            item *it = new item(w->x, w->y, w->z, itid, (int)pflags, 0);
            it->fakez = w->fakez;
            items.add(it);
        }
    }

    q30_combo_sprite_at(x, y - z - w->q30_fz_px(), (int)dspr);

    if(dsfx > 0)
        sfx((int)dsfx, pan(x));

    z30_lf_set(uid, 1 + Z30W_DITEM, 0, -1);     // (upstream clears them: the effects run once)
    z30_lf_set(uid, 1 + Z30W_IPICKUP, 0, 0);
    z30_lf_set(uid, 1 + Z30W_DROPSET, 0, -1);
    z30_lf_set(uid, 1 + Z30W_DSPR, 0, -1);
    z30_lf_set(uid, 1 + Z30W_DSFX, 0, 0);
}

// itemsprite->NoSound and NoHoldSound, as the item is picked up (link.cpp)
bool q30_item_quiet(long uid, bool hold)
{
    return q30_active() && z30_lf_get(uid, hold ? Z30R_ITEMNOHOLDSOUND : Z30R_ITEMNOSOUND, 0, 0) != 0;
}

// Hero->CanFlicker and npc->CanFlicker (upstream's sprite::can_flicker, on to start): off, a hurt sprite
// neither flickers nor flashes
// The flicker colour or transparency passes a script gave an enemy, or Link (NULL); -1 none (link.cpp)
int q30_own_flicker(enemy *e, bool transp)
{
    if(!e)
        return (int)z30_lf_get(Z30LF_HERO, transp ? Z30R_HEROFLICKERTRANSP : Z30R_HEROFLICKERCOLOR, 0, -1);

    return (int)z30_lf_get(e->q30_uid(), transp ? Z30R_NPCFLICKERTRANSP : Z30R_NPCFLICKERCOLOR, 0, -1);
}

// The pickup string and flags a script gave an item sprite; those it didn't are left as they are
bool q30_live_item_string(long uid, int *str, int *flags)
{
    *str = (int)z30_lf_get(uid, Z30R_ITEMPSTRING, 0, *str);
    *flags = (int)z30_lf_get(uid, Z30R_ITEMPSTRINGFLAGS, 0, *flags);
    return true;
}

int q30_respawn_place(int which, bool write, int v);        // link.cpp
int q30_savemenu_special(bool f6, bool write, int v);       // q30_scripts_sys.h
bool q30_hero_can_flicker() { return z30_lf_get(Z30LF_HERO, Z30R_LINKCANFLICKER, 0, 1) != 0; }
bool q30_npc_can_flicker(long uid) { return z30_lf_get(uid, Z30R_NPCCANFLICKER, 0, 1) != 0; }

// ---- Game->OverrideItems[] in the save: an array at the end of game->globalRAM, as Screen->Data[] has one
// (q30_scripts_save.h). Layout: magic, then the 512 values; a game that never sets one has none.
static const long Z30_OVERRIDE_MAGIC = 0x51333056;     // "Q30V"

static ZScriptArray *z30_override_array()
{
    for(size_t i = game ? game->globalRAM.size() : 0; i > 0; --i)
    {
        ZScriptArray &a = game->globalRAM[i - 1];

        if(a.Size() == 513 && a[0] == Z30_OVERRIDE_MAGIC)
            return &a;
    }

    return NULL;
}

static void z30_override_save(long type, long v)
{
    ZScriptArray *a = z30_override_array();

    if(!a)
    {
        if(!game || v == -2)
            return;

        game->globalRAM.resize(game->globalRAM.size() + 1);
        a = &game->globalRAM.back();
        a->Resize(513);
        (*a)[0] = Z30_OVERRIDE_MAGIC;

        for(dword n = 1; n < 513; ++n)
            (*a)[n] = -2;
    }

    (*a)[(dword)type + 1] = v;
}

static void z30_override_load()
{
    ZScriptArray *a = z30_override_array();

    for(long n = 0; a && n < 512; ++n)
        if((*a)[(dword)n + 1] != -2)
        {
            z30_lf_set(Z30LF_GAME, Z30R_GAMEOVERRIDEITEMS, n, vbound((*a)[(dword)n + 1], -1, Q30_MAX_ITEMS - 1));
            z30_items_overridden = true;
        }
}

// Game->OverrideItems[type] (upstream's current_item_id): the item standing for its type, -1 none, -2 not overridden
int q30_override_item(int type)
{
    return z30_items_overridden && type >= 0 && type < 512 ? (int)z30_lf_get(Z30LF_GAME, Z30R_GAMEOVERRIDEITEMS, type, -2) : -2;
}

static bool z30_live_wpn(const long arg, bool write, long value, long &ret)
{
    static const long tab[][3] =
    {
        { Z30R_LWPNDEATHDROPSET, Z30R_EWPNDEATHDROPSET, Z30W_DROPSET }, { Z30R_LWPNDEATHIPICKUP, Z30R_EWPNDEATHIPICKUP, Z30W_IPICKUP },
        { Z30R_LWPNDEATHITEM, Z30R_EWPNDEATHITEM, Z30W_DITEM }, { Z30R_LWPNDEATHSFX, Z30R_EWPNDEATHSFX, Z30W_DSFX },
        { Z30R_LWPNDEATHSPRITE, Z30R_EWPNDEATHSPRITE, Z30W_DSPR }, { Z30R_LWPNDROWNCMB, Z30R_EWPNDROWNCMB, Z30W_DROWNCMB },
        { Z30R_LWPNFALLCMB, Z30R_EWPNFALLCMB, Z30W_FALLCMB }, { -1, Z30R_EWPNLIFTHEIGHT, Z30W_LIFTH },
        { -1, Z30R_EWPNLIFTLEVEL, Z30W_LIFTL }, { -1, Z30R_EWPNLIFTTIME, Z30W_LIFTT },
        { Z30R_LWPNPIERCE, Z30R_EWPNPIERCE, Z30W_PIERCE }, { Z30R_LWPNSPRITES, Z30R_EWPNSPRITES, Z30W_SPRITES },
        { Z30R_LWPNBURNLIGHTRADIUS, Z30R_EWPNBURNLIGHTRADIUS, Z30W_LRAD }, { Z30R_LWPNBURNLIGHTOFFSET, Z30R_EWPNBURNLIGHTOFFSET, Z30W_LOFS },
        { Z30R_LWPNTOTALDYOFFS, Z30R_EWPNTOTALDYOFFS, Z30W_DY }, { Z30R_LWPN_BOUNCE_MULT, Z30R_EWPN_BOUNCE_MULT, Z30W_BMULT },
        { Z30R_LWPN_BOUNCE_ADD, Z30R_EWPN_BOUNCE_ADD, Z30W_BADD }, { Z30R_LWPN_NO_TRIGGERS, Z30R_EWPN_NO_TRIGGERS, Z30W_NOTRIG },
        { Z30R_LWSWHOOKED, Z30R_EWSWHOOKED, Z30W_HOOKED }, { Z30R_LWPNSPECIAL, -1, Z30W_SPECIAL },
        { -1, Z30R_EWPNDROWNCLK, Z30W_DROWNCLK }, { -1, Z30R_EWPNVX, Z30W_VX }, { -1, Z30R_EWPNVY, Z30W_VY },
    };

    int field = -1;
    bool lw = false;

    for(size_t i = 0; i < sizeof(tab) / sizeof(tab[0]) && field < 0; ++i)
        if(tab[i][0] == arg || tab[i][1] == arg)
        {
            field = (int)tab[i][2];
            lw = tab[i][0] == arg;
        }

    if(field < 0)
        return false;

    weapon *w = lw ? z30_lwpn_ref() : z30_ewpn_ref();
    ret = 0;

    if(!w)
        return true;

    const long uid = w->getUID(), reg = 1 + field;  // (the same field of an lweapon and an eweapon)
    long n = 0;

    switch(field)
    {
    case Z30W_DROPSET: case Z30W_DITEM: case Z30W_DSPR:
        if(write)
            z30_lf_set(uid, reg, 0, field == Z30W_DROPSET ? vbound(value / 10000, -1, MAXITEMDROPSETS - 1)
                       : field == Z30W_DITEM ? vbound(value / 10000, -1, Q30_MAX_ITEMS - 1) : vbound(value / 10000, -255, 8191));
        else
            ret = z30_lf_get(uid, reg, 0, -1) * 10000;
        return true;
    case Z30W_IPICKUP: case Z30W_SPECIAL:
        if(write) z30_lf_set(uid, reg, 0, value / 10000);
        else ret = z30_lf_get(uid, reg, 0, 0) * 10000;
        return true;
    case Z30W_DSFX:
        if(write) z30_lf_set(uid, reg, 0, vbound(value / 10000, 0, 1024));
        else ret = z30_lf_get(uid, reg, 0, 0) * 10000;
        return true;
    case Z30W_DROWNCMB: case Z30W_FALLCMB:
        if(write) z30_lf_set(uid, reg, 0, vbound(value / 10000, 0, MAXCOMBOS - 1));
        else ret = z30_lf_get(uid, reg, 0, 0) * 10000;
        return true;
    case Z30W_LIFTH:        // (a zfix, as written)
        if(write) z30_lf_set(uid, reg, 0, value);
        else ret = z30_lf_get(uid, reg, 0, 8 * 10000);
        return true;
    case Z30W_LIFTL: case Z30W_LIFTT:
        if(write) z30_lf_set(uid, reg, 0, vbound(value / 10000, 0, 255));
        else ret = z30_lf_get(uid, reg, 0, field == Z30W_LIFTT ? 16 : 0) * 10000;
        return true;
    case Z30W_PIERCE:
        if(write) z30_lf_set(uid, reg, 0, vbound(value / 10000, -1, 32767));
        else ret = z30_lf_get(uid, reg, 0, -1) * 10000;
        return true;
    case Z30W_SPRITES: case Z30W_LRAD: case Z30W_LOFS:      // WPNSPR_BASE .. WPNSPR_IGNITE_DIVINE
    {
        if(!z30_live_idx(5, n))
            return true;

        // light_rads[WPNSPR_BASE] starts as the weapon's glow radius
        const Zasm30SpriteState *st = zasm30_sprite_state_if(uid);
        const long dflt = (field == Z30W_LRAD && n == 0 && st) ? st->glow_rad : 0;

        if(write)
            z30_lf_set(uid, reg, n, field == Z30W_SPRITES ? vbound(value / 10000, 0, 8191)
                       : field == Z30W_LRAD ? vbound(value / 10000, 0, 255) : value / 10000);
        else
            ret = z30_lf_get(uid, reg, n, dflt) * 10000;
        return true;
    }
    case Z30W_DY:           // read-only
        if(!write)
        {
            const long dy = (long)(int)(w->yofs - z30_pfo());
            ret = (dy + z30_hook_rise(w)) * 10000;
        }
        return true;
    case Z30W_BMULT:
        if(write) z30_lf_set(uid, reg, 0, zc_max(0L, value));
        else ret = z30_lf_get(uid, reg, 0, 0);
        return true;
    case Z30W_BADD:
        if(write) z30_lf_set(uid, reg, 0, value);
        else ret = z30_lf_get(uid, reg, 0, 0);
        return true;
    case Z30W_NOTRIG:
        if(write) z30_lf_set(uid, reg, 0, value != 0);
        else ret = z30_lf_get(uid, reg, 0, 0) ? 10000 : 0;
        return true;
    case Z30W_HOOKED:       // read-only
        if(!write)
            ret = q30_switch_hooked(w, -1) ? 10000 : 0;
        return true;
    case Z30W_DROWNCLK:
        if(write) z30_wpn_clk_write(w, z30_state_of(w)->drown_clk, value);
        else ret = z30_state_of(w)->drown_clk * 10000;
        return true;
    case Z30W_VX: case Z30W_VY:
        if(write) z30_wpn_set_v(w, field == Z30W_VX, value);
        else ret = z30_wpn_v(w, field == Z30W_VX);
        return true;
    }

    return true;
}

// itemsprite->
static bool z30_live_item(const long arg, bool write, long value, long &ret)
{
    switch(arg)
    {
    case Z30R_ITEMFORCEGRAB: case Z30R_ITEMGRAVITY: case Z30R_ITEMACLK: case Z30R_ITEMDIR: case Z30R_ITEMDROPPEDBY:
    case Z30R_ITEMDROWNCLK: case Z30R_ITEMDROWNCMB: case Z30R_ITEMENGINEANIMATE: case Z30R_ITEMFAKEJUMP: case Z30R_ITEMFAKEZ:
    case Z30R_ITEMFALLCLK: case Z30R_ITEMFALLCMB: case Z30R_ITEMLEVEL: case Z30R_ITEMNOHOLDSOUND: case Z30R_ITEMNOSOUND:
    case Z30R_ITEMPICKUPEXSTATE: case Z30R_ITEMPSTRINGFLAGS: case Z30R_ITEMSCRIPTUID: case Z30R_ITEMTYPE: case Z30R_ITMSWHOOKED:
        break;
    default:
        return false;
    }

    item *it = z30_item_ref();
    ret = 0;

    if(!it)
        return true;

    const long uid = it->getUID();
    const int id = vbound(it->id & 0xFFF, 0, Q30_MAX_ITEMS - 1);
    Zasm30SpriteState *st = zasm30_item_state(it);

    switch(arg)
    {
    case Z30R_ITEMFORCEGRAB:    // (upstream's set_forcegrab: a falling or drowning item is saved)
        if(write)
        {
            q30_set_autograb(uid, value != 0);

            if(value)
                st->fall_clk = st->drown_clk = 0;
        }
        else ret = q30_autograbbed(uid) ? 10000 : 0;
        return true;
    case Z30R_ITEMNOSOUND: case Z30R_ITEMNOHOLDSOUND:
        if(write) z30_lf_set(uid, arg, 0, value != 0);
        else ret = z30_lf_get(uid, arg, 0, 0) ? 10000 : 0;
        return true;
    case Z30R_ITEMGRAVITY:
        if(write) z30_flag_set(st->move_flags, 0, 11, value != 0);
        else ret = (st->move_flags & 1) ? 10000 : 0;
        return true;
    case Z30R_ITEMACLK:
        if(write) it->aclk = value / 10000;
        else ret = it->aclk * 10000;
        return true;
    case Z30R_ITEMDIR:
        if(write) it->dir = value / 10000;
        else ret = it->dir * 10000;
        return true;
    case Z30R_ITEMDROPPEDBY:
        if(write) z30_lf_set(uid, arg, 0, vbound(value / 10000, -1, 255));
        else ret = z30_lf_get(uid, arg, 0, -1) * 10000;
        return true;
    case Z30R_ITEMPICKUPEXSTATE:    // (the one a trigger's item has too)
        if(write) q30_note_item_exstate(uid, vbound(value / 10000, -1, 31));
        else ret = q30_item_exstate(uid) * 10000;
        return true;
    case Z30R_ITEMDROWNCLK:
        if(write) z30_item_clk_write(it, st->drown_clk, value);
        else ret = st->drown_clk * 10000;
        return true;
    case Z30R_ITEMFALLCLK:
        if(write) z30_item_clk_write(it, st->fall_clk, value);
        else ret = st->fall_clk * 10000;
        return true;
    case Z30R_ITEMDROWNCMB: case Z30R_ITEMFALLCMB:
        if(write) z30_lf_set(uid, arg, 0, vbound(value / 10000, 0, MAXCOMBOS - 1));
        else ret = z30_lf_get(uid, arg, 0, 0) * 10000;
        return true;
    case Z30R_ITEMENGINEANIMATE:
        if(write) st->engine_animate = value != 0;
        else ret = st->engine_animate ? 10000 : 0;
        return true;
    case Z30R_ITEMFAKEJUMP:
        if(write) it->fakefall = z30_fake_jump_write(value);
        else ret = z30_fake_jump_read(it->fakefall);
        return true;
    case Z30R_ITEMFAKEZ:    // (whole pixels, as upstream's item setter)
        if(write) it->fakez = zc_max(0L, (value / 10000) * 10000);
        else ret = q30_quest_rule(644) ? it->fakez : (it->fakez / 10000) * 10000;     // qr_SPRITEXY_IS_FLOAT
        return true;
    case Z30R_ITEMTYPE:     // (upstream's item::type and lvl start as the item's data)
        if(write) z30_lf_set(uid, arg, 0, value / 10000);
        else ret = z30_lf_get(uid, arg, 0, itemsbuf[id].family) * 10000;
        return true;
    case Z30R_ITEMLEVEL:
        if(write) z30_lf_set(uid, arg, 0, value / 10000);
        else ret = z30_lf_get(uid, arg, 0, itemsbuf[id].fam_type) * 10000;
        return true;
    case Z30R_ITEMPSTRINGFLAGS:
    {
        long pickup = 0;
        int mode = 0, pstring = 0, psflags = 0;
        q30_item_pickup_info(id, &pickup, &mode, &pstring, &psflags);

        if(write) z30_lf_set(uid, arg, 0, vbound(value / 10000, 0, 214748));
        else ret = z30_lf_get(uid, arg, 0, psflags) * 10000;
        return true;
    }
    case Z30R_ITEMSCRIPTUID:
        if(!write) ret = uid;
        return true;
    case Z30R_ITMSWHOOKED:
        if(!write) ret = q30_switch_hooked(it, -1) ? 10000 : 0;
        return true;
    }

    return true;
}

// An enemy's own weapon sprite and firing sounds (upstream's enemy::wpnsprite, firesfx and
// firesfx_secondary): the enemy editor's until a script gives it others.
int q30_npc_wpnsprite(sprite *e)
{
    return z30_lf_get(e->q30_uid(), Z30R_NPCWEAPSPRITE, 0, q30_guy_wpnsprite(e->id & 0xFFF));
}

int q30_npc_firesfx(sprite *e, bool secondary)
{
    const Q30GuyData *g = q30_guy_data(e->id & 0xFFF);
    return z30_lf_get(e->q30_uid(), secondary ? Z30R_NPCFIRESFXSECONDARY : Z30R_NPCFIRESFX, 0,
                      !g ? 0 : secondary ? g->firesfx_secondary : g->firesfx);
}

// upstream's GetDefaultWeaponSprite: the sprite of each weapon, -1 for one without
static long z30_default_wpnsprite(long w)
{
    static const signed char hero[] =   // wNone to lwMax
    {
        0, 0, 1, 4, 9, 75, 7, 8, 10, 12, 45, 14, 15, 16, 45, 13, 16, 17, 18, 25, 26, 28, 27, 29, 32, 33, -1, 87, 1, 45, 45
    };
    static const signed char enemies[] =    // wEnemyWeapons to ewFireball2
    {
        17, 17, 19, 4, 20, 18, 21, 78, 79, 76, 77, 80, 35, 36, 81, 82, 83, 17
    };

    if(w >= 0 && w < (long)sizeof(hero))
        return hero[w];
    if(w >= wEnemyWeapons && w < wEnemyWeapons + (long)sizeof(enemies))
        return enemies[w - wEnemyWeapons];
    if(w >= wScript1 && w <= wScript10)     // qr_WRITING_NPC_WEAPON_UNIQUE_SPRITES
        return q30_quest_rule(668) ? 246 + w - wScript1 : 0;

    switch(w)   // (weapons 2.53 doesn't have)
    {
    case 41: return 83;             // wIce
    case 53: return 10;             // wRefArrow
    case 54: case 55: return 12;    // wRefFire, wRefFire2
    }

    return -1;
}

// upstream's GetDefaultWeaponSFX
static long z30_default_wpnsfx(long w)
{
    switch(w)
    {
    case ewFireTrail: case ewFlame: case ewFlame2Trail: case ewFlame2: return WAV_FIRE;
    case ewWind: case ewMagic: return WAV_WAND;
    case ewIce: return WAV_ZN1ICE;
    case ewRock: return WAV_ZN1ROCK;
    case ewFireball: case ewFireball2: return WAV_ZN1FIREBALL;
    }

    return -1;
}

// A script wrote npc->Weapon (ffscript.cpp): the enemy's sprite and sound go with it when the
// quest's rules say so.
void q30_npc_weapon_written(sprite *e, long weapon)
{
    if(q30_quest_rule(666))     // qr_SETENEMYWEAPONSPRITESONWPNCHANGE
        z30_lf_set(e->getUID(), Z30R_NPCWEAPSPRITE, 0, z30_default_wpnsprite(weapon));

    if(q30_quest_rule(691))     // qr_SETENEMYWEAPONSOUNDSONWPNCHANGE
        z30_lf_set(e->getUID(), Z30R_NPCFIRESFX, 0, z30_default_wpnsfx(weapon));
}

// npc->
static bool z30_live_npc_reg(const long arg, bool write, long value, long &ret)
{
    long dflt_none = -10000;    // what upstream's GET_NPC_VAR_INT gives for no enemy

    switch(arg)
    {
    case Z30R_NPCCANFLICKER: case Z30R_NPCDROWNCMB: case Z30R_NPCFALLCMB: case Z30R_NPCSWHOOKED: case Z30R_NPC_SUMMONER_PARENT:
    case Z30R_NPC_WEAPONDATA: case Z30R_NPCPARENTUID: case Z30R_NPCHASITEM: case Z30R_NPCSCRDEFENSED:
        dflt_none = 0;
        break;
    case Z30R_NPCDEATHEXSTATE: case Z30R_NPCFADING: case Z30R_NPCFIRESFXSECONDARY: case Z30R_NPCFLICKERCOLOR:
    case Z30R_NPCFLICKERTRANSP: case Z30R_NPCFROZEN: case Z30R_NPCFROZENCSET: case Z30R_NPCFROZENTILE: case Z30R_NPCGRAVITY:
    case Z30R_NPCMOVESTATUS: case Z30R_NPCORIGINALHP: case Z30R_NPCSLIDECLK: case Z30R_NPCSUPERMAN: case Z30R_NPCTOTALDYOFFS:
    case Z30R_NPCFIRESFX: case Z30R_NPCWEAPSPRITE:
        break;
    case Z30R_NPCDEFENSED:      // (2.53's indexes stay with ffscript.cpp; upstream's go to 40, or count back)
        if(!zasm30_size_probe && Z30_INDEX >= 0 && Z30_INDEX <= edefSCRIPT)
            return false;
        dflt_none = z30_array_default(-10000);
        break;
    default:
        return false;
    }

    q30_live_enemy_access *e = (q30_live_enemy_access *)z30_npc_ref();
    ret = dflt_none;

    if(!e)
        return true;

    const long uid = e->getUID();
    ret = 0;

    switch(arg)
    {
    case Z30R_NPCCANFLICKER:
        if(write) z30_lf_set(uid, arg, 0, value != 0);
        else ret = z30_lf_get(uid, arg, 0, 1) ? 10000 : 0;
        return true;
    case Z30R_NPCDROWNCMB: case Z30R_NPCFALLCMB:
        if(write)
        {
            z30_lf_set(uid, arg, 0, vbound(value / 10000, 0, MAXCOMBOS - 1));
            q30_enemy_set_sink_combo(uid, arg == Z30R_NPCDROWNCMB, vbound(value / 10000, 0, MAXCOMBOS - 1));
        }
        else ret = q30_enemy_sink_combo(uid, arg == Z30R_NPCDROWNCMB, (int)z30_lf_get(uid, arg, 0, 0)) * 10000;
        return true;
    case Z30R_NPCSWHOOKED:
        if(!write) ret = q30_switch_hooked(e, -1) ? 10000 : 0;
        return true;
    case Z30R_NPCPARENTUID:     // (a uid, not *10000; a sprite that's gone reads 0)
        if(write)
            z30_lf_set(uid, arg, 0, (value && z30_sprite(value).s != NULL) ? value : 0);
        else
        {
            const long p = z30_lf_get(uid, arg, 0, 0);
            ret = (p && z30_sprite(p).s != NULL) ? p : 0;
        }
        return true;
    case Z30R_NPC_SUMMONER_PARENT:      // (the enemy that summoned it, whose minions its limits count)
        if(write)
            e->q30_summoner = (value && guys.getByUID(value) != NULL) ? value : 0;
        else
            ret = (e->q30_summoner && guys.getByUID(e->q30_summoner) != NULL) ? e->q30_summoner : 0;
        return true;
    case Z30R_NPC_WEAPONDATA:   // a weapondata object of the enemy's own weap_data (upstream's wdata_type::npc)
        if(!write)
            ret = Z30_REF(WEAPDATA) = z30d_weapdata_view(Z30D_WDV_NPC, uid);
        return true;
    case Z30R_NPCHASITEM:
        if(write) e->itemguy = (value / 10000) != 0;
        else ret = e->itemguy ? 10000 : 0;
        return true;
    case Z30R_NPCSCRDEFENSED:   // edefSCRIPT01 .. edefSCRIPT10: the enemy's data, as stored
    {
        long n;

        if(!z30_live_idx(10, n))
            return true;

        if(write)
            z30_lf_set(uid, arg, n, (byte)(value / 10000));
        else
            ret = q30_npc_defense_raw(e, 20 + (int)n) * 10000;
        return true;
    }
    // npc->Defense[] past 2.53's: upstream's edefLAST250 to edefREFFIRE2 (40), the enemy's data as
    // stored; 20-29 (edefSCRIPT01-10) are ScriptDefense[]'s. A negative index counts back from 41.
    case Z30R_NPCDEFENSED:
    {
        long n;

        if(!z30_array_index(Z30_INDEX, 41, n))
        {
            if(!write)
                ret = z30_array_default(-10000);
            return true;
        }

        const long key = (n >= 20 && n < 30) ? Z30R_NPCSCRDEFENSED : arg, k = key == arg ? n : n - 20;

        if(n <= edefSCRIPT)
        {
            if(!write)
                ret = e->defense[n] * 10000;
            else
            {
                e->defense[n] = (byte)vbound(value / 10000, 0, 255);

                if(n == edefSCRIPT)
                    q30_npc_script_defenses(e, (int)(value / 10000));
            }
        }
        else if(write)
            z30_lf_set(uid, key, k, (byte)vbound(value / 10000, 0, 255));
        else
            ret = z30_lf_get(uid, key, k, q30_guy_defense(e->id & 0xFFF, (int)n)) * 10000;
        return true;
    }
    case Z30R_NPCDEATHEXSTATE:      // (the one a trigger's enemy has too)
        if(write) q30_note_enemy_exstate(uid, vbound(value / 10000, -1, 31));
        else ret = q30_enemy_exstate(uid) * 10000;
        return true;
    case Z30R_NPCFADING:
        if(write) e->fading = vbound(value / 10000, 0, 4);
        else ret = e->fading * 10000;
        return true;
    case Z30R_NPCFIRESFX: case Z30R_NPCFIRESFXSECONDARY:
        if(write) z30_lf_set(uid, arg, 0, vbound(value / 10000, 0, 255));
        else ret = q30_npc_firesfx(e, arg == Z30R_NPCFIRESFXSECONDARY) * 10000;
        return true;
    case Z30R_NPCWEAPSPRITE:
        if(write) z30_lf_set(uid, arg, 0, vbound(value / 10000, 0, Z30_LAST_SPRITE));
        else ret = q30_npc_wpnsprite(e) * 10000;
        return true;
    case Z30R_NPCFLICKERCOLOR: case Z30R_NPCFLICKERTRANSP:
        if(write) z30_lf_set(uid, arg, 0, vbound(value / 10000, -1, 255));
        else ret = z30_lf_get(uid, arg, 0, -1) * 10000;
        return true;
    case Z30R_NPCFROZEN: case Z30R_NPCFROZENCSET: case Z30R_NPCFROZENTILE:     // (the enemy's own, guys.cpp)
    {
        int &v = arg == Z30R_NPCFROZEN ? e->q30_frozenclock : arg == Z30R_NPCFROZENCSET ? e->q30_frozencset : e->q30_frozentile;
        if(write) v = value / 10000;
        else ret = v * 10000L;
        return true;
    }
    case Z30R_NPCGRAVITY:
    {
        Zasm30SpriteState *st = zasm30_npc_state(e);
        if(write) z30_flag_set(st->move_flags, 0, 16, value != 0);
        else ret = (st->move_flags & 1) ? 10000 : 0;
        return true;
    }
    case Z30R_NPCMOVESTATUS:
        if(write) e->movestatus = (byte)vbound(value / 10000, 0, 3);
        else ret = e->movestatus * 10000;
        return true;
    case Z30R_NPCORIGINALHP:
        if(write) e->set_starting_hp(value / 10000);
        else ret = e->get_starting_hp() * 10000;
        return true;
    case Z30R_NPCSLIDECLK:
        if(write) e->set_sclk(value / 10000);
        else ret = e->get_sclk() * 10000;
        return true;
    case Z30R_NPCSUPERMAN:
        if(write) e->superman = value / 10000;
        else ret = e->superman * 10000;
        return true;
    case Z30R_NPCTOTALDYOFFS:   // read-only
        if(!write) ret = ((long)(int)(e->yofs - z30_pfo()) + z30_hook_rise(e)) * 10000;
        return true;
    }

    return true;
}

// Hero-> (the state q30_triggers.cpp keeps: q30_live_state)
enum
{
    Z30LS_PULLDIR, Z30LS_PULLCLK, Z30LS_ICECMB, Z30LS_SCRICECMB, Z30LS_ICEVX, Z30LS_ICEVY, Z30LS_ICEENTRY, Z30LS_ICEMENTRY,
    Z30LS_SLIDING, Z30LS_LIFTCLK, Z30LS_LIFTTCLK, Z30LS_LIFTHEIGHT, Z30LS_LIFTFLAGS, Z30LS_SWCLK, Z30LS_SWMAX, Z30LS_FORCEDRESPAWN
};


// upstream's HeroClass::getFlashingCSet (the Hero's CSet as he flashes)
static long z30_hero_flashing_cset()
{
    long cs = zasm30_hero_script_cset > -1 ? zasm30_hero_script_cset : 6;

    if(!get_bit(quest_rules, qr_LINKFLICKER) && Link.getHClk())
        cs += (Link.getHClk() >> 1) & 3;

    return cs;
}

// upstream's HeroClass::getHammerState: 1 to 3 as the hammer comes down, 0 with no hammer out
static long z30_hero_hammer_state()
{
    if(Lwpns.idFirst(wHammer) < 0)
        return 0;

    const int clk = Link.getAttackClk();
    return clk >= 15 ? 3 : clk >= 13 ? 2 : 1;
}

static bool z30_live_hero(const long arg, bool write, long value, long &ret)
{
    long n = 0;
    ret = 0;

    switch(arg)
    {
    case Z30R_CLOCKCLK:
        if(write) clockclk = vbound(value / 10000, 0, 214748);
        else ret = clockclk * 10000;
        return true;
    case Z30R_HEROCOYOTETIME:
        if(write)
        {
            long v = value / 10000;
            q30_jump_state(1, true, (v < 0 || v > 65535) ? 65535 : v);
        }
        else ret = q30_jump_state(1, false, 0) * 10000;
        return true;
    case Z30R_HERODROWNCMB:
        if(write) q30_set_drown_combo(vbound(value / 10000, 0, MAXCOMBOS - 1));
        else ret = q30_drown_combo() * 10000;
        return true;
    case Z30R_HEROFLASHINGCSET:
        if(!write) ret = z30_hero_flashing_cset() * 10000;
        return true;
    case Z30R_HEROFLICKERCOLOR: case Z30R_HEROFLICKERTRANSP:
        if(write) z30_lf_set(Z30LF_HERO, arg, 0, value / 10000);
        else ret = z30_lf_get(Z30LF_HERO, arg, 0, -1) * 10000;
        return true;
    case Z30R_HEROFORCEDRESPAWN:
        if(write) q30_live_state(Z30LS_FORCEDRESPAWN, true, value != 0);
        else ret = q30_live_state(Z30LS_FORCEDRESPAWN, false, 0) ? 10000 : 0;
        return true;
    case Z30R_HEROHAMMERSTATE: case Z30R_HERO_HAMMER_POS:   // read-only
        if(!write) ret = z30_hero_hammer_state() * 10000;
        return true;
    case Z30R_HEROHEALTHBEEP:
        if(write)
        {
            heart_beep_timer = vbound(value / 10000, -4, 255);

            if(heart_beep_timer > -1)
                cont_sfx(WAV_ER);
            else
                stop_sfx(WAV_ER);
        }
        else ret = heart_beep ? heart_beep_timer * 10000 : 0;
        return true;
    case Z30R_HEROICECMB: case Z30R_HEROSLIDING: case Z30R_HEROSWITCHTIMER: case Z30R_HEROSWITCHMAXTIMER:  // read-only
        if(!write)
            ret = q30_live_state(arg == Z30R_HEROICECMB ? Z30LS_ICECMB : arg == Z30R_HEROSLIDING ? Z30LS_SLIDING
                                 : arg == Z30R_HEROSWITCHTIMER ? Z30LS_SWCLK : Z30LS_SWMAX, false, 0) * 10000;
        return true;
    case Z30R_HEROICEENTRYFRAMES: case Z30R_HEROICEENTRYMAXFRAMES:
    {
        const int w = arg == Z30R_HEROICEENTRYFRAMES ? Z30LS_ICEENTRY : Z30LS_ICEMENTRY;
        if(write) q30_live_state(w, true, vbound(value / 10000, 0, 255));
        else ret = q30_live_state(w, false, 0) * 10000;
        return true;
    }
    case Z30R_HEROICEVX: case Z30R_HEROICEVY:   // (zfix, as written)
        ret = q30_live_state(arg == Z30R_HEROICEVX ? Z30LS_ICEVX : Z30LS_ICEVY, write, value);
        return true;
    case Z30R_HEROSCRICECMB:
        if(write) q30_live_state(Z30LS_SCRICECMB, true, vbound(value / 10000, -1, MAXCOMBOS));
        else ret = q30_live_state(Z30LS_SCRICECMB, false, 0) * 10000;
        return true;
    case Z30R_HEROJUMPCOUNT:
        if(write) q30_jump_state(0, true, value / 10000);
        else ret = q30_jump_state(0, false, 0) * 10000;
        return true;
    case Z30R_HEROLIFTHEIGHT:
        ret = q30_live_state(Z30LS_LIFTHEIGHT, write, value);
        return true;
    case Z30R_HEROLIFTMAXTIMER: case Z30R_HEROLIFTTIMER:
    {
        const int w = arg == Z30R_HEROLIFTTIMER ? Z30LS_LIFTCLK : Z30LS_LIFTTCLK;
        if(write) q30_live_state(w, true, value / 10000);
        else ret = q30_live_state(w, false, 0) * 10000;
        return true;
    }
    case Z30R_HEROLIFTFLAGS:    // NUM_LIFTFL (4) bits
    {
        if(!z30_live_idx(4, n))
            return true;

        long bits = q30_live_state(Z30LS_LIFTFLAGS, false, 0);

        if(write)
        {
            z30_flag_set(bits, n, 4, value != 0);
            q30_live_state(Z30LS_LIFTFLAGS, true, bits);
        }
        else ret = z30_flag_get(bits, n, 4) ? 10000 : 0;
        return true;
    }
    case Z30R_HERONOSTEPFORWARD:
        if(write) q30_hero_nostep = value != 0;
        else ret = q30_hero_nostep ? 10000 : 0;
        return true;
    case Z30R_LINKCANFLICKER:
        if(write) z30_lf_set(Z30LF_HERO, arg, 0, value / 10000 != 0);
        else ret = q30_hero_can_flicker() ? 10000 : 0;
        return true;
    case Z30R_HEROPULLCLK:
        if(write) q30_live_state(Z30LS_PULLCLK, true, value / 10000);
        else ret = q30_live_state(Z30LS_PULLCLK, false, 0) * 10000;
        return true;
    case Z30R_HEROPULLDIR:      // read-only
        if(!write) ret = q30_live_state(Z30LS_PULLDIR, false, 0) * 10000;
        return true;
    // The respawn point's place (upstream's respawn_dmap and _scr)
    case Z30R_HERORESPAWNDMAP:
        if(write) q30_respawn_place(0, true, vbound(value / 10000, 0, MAXDMAPS - 1));
        else ret = q30_respawn_place(0, false, 0) * 10000;
        return true;
    case Z30R_HERORESPAWNSCR:
        if(write) q30_respawn_place(1, true, vbound(value / 10000, 0, 0x7F));
        else ret = q30_respawn_place(1, false, 0) * 10000;
        return true;
    case Z30R_HERORESPAWNDMSCR:
    {
        const int off = DMaps[q30_respawn_place(0, false, 0)].xoff;
        if(write) q30_respawn_place(1, true, vbound(value / 10000 + off, 0, 0x7F));
        else ret = (q30_respawn_place(1, false, 0) - off) * 10000;
        return true;
    }
    case Z30R_HERORESPAWNX: case Z30R_HERORESPAWNY:
        if(write)
            Link.q30_set_respawn(arg == Z30R_HERORESPAWNX ? fix(value / 10000.0) : fix(Link.getEntryX()),
                                 arg == Z30R_HERORESPAWNY ? fix(value / 10000.0) : fix(Link.getEntryY()));
        else ret = (arg == Z30R_HERORESPAWNX ? Link.getEntryX() : Link.getEntryY()) * 10000;
        return true;
    case Z30R_HEROSHOVEOFFSET:
        if(write) q30_hero_shove = vbound(value, 0L, 16L * 10000);
        else ret = q30_hero_shove;
        return true;
    case Z30R_HEROSTEPS:        // lsteps[8]
        if(z30_live_idx(8, n))
        {
            if(write) lsteps[n] = (byte)(value / 10000);
            else ret = lsteps[n] * 10000;
        }
        return true;
    case Z30R_HEROTOTALDYOFFS:  // read-only
        if(!write) ret = 10000 * ((long)(int)(Link.getYOfs() - z30_pfo()) + z30_hook_rise(&Link));
        return true;
    case Z30R_HERO_ITEMBOX_HEIGHT: case Z30R_HERO_ITEMBOX_WIDTH: case Z30R_HERO_ITEMBOX_XOFF: case Z30R_HERO_ITEMBOX_YOFF:
    {
        const int i = arg == Z30R_HERO_ITEMBOX_XOFF ? 0 : arg == Z30R_HERO_ITEMBOX_YOFF ? 1 : arg == Z30R_HERO_ITEMBOX_WIDTH ? 2 : 3;

        if(write) q30_live_state(16 + i, true, i < 2 ? vbound(value / 10000, -128, 127) : vbound(value / 10000, 0, 255));
        else ret = q30_live_state(16 + i, false, 0) * 10000;
        return true;
    }
    case Z30R_LINKDEFENCE:      // (the Hero's defences: kept for the script)
        if(z30_live_idx(256, n))
        {
            if(write) z30_lf_set(Z30LF_HERO, arg, n, value / 10000);
            else ret = z30_lf_get(Z30LF_HERO, arg, n, 0) * 10000;
        }
        return true;
    case Z30R_HEROITEMCOOLDOWN: // (the engine's, link.cpp)
        if(z30_live_idx(Q30_MAX_ITEMS, n))
        {
            if(write) q30_set_item_cooldown((int)n, value / 10000);
            else ret = q30_item_cooldown((int)n) * 10000;
        }
        return true;
    case Z30R_LINKENGINEANIMATE:
        if(write) z30_lf_set(Z30LF_HERO, arg, 0, value != 0);
        else ret = z30_lf_get(Z30LF_HERO, arg, 0, 1) ? 10000 : 0;
        return true;
    case Z30R_LINKGRAVITY:
        if(write) z30_flag_set(zasm30_hero_move_flags, 0, 11, value != 0);
        else ret = (zasm30_hero_move_flags & 1) ? 10000 : 0;
        return true;
    }

    return false;
}

static long zasm30_saved_portal_count();        // q30_scripts_sys.h
static long zasm30_saved_portal_uid(long i);

// Game->
static bool z30_live_game(const long arg, bool write, long value, long &ret)
{
    long n = 0;
    ret = 0;

    switch(arg)
    {
    // upstream's own version (3.0, as this engine plays it)
    case Z30R_ZELDABUILD: if(!write) ret = 61 * 10000; return true;
    case Z30R_ZELDABETA: if(!write) ret = 120 * 10000; return true;
    case Z30R_ZELDABETATYPE: if(!write) ret = 3 * 10000; return true;   // (release)
    case Z30R_ZSCRIPTVERSION: if(!write) ret = q30_zscript_last_compiled * 10000; return true;
    case Z30R_GAMEMAXMAPS: if(!write) ret = map_count * 10000; return true;
    case Z30R_GAMENUMMESSAGES: if(!write) ret = (msg_count - 1) * 10000; return true;
    case Z30R_GAMENUMASUB: case Z30R_GAMENUMPSUB: case Z30R_GAMENUMOSUB: case Z30R_GAMENUMMSUB:
    {
        const int list = arg == Z30R_GAMENUMASUB ? 0 : arg == Z30R_GAMENUMPSUB ? 1 : arg == Z30R_GAMENUMOSUB ? 2 : 3;

        if(write)
            z30_sub_set_count(list, value);
        else
            ret = (long)zasm30_subs[list].size() * 10000;
        return true;
    }
    case Z30R_GAMEASUBOPEN: case Z30R_GAMEMSUBOPEN:     // (scripts don't run here while a subscreen is open)
        return true;
    case Z30R_GAMEMAXCHEAT:
        // (kept in the save, as upstream; the cheats' own menu still asks for the quest's codes)
        if(write)
        {
            game->set_cheat((byte)vbound(value / 10000, 0, 4));
            cheat = zc_min((int)cheat, (int)game->get_cheat());
        }
        else ret = zc_max((int)game->get_cheat(), (int)cheat) * 10000;
        return true;
    case Z30R_GAMEMOUSECURSOR:  // (no game cursor is shown here: kept for the script)
        if(write) z30_lf_set(Z30LF_GAME, arg, 0, value / 10000);
        else ret = z30_lf_get(Z30LF_GAME, arg, 0, 1) * 10000;     // ZCM_BLANK
        return true;
    case Z30R_GAME_SAVEMENU_F6: case Z30R_GAME_SAVEMENU_GAMEOVER:
        if(write) q30_savemenu_special(arg == Z30R_GAME_SAVEMENU_F6, true, value / 10000);
        else ret = q30_savemenu_special(arg == Z30R_GAME_SAVEMENU_F6, false, 0) * 10000;
        return true;
    case Z30R_TYPINGMODE:
        if(write) z30_lf_set(Z30LF_GAME, arg, 0, arg == Z30R_TYPINGMODE ? (value != 0) : value / 10000);
        else ret = z30_lf_get(Z30LF_GAME, arg, 0, 0) * (arg == Z30R_TYPINGMODE ? 10000 : 10000);
        return true;
    case Z30R_DISABLEDITEM:     // (game->items_off, MAXITEMS of them)
        if(z30_live_idx(Q30_MAX_ITEMS, n))
        {
            if(n >= MAXITEMS)
            {
                if(write) z30_lf_set(Z30LF_GAME, arg, n, value != 0);
                else ret = z30_lf_get(Z30LF_GAME, arg, n, 0) ? 10000 : 0;
            }
            else if(write)
            {
                game->items_off[n] = value != 0;
                removeFromItemCache(itemsbuf[n].family);
            }
            else ret = game->items_off[n] ? 10000 : 0;
        }
        return true;
    case Z30R_JOYPADPRESS:      // read-only
        if(!write && z30_live_idx(32, n))
            ret = zc_session_value(SV_PAD + (int)n, joybtn((int)n)) ? 10000 : 0;
        return true;
    case Z30R_BUTTONHELD:       // (raw values, as upstream's)
        if(z30_live_idx(18, n))
        {
            if(write) button_hold[n] = value != 0;
            else ret = button_hold[n] ? 1 : 0;
        }
        return true;
    case Z30R_GAMEMISCSPR:
        if(z30_live_idx(256, n))
        {
            if(write) q30_set_misc_sprite((int)n, vbound(value / 10000, 0, 8191));
            else ret = q30_misc_sprite((int)n) * 10000;
        }
        return true;
    case Z30R_GAMEOVERRIDEITEMS:    // by item type (itype_max); -2 none
        if(z30_live_idx(512, n))
        {
            if(write)
            {
                const long v = value / 10000;
                z30_lf_set(Z30LF_GAME, arg, n, (v < -1 || v >= Q30_MAX_ITEMS) ? -2 : v);
                z30_items_overridden = true;
                z30_override_save(n, (v < -1 || v >= Q30_MAX_ITEMS) ? -2 : v);
            }
            else ret = z30_lf_get(Z30LF_GAME, arg, n, -2) * 10000;
        }
        return true;
    case Z30R_SAVEDPORTALCOUNT:     // read-only
        if(!write) ret = zasm30_saved_portal_count() * 10000;
        return true;
    case Z30R_GAME_SAVED_PORTALS:   // read-only, the uids themselves
        if(!write && z30_live_idx(zasm30_saved_portal_count(), n))
            ret = zasm30_saved_portal_uid(n);
        return true;
    case Z30R_GAMELAYERZTHRESHOLDS:     // zinit.sprite_z_thresholds
        if(z30_live_idx(5, n))
        {
            if(write) q30_sprite_z_thresholds[n] = (word)(value / 10000);
            else ret = q30_sprite_z_thresholds[n] * 10000;
        }
        return true;
    }

    return false;
}

static bool zasm30_live_more(const long arg, bool write, long value, long &ret)
{
    return z30_live_wpn(arg, write, value, ret) || z30_live_item(arg, write, value, ret) || z30_live_npc_reg(arg, write, value, ret)
           || z30_live_hero(arg, write, value, ret) || z30_live_game(arg, write, value, ret);
}

// ---- registers ---------------------------------------------------------------------------------

static bool zasm30_live_get(const long arg, long &ret)
{
    if(zasm30_live_more(arg, false, 0, ret))
        return true;

    switch(arg)
    {
    // Hero
    case Z30R_HEROFALLCMB: ret = q30_pit_combo() * 10000; return true;
    case Z30R_HEROFALLCLK: ret = q30_pit_falling() ? Link.q30_drown_clk() * 10000 : 0; return true;
    case Z30R_HERODROWNCLK:
        ret = (Link.getAction() == drowning && !q30_pit_falling()) ? Link.q30_drown_clk() * 10000 : 0;
        return true;
    case Z30R_LINKOTILE: ret = z30_hero_otile(Z30_INDEX, ri->d[1] / 10000); return true;
    case Z30R_LINKOFLIP: ret = 0; return true;     // Hero->GetOriginalFlip(): never implemented upstream, always 0
    case Z30R_SETITEMSLOT:
        Z_scripterrlog("Hero->SetItemSlot(): Not supported.\n");
        ret = 0;
        return true;

    // Game->
    case Z30R_INCQST:
    {
        const int newqst = game->get_quest() < 255 ? game->get_quest() + 1 : 1;    // 255 is a custom quest

        if(newqst < 11)
        {
            ret = newqst * 10000;
            Quit = qINCQST;
        }
        else
            ret = -10000;

        return true;
    }
    case Z30R_SKIPCREDITS: ret = zasm30_skip_credits ? 10000 : 0; return true;
    case Z30R_GAMEGRAVITY:
    {
        long n;

        if(!z30_array_index(Z30_INDEX, 4, n))
        {
            ret = -10000;
            return true;
        }

        switch(n)
        {
        case 0:
            ret = (zasm30_gravity_set && zinit.gravity == (byte)vbound(zasm30_gravity_written / 100, 0, 255))
                  ? zasm30_gravity_written : (long)zinit.gravity * 100;
            break;
        case 1:  ret = (long)zinit.terminalv * 100; break;
        case 2:  ret = (long)zinit.jump_link_layer_threshold * 10000; break;
        default: ret = zasm30_air_drag; break;
        }

        return true;
    }
    case Z30R_GAMEMISCSFX:
    {
        long n;     // (256 of them, upstream's sfxMAX)
        ret = z30_array_index(Z30_INDEX, 256, n) ? q30_misc_sfx(n) * 10000 : -10000;
        return true;
    }

    // npc->
    case Z30R_NPCCOLLISION:
    {
        const long type = Z30_INDEX;
        ret = 0;

        if(GuyH::loadNPC(ri->guyref, "npc->Collision()") == SH::_NoError && (type < 0 || type > 6))
            Z_scripterrlog("Invalid object type (%ld) passed to npc->Collision(int32_t type, int32_t ptr)\n", type);
        return true;
    }
    case Z30R_NPCSUBMERGED:
    {
        enemy *e = z30_npc_ref();

        // a wizzrobe that has gone (upstream's submerge(), whose submerged stays false under
        // qr_OLD_WIZZROBE_SUBMERGING, 354)
        if(!e)
            ret = -10000;
        else
            ret = (e->family == eeWIZZ && e->hxofs >= 1000 && !q30_quest_rule(354)) ? 10000 : 0;
        return true;
    }
    case Z30R_NPCENGINEANIMATE:
    case Z30R_LWPNENGINEANIMATE:
    case Z30R_EWPNENGINEANIMATE:
    {
        sprite *s = arg == Z30R_NPCENGINEANIMATE ? (sprite *)z30_npc_ref() : arg == Z30R_LWPNENGINEANIMATE ? (sprite *)z30_lwpn_ref()
                    : (sprite *)z30_ewpn_ref();
        Zasm30SpriteState *st = z30_sprite_st(z30_sprite(s ? s->getUID() : 0));
        ret = st ? (st->engine_animate ? 10000 : 0) : (arg == Z30R_NPCENGINEANIMATE ? -10000 : 0);
        return true;
    }
    case Z30R_NPCDROWNCLK:
    {
        enemy *e = z30_npc_ref();
        ret = e ? q30_enemy_drown_clk(e->getUID()) * 10000 : 0;
        return true;
    }
    case Z30R_NPCRINGLEAD:
    {
        enemy *e = z30_npc_ref();
        ret = (e && e->leader) ? 10000 : 0;
        return true;
    }

    // lweapon-> and eweapon->
    case Z30R_LWPNUSEDEFENCE: ret = zasm30_store_get(arg, ri->lwpn, 0) * 10000; return true;
    case Z30R_LWPNAUTOROTATE: { Zasm30SpriteState *st = z30_state_of(z30_lwpn_ref()); ret = (st && st->auto_rotate) ? 10000 : 0; return true; }
    case Z30R_LWPNGRAVITY: { Zasm30SpriteState *st = z30_state_of(z30_lwpn_ref()); ret = (st && (st->move_flags & 1)) ? 10000 : 0; return true; }
    case Z30R_LWPNDROWNCLK: { Zasm30SpriteState *st = z30_state_of(z30_lwpn_ref()); ret = st ? st->drown_clk * 10000 : 0; return true; }
    case Z30R_EWPNFALLCLK: { Zasm30SpriteState *st = z30_state_of(z30_ewpn_ref()); ret = st ? st->fall_clk * 10000 : 0; return true; }
    case Z30R_LWPNFALLCLK: { Zasm30SpriteState *st = z30_state_of(z30_lwpn_ref()); ret = st ? st->fall_clk * 10000 : 0; return true; }
    case Z30R_LWPNVX:
    case Z30R_LWPNVY:
    {
        weapon *w = z30_lwpn_ref();
        ret = w ? z30_wpn_v(w, arg == Z30R_LWPNVX) : 0;
        return true;
    }
    case Z30R_EWPNPARENTUID:
    {
        ret = 0;

        if(weapon *w = z30_ewpn_ref())
        {
            std::map<long, long>::const_iterator it = zasm30_ewpn_parent.find(w->getUID());

            if(it != zasm30_ewpn_parent.end() && z30_sprite(it->second).s)
                ret = it->second;
        }
        return true;
    }
    }

    return false;
}

static bool zasm30_live_set(const long arg, const long value)
{
    long unused;

    if(zasm30_live_more(arg, true, value, unused))
        return true;

    switch(arg)
    {
    // Hero
    case Z30R_HEROFALLCMB: q30_set_pit_combo(vbound(value / 10000, 0, MAXCOMBOS - 1)); return true;
    case Z30R_HEROFALLCLK: q30_set_pit_fall_clk(value / 10000); return true;
    case NPCTYPE:       // npc->Type = v (a 2.53 quest's write does nothing, as ever)
        if(zasm30_ffscript_version)
        {
            if(enemy *e = z30_npc_ref())
                e->family = value / 10000;
        }
        return true;
    case Z30R_HERODROWNCLK:
        q30_set_water_drown_clk(value / 10000);
        return true;
    case Z30R_LINKOTILE:
    case Z30R_LINKOFLIP: return true;
    case Z30R_SETITEMSLOT:
        // item, slot, force: force is the value being set
        q30_set_item_slot(vbound(Z30_INDEX, -1, Q30_MAX_ITEMS - 1), ri->d[1] / 10000, value / 10000);
        return true;

    // Game->
    case Z30R_INCQST: return true;
    case Z30R_SKIPCREDITS: zasm30_skip_credits = (value / 10000) != 0; return true;
    case Z30R_GAMEGRAVITY:
    {
        long n;

        if(!z30_array_index(Z30_INDEX, 4, n))
            return true;

        switch(n)
        {
        case 0:
            zinit.gravity = (byte)vbound(value / 100, 0, 255);
            zasm30_gravity_written = value;
            zasm30_gravity_set = true;
            break;
        case 1:  zinit.terminalv = (word)(value / 100); break;
        case 2:  zinit.jump_link_layer_threshold = (byte)(value / 10000); break;
        default: zasm30_air_drag = value; break;
        }

        return true;
    }
    case Z30R_GAMEMISCSFX:
    {
        long n;

        if(z30_array_index(Z30_INDEX, 256, n))
            q30_set_misc_sfx(n, vbound(value / 10000, 0, 65535));
        return true;
    }

    // npc->
    case Z30R_NPCCOLLISION:
    case Z30R_NPCSUBMERGED: return true;
    case Z30R_NPCENGINEANIMATE:
    case Z30R_LWPNENGINEANIMATE:
    case Z30R_EWPNENGINEANIMATE:
    {
        sprite *s = arg == Z30R_NPCENGINEANIMATE ? (sprite *)z30_npc_ref() : arg == Z30R_LWPNENGINEANIMATE ? (sprite *)z30_lwpn_ref()
                    : (sprite *)z30_ewpn_ref();

        if(Zasm30SpriteState *st = z30_sprite_st(z30_sprite(s ? s->getUID() : 0)))
            st->engine_animate = arg == Z30R_NPCENGINEANIMATE ? (value / 10000) != 0 : value != 0;
        return true;
    }
    case Z30R_NPCDROWNCLK:
    {
        if(enemy *e = z30_npc_ref())
            q30_enemy_set_sink(e, true, vbound(value / 10000, 0, 70), (int)z30_lf_get(e->getUID(), Z30R_NPCDROWNCMB, 0, 0));
        return true;
    }
    case Z30R_NPCFALLCLK:
    {
        if(enemy *e = z30_npc_ref())
            q30_enemy_set_sink(e, false, vbound(value / 10000, 0, 70), (int)z30_lf_get(e->getUID(), Z30R_NPCFALLCMB, 0, 0));
        return true;
    }
    case Z30R_NPCRINGLEAD:
        if(enemy *e = z30_npc_ref())
            e->leader = (value / 10000) != 0;
        return true;

    // lweapon-> and eweapon->
    case Z30R_LWPNUSEDEFENCE:
        if(z30_lwpn_ref())
            zasm30_store_set(arg, ri->lwpn, 0, vbound(value / 10000, 0, 255));
        return true;
    case Z30R_LWPNAUTOROTATE:
        if(weapon *w = z30_lwpn_ref())
        {
            Zasm30SpriteState *st = z30_state_of(w);
            st->auto_rotate = value != 0;
            q30_weapon_turn(w, false, true);
        }
        return true;
    case Z30R_LWPNGRAVITY:
        if(Zasm30SpriteState *st = z30_state_of(z30_lwpn_ref()))
            z30_flag_set(st->move_flags, 0, 32, value != 0);
        return true;
    case Z30R_LWPNDROWNCLK:
        if(weapon *w = z30_lwpn_ref())
            z30_wpn_clk_write(w, z30_state_of(w)->drown_clk, value);
        return true;
    case Z30R_EWPNFALLCLK:
        if(weapon *w = z30_ewpn_ref())
            z30_wpn_clk_write(w, z30_state_of(w)->fall_clk, value);
        return true;
    case Z30R_LWPNFALLCLK:
        if(weapon *w = z30_lwpn_ref())
            z30_wpn_clk_write(w, z30_state_of(w)->fall_clk, value);
        return true;
    case Z30R_LWPNVX:
    case Z30R_LWPNVY:
        if(weapon *w = z30_lwpn_ref())
            z30_wpn_set_v(w, arg == Z30R_LWPNVX, value);
        return true;
    case Z30R_EWPNPARENTUID:
        if(weapon *w = z30_ewpn_ref())
        {
            if(value && z30_sprite(value).s)
                zasm30_ewpn_parent[w->getUID()] = value;
            else
                zasm30_ewpn_parent.erase(w->getUID());
        }
        return true;
    }

    return false;
}

// ---- commands ----------------------------------------------------------------------------------

static bool zasm30_live_command(word cmd)
{
    switch(cmd)
    {
    // sprite->Explode()
    case Z30C_LINKEXPLODER: z30_explode_command(&Link, "Hero", true); return true;
    case Z30C_NPCEXPLODER:
    {
        const long mode = get_register(sarg1) / 10000;

        if((unsigned long)mode > 2)
            Z_scripterrlog("Invalid mode (%ld) passed to npc->Explode(int32_t mode)\n", mode);
        else if(GuyH::loadNPC(ri->guyref, "npc->Explode()") == SH::_NoError)
            z30_explode(GuyH::getNPC(), (int)mode, false);
        return true;
    }
    case Z30C_ITEMEXPLODER: z30_explode_command(z30_item_ref(), "item", false); return true;
    case Z30C_LWEAPONEXPLODER: z30_explode_command(z30_lwpn_ref(), "lweapon", false); return true;
    case Z30C_EWEAPONEXPLODER: z30_explode_command(z30_ewpn_ref(), "eweapon", false); return true;

    // Game->GetNPC("name"): the enemy id of that name, -1 if none
    case Z30C_GETNPCBYNAME:
    {
        std::string name;
        long num = -1;
        ArrayH::getString(zasm30_aptr(get_register(sarg1)), name, 256);

        for(int q = 0; q < MAXGUYS; ++q)
        {
            if(guy_string[q] && !strcmp(name.c_str(), guy_string[q]))
            {
                num = q;
                break;
            }
        }

        set_register(sarg1, num * 10000);
        return true;
    }

    // Game->SetCustomCursor(bitmap, fx, fy, recolor, scale)
    case Z30C_GAMESETCUSTOMCURSOR:
    {
        const long ptr = SH::read_stack(SPR + 4);
        BITMAP *b = z30_bitmap(ptr);

        if(!b)
            Z_scripterrlog("Game->SetCustomCursor(): invalid bitmap %ld\n", ptr);
        else
        {
            if(zasm30_custom_cursor)
                destroy_bitmap(zasm30_custom_cursor);

            zasm30_custom_cursor = create_bitmap_ex(8, b->w, b->h);
            blit(b, zasm30_custom_cursor, 0, 0, 0, 0, b->w, b->h);
            zasm30_custom_cursor_fx = SH::read_stack(SPR + 3) / 10000;
            zasm30_custom_cursor_fy = SH::read_stack(SPR + 2) / 10000;
        }
        return true;
    }

    // npc-> movement
    case Z30C_NPCVARWALK:
    case Z30C_NPCVARWALK8:
    case Z30C_NPCHALTWALK:
    case Z30C_NPCHALTWALK8:
    case Z30C_NPCFLOATWALK:
    {
        ZScriptArray *a = z30_live_array(get_register(sarg1));

        if(!a)
            return true;

        q30_live_enemy_access *e = z30_live_npc("npc->Walk()");

        if(!e)
            return true;

        const long sz = (long)a->Size();
        long v[8];

        for(int n = 0; n < 8; ++n)
            v[n] = n < sz ? (*a)[n] / 10000 : 0;

        if(cmd == Z30C_NPCVARWALK && sz == 3) e->var_walk(v[0], v[1], v[2]);
        else if(cmd == Z30C_NPCVARWALK8 && sz == 4) e->var_walk8(v[0], v[1], v[2], v[3]);
        else if(cmd == Z30C_NPCVARWALK8 && sz == 8) e->var_walk8(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
        else if(cmd == Z30C_NPCHALTWALK && sz == 5) e->halt_walk(v[0], v[1], v[2], v[3], v[4]);
        else if(cmd == Z30C_NPCHALTWALK8 && sz == 6) e->halt_walk8(v[0], v[1], v[2], v[3], v[4], v[5]);
        else if(cmd == Z30C_NPCFLOATWALK && sz == 3) e->float_walk(v[0], v[1], fix(v[2]));
        else if(cmd == Z30C_NPCFLOATWALK && sz == 7) e->float_walk(v[0], v[1], fix(v[2]), fix(v[3]), v[4], v[5], v[6]);
        else Z_scripterrlog("Invalid array size: %ld\n", sz);
        return true;
    }
    case Z30C_NPCFIREBREATH:
    {
        const bool seek = get_register(sarg1) != 0;

        if(q30_live_enemy_access *e = z30_live_npc("npc->BreathAttack()"))
            e->fire_breath(seek);
        return true;
    }
    case Z30C_NPCCANMOVE:
    {
        const long ptr = get_register(sarg1);
        q30_live_enemy_access *e = z30_live_npc("npc->CanMove()");
        ZScriptArray *a = e ? z30_live_array(ptr) : NULL;

        if(!a)
            return true;

        const long sz = (long)a->Size();
        long v[7];

        for(int n = 0; n < 7; ++n)
            v[n] = n < sz ? (*a)[n] / 10000 : 0;

        if(sz == 1) set_register(sarg1, e->can_move(v[0]) ? 10000 : 0);
        else if(sz == 2) set_register(sarg1, e->can_move(v[0], (int)v[1]) ? 10000 : 0);
        else if(sz == 3) set_register(sarg1, e->can_move(v[0], fix(v[1]), v[2]) ? 10000 : 0);
        else if(sz == 7) set_register(sarg1, e->can_move(v[0], fix(v[1]), v[2], v[3], v[4], v[5], v[6]) ? 10000 : 0);
        else
        {
            Z_scripterrlog("Invalid array size (%ld) passed to npc->CanMove(). The array size must be [1], [2], [3], or [7].\n", sz);
            set_register(sarg1, 0);
        }
        return true;
    }
    case Z30C_NPCCANPLACE:
    {
        ri->guyref = SH::read_stack(SPR + 6);
        ri->d[2] = 0;

        if(q30_live_enemy_access *e = z30_live_npc("npc->CanPlace()"))
        {
            const fix nx = fix(SH::read_stack(SPR + 5) / 10000.0), ny = fix(SH::read_stack(SPR + 4) / 10000.0);
            const int special = SH::read_stack(SPR + 3) / 10000;
            const int nw = SH::read_stack(SPR + 1) / 10000, nh = SH::read_stack(SPR + 0) / 10000;
            ri->d[2] = z30_npc_canplace(e, nx, ny, special, nw, nh) ? 10000 : 0;
        }
        return true;
    }
    case Z30C_NPCCANSLIDE:
    {
        q30_live_enemy_access *e = z30_live_npc("npc->CanSlide()");

        if(!e)
        {
            set_register(sarg1, -10000);
            return true;
        }

        // upstream's enemy::can_slide; this engine's knockback is the old kind (12 pixels a check)
        const int sclk = e->get_sclk();
        bool ok = !(sclk == 0 || e->hp <= 0);

        if(ok && (sclk & 255) == 16 && !e->can_move(sclk >> 8, fix(e->dmisc2 == e2tSPLITHIT ? 1 : 12), 0))
            ok = false;

        set_register(sarg1, ok ? 10000 : 0);
        return true;
    }
    case Z30C_NPCHITWITH:
    {
        ZScriptArray *a = z30_live_array(get_register(sarg1));

        if(!a)
            return true;

        bool ishit = false;

        if(q30_live_enemy_access *e = z30_live_npc("npc->SimulateHit()"))
        {
            const long sz = (long)a->Size();

            if(sz == 6)
                ishit = e->hit((*a)[0] / 10000, (*a)[1] / 10000, (*a)[2] / 10000, (*a)[3] / 10000, (*a)[4] / 10000, (*a)[5] / 10000);
            else
                Z_scripterrlog("Invalid array size (%ld) passed to npc->SimulateHit(). The array size must be [1] or [3].\n", sz);
        }

        set_register(sarg1, ishit ? 10000 : 0);
        return true;
    }
    case Z30C_NPCKNOCKBACK:
    {
        const int time = get_register(sarg1) / 10000, dir = get_register(sarg2) / 10000;
        const int spd = vbound(ri->d[0] / 10000, 0, 255);
        bool ok = false;

        // upstream's enemy::knockback, then sprite::knockback
        if(q30_live_enemy_access *e = z30_live_npc("npc->Knockback()"))
        {
            if(e->hp > 0 && e->can_move(dir, fix(spd), 0, 0, 0, 15, 15) && !zasm30_npc_state(e)->no_script_kb)
            {
                Zasm30ScriptKb kb = { (time & 0xFF) | ((dir & 0xFF) << 8), spd };
                zasm30_script_kb[e->getUID()] = kb;
                e->set_sclk(0);     // the engine's own knockback stops
                ok = true;
            }
        }

        set_register(sarg1, ok ? 10000 : 0);
        return true;
    }

    // sprite->OwnBitmap() and friends (types: upstream's ScriptType, see zasm30_own_sprite_uid)
    case Z30C_OBJ_OWN_BITMAP:
    {
        const long v = get_register(sarg1);

        if(v >= 1000 && z30_bitmap_peek(v))     // (never the system bitmaps)
            z30_own_value(v, sarg2);
        return true;
    }
    case Z30C_OBJ_OWN_FILE:
    {
        const long v = get_register(sarg1);

        if(z30_file(v, false))
            z30_own_value(v, sarg2);
        return true;
    }
    case Z30C_OBJ_OWN_DIR:
    {
        const long v = get_register(sarg1);

        if(z30_dir(v))
            z30_own_value(v, sarg2);
        return true;
    }
    case Z30C_OBJ_OWN_STACK:
    {
        const long v = get_register(sarg1);

        if(zasm30_stacks.count(v))
            z30_own_value(v, sarg2);
        return true;
    }
    case Z30C_OBJ_OWN_PALDATA:
    {
        const long v = get_register(sarg1);

        if(z30_paldata(v))
            z30_own_value(v, sarg2);
        return true;
    }
    case Z30C_OBJ_OWN_RNG:
    {
        const long v = get_register(sarg1);

        if(zasm30_rngs.count(v))
            z30_own_value(v, sarg2);
        return true;
    }
    case Z30C_OBJ_OWN_ARRAY:
        zasm30_own_array(get_register(sarg1), sarg2);
        return true;
    }

    return false;
}

#endif
