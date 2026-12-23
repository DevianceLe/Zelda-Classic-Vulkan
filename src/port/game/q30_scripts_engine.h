// The script engine for 2.55 and 3.0 quests: script instances, the frame stages that run them,
// and the sprite/combo/generic bookkeeping. Included once, at the end of src/ffscript.cpp.

#ifndef ZC_Q30_SCRIPTS_ENGINE_H
#define ZC_Q30_SCRIPTS_ENGINE_H

#include <set>

#include "q30_triggers.h"

extern dword q255_compat_rule_version;
extern sprite_list guys, items, Ewpns, Lwpns, Sitems, chainlinks, decorations;
extern ffscript *screenscripts[256];
extern ffscript *guyscripts[256];
extern ffscript *wpnscripts[256];

// ---- what each script type is keyed by ---------------------------------------------------

// Upstream's per-sprite script settings, kept beside the sprite. The extra fields are the parts
// of 3.0's sprite that 2.53's has no room for.
struct Zasm30SpriteState
{
    word script;
    long initd[8];
    long inst;            // its exported variables (q30_inst_over.h)
    long misc2[16];       // Misc[16..31]
    long script_flip, script_tile, rotation, scale, gravity_strength, terminal_v;
    long no_colldet, shadow_spr, shadow_xofs, shadow_yofs, invis_clk, move_flags, fall_clk, drown_clk;
    long glow_rad, glow_shape, glow_ofs;
    long spawn_spr, death_spr;
    long sw_hooked;
    long weapon_flags, level, pstring, weap_timeout, unblockable, knockback_speed;
    bool engine_animate, script_started, auto_rotate, no_slide, no_script_kb;
    // an FFC's (it is no sprite here): what a script reads and sets of upstream's sprite on it
    bool is_ffc;
    long ffc_xofs, ffc_yofs, ffc_drawstyle, ffc_dir, ffc_hxofs, ffc_hyofs, ffc_fakez, ffc_fakefall;

    Zasm30SpriteState()
    {
        memset(this, 0, sizeof(*this));
        script_tile = -1;
        script_flip = -1;
        shadow_spr = -1;    // (none set: the sprite's own, see z30_shadow_spr)
        scale = 100;
        engine_animate = true;
        knockback_speed = 4;
    }
};

static std::map<long, Zasm30SpriteState> zasm30_sprite_states;

static Zasm30SpriteState &zasm30_sprite_state(long uid)
{
    return zasm30_sprite_states[uid];
}

static Zasm30SpriteState *zasm30_sprite_state_if(long uid)
{
    std::map<long, Zasm30SpriteState>::iterator it = zasm30_sprite_states.find(uid);
    return it == zasm30_sprite_states.end() ? NULL : &it->second;
}

static std::map<int, Q30ScriptRef> zasm30_guy_scripts, zasm30_guy_weapon_scripts;
static std::map<int, dword> zasm30_guy_moveflags;       // what each enemy's editor data sets
static std::map<int, Q30ScriptRef> zasm30_item_sprite_scripts, zasm30_item_weapon_scripts;

static void zasm30_put_ref(std::map<int, Q30ScriptRef> &t, int key, word script, const long *initd)
{
    // (InitD without a script stays too: npcdata->InitD[] reads and sets it either way)
    bool args = false;

    for(int n = 0; initd && n < 8; ++n)
        args = args || initd[n];

    if(!script && !args)
    {
        t.erase(key);
        return;
    }

    Q30ScriptRef ref;
    ref.script = script;
    if(initd)
        memcpy(ref.initd, initd, sizeof(ref.initd));
    t[key] = ref;
}

static const Q30ScriptRef *zasm30_get_ref(std::map<int, Q30ScriptRef> &t, int key)
{
    std::map<int, Q30ScriptRef>::iterator it = t.find(key);
    return it == t.end() ? NULL : &it->second;
}

void q30_clear_guy_scripts() { zasm30_guy_scripts.clear(); zasm30_guy_weapon_scripts.clear(); zasm30_guy_moveflags.clear(); }
void q30_set_guy_moveflags(int guy, dword flags) { if(flags) zasm30_guy_moveflags[guy] = flags; else zasm30_guy_moveflags.erase(guy); }
dword q30_guy_moveflags(int guy) { std::map<int, dword>::const_iterator it = zasm30_guy_moveflags.find(guy); return it == zasm30_guy_moveflags.end() ? 0 : it->second; }
void q30_set_guy_script(int guy, word script, const long *initd) { zasm30_put_ref(zasm30_guy_scripts, guy, script, initd); }
const Q30ScriptRef *q30_guy_script(int guy) { return zasm30_get_ref(zasm30_guy_scripts, guy); }
void q30_set_guy_weapon_script(int guy, word script, const long *initd) { zasm30_put_ref(zasm30_guy_weapon_scripts, guy, script, initd); }
const Q30ScriptRef *q30_guy_weapon_script(int guy) { return zasm30_get_ref(zasm30_guy_weapon_scripts, guy); }

static bool zasm30_item_passive[Q30_MAX_ITEMS];  // upstream's item_passive_script; the reader fills it
static byte zasm30_item_doscript[Q30_MAX_ITEMS]; // upstream's data.doscript, for an item's own script

void q30_clear_item_scripts()
{
    zasm30_item_sprite_scripts.clear();
    zasm30_item_weapon_scripts.clear();
    memset(zasm30_item_passive, 0, sizeof(zasm30_item_passive));
}

void q30_set_item_passive_script(int id, bool on)
{
    if(id >= 0 && id < Q30_MAX_ITEMS)
        zasm30_item_passive[id] = on;
}

void q30_set_item_sprite_script(int item, word script, const long *initd) { zasm30_put_ref(zasm30_item_sprite_scripts, item, script, initd); }
const Q30ScriptRef *q30_item_sprite_script(int item) { return zasm30_get_ref(zasm30_item_sprite_scripts, item); }
void q30_set_item_weapon_script(int item, word script, const long *initd) { zasm30_put_ref(zasm30_item_weapon_scripts, item, script, initd); }
const Q30ScriptRef *q30_item_weapon_script(int item) { return zasm30_get_ref(zasm30_item_weapon_scripts, item); }

// ---- generic scripts ------------------------------------------------------------------------

Zasm30Generic zasm30_generic[Q30_GENERIC_SLOTS];
static int zasm30_max_generic = 0;
static std::vector<int> zasm30_generic_coded;  // the slots that hold a script (zasm30_count_generic)
int zasm30_genscript_timing = Z30T_START_FRAME;
static int zasm30_generic_frozen_depth = 0;

void q30_clear_generic_init()
{
    for(int i = 0; i < Q30_GENERIC_SLOTS; ++i)
        zasm30_generic[i] = Zasm30Generic();
}

void q30_set_generic_init(int slot, bool run, word exit_state, word reload_state, dword event_state,
                          const long *initd, const std::map<dword, long> *data)
{
    if(slot < 0 || slot >= Q30_GENERIC_SLOTS)
        return;

    Zasm30Generic &g = zasm30_generic[slot];
    g.loaded = true;
    g.run = run;
    g.exit_state = exit_state;
    g.reload_state = reload_state;
    g.event_state = event_state;
    if(initd)
        memcpy(g.initd, initd, sizeof(g.initd));
    g.data.clear();

    if(data)
    {
        for(std::map<dword, long>::const_iterator it = data->begin(); it != data->end(); ++it)
        {
            if(it->first >= g.data.size())
                g.data.resize(it->first + 1, 0);
            g.data[it->first] = it->second;
        }
    }
}

static void zasm30_generic_quit(int slot)
{
    zasm30_generic[slot].run = false;
    zasm30_drop_instance(SCRIPT_GENERIC, slot);
}

static void zasm30_generic_launch(int slot)
{
    zasm30_generic_quit(slot);
    Zasm30Generic &g = zasm30_generic[slot];
    g.run = true;
    g.atleast = true;
    g.waituntil = Z30T_START_FRAME;
    g.waitevent = false;
}

// A generic script's exit-state bits (GENSCR_ST_*) say when it stops.
void q30_generic_exit_state(int state)
{
    for(int q = 1; q <= zasm30_max_generic; ++q)
    {
        if((zasm30_generic[q].exit_state & (1 << state)) && zasm30_generic[q].run)
            zasm30_generic_quit(q);
    }
}

// Reloads scripts whose reload-state bit is set.
void q30_generic_reload_state(int state)
{
    for(int q = 1; q <= zasm30_max_generic; ++q)
    {
        if((zasm30_generic[q].reload_state & (1 << state)))
            zasm30_generic_launch(q);
    }
}

// A game event: any generic script waiting for it runs now.
void q30_generic_event(int event)
{
    for(int q = 1; q <= zasm30_max_generic; ++q)
    {
        Zasm30Generic &g = zasm30_generic[q];

        if(!g.run || !q30_generic_scripts[q] || !g.waitevent)
            continue;

        if(g.event_state & (1 << event))
        {
            if(zasm30_trace_on)
                al_trace("q30: generic event %d wakes generic script %d (frame %d)\n", event, q, frame);

            Zasm30Instance *in = zasm30_instance(SCRIPT_GENERIC, q);
            in->ri.d[2] = event * 10000;
            g.waitevent = false;
            zasm30_run(SCRIPT_GENERIC, q, q);
        }
    }
}

// Game->EventData while a generic script event is being thrown (upstream's FFCore.eventData).
static std::vector<long> zasm30_event_data;

// A running generic script is waiting in WaitEvent() for this event.
bool q30_generic_listening(int event)
{
    if(!zasm30_ffscript_version)
        return false;

    for(int q = 1; q <= zasm30_max_generic; ++q)
    {
        const Zasm30Generic &g = zasm30_generic[q];

        if(g.run && q30_generic_scripts[q] && g.waitevent && (g.event_state & (1 << event)))
            return true;
    }

    return false;
}

// Throws a generic script event (upstream's throwGenScriptEvent) with its Game->EventData, which
// the scripts it wakes may change: the changed values come back in `data`. The engine can throw
// one while a script runs, so the running script's state is put back afterwards.
void q30_throw_generic_event(int event, long *data, int count)
{
    if(!zasm30_ffscript_version || !zasm30_max_generic)
        return;

    if(!q30_generic_listening(event))
        return;

    std::vector<long> outer_data;
    outer_data.swap(zasm30_event_data);
    zasm30_event_data.assign(data, data + count);

    refInfo *saved_ri = ri;
    ffscript *saved_curscript = curscript;
    long (*saved_stack)[ZSCRIPT_STACK_ALLOC] = stack;
    Zasm30Frame *saved_frame = zasm30_cur_frame;
    Zasm30Instance *saved_inst = zasm30_cur_inst;
    long *saved_sp = zasm30_wide_sp;
    long saved_limit = zasm30_stack_limit;
    long saved_arg1 = sarg1, saved_arg2 = sarg2;
    byte saved_type = curScriptType;
    word saved_num = curScriptNum;
    long saved_key = zasm30_run_key;

    q30_generic_event(event);

    ri = saved_ri;
    curscript = saved_curscript;
    stack = saved_stack;
    zasm30_cur_frame = saved_frame;
    zasm30_cur_inst = saved_inst;
    zasm30_wide_sp = saved_sp;
    zasm30_stack_limit = saved_limit;
    sarg1 = saved_arg1;
    sarg2 = saved_arg2;
    curScriptType = saved_type;
    curScriptNum = saved_num;
    zasm30_run_key = saved_key;

    for(int n = 0; n < count && n < (int)zasm30_event_data.size(); ++n)
        data[n] = zasm30_event_data[n];

    zasm30_event_data.swap(outer_data);
}

// The same for an event with no data (INIT, CONTINUE, the screen and DMap changes...).
void q30_throw_generic_event(int event)
{
    q30_throw_generic_event(event, NULL, 0);
}

// A running generic script whose exit state has this bit stops; else one whose reload state has
// it starts over (upstream's timeExitAllGenscript).
void q30_generic_time_exit(int state)
{
    if(!zasm30_ffscript_version)
        return;

    // Upstream counts the generic scripts as init_game loads their run flags, before its first
    // loadscr, so that loadscr's CHANGE_SCREEN already stops the ones set to (a shop's
    // Screen->D[0] = 1 never runs at the start: Tranquil Expression's heart icon). Ours counts
    // in q30_game_init, after that loadscr: count here until then.
    int maxq = zasm30_max_generic;

    if(!maxq)
        for(int q = 1; q < Q30_GENERIC_SLOTS; ++q)
            if(q30_generic_scripts[q])
                maxq = q;

    for(int q = 1; q <= maxq; ++q)
    {
        Zasm30Generic &g = zasm30_generic[q];

        if(!g.run)
            continue;

        if(g.exit_state & (1 << state))
            zasm30_generic_quit(q);
        else if(g.reload_state & (1 << state))
            zasm30_generic_launch(q);
    }
}

// loadscr for the screen being played: before it loads (loaded false), a DMap or level change
// since the last one ends or restarts the generic scripts set to and throws CHANGE_DMAP and
// CHANGE_LEVEL, then the same for CHANGE_SCREEN; once it has loaded, CHANGE_SCREEN is thrown.
// Upstream does the DMap and level part where it warps or scrolls to another DMap.
static int zasm30_event_dmap = -1, zasm30_event_level = -1;

void q30_screen_change_events(bool loaded)
{
    if(!zasm30_ffscript_version)
        return;

    if(loaded)
    {
        q30_throw_generic_event(Z30EV_CHANGE_SCREEN);
        return;
    }

    const bool dmap = currdmap != zasm30_event_dmap, level = dlevel != zasm30_event_level;

    if(dmap)
        q30_generic_time_exit(Z30ST_CHANGE_DMAP);
    if(level)
        q30_generic_time_exit(Z30ST_CHANGE_LEVEL);

    zasm30_event_dmap = currdmap;
    zasm30_event_level = dlevel;

    if(dmap)
        q30_throw_generic_event(Z30EV_CHANGE_DMAP);
    if(level)
        q30_throw_generic_event(Z30EV_CHANGE_LEVEL);

    q30_generic_time_exit(Z30ST_CHANGE_SCREEN);
}

static void zasm30_generic_passive(int timing)
{
    if(!zasm30_max_generic)
        return;

    bool init = timing == Z30T_INIT;

    if(!init)
    {
        while(zasm30_genscript_timing != timing)
            zasm30_generic_passive(zasm30_genscript_timing);
    }

    // Only the slots that hold a script: a quest has 511, and this runs some 40 times a frame.
    for(size_t n = 0; n < zasm30_generic_coded.size(); ++n)
    {
        const int q = zasm30_generic_coded[n];
        Zasm30Generic &g = zasm30_generic[q];

        if(!g.run || !q30_generic_scripts[q] || g.waitevent)
            continue;

        if(!init && (g.waituntil > timing || (!g.atleast && g.waituntil != timing)))
            continue;

        zasm30_run(SCRIPT_GENERIC, q, q);
    }

    if(init || zasm30_genscript_timing >= Z30T_END_FRAME)
        zasm30_genscript_timing = Z30T_START_FRAME;
    else
        ++zasm30_genscript_timing;
}

static void zasm30_count_generic()
{
    zasm30_max_generic = 0;
    zasm30_generic_coded.clear();

    for(int q = 1; q < Q30_GENERIC_SLOTS; ++q)
    {
        if(q30_generic_scripts[q])
            zasm30_max_generic = q;

        // a slot with no script never runs (zasm30_prepare_type refuses it)
        if(q30_generic_scripts[q] && q30_generic_scripts[q][0].command != 0xFFFF)
            zasm30_generic_coded.push_back(q);
    }
}

// ---- the running script's frame ----------------------------------------------------------

static ffscript *zasm30_script_for(int type, word script)
{
    switch(type)
    {
    case SCRIPT_ITEM:       return script < NUMSCRIPTITEM ? itemscripts[script] : NULL;
    case SCRIPT_LINK:       return script < Q30_HERO_SLOTS ? q30_hero_scripts[script] : NULL;
    case SCRIPT_LWPN:       return script < Q30_LWPN_SLOTS ? q30_lwpn_scripts[script] : NULL;
    case SCRIPT_EWPN:       return script < Q30_EWPN_SLOTS ? q30_ewpn_scripts[script] : NULL;
    case SCRIPT_NPC:        return script < 256 ? guyscripts[script] : NULL;
    case SCRIPT_DMAP:
    case SCRIPT_PASSIVESUB:
    case SCRIPT_ACTIVESUB:
    case SCRIPT_ONMAP:      return script < Q30_DMAP_SLOTS ? q30_dmap_scripts[script] : NULL;
    case SCRIPT_ITEMSPRITE: return script < Q30_ITEMSPRITE_SLOTS ? q30_itemsprite_scripts[script] : NULL;
    case SCRIPT_COMBO:      return script < Q30_COMBO_SLOTS ? q30_combo_scripts[script] : NULL;
    case SCRIPT_GENERIC:
    case SCRIPT_GENERICFROZEN: return script < Q30_GENERIC_SLOTS ? q30_generic_scripts[script] : NULL;
    case SCRIPT_ENGINESUB:  return script < Q30_SUBSCREEN_SLOTS ? q30_subscreen_scripts[script] : NULL;
    }
    return NULL;
}

static bool zasm30_prepare_type(byte type, word script, long key)
{
    ffscript *code = zasm30_script_for(type, script);

    if(!code || code[0].command == 0xFFFF)
        return false;

    Zasm30Instance *in = zasm30_instance(type, key);

    if(!in->doscript)
        return false;

    zasm30_cur_inst = in;
    zasm30_cur_frame = &in->frame;
    ri = &in->ri;
    curscript = code;
    in->script = script;
    return true;
}

static const Zasm30Instance *zasm30_cur_inst_const() { return zasm30_cur_inst; }

static void zasm30_engsub_init(Zasm30Instance *in);     // q30_scripts_subscr.h

// `this` and the InitD values when a script of a new type first runs.
static void zasm30_init_type(byte type, Zasm30Instance *in)
{
    switch(type)
    {
    case SCRIPT_ITEM:
        in->ri.idata = in->key;
        in->frame.inst[0] = in->key;
        memcpy(in->ri.d, itemsbuf[in->key].initiald, 8 * sizeof(long));
        memcpy(in->ri.a, itemsbuf[in->key].initiala, 2 * sizeof(long));
        break;

    case SCRIPT_NPC:
    {
        in->ri.guyref = in->key;
        Zasm30SpriteState &st = zasm30_sprite_state(in->key);
        memcpy(in->ri.d, st.initd, sizeof(st.initd));
        in->frame.inst[0] = in->key;
        break;
    }
    case SCRIPT_LWPN:
    {
        in->ri.lwpn = in->key;
        Zasm30SpriteState &st = zasm30_sprite_state(in->key);
        memcpy(in->ri.d, st.initd, sizeof(st.initd));
        in->frame.inst[0] = in->key;
        break;
    }
    case SCRIPT_EWPN:
    {
        in->ri.ewpn = in->key;
        Zasm30SpriteState &st = zasm30_sprite_state(in->key);
        memcpy(in->ri.d, st.initd, sizeof(st.initd));
        in->frame.inst[0] = in->key;
        break;
    }
    case SCRIPT_ITEMSPRITE:
    {
        in->ri.itemref = in->key;
        Zasm30SpriteState &st = zasm30_sprite_state(in->key);
        memcpy(in->ri.d, st.initd, sizeof(st.initd));
        in->frame.inst[0] = in->key;
        break;
    }
    case SCRIPT_DMAP:
    case SCRIPT_PASSIVESUB:
    case SCRIPT_ACTIVESUB:
    case SCRIPT_ONMAP:
    {
        int kind = type == SCRIPT_DMAP ? q30_dmap_active : type == SCRIPT_PASSIVESUB ? q30_dmap_passive_subscreen :
                   type == SCRIPT_ACTIVESUB ? q30_dmap_active_subscreen : q30_dmap_onmap;
        const Q30ScriptRef *ref = q30_dmap_script(currdmap, kind);
        in->frame.refs[Z30REF_DMAPDATA] = currdmap;
        in->frame.inst[0] = currdmap;
        if(ref)
            memcpy(in->ri.d, ref->initd, sizeof(ref->initd));
        if(zasm30_trace_on && ref)
            al_trace("q30: dmap %d script %d (type %d) starts with InitD %ld %ld %ld %ld %ld\n", (int)currdmap, (int)ref->script, (int)type,
                     (long)ref->initd[0], (long)ref->initd[1], (long)ref->initd[2], (long)ref->initd[3], (long)ref->initd[4]);
        break;
    }
    case SCRIPT_COMBO:
    {
        const int layer = in->key >> 16, pos = in->key & 0xFFFF;
        mapscr *m = layer ? &tmpscr2[layer - 1] : tmpscr;
        const int cid = (pos >= 0 && pos < 176) ? m->data[pos] : 0;
        const Q30ScriptRef *ref = q30_combo_script(cid);
        in->frame.refs[Z30REF_COMBODATA] = cid;
        in->frame.refs[Z30REF_COMBOPOS] = in->key;
        in->frame.inst[0] = cid;
        if(ref)
            memcpy(in->ri.d, ref->initd, sizeof(ref->initd));
        break;
    }
    case SCRIPT_ENGINESUB:
    {
        zasm30_engsub_init(in);     // q30_scripts_subscr.h
        break;
    }
    case SCRIPT_GENERIC:
    case SCRIPT_GENERICFROZEN:
    {
        // `this` and the genericdata reference are the slot itself, as LOADGENERICDATA sets it
        // (upstream's genericdataref = script); slot * 10000 made this->Data[] and
        // this->EventListen[] miss the slot.
        word slot = in->script;
        in->frame.refs[Z30REF_GENERICDATA] = slot;
        in->frame.inst[0] = slot;
        if(slot < Q30_GENERIC_SLOTS)
            memcpy(in->ri.d, zasm30_generic[slot].initd, sizeof(zasm30_generic[slot].initd));
        break;
    }
    case SCRIPT_LINK:
    {
        extern long zasm30_hero_initd[Q30_HERO_SLOTS][8];
        if(in->script < Q30_HERO_SLOTS)
            memcpy(in->ri.d, zasm30_hero_initd[in->script], 8 * sizeof(long));
        break;
    }
    case SCRIPT_GLOBAL:
    {
        extern long zasm30_global_initd[Q30_GLOBAL_SLOTS][8];
        if(in->script < Q30_GLOBAL_SLOTS)
            memcpy(in->ri.d, zasm30_global_initd[in->script], 8 * sizeof(long));
        break;
    }
    default:
        break;
    }
}

static long zasm30_frozen_inst = -1;    // q30_msg_run_generic_frozen: what the frozen script it starts is given
static long z30_engsub_values();         // q30_scripts_subscr.h

// The exported variables' values for a script with an instance (zasm30_start_values)
static long zasm30_instance_values(byte type, word script, long key)
{
    switch(type)
    {
    case SCRIPT_NPC: case SCRIPT_LWPN: case SCRIPT_EWPN: case SCRIPT_ITEMSPRITE:
    {
        const Zasm30SpriteState *st = zasm30_sprite_state_if(key);
        return st ? st->inst : 0;
    }
    case SCRIPT_DMAP: return q30_inst_get(Q30IV_DMAP + q30_dmap_active, currdmap);
    case SCRIPT_PASSIVESUB: return q30_inst_get(Q30IV_DMAP + q30_dmap_passive_subscreen, currdmap);
    case SCRIPT_ACTIVESUB: return q30_inst_get(Q30IV_DMAP + q30_dmap_active_subscreen, currdmap);
    case SCRIPT_ONMAP: return q30_inst_get(Q30IV_DMAP + q30_dmap_onmap, currdmap);
    case SCRIPT_COMBO:
    {
        const int layer = key >> 16, pos = key & 0xFFFF;
        const mapscr *m = layer ? &tmpscr2[layer - 1] : tmpscr;
        return pos < 176 ? q30_inst_get(Q30IV_COMBO, m->data[pos]) : 0;
    }
    case SCRIPT_ENGINESUB: return z30_engsub_values();
    case SCRIPT_GENERIC: return q30_inst_get(Q30IV_GENERIC, script);

    case SCRIPT_GENERICFROZEN:      // (one a string, widget or save menu runs with arguments has its own)
    {
        const long own = zasm30_frozen_inst;
        zasm30_frozen_inst = -1;
        return own >= 0 ? own : q30_inst_get(Q30IV_GENERIC, script);
    }
    default: return 0;
    }
}

// Things that hold on every run.
static void zasm30_setup_frame(byte type)
{
    Zasm30Frame &f = zasm30_frame();
    f.refs[Z30REF_SCREEN] = currscr * 10000;

    // An FFC script's `this`, instance variable 0 (SCR0) in 3.0 scripts, is its own FFC as REFFFC
    // reads it (upstream's set_script_this_ref(ri->ffcref()) on every run). Left at 0 it made
    // every 3.0 FFC script act on FFC 1: the VulturPeak cart made FFC 1 solid, not itself.
    if(type == SCRIPT_FFC && zasm30_ffscript_version)
        f.inst[0] = zasm30_zscript_version >= 26 ? zasm30_ffc_ref(currscr, ri->ffcref) : ri->ffcref * 10000;
}

// The script ran off its end, or quit.
static void zasm30_script_finished(byte type, word script, Zasm30Instance *in)
{
    switch(type)
    {
    case SCRIPT_ITEM:
        // A passive item's script that quits stays quit, as upstream's does.
        if(zasm30_item_passive[in->key] && game->get_item(in->key))
            itemsbuf[in->key].script = 0;

        zasm30_item_doscript[in->key] = 0;
        in->doscript = false;
        break;

    case SCRIPT_NPC:
    case SCRIPT_LWPN:
    case SCRIPT_EWPN:
    case SCRIPT_ITEMSPRITE:
    {
        if(Zasm30SpriteState *st = zasm30_sprite_state_if(in->key))
            st->script = 0;
        in->doscript = false;
        break;
    }
    case SCRIPT_GENERIC:
        if(script < Q30_GENERIC_SLOTS)
            zasm30_generic[script].run = false;
        in->doscript = false;
        break;
    default:
        in->doscript = false;
        break;
    }
}

static void zasm30_drop_all_state()
{
    for(std::map<std::pair<int,long>, Zasm30Instance*>::iterator it = zasm30_instances.begin(); it != zasm30_instances.end(); ++it)
        zasm30_retire_instance(it->second);

    zasm30_instances.clear();
    zasm30_sprite_states.clear();
    zasm30_ffc_waitdraw.clear();
}

extern void (*q30_sprite_destroy_hook)(long);

void q30_set_generic_script_runner(void (*fn)(word));
void q30_set_music_player(void (*fn)(long));
void q30_play_music(long ref);

static bool z30_run_generic_frozen(word script);    // q30_scripts_cmds.h

// A combo trigger's generic script runs frozen there and then, as upstream's do_trigger_combo
// (runGenericFrozenEngine): the game waits, frame after frame, until it quits.
static void zasm30_launch_generic_slot(word slot)
{
    if(slot < Q30_GENERIC_SLOTS)
        z30_run_generic_frozen(slot);
}

extern void (*q30_sprite_appearance_hook)(sprite *, int *, int *, fix *);
void q30_sprite_appearance(sprite *s, int *tile, int *flip, fix *yofs);

void q30_clear_engine()
{
    if(quest_header_zelda_version < 0x255)
    {
        zasm30_ffscript_version = 0; // a 2.53 quest loaded after a newer one
        zasm30_zscript_version = 0;
    }

    zasm30_drop_all_state();
    q30_set_generic_script_runner(zasm30_launch_generic_slot);
    q30_set_music_player(q30_play_music);
    q30_sprite_destroy_hook = q30_sprite_destroyed;
    q30_sprite_appearance_hook = q30_sprite_appearance;
}

void zasm30_live_sprite_released(long uid);    // q30_scripts_live.h

void q30_sprite_destroyed(long uid)
{
    if(zasm30_ffscript_version == 0 && zasm30_instances.empty())
        return;

    if(!zasm30_sprite_states.empty())
        zasm30_sprite_states.erase(uid);

    static const int kinds[] = { SCRIPT_NPC, SCRIPT_LWPN, SCRIPT_EWPN, SCRIPT_ITEMSPRITE };

    for(int i = 0; i < 4; ++i)
        zasm30_drop_instance(kinds[i], uid);

    zasm30_sprite_released(uid);    // the objects it owned (sprite->OwnObject)
    zasm30_internals_expire(uid);   // the arrays of it that scripts hold
    zasm30_live_sprite_released(uid);   // and its other owned objects, its knockback (q30_scripts_live.h)
}

void zasm30_live_owned_released(long uid);     // q30_scripts_live.h

// An enemy weapon Link's shield turned into his own (link.cpp; upstream's weapon::setIsLWeapon,
// 635e4b842 / 3d0b658cd): the eweapon script it ran ends, with the objects and arrays it owned
// (upstream's clear_script_engine_data), and it keeps no script number, which named an eweapon
// script; the lweapon pass would otherwise start the lweapon script of that number. Its other
// fields (death effects, Misc[]) stay.
void q30_weapon_left_ewpn_script(long uid)
{
    if(!zasm30_ffscript_version)
        return;

    zasm30_drop_instance(SCRIPT_EWPN, uid);
    zasm30_sprite_released(uid);
    zasm30_live_owned_released(uid);
    Zasm30SpriteState &st = zasm30_sprite_state(uid);
    st.script_started = true;   // (nor does the lweapon pass give it its item's script)
    st.script = 0;
}

static int zasm30_run(byte type, word script, long key, bool)
{
    zasm30_run_key = key;
    return run_script(type, script, 0);
}

// ---- item scripts that keep running across frames ---------------------------------------------
// Quest rule 162, from FFScript::itemScriptEngine in upstream. zasm30_item_doscript holds upstream's
// states: 0 not running, 1 was just used (ran its first frame), 2 running, 4 told to stop.
// Passive items just run every frame while the Hero has them. Screen changes don't end a script:
// the scrolling loop keeps these going, and only a new or continued game resets them.

enum { Z30_QR_ITEMSCRIPTSKEEPRUNNING = 162, Z30_QR_OLD_ITEMDATA_SCRIPT_TIMING = 243,
       Z30_QR_PASSIVE_ITEM_SCRIPT_ONLY_HIGHEST = 268, Z30_QR_NOITEMWAITDRAW = 657 };

bool q30_items_keep_running()
{
    // Upstream switches the rule off for 2.55 quests older than build 44 as it reads them.
    return q30_quest_rule(Z30_QR_ITEMSCRIPTSKEEPRUNNING)
           && !(quest_header_zelda_version == 0x255 && quest_header_zelda_build < 44);
}

static bool zasm30_item_waitdraw_allowed()
{
    return !q30_quest_rule(Z30_QR_NOITEMWAITDRAW);
}

// Runs the item's script until its next Waitframe; a script that ended gives up its slot.
static void zasm30_item_run(int id)
{
    const word script = itemsbuf[id].script;
    ffscript *code = zasm30_script_for(SCRIPT_ITEM, script);

    if(!code || code[0].command == 0xFFFF)
    {
        zasm30_item_doscript[id] = 0;
        zasm30_drop_instance(SCRIPT_ITEM, id);
        return;
    }

    zasm30_item_slot_run = true;
    zasm30_run(SCRIPT_ITEM, script, id);
    zasm30_item_slot_run = false;

    if(zasm30_trace_on)
        al_trace("q30: item %d script %d state %d\n", id, (int)script, (int)zasm30_item_doscript[id]);

    if(!zasm30_item_doscript[id])
        zasm30_drop_instance(SCRIPT_ITEM, id);
}

bool q30_item_script_busy(int id)
{
    return id >= 0 && id < q30_items_end() && q30_items_keep_running() && zasm30_item_doscript[id] != 0;
}

// another frame of a script that is still going (the Triforce scene)
void q30_continue_item_script(int id)
{
    if(q30_item_script_busy(id))
        zasm30_item_run(id);
}

// The player used the item.
void q30_use_item_script(int id)
{
    if(!q30_items_keep_running())
    {
        ZScriptVersion::RunScript(SCRIPT_ITEM, itemsbuf[id].script, id & 0xFFF);
        return;
    }

    zasm30_drop_instance(SCRIPT_ITEM, id);
    zasm30_item_doscript[id] = 1;
    zasm30_item_run(id);
}

static bool zasm30_item_passive_outranked(int id)
{
    return q30_quest_rule(Z30_QR_PASSIVE_ITEM_SCRIPT_ONLY_HIGHEST)
           && current_item(itemsbuf[id].family) > itemsbuf[id].fam_type;
}

// The Hero just got the item. run false is upstream's passiveitem_script(id, false), what its
// resetItems asks for: the script is set to start but doesn't run yet (a new game's
// zasm30_items_init, or in play the item engine's next turn, starts it).
void q30_passive_item_script(int id, bool run)
{
    if(id < 0 || id >= q30_items_end() || !itemsbuf[id].script || !zasm30_item_passive[id] || !q30_items_keep_running())
        return;

    zasm30_drop_instance(SCRIPT_ITEM, id);

    if(zasm30_item_passive_outranked(id))
    {
        zasm30_item_doscript[id] = 0;
        return;
    }

    zasm30_item_doscript[id] = 1;

    if(run)
        zasm30_item_run(id);
    else if(getenv("ZC_Q30_TRACE"))
        al_trace("q30: item %d's passive script %d waits for the item engine (a starting item)\n", id, (int)itemsbuf[id].script);
}

// whether the Hero owning the item runs a passive script (ZC_Q30_ITEMDUMP's survey)
bool q30_item_has_passive_script(int id)
{
    return id >= 0 && id < q30_items_end() && itemsbuf[id].script && zasm30_item_passive[id] && q30_items_keep_running();
}

// itemdata->RunScript(mode).
static void zasm30_item_run_command(int id, long mode)
{
    byte &state = zasm30_item_doscript[id];

    if(mode == 0)
        state = 4;
    else if(itemsbuf[id].script)
    {
        if(mode != 1)
            state = 2;
        else if(!state)
        {
            zasm30_drop_instance(SCRIPT_ITEM, id);
            state = 1;
        }
    }
}

static void zasm30_item_engine(bool waitdraw)
{
    if(!q30_items_keep_running() || q30_game_suspended(Z30SUS_ITEMSCRIPTENGINE))
        return;

    for(int q = 0; q < q30_items_end(); ++q)
    {
        const word script = itemsbuf[q].script;
        byte &state = zasm30_item_doscript[q];

        if(script == 0 || script >= NUMSCRIPTITEM || state == 0)
            continue;

        if(waitdraw)
        {
            std::map<std::pair<int,long>, Zasm30Instance*>::iterator it = zasm30_instances.find(std::make_pair((int)SCRIPT_ITEM, (long)q));

            if(it == zasm30_instances.end() || !it->second->waitdraw)
                continue;

            it->second->waitdraw = false;
        }

        if(zasm30_item_passive[q])
        {
            if(game->get_item(q))
            {
                if(zasm30_item_passive_outranked(q))
                {
                    state = 0;
                    zasm30_drop_instance(SCRIPT_ITEM, q);
                }
                else
                    zasm30_item_run(q);
            }

            continue;
        }

        if(state == 1)
            state = 2;      // it already ran this frame, when it was used
        else if(state == 2)
            zasm30_item_run(q);
        else if(state == 4)
        {
            state = 0;
            zasm30_drop_instance(SCRIPT_ITEM, q);
        }
    }
}

// Also what the scrolling loop calls.
void q30_item_scripts_tick(bool waitdraw)
{
    if(zasm30_ffscript_version)
        zasm30_item_engine(waitdraw);
}

// A new or continued game.
static void zasm30_items_init()
{
    for(int q = 0; q < q30_items_end(); ++q)
    {
        zasm30_drop_instance(SCRIPT_ITEM, q);
        zasm30_item_doscript[q] = (zasm30_item_passive[q] && itemsbuf[q].script && game->get_item(q)) ? 1 : 0;
    }
}

// ---- sprite scripts ---------------------------------------------------------------------------

// Fills a new sprite's script in from the data it was made from, once.
static Zasm30SpriteState *zasm30_npc_state(sprite *spr)
{
    Zasm30SpriteState &st = zasm30_sprite_state(spr->getUID());

    if(!st.script_started)
    {
        st.script_started = true;
        const int guy_id = spr->id & 0xFFF;
        std::map<int, dword>::const_iterator flags = zasm30_guy_moveflags.find(guy_id);

        if(flags != zasm30_guy_moveflags.end())
            st.move_flags = flags->second;

        const Q30ScriptRef *ref = q30_guy_script(guy_id);

        if(ref)
        {
            st.script = ref->script;
            st.inst = q30_inst_get(Q30IV_NPC, guy_id);
            memcpy(st.initd, ref->initd, sizeof(st.initd));
        }
    }

    return &st;
}

dword q30_npc_moveflags(sprite *e) { return (dword)zasm30_npc_state(e)->move_flags; }

long q30_item_moveflags_of(int id);     // q30_scripts_sys.h

static Zasm30SpriteState *zasm30_item_state(item *spr)
{
    Zasm30SpriteState &st = zasm30_sprite_state(spr->getUID());

    if(!st.script_started)
    {
        st.script_started = true;
        st.move_flags = q30_item_moveflags_of(spr->id & 0xFFF);     // the item's data (upstream's item constructor)
        const Q30ScriptRef *ref = q30_item_sprite_script(spr->id & 0xFFF);

        if(ref)
        {
            st.inst = q30_inst_get(Q30IV_ITEM_SPRITE, spr->id & 0xFFF);
            st.script = ref->script;
            memcpy(st.initd, ref->initd, sizeof(st.initd));
        }
    }

    return &st;
}

// how an enemy slides when hit, as a script left it (npc->KnockbackSpeed and NoSlide): pixels a frame
int q30_npc_knockback(sprite *e, bool *no_slide)
{
    const Zasm30SpriteState *st = zasm30_sprite_state_if(e->getUID());
    *no_slide = st && st->no_slide;
    return st ? (int)st->knockback_speed : 4;
}

// a live item's move flags and FakeZ (its conveyor move: zc_sprite.cpp)
dword q30_item_moveflags(item *i)
{
    const Zasm30SpriteState *st = zasm30_sprite_state_if(i->getUID());
    return (st && st->script_started) ? (dword)st->move_flags : (dword)q30_item_moveflags_of(i->id & 0xFFF);
}

static Zasm30SpriteState *zasm30_lweapon_state(weapon *spr)
{
    Zasm30SpriteState &st = zasm30_sprite_state(spr->getUID());

    if(!st.script_started)
    {
        st.script_started = true;
        // A weapon an item made runs the script the item gave it (0 means the parent had none).
        const Q30ScriptRef *ref = spr->parentitem >= 0 ? q30_item_weapon_script(spr->parentitem) : NULL;

        if(ref)
        {
            st.inst = q30_inst_get(Q30IV_ITEM_WEAPON, spr->parentitem);
            st.script = ref->script;
            memcpy(st.initd, ref->initd, sizeof(st.initd));
        }
    }

    return &st;
}

static Zasm30SpriteState *zasm30_eweapon_state(weapon *spr)
{
    Zasm30SpriteState &st = zasm30_sprite_state(spr->getUID());

    if(!st.script_started)
    {
        st.script_started = true;
        enemy *parent = spr->parentid >= 0 ? (enemy *)guys.getByUID(spr->parentid) : NULL;
        const Q30ScriptRef *ref = parent ? q30_guy_weapon_script(parent->id & 0xFFF) : NULL;

        if(ref)
        {
            st.inst = q30_inst_get(Q30IV_NPC_WEAPON, parent->id & 0xFFF);
            st.script = ref->script;
            memcpy(st.initd, ref->initd, sizeof(st.initd));
        }
    }

    return &st;
}

// Run one sprite's script for the normal pass, or for its Waitdraw.
static void zasm30_run_sprite(byte type, word script, sprite *spr, bool waitdraw)
{
    if(script == 0 || !zasm30_script_for(type, script))
        return;

    if(q30_game_suspended(type == SCRIPT_NPC ? Z30SUS_NPCSCRIPTS : type == SCRIPT_LWPN ? Z30SUS_LWEAPONSCRIPTS
                          : type == SCRIPT_EWPN ? Z30SUS_EWEAPONSCRIPTS : Z30SUS_ITEMSPRITESCRIPTS))
        return;

    // what is being switched with Link runs no script (unless qr_SWITCHOBJ_RUN_SCRIPT)
    if(q30_switch_hooked(spr, -1) && !q30_quest_rule(258))
        return;

    const long uid = spr->getUID();
    Zasm30Instance *in = zasm30_instance(type, uid);

    if(!in->doscript)
        return;

    if(waitdraw)
    {
        if(!in->waitdraw)
            return;
        in->waitdraw = false;
    }

    zasm30_run(type, script, uid);
}

bool q30_run_npc_script(sprite *spr)
{
    if(!zasm30_ffscript_version)
        return false;

    enemy *e = (enemy *)spr;
    long uid = spr->getUID();
    Zasm30SpriteState *st = zasm30_npc_state(spr);

    if(!st->script)
        return false;

    zasm30_run_sprite(SCRIPT_NPC, st->script, spr, false);

    // The script may have deleted the enemy.
    return guys.getByUID(uid) == NULL;
}

FILE *q31_enemy_trace_file();   // guys.cpp

void q30_npc_spawn_script(sprite *spr)
{
    if(!zasm30_ffscript_version || !q30_scripts_active() || q30_compat_rule(357))
        return;

    Zasm30SpriteState *st = zasm30_npc_state(spr);

    if(FILE *tf = q31_enemy_trace_file())   // diagnostics (ZC_ENEMY_TRACE)
        fprintf(tf, "spawn script id %d script %d\n", spr->id & 0xFFF, int(st->script));

    if(st->script)
        zasm30_run_sprite(SCRIPT_NPC, st->script, spr, false);
}

void q30_run_npc_scripts(bool waitdraw)
{
    if(!zasm30_ffscript_version)
        return;

    for(int i = 0; i < guys.Count(); ++i)
    {
        sprite *spr = guys.spr(i);
        long uid = spr->getUID();
        Zasm30SpriteState *st = zasm30_npc_state(spr);

        if(st->script && !q30_vp_frozen(&guys, uid))     // (a 3.0 region: not while it is suspended)
            zasm30_run_sprite(SCRIPT_NPC, st->script, spr, waitdraw);

        if(guys.getByUID(uid) == NULL && i < guys.Count() && guys.spr(i) != spr)
            --i;
    }
}

void q30_run_lweapon_scripts(bool waitdraw)
{
    if(!zasm30_ffscript_version)
        return;

    for(int i = 0; i < Lwpns.Count(); ++i)
    {
        sprite *spr = Lwpns.spr(i);
        long uid = spr->getUID();
        Zasm30SpriteState *st = zasm30_lweapon_state((weapon *)spr);

        // (FakeZ falls in weapon::animate: q30_weapon_fall)

        if(st->script)
            zasm30_run_sprite(SCRIPT_LWPN, st->script, spr, waitdraw);

        if(Lwpns.getByUID(uid) == NULL && i < Lwpns.Count() && Lwpns.spr(i) != spr)
            --i;
    }
}

// qr_WEAPONS_EXTRA_SPAWN_FRAME: a weapon's script runs before its first frame too
bool q30_run_weapon_spawn_script(weapon *w)
{
    if(!zasm30_ffscript_version)
        return false;

    const long uid = w->getUID();
    const bool lw = Lwpns.getByUID(uid) != NULL;

    if(!lw && !Ewpns.getByUID(uid))
        return false;

    Zasm30SpriteState *st = lw ? zasm30_lweapon_state(w) : zasm30_eweapon_state(w);

    if(!st->script)
        return false;

    zasm30_run_sprite(lw ? SCRIPT_LWPN : SCRIPT_EWPN, st->script, w, false);
    return (lw ? Lwpns : Ewpns).getByUID(uid) == NULL;
}

// qr_LIFTED_WEAPONS_RUN_SCRIPTS: the weapon Link holds up is in no list, so it is run on its own
void q30_run_held_weapon_script(weapon *w)
{
    if(!zasm30_ffscript_version)
        return;

    Zasm30SpriteState *st = zasm30_lweapon_state(w);

    if(st->script)
        zasm30_run_sprite(SCRIPT_LWPN, st->script, w, false);
}

enum { Z30WF_CARRYABLE_CROSS_SCREEN = 1 << 13 };

// upstream's WFLAG_CARRYABLE_CROSS_SCREEN: the held weapon goes from screen to screen whatever the rules say
bool q30_weapon_crosses_screens(weapon *w)
{
    return zasm30_ffscript_version && (zasm30_lweapon_state(w)->weapon_flags & Z30WF_CARRYABLE_CROSS_SCREEN) != 0;
}

void q30_run_eweapon_scripts(bool waitdraw)
{
    if(!zasm30_ffscript_version)
        return;

    for(int i = 0; i < Ewpns.Count(); ++i)
    {
        sprite *spr = Ewpns.spr(i);
        long uid = spr->getUID();
        Zasm30SpriteState *st = zasm30_eweapon_state((weapon *)spr);

        // (FakeZ falls in weapon::animate: q30_weapon_fall)

        if(st->script && !q30_vp_frozen(&Ewpns, uid))
            zasm30_run_sprite(SCRIPT_EWPN, st->script, spr, waitdraw);

        if(Ewpns.getByUID(uid) == NULL && i < Ewpns.Count() && Ewpns.spr(i) != spr)
            --i;
    }
}

void q30_run_itemsprite_scripts(bool waitdraw)
{
    if(!zasm30_ffscript_version)
        return;

    for(int i = 0; i < items.Count(); ++i)
    {
        sprite *spr = items.spr(i);
        long uid = spr->getUID();
        Zasm30SpriteState *st = zasm30_item_state((item *)spr);

        if(st->script && !q30_vp_frozen(&items, uid))
            zasm30_run_sprite(SCRIPT_ITEMSPRITE, st->script, spr, waitdraw);

        if(items.getByUID(uid) == NULL && i < items.Count() && items.spr(i) != spr)
            --i;
    }
}

// ---- hero, dmap, combo ----------------------------------------------------------------------

static bool zasm30_hero_running[Q30_HERO_SLOTS];

static void zasm30_run_hero(int slot)
{
    if(slot >= Q30_HERO_SLOTS || !q30_hero_scripts[slot] || q30_hero_scripts[slot][0].command == 0xFFFF)
        return;

    zasm30_run(SCRIPT_LINK, slot, slot);
}

void q30_run_hero_active()
{
    if(zasm30_ffscript_version)
    {
        if(!q30_game_suspended(Z30SUS_HEROACTIVE))
            zasm30_run_hero(2);
    }
}

void q30_run_hero_script(int slot)
{
    if(!zasm30_ffscript_version)
        return;

    zasm30_drop_instance(SCRIPT_LINK, slot);
    zasm30_run_hero(slot);

    if(slot == 1)       // (upstream's HeroClass::init: what its init script sets there doesn't last)
        q30_hero_nostep = false;
}

// A script run from a menu loop: runs until it quits, a frame at a time, drawing only what it draws.
static void zasm30_menu_script(byte type, word script, long key)
{
    Zasm30Instance *in = zasm30_instance(type, key);

    extern void doScriptMenuDraws();
    const bool saved_skip = q30_skip_script_draws;  // (it draws its own frames, as upstream)
    q30_skip_script_draws = false;

    while(in->doscript && !Quit)
    {
        script_drawing_commands.Clear();
        load_control_state();
        zasm30_run(type, script, key);

        if(in->waitdraw && in->doscript)
        {
            zasm30_run(type, script, key);
            in->waitdraw = false;
        }

        clear_bitmap(framebuf);

        if(!q30_game_suspended(Z30SUS_COMBOANIM))
            animate_combos();

        doScriptMenuDraws();
        advanceframe(true);
    }

    script_drawing_commands.Clear();
    q30_skip_script_draws = saved_skip;
    zasm30_drop_instance(type, key);
}

void q30_run_ondeath()
{
    if(zasm30_ffscript_version && q30_hero_scripts[3] && q30_hero_scripts[3][0].command != 0xFFFF)
    {
        zasm30_drop_instance(SCRIPT_LINK, 3);
        zasm30_menu_script(SCRIPT_LINK, 3, 3);
    }
}

void q30_run_onwin()
{
    if(zasm30_ffscript_version && q30_hero_scripts[4] && q30_hero_scripts[4][0].command != 0xFFFF)
    {
        zasm30_drop_instance(SCRIPT_LINK, 4);
        zasm30_menu_script(SCRIPT_LINK, 4, 4);
    }
}

// upstream's runOnSaveEngine (every save: the game over screen's Save and Quit, the save screen's
// and save menus' SAVE, Game->Save(), save points): the onSave global script runs once, to its
// first Waitframe or its end, with Quit put aside while it runs. A save the onSave script makes
// itself (Game->Save() in it) doesn't run it again (upstream would start it over inside itself).
void q30_run_onsave()
{
    static bool running = false;

    if(!running && zasm30_ffscript_version && q30_global_scripts[7] && q30_global_scripts[7][0].command != 0xFFFF)
    {
        running = true;
        const int was_quit = Quit;
        Quit = 0;
        zasm30_drop_instance(SCRIPT_GLOBAL, 7);
        zasm30_run(SCRIPT_GLOBAL, 7, 7);
        zasm30_drop_instance(SCRIPT_GLOBAL, 7);
        Quit = was_quit;
        running = false;
    }
}

static int zasm30_last_dmap_run = -1;

// A warp has ended (LinkClass::dowarp; flags: a script's WarpEx, else -1): the DMap's scripts start again on the
// same DMap too with qr_WARPS_RESTART_DMAPSCRIPT, and after a WarpEx unless its flag (or qr_SCRIPT_WARPS_DMAP_SCRIPT_TOGGLE
// without it) says not to.
void q30_warp_dmap_scripts(int flags)
{
    if(zasm30_ffscript_version && (flags >= 0 ? ((flags & 0x80) != 0) == q30_quest_rule(335) : q30_version_rule(333)))
        zasm30_last_dmap_run = -1;
}

static void zasm30_reset_dmap_if_changed()
{
    if(currdmap != zasm30_last_dmap_run)
    {
        zasm30_last_dmap_run = currdmap;
        zasm30_drop_instance(SCRIPT_DMAP, 0);
        zasm30_drop_instance(SCRIPT_PASSIVESUB, 0);
    }
}

void q30_run_dmap_active()
{
    if(!zasm30_ffscript_version)
        return;

    zasm30_reset_dmap_if_changed();
    const Q30ScriptRef *ref = q30_dmap_script(currdmap, q30_dmap_active);

    if(ref && ref->script && !q30_game_suspended(Z30SUS_DMAPSCRIPT))
        zasm30_run(SCRIPT_DMAP, ref->script, 0);
}

void q30_run_passive_subscreen()
{
    if(!zasm30_ffscript_version)
        return;

    zasm30_reset_dmap_if_changed();
    const Q30ScriptRef *ref = q30_dmap_script(currdmap, q30_dmap_passive_subscreen);

    if(ref && ref->script && !q30_game_suspended(Z30SUS_DMAPSCRIPT))
        zasm30_run(SCRIPT_PASSIVESUB, ref->script, 0);
}

static std::vector<word> zasm30_combo_cache;
static int zasm30_combo_cache_screen = -1;

// The current screen's combo scripts (q30_run_combo_scripts: in a 3.0 scrolling region, each
// screen of it in turn, with its own instances).
static void zasm30_combo_scripts_here(int waitdraw)
{
    const int screen_id = currmap * MAPSCRS + currscr;

    if(zasm30_combo_cache.size() != 7 * 176 || zasm30_combo_cache_screen != screen_id)
    {
        zasm30_combo_cache.assign(7 * 176, 0xFFFF);
        zasm30_combo_cache_screen = screen_id;

        for(int layer = 0; layer < 7; ++layer)
            for(int pos = 0; pos < 176; ++pos)
                zasm30_drop_instance(SCRIPT_COMBO, (layer << 16) | pos);
    }

    for(int layer = 0; layer < 7; ++layer)
    {
        extern bool zasm30_combo_layer_on(int layer);

        if(!zasm30_combo_layer_on(layer))
            continue;

        mapscr *m = layer ? &tmpscr2[layer - 1] : tmpscr;

        if(layer && m->valid == 0)
            continue;

        for(int pos = 0; pos < 176; ++pos)
        {
            const word cid = m->data[pos];
            const long key = (layer << 16) | pos;

            if(zasm30_combo_cache[layer * 176 + pos] != cid)
            {
                zasm30_combo_cache[layer * 176 + pos] = cid;
                zasm30_drop_instance(SCRIPT_COMBO, key);
            }

            const Q30ScriptRef *ref = q30_combo_script(cid);

            if(!ref || !ref->script || !zasm30_script_for(SCRIPT_COMBO, ref->script))
                continue;

            Zasm30Instance *in = zasm30_instance(SCRIPT_COMBO, key);

            if(!in->doscript)
                continue;

            if(waitdraw)
            {
                if(!in->waitdraw)
                    continue;
                in->waitdraw = false;
            }

            zasm30_run(SCRIPT_COMBO, ref->script, key);
        }
    }
}

void q30_run_combo_scripts(bool waitdraw)
{
    if(!zasm30_ffscript_version || q30_game_suspended(Z30SUS_COMBOSCRIPTS))
        return;

    if(!q30_region_each_screen(waitdraw ? Q30_EACH_COMBO_WAITDRAW : Q30_EACH_COMBO_SCRIPTS, zasm30_combo_scripts_here, waitdraw))
        zasm30_combo_scripts_here(waitdraw);
}

// The second half of the current screen's FFC scripts that called Waitdraw (in a 3.0 scrolling
// region, each screen of it in turn).
static void zasm30_ffc_waitdraw_here(int)
{
    if(!zasm30_ffc_waitdraw.any())
        return;

    for(int i = 0; i < tmpscr->ffc_count(); i++)
    {
        if(zasm30_ffc_waitdraw.has(i) && tmpscr->ffscript[i])
        {
            zasm30_ffc_waitdraw.unset(i);
            ZScriptVersion::RunScript(SCRIPT_FFC, tmpscr->ffscript[i], i);
        }
    }

    zasm30_ffc_waitdraw.clear();
}

void q30_run_ffc_waitdraw()
{
    if(!zasm30_ffscript_version || q30_game_suspended(Z30SUS_FFCSCRIPTS))
        return;

    if(!q30_region_each_screen(Q30_EACH_FFC_WAITDRAW, zasm30_ffc_waitdraw_here, 0))
        zasm30_ffc_waitdraw_here(0);
}

// The second half of a screen script that called Waitdraw, every screen of a scrolling region in
// turn (upstream's game_loop: for_every_base_screen_in_region ... waitdraw(ScriptType::Screen)).
static void zasm30_screen_waitdraw_here(int)
{
    if(!zasm30_screen_waitdraw)
        return;

    zasm30_screen_waitdraw = false;
    zasm30_run_screen_script();
}

void q30_run_screen_waitdraw()
{
    if(!zasm30_ffscript_version || q30_game_suspended(Z30SUS_SCREENSCRIPTS))
        return;

    if(!q30_region_each_screen(Q30_EACH_SCREEN_SCRIPT, zasm30_screen_waitdraw_here, 0))
        zasm30_screen_waitdraw_here(0);
}

// The second half of a hero, DMap or passive subscreen script that called Waitdraw.
static void zasm30_run_waitdraw_half(byte type, word script, long key)
{
    std::map<std::pair<int,long>, Zasm30Instance*>::iterator it = zasm30_instances.find(std::make_pair((int)type, key));

    if(!script || it == zasm30_instances.end() || !it->second->waitdraw || !it->second->doscript)
        return;

    if(q30_game_suspended(type == SCRIPT_LINK ? Z30SUS_HEROACTIVE : Z30SUS_DMAPSCRIPT))
        return;

    it->second->waitdraw = false;
    zasm30_run(type, script, key);
}

// Runs after the global script's Waitdraw half, with the generic timing at POST_PLAYER_WAITDRAW.
// Each script group runs its Waitdraw half, then the generic scripts waiting for the point that
// follows it, in upstream's order (zc/zelda.cpp game_loop). This used to run the WAITDRAW point
// here, which walked the generic timing all the way round to the next frame's WAITDRAW first, so
// every generic script ran twice a frame.
void q30_run_waitdraw_scripts()
{
    if(!zasm30_ffscript_version)
        return;

    if(q30_hero_scripts[2] && q30_hero_scripts[2][0].command != 0xFFFF)
        zasm30_run_waitdraw_half(SCRIPT_LINK, 2, 2);
    zasm30_generic_passive(Z30T_POST_PLAYER_WAITDRAW);

    const Q30ScriptRef *dmap = q30_dmap_script(currdmap, q30_dmap_active);
    if(dmap)
        zasm30_run_waitdraw_half(SCRIPT_DMAP, dmap->script, 0);
    zasm30_generic_passive(Z30T_POST_DMAPDATA_ACTIVE_WAITDRAW);

    const Q30ScriptRef *passive = q30_dmap_script(currdmap, q30_dmap_passive_subscreen);
    if(passive)
        zasm30_run_waitdraw_half(SCRIPT_PASSIVESUB, passive->script, 0);
    zasm30_generic_passive(Z30T_POST_DMAPDATA_PASSIVESUBSCREEN_WAITDRAW);

    q30_run_screen_waitdraw();
    zasm30_generic_passive(Z30T_POST_SCREEN_WAITDRAW);
    q30_run_ffc_waitdraw();
    zasm30_generic_passive(Z30T_POST_FFC_WAITDRAW);
    q30_run_combo_scripts(true);
    zasm30_generic_passive(Z30T_POST_COMBO_WAITDRAW);
    zasm30_item_engine(true);
    zasm30_generic_passive(Z30T_POST_ITEM_WAITDRAW);
    q30_run_npc_scripts(true);
    zasm30_generic_passive(Z30T_POST_NPC_WAITDRAW);
    q30_run_eweapon_scripts(true);
    zasm30_generic_passive(Z30T_POST_EWPN_WAITDRAW);
    q30_run_lweapon_scripts(true);
    zasm30_generic_passive(Z30T_POST_LWPN_WAITDRAW);
    q30_run_itemsprite_scripts(true);
    zasm30_generic_passive(Z30T_POST_ITEMSPRITE_WAITDRAW);
}

// Set while init_game or cont_game opens the screen before the global script is set up for the
// game (quests with the old Init timing, and continues): q30_warp_script_check then runs nothing.
bool q30_warp_scripts_held = false;

// How many times q30_warp_script_check has run the global script: init_game sees whether the
// opening gave it its first frame.
int q30_warp_global_runs = 0;

// Upstream's FFScript::warpScriptCheck, for newer quests. Before the engine holds the game for a
// screen's opening wipe, a warp's fade or zap, or the frame before a tile warp, "Scripts Draw
// During Warps" (qr_SCRIPTDRAWSINWARPS) runs the global, item, hero, DMap and passive subscreen
// scripts for one frame and then their Waitdraw halves, so what they set up and draw is there
// through it: at a game start Mystical Harps' HUD, A item and mermaid Ariana show through the
// opening, as upstream, not only once it ends. Without that rule, "Passive Subscreen Script Runs
// When Game Is Frozen" runs the passive subscreen script alone. (Upstream also runs a preload
// screen script here; this engine doesn't keep that flag.) Nothing for 2.53 quests.
// qr_SCRIPTDRAWSINWARPS (rule 165). Upstream switches it off for 2.55 quests older than build 44
// as it reads them (the same block that clears qr_ITEMSCRIPTSKEEPRUNNING, q30_items_keep_running).
static bool q30_scripts_draw_in_warps()
{
    return q30_quest_rule(165) && !(quest_header_zelda_version == 0x255 && quest_header_zelda_build < 44);
}

void q30_warp_script_check()
{
    // (and never from inside a running script: they don't nest here)
    if(!zasm30_ffscript_version || q30_warp_scripts_held || zasm30_run_depth > 0)
        return;

    const Q30ScriptRef *passive = q30_dmap_script(currdmap, q30_dmap_passive_subscreen);

    if(q30_scripts_draw_in_warps())     // (runWarpScripts(false), then (true))
    {
        const bool held = q30_game_suspended(Z30SUS_GLOBALGAME);

        if(g_doscript && !held)
        {
            ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_GAME);
            ++q30_warp_global_runs;
        }

        zasm30_item_engine(false);
        if(!q30_game_suspended(Z30SUS_HEROACTIVE))
            zasm30_run_hero(2);     // the hero's active script alone (no FakeZ step: not a frame)
        q30_run_dmap_active();
        q30_run_passive_subscreen();

        if(global_wait && !held)
        {
            ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_GAME);
            global_wait = false;
        }

        zasm30_item_engine(true);

        if(q30_hero_scripts[2] && q30_hero_scripts[2][0].command != 0xFFFF)
            zasm30_run_waitdraw_half(SCRIPT_LINK, 2, 2);

        const Q30ScriptRef *dmap = q30_dmap_script(currdmap, q30_dmap_active);
        if(dmap)
            zasm30_run_waitdraw_half(SCRIPT_DMAP, dmap->script, 0);
        if(passive)
            zasm30_run_waitdraw_half(SCRIPT_PASSIVESUB, passive->script, 0);
    }
    else if(q30_quest_rule(684))    // qr_PASSIVE_SUBSCRIPT_RUNS_WHEN_GAME_IS_FROZEN
    {
        q30_run_passive_subscreen();

        if(passive)
            zasm30_run_waitdraw_half(SCRIPT_PASSIVESUB, passive->script, 0);
    }
}

// 2.55/3.0 quests with the old Init timing (qr_OLD_INIT_SCRIPT_TIMING): upstream's init_game sets
// up the active global script before the opening, whose warp check can give it its first frame,
// and runs Init (or onSaveLoad) only after the opening, each script with its own data, so the
// active script then goes on from where it waited (Dragon Dream's Active script copies a HUD icon's
// tiles before the first frame). This engine keeps one slot for the global scripts 0-3: the Init
// or onSaveLoad script runs here with that slot's state set aside, and put back after.
void q30_run_global_aside(word script)
{
    static long saved_stack[ZSCRIPT_STACK_ALLOC];
    const refInfo saved_ri = globalScriptData;
    memcpy(saved_stack, global_stack, sizeof(saved_stack));
    Zasm30Frame saved_frame;
    std::swap(saved_frame, zasm30_frames[33]);
    const word saved_doscript = g_doscript;
    const bool saved_wait = global_wait;

    globalScriptData.Clear();
    clear_global_stack();
    ZScriptVersion::RunScript(SCRIPT_GLOBAL, script);

    zasm30_release_frame(zasm30_frames[33]);
    std::swap(saved_frame, zasm30_frames[33]);
    globalScriptData = saved_ri;
    memcpy(global_stack, saved_stack, sizeof(saved_stack));
    g_doscript = saved_doscript;
    global_wait = saved_wait;
}

void q30_run_onlaunch()
{
    if(zasm30_ffscript_version && q30_global_scripts[4] && q30_global_scripts[4][0].command != 0xFFFF)
    {
        zasm30_drop_instance(SCRIPT_GLOBAL, 4);
        zasm30_menu_script(SCRIPT_GLOBAL, 4, 4);
    }
}

void q30_run_continue()
{
    // upstream cont_game: generic scripts set to end or restart on a continue do, then CONTINUE
    q30_generic_time_exit(Z30ST_CONTINUE);
    q30_throw_generic_event(Z30EV_CONTINUE);

    if(zasm30_ffscript_version)
        zasm30_items_init();

    if(zasm30_ffscript_version && q30_global_scripts[5] && q30_global_scripts[5][0].command != 0xFFFF)
    {
        zasm30_drop_instance(SCRIPT_GLOBAL, 5);
        zasm30_run(SCRIPT_GLOBAL, 5, 5);
        zasm30_drop_instance(SCRIPT_GLOBAL, 5);
    }
}

static void zasm30_update_input();

static void zasm30_frame_start();
static void z30_scrdata_savetest();
static void zasm30_subdump_tick();
static void z30_clear_script_lights();

void q31_enemy_watch(int stage);   // guys.cpp: diagnostics (ZC_ENEMY_TRACE)

void q30_gen_timing(int timing)
{
    q31_enemy_watch(timing);
    if(!zasm30_ffscript_version)
        return;

    if(timing == Z30T_START_FRAME)
    {
        zasm30_frame_start();
        z30_scrdata_savetest();
        zasm30_subdump_tick();

        // with the frame's other script drawing, which game_loop now clears just before this stage
        // (upstream), and keeps while a message freezes the game
        const bool freezemsg = (msg_active || (intropos && intropos < 72) || (linkedmsgclk && get_bit(quest_rules, qr_MSGDISAPPEAR)))
                               && get_bit(quest_rules, qr_MSGFREEZE);
        if(!freezemsg)
            z30_clear_script_lights();
    }

    if(timing == Z30T_POST_POLL_INPUT)
        zasm30_update_input();

    zasm30_generic_passive(timing);

    // Item scripts run just after the Hero, or before for quests made before that timing changed.
    const bool old_timing = q255_compat_rule_version < 4 || q30_quest_rule(Z30_QR_OLD_ITEMDATA_SCRIPT_TIMING);

    if(timing == (old_timing ? Z30T_POST_EWPN_SCRIPT : Z30T_POST_PLAYER_ANIMATE))
        zasm30_item_engine(false);
}

bool q30_scripts_active()
{
    return zasm30_ffscript_version != 0;
}

// The last frame's remaining generic stages (POST_STRINGS, END_FRAME), run before the next frame
// clears the script drawing, as upstream runs them at the end of its frame. Nothing if they ran.
void q30_gen_frame_end()
{
    if(!zasm30_ffscript_version || zasm30_genscript_timing == Z30T_START_FRAME)
        return;

    zasm30_generic_passive(Z30T_END_FRAME);
}

// The scrolling loop (LinkClass::scrollscr) runs no game_loop, but upstream keeps the generic
// scripts going through it (run_generic_scrolling, run_scrolling_script): each frame they run
// every stage up to this one.
static void z30_scroll_scripts(bool waitdraw, bool start);     // below

void q30_scroll_generic(int timing)
{
    if(zasm30_ffscript_version)
        zasm30_generic_passive(timing);
}

// The script drawing so far (and the lights with it) goes, before a scroll's frame draws its own.
void q30_scroll_clear_draws()
{
    script_drawing_commands.Clear();
    z30_clear_script_lights();
}

// Upstream's run_scrolling_script_int, after the global script: through a scroll a 2.55 or newer
// quest also runs the hero's active script, the DMap's and the passive subscreen's (or, in the
// Waitdraw pass, their Waitdraw halves), each followed by its generic stage: a DMap script
// that draws shallow water over both scrolling screens keeps drawing it.
void q30_scroll_scripts(bool waitdraw)
{
    z30_scroll_scripts(waitdraw, false);
}

// (start: a scroll's first frame, where upstream's generic stages see Link scrolling and the other scripts don't yet)
static void z30_scroll_scripts_stage(int timing, bool start)
{
    if(start)
        Link.q30_scroll_stage(timing, true);
    else
        zasm30_generic_passive(timing);
}

static void z30_scroll_scripts(bool waitdraw, bool start)
{
    if(!zasm30_ffscript_version)
        return;

    const Q30ScriptRef *dmap = q30_dmap_script(currdmap, q30_dmap_active);
    const Q30ScriptRef *passive = q30_dmap_script(currdmap, q30_dmap_passive_subscreen);

    if(waitdraw)
    {
        z30_scroll_scripts_stage(Z30T_POST_GLOBAL_WAITDRAW, start);
        if(q30_hero_scripts[2] && q30_hero_scripts[2][0].command != 0xFFFF)
            zasm30_run_waitdraw_half(SCRIPT_LINK, 2, 2);
        z30_scroll_scripts_stage(Z30T_POST_PLAYER_WAITDRAW, start);
        if(dmap)
            zasm30_run_waitdraw_half(SCRIPT_DMAP, dmap->script, 0);
        z30_scroll_scripts_stage(Z30T_POST_DMAPDATA_ACTIVE_WAITDRAW, start);
        if(passive)
            zasm30_run_waitdraw_half(SCRIPT_PASSIVESUB, passive->script, 0);
        z30_scroll_scripts_stage(Z30T_POST_DMAPDATA_PASSIVESUBSCREEN_WAITDRAW, start);
        return;
    }

    zasm30_run_hero(2);         // the hero's active script alone (no FakeZ step, as upstream here)
    zasm30_generic_passive(Z30T_POST_PLAYER_ACTIVE);
    q30_run_dmap_active();
    zasm30_generic_passive(Z30T_POST_DMAPDATA_ACTIVE);
    q30_run_passive_subscreen();
    zasm30_generic_passive(Z30T_POST_DMAPDATA_PASSIVESUBSCREEN);
}

static void zasm30_run_screen_preload(int);     // ffscript.cpp

// Upstream's run_scrolling_script_int: what runs in each half of a scroll's frame, with its generic
// stages. First the scripts of screens that run theirs at the screen's load, the global script, the
// hero's, DMap's and passive subscreen's and the items'; then all their Waitdraw halves.
void q30_scroll_script_frame(bool waitdraw)
{
    if(waitdraw)
    {
        if(!q30_game_suspended(Z30SUS_GLOBALGAME))
        {
            if(global_wait && g_doscript)
                ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_GAME);

            global_wait = false;
        }

        q30_scroll_scripts(true);
        q30_run_screen_waitdraw();
        zasm30_generic_passive(Z30T_POST_SCREEN_WAITDRAW);
        q30_item_scripts_tick(true);
        zasm30_generic_passive(Z30T_POST_ITEM_WAITDRAW);
        return;
    }

    if(!zasm30_screen_preload.empty() && !q30_game_suspended(Z30SUS_SCREENSCRIPTS) && !q30_region_each_screen(Q30_EACH_SCREEN_SCRIPT, zasm30_run_screen_preload, 0))
        zasm30_run_screen_preload(0);

    zasm30_generic_passive(Z30T_POST_FFCS);

    if(g_doscript && !q30_game_suspended(Z30SUS_GLOBALGAME))
        ZScriptVersion::RunScript(SCRIPT_GLOBAL, GLOBAL_SCRIPT_GAME);

    zasm30_generic_passive(Z30T_POST_GLOBAL_ACTIVE);
    q30_scroll_scripts(false);

    // (the items' before their stage in quests made before that timing changed, as q30_gen_timing)
    const bool old_timing = q255_compat_rule_version < 4 || q30_quest_rule(Z30_QR_OLD_ITEMDATA_SCRIPT_TIMING);

    if(old_timing)
        q30_item_scripts_tick(false);

    zasm30_generic_passive(Z30T_POST_OLD_ITEMDATA_SCRIPT);

    if(!old_timing)
        q30_item_scripts_tick(false);
}

// Before a scroll's first frame upstream's scrollscr runs the Waitdraw halves still pending from
// the frame the scroll starts in, after the global script's: the hero's, the DMap's, the passive
// subscreen's, the screens', the FFCs', the items', the eweapons' and the item sprites', each
// with its generic stage. Left pending, the scroll's frames would run those halves the wrong way
// round, a DMap script drawing with the frame before's Game->Scrolling.
void q30_scroll_start_waitdraw()
{
    if(!zasm30_ffscript_version)
        return;

    z30_scroll_scripts(true, true);     // (from the generic stage after the global script's)
    q30_run_screen_waitdraw();
    z30_scroll_scripts_stage(Z30T_POST_SCREEN_WAITDRAW, true);
    q30_run_ffc_waitdraw();
    z30_scroll_scripts_stage(Z30T_POST_COMBO_WAITDRAW, true);
    zasm30_item_engine(true);
    z30_scroll_scripts_stage(Z30T_POST_NPC_WAITDRAW, true);
    q30_run_eweapon_scripts(true);
    z30_scroll_scripts_stage(Z30T_POST_EWPN_WAITDRAW, true);
    q30_run_itemsprite_scripts(true);
    z30_scroll_scripts_stage(Z30T_POST_ITEMSPRITE_WAITDRAW, true);
}

static void z30_reset_script_objects();
static void zasm30_reset_register_state();
static void z30_scrdata_game_init(bool first);     // q30_scripts_save.h
static void zasm30_live_game_init();                // q30_scripts_live.h

void q30_game_init(bool first)
{
    // limits a newer quest's script set (Game->MaxNPCs ...) end with that game
    guys.setMax(SLMAX);
    Lwpns.setMax(SLMAX);
    Ewpns.setMax(SLMAX);
    items.setMax(SLMAX);
    zasm30_live_game_init();     // (q30_scripts_live.h: what a newer quest's script changed in Link's steps)

    if(!zasm30_ffscript_version)
        return;

    zasm30_reset_register_state();
    zasm30_items_init();

    // Newer scripts draw to the screen unless they ask otherwise. init_game runs before the
    // quest's script format is known, so this is the place that can tell.
    zscriptDrawingRenderTarget->SetCurrentRenderTarget(-1);

    zasm30_count_generic();
    zasm30_genscript_timing = Z30T_START_FRAME;

    if(getenv("ZC_Q30_TRACE"))     // which generic scripts start, and what ends them or wakes them
        for(int q = 1; q <= zasm30_max_generic; ++q)
            if(q30_generic_scripts[q])
                al_trace("q30: generic slot %d: run %d exit %04x reload %04x events %08lx\n", q, (int)zasm30_generic[q].run,
                         (unsigned)zasm30_generic[q].exit_state, (unsigned)zasm30_generic[q].reload_state, (unsigned long)zasm30_generic[q].event_state);

    for(int q = 1; q < Q30_GENERIC_SLOTS; ++q)
    {
        if(zasm30_generic[q].loaded)
        {
            if(first)
            {
                zasm30_generic[q].waituntil = Z30T_START_FRAME;
                zasm30_generic[q].atleast = true;
            }
            // A saved game keeps which ones ran through the quest's data here.
        }
    }

    // A loaded game: generic scripts set to end or restart on a reload do (upstream init_game).
    if(!first)
        q30_generic_time_exit(Z30ST_RELOAD);

    // Each generic that starts running does so at the game's start, then gets the INIT event.
    zasm30_generic_passive(Z30T_INIT);
    q30_throw_generic_event(Z30EV_INIT);
}

#endif
