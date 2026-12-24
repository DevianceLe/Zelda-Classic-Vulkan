// The script debugger's side of the engine (port/debugger30/dbg30.h): which scripts run and where
// they are, their variables, arrays and objects, and calling a function of theirs. Included by
// ffscript.cpp after everything it reads.
//
// Only 2.55 and 3.0 quests have any of this. A quest whose scripts were compiled by 3.0 with debug
// data has the whole debugger; for the others its window shows what scripts print.

#ifdef ZC_DEBUGGER30

#include "port/debugger30/dbg30.h"
#include "zcmusic.h"

namespace
{

struct ZdbgScript
{
    refInfo *ri;
    Zasm30Frame *frame;
    int type, script;
    long key;
};

int zdbg_names_of(int type)
{
    switch(type)
    {
    case SCRIPT_FFC: return q30_names_ffc;
    case SCRIPT_GLOBAL: return q30_names_global;
    case SCRIPT_ITEM: return q30_names_item;
    case SCRIPT_NPC: return q30_names_npc;
    case SCRIPT_LWPN: return q30_names_lweapon;
    case SCRIPT_EWPN: return q30_names_eweapon;
    case SCRIPT_LINK: return q30_names_hero;
    case SCRIPT_DMAP: case SCRIPT_ONMAP: case SCRIPT_ACTIVESUB: case SCRIPT_PASSIVESUB: return q30_names_dmap;
    case SCRIPT_SCREEN: return q30_names_screen;
    case SCRIPT_ITEMSPRITE: return q30_names_itemsprite;
    case SCRIPT_COMBO: return q30_names_combo;
    case SCRIPT_GENERIC: case SCRIPT_GENERICFROZEN: return q30_names_generic;
    case SCRIPT_ENGINESUB: return q30_names_subscreen;
    }

    return -1;
}

const char *zdbg_type_name(int type)
{
    switch(type)
    {
    case SCRIPT_FFC: return "FFC";
    case SCRIPT_GLOBAL: return "GLOBAL";
    case SCRIPT_ITEM: return "ITEMDATA";
    case SCRIPT_NPC: return "NPC";
    case SCRIPT_LWPN: return "LWEAPON";
    case SCRIPT_EWPN: return "EWEAPON";
    case SCRIPT_LINK: return "HERO";
    case SCRIPT_DMAP: case SCRIPT_ONMAP: case SCRIPT_ACTIVESUB: case SCRIPT_PASSIVESUB: return "DMAP";
    case SCRIPT_SCREEN: return "SCREEN";
    case SCRIPT_ITEMSPRITE: return "ITEMSPRITE";
    case SCRIPT_COMBO: return "COMBODATA";
    case SCRIPT_GENERIC: case SCRIPT_GENERICFROZEN: return "GENERIC";
    case SCRIPT_ENGINESUB: return "SUBSCREEN";
    }

    return "UNKNOWN";
}

std::string zdbg_name(int type, int script)
{
    const int table = zdbg_names_of(type), slot = type == SCRIPT_GLOBAL ? script : script - 1;

    if(table >= 0)
    {
        for(std::map<std::string, int>::const_iterator it = q30_script_names[table].begin(); it != q30_script_names[table].end(); ++it)
            if(it->second == slot)
                return it->first;
    }

    char b[24];
    sprintf(b, "#%d", script);
    return b;
}

void zdbg_add(std::vector<ZdbgScript> &list, refInfo *r, Zasm30Frame *f, int type, int script, long key)
{
    for(size_t n = 0; n < list.size(); ++n)
        if(list[n].ri == r)
            return;

    ZdbgScript s;
    s.ri = r;
    s.frame = f;
    s.type = type;
    s.script = script;
    s.key = key;
    list.push_back(s);
}

// Every script that runs or waits for a later frame.
void zdbg_scripts(std::vector<ZdbgScript> &list)
{
    for(size_t n = zasm30_destructor_runs.size(); n-- > 0; )
        if(!zasm30_destructor_runs[n]->call)
            zdbg_add(list, &zasm30_destructor_runs[n]->ri, &zasm30_destructor_runs[n]->frame, zasm30_destructor_runs[n]->type,
                     zasm30_destructor_runs[n]->script, 0);

    // the one that runs now, and those it interrupted
    if(zasm30_run_depth > 0 && ri && zasm30_cur_frame && !(zasm30_destructor_runs.size() && zasm30_destructor_runs.back()->call))
        zdbg_add(list, ri, zasm30_cur_frame, curScriptType, curScriptNum, zasm30_cur_inst ? zasm30_cur_inst->key : 0);

    for(size_t n = zdbg_outer.size(); n-- > 0; )
        if(zdbg_outer[n].ri)
            zdbg_add(list, zdbg_outer[n].ri, zdbg_outer[n].frame, zdbg_outer[n].type, zdbg_outer[n].script, 0);

    if(!Playing || !game)
        return;

    if(g_doscript && globalScriptData.pc)
        zdbg_add(list, &globalScriptData, &zasm30_frames[33], SCRIPT_GLOBAL, GLOBAL_SCRIPT_GAME, 0);

    if(!zasm30_screen_done && zasm30_screen_ri.pc)
        if(const Zasm30ScreenScript *s = zasm30_screen_script(currmap * MAPSCRS + currscr, true))
            zdbg_add(list, &zasm30_screen_ri, &zasm30_frames[34], SCRIPT_SCREEN, s->script, 0);

    for(int i = 0; i < Q30_MAXFFCS; ++i)
        if(tmpscr->ffscript[i] && tmpscr->initialized[i] && ffcScriptData[i].pc)
            zdbg_add(list, &ffcScriptData[i], &zasm30_ffc_frame(i), SCRIPT_FFC, tmpscr->ffscript[i], i);

    for(std::map<std::pair<int, long>, Zasm30Instance *>::const_iterator it = zasm30_instances.begin(); it != zasm30_instances.end(); ++it)
        if(it->second->doscript && it->second->initialized && it->second->ri.pc)
            zdbg_add(list, &it->second->ri, &it->second->frame, it->first.first, it->second->script, it->first.second);
}

bool zdbg_find(dbg30::ScriptId id, ZdbgScript &found)
{
    if(!id)
        return false;

    std::vector<ZdbgScript> list;
    zdbg_scripts(list);

    for(size_t n = 0; n < list.size(); ++n)
    {
        if(list[n].ri == id)
        {
            found = list[n];
            return true;
        }
    }

    return false;
}

// Its frame alone; the one that runs now is found at once (asked for with every command).
Zasm30Frame *zdbg_frame(dbg30::ScriptId id)
{
    if(id && zasm30_run_depth > 0 && id == ri)
        return zasm30_cur_frame;

    ZdbgScript s;
    return zdbg_find(id, s) ? s.frame : NULL;
}

// Between frames no script's registers are in place (the last one's may be gone): some to use.
struct ZdbgRegs
{
    refInfo *s_ri;
    Zasm30Frame *s_frame;
    long s_arg1, s_arg2, s_flag;

    ZdbgRegs() : s_ri(ri), s_frame(zasm30_cur_frame), s_arg1(sarg1), s_arg2(sarg2), s_flag(0)
    {
        static refInfo spare;
        static Zasm30Frame spare_frame;

        if(zasm30_run_depth == 0)
        {
            ri = &spare;
            zasm30_cur_frame = &spare_frame;
        }
        else
            s_flag = ri->scriptflag;
    }

    ~ZdbgRegs()
    {
        if(zasm30_run_depth != 0)
            ri->scriptflag = s_flag;

        ri = s_ri;
        zasm30_cur_frame = s_frame;
        sarg1 = s_arg1;
        sarg2 = s_arg2;
    }
};

struct ZdbgHost : public dbg30::Host
{
    void running(std::vector<dbg30::RunningScript> &out)
    {
        std::vector<ZdbgScript> list;
        zdbg_scripts(list);

        for(size_t n = 0; n < list.size(); ++n)
        {
            const ZdbgScript &s = list[n];
            dbg30::RunningScript r;
            r.id = s.ri;
            r.name = zdbg_name(s.type, s.script) + " (" + zdbg_type_name(s.type) + ")";
            r.sprite = s.type == SCRIPT_NPC || s.type == SCRIPT_LWPN || s.type == SCRIPT_EWPN || s.type == SCRIPT_ITEMSPRITE ? (int)s.key : 0;
            out.push_back(r);
        }
    }

    dbg30::ScriptId current()
    {
        return zasm30_run_depth > 0 ? ri : NULL;
    }

    bool calls(dbg30::ScriptId id, std::vector<unsigned> &pcs)
    {
        const Zasm30Frame *f = zdbg_frame(id);

        if(!f)
            return false;

        long pc = -1;

        if(zasm30_run_depth > 0 && id == ri)
            pc = zasm30_dbg_pc;
        else
        {
            for(size_t n = zdbg_outer.size(); n-- > 0 && pc < 0; )
                if(zdbg_outer[n].ri == id)
                    pc = zdbg_outer[n].pc;

            // (one that waits goes on with the command after its Waitframe)
            if(pc < 0)
                pc = zc_max(0L, (long)((const refInfo *)id)->pc - 1);
        }

        pcs.push_back((unsigned)pc);

        for(size_t n = f->ret.size(); n-- > 0; )
            pcs.push_back((unsigned)(f->ret[n] - 1));

        return true;
    }

    int depth(dbg30::ScriptId id)
    {
        const Zasm30Frame *f = zdbg_frame(id);
        return f ? (int)f->ret.size() : 0;
    }

    // Where a call's variables begin on the stack: the frame register's value there. The callers'
    // were noted as they made their calls.
    long *stack_at(dbg30::ScriptId id, int frame, int offset)
    {
        Zasm30Frame *f = zdbg_frame(id);

        if(!f || frame < 0 || frame > (int)f->calls.size())
            return NULL;

        const long base = frame ? f->calls[f->calls.size() - frame].first : ((const refInfo *)id)->d[4];
        const long at = base + offset;
        return at >= 0 && at < (long)f->wstack.size() ? &f->wstack[at] : NULL;
    }

    int read_stack(dbg30::ScriptId id, int frame, int offset)
    {
        const long *v = stack_at(id, frame, offset);
        return v ? *v : -10000;
    }

    void write_stack(dbg30::ScriptId id, int frame, int offset, int value)
    {
        if(long *v = stack_at(id, frame, offset))
            *v = value;
    }

    int this_of(dbg30::ScriptId id, int frame)
    {
        const Zasm30Frame *f = zdbg_frame(id);

        if(!f || frame < 0 || frame > (int)f->calls.size())
            return 0;

        if(frame < (int)f->calls.size())
            return f->calls[f->calls.size() - 1 - frame].second;

        for(size_t n = 0; n < zasm30_destructor_runs.size(); ++n)
            if(&zasm30_destructor_runs[n]->frame == f)
                return zasm30_destructor_runs[n]->id;

        return 0;
    }

    int read_instance(dbg30::ScriptId id, int index)
    {
        const Zasm30Frame *f = zdbg_frame(id);
        return f && index >= 0 && index < 256 ? f->inst[index] : 0;
    }

    void write_instance(dbg30::ScriptId id, int index, int value)
    {
        Zasm30Frame *f = zdbg_frame(id);

        if(f && index >= 0 && index < 256)
            f->inst[index] = value;
    }

    int read_global(int index)
    {
        return game && index >= 0 && index < ZASM30_GD_LAST ? (int)get_register(GD(index)) : 0;
    }

    void write_global(int index, int value)
    {
        if(game && index >= 0 && index < ZASM30_GD_LAST)
            set_register(GD(index), value);
    }

    int get_reg(int reg)
    {
        ZdbgRegs regs;
        return get_register(reg);
    }

    void set_reg(int reg, int value)
    {
        // (what names an object for the next command of the running script is that script's)
        if(zasm30_run_depth > 0)
        {
            set_register(reg, value);
            return;
        }

        ZdbgRegs regs;
        set_register(reg, value);
    }

    int array_size(int ptr)
    {
        if(!ptr || !game)
            return -1;

        ZdbgRegs regs;
        const long p = zasm30_aptr(ptr);
        return ArrayH::isValid(p) ? (int)ArrayH::getSize(p) : -1;
    }

    bool array_get(int ptr, int index, int &value, int &kind)
    {
        ZdbgRegs regs;
        const long p = zasm30_aptr(ptr);

        if(!ArrayH::isValid(p))
            return false;

        value = ArrayH::getElement(p, index);
        kind = zasm30_gc_arrays() ? zasm30_ptr_elem_type(p, index) : 0;
        return true;
    }

    bool array_set(int ptr, int index, int value, int kind)
    {
        ZdbgRegs regs;
        const long p = zasm30_aptr(ptr);

        if(!ArrayH::isValid(p))
            return false;

        if(zasm30_is_iarr_proxy(p))
            zasm30_iarr_type = kind;
        else if(zasm30_array_holds(p))
            zasm30_elem_write(p, index, value, kind);

        ArrayH::setElement(p, index, value);
        zasm30_iarr_write_back();
        return true;
    }

    int internal_array(int reg, int ref_reg, int ref)
    {
        if(!zasm30_gc_arrays())
            return 0;

        const long to = ref_reg ? ref : 0;

        for(std::map<long, Zasm30Internal>::const_iterator it = zasm30_internals.begin(); it != zasm30_internals.end(); ++it)
            if(!it->second.expired && it->second.var == reg && it->second.ref == to && it->second.refreg == ref_reg)
                return it->first;

        const long id = zasm30_object_id_new();

        if(id)
        {
            Zasm30Internal ia;
            ia.var = reg;
            ia.refreg = ref_reg;
            ia.ref = to;
            ia.expired = false;
            zasm30_internals[id] = ia;
            zasm30_obj_refs[id] = 1;
        }

        return id;
    }

    int new_array(const std::vector<int> &values)
    {
        const long id = zasm30_new_array_or_collect((long)values.size()), p = id ? zasm30_aptr(id) : 0;

        for(size_t n = 0; p && n < values.size(); ++n)
            ArrayH::setElement(p, (long)n, values[n]);

        return id;
    }

    bool field_get(int object, int index, int &value)
    {
        const Zasm30Object *o = zasm30_object(object);

        if(!o || index < 0 || index >= (int)o->data.size())
            return false;

        value = o->data[index];
        return true;
    }

    bool field_set(int object, int index, int value)
    {
        Zasm30Object *o = zasm30_object(object);

        if(!o || index < 0 || index >= (int)o->data.size())
            return false;

        if(index >= o->nvars || (index < (int)o->types.size() && o->types[index]))
        {
            zasm30_ref_inc(value);
            zasm30_ref_dec(o->data[index]);

            if((o = zasm30_object(object)) == NULL)     // (a destructor ran)
                return false;
        }

        o->data[index] = value;
        return true;
    }

    int class_pc(int object)
    {
        const Zasm30Object *o = zasm30_object(object);
        return o ? (int)o->made_at : 0;
    }

    void ref(int id, bool more)
    {
        if(more)
            zasm30_ref_inc(id);
        else
            zasm30_ref_dec(id);
    }

    // In the manner of a destructor's run: with a state of its own, and the script it interrupts
    // goes on as if nothing had happened.
    bool call(unsigned pc, int this_reg, int this_value, const std::vector<int> &args, int &result, std::string &error)
    {
        if(!game || !zasm30_stream || Quit)
        {
            error = "Cannot call functions before scripts have started";
            return false;
        }

        if(zasm30_destructor_runs.size() >= 256 || (long)args.size() >= ZASM30_STACK_SIZE)
        {
            error = "Function call overflowed";
            return false;
        }

        Zasm30DestructorRun *run = new Zasm30DestructorRun();
        run->call = true;
        run->this_reg = this_reg;
        run->this_value = this_value;
        run->ri.Clear();
        run->ri.pc = pc;
        run->frame.wstack.resize(ZASM30_STACK_SIZE, 0);
        run->frame.sp = ZASM30_STACK_SIZE - (long)args.size();
        run->code = zasm30_stream;

        for(size_t n = 0; n < args.size(); ++n)
            run->frame.wstack[ZASM30_STACK_SIZE - 1 - n] = args[n];

        const byte type = zasm30_run_depth > 0 ? curScriptType : (byte)SCRIPT_GLOBAL;
        const word script = zasm30_run_depth > 0 ? curScriptNum : (word)GLOBAL_SCRIPT_GAME;
        const long counted = numInstructions;
        run->type = type;
        run->script = script;
        zasm30_destructor_runs.push_back(run);
        zasm30_destructor_next = run;
        run_script(type, script, 0);
        zasm30_destructor_next = NULL;
        numInstructions = counted;
        zasm30_destructor_runs.pop_back();
        result = run->ri.d[2];
        const bool ok = run->returned;

        if(run->waited)
            error = "Cannot call Waitframe for expressions evaluated in the debugger";
        else if(run->slices > ZDBG_CALL_SLICES)
            error = "Detected possible infinite loop, aborting function call";
        else if(!ok)
            error = "Cannot quit the script from an expression evaluated in the debugger";

        zasm30_release_frame(run->frame);
        delete run;
        return ok;
    }

    void quiet(bool on)
    {
        q30_debugger_quiet = on;
    }

    std::string quest()
    {
        return qstpath ? get_filename(qstpath) : "";
    }

    std::string settings_file()
    {
        return "script_debugger.cfg";
    }

    bool picture(int bitmap, int &w, int &h, std::vector<unsigned> &rgba)
    {
        BITMAP *b = z30_bitmap_peek(bitmap);

        if(!b || b->w <= 0 || b->h <= 0)
            return false;

        // (one larger than the window's texture is shown smaller)
        const int part = zc_max(1, zc_max((b->w + 1023) / 1024, (b->h + 1023) / 1024));
        w = b->w / part;
        h = b->h / part;

        if(w <= 0 || h <= 0)
            return false;

        rgba.resize((size_t)w * h);

        for(int y = 0; y < h; ++y)
        {
            for(int x = 0; x < w; ++x)
            {
                const int c = getpixel(b, x * part, y * part) & 0xFF;
                const RGB &p = RAMpal[c];
                rgba[(size_t)y * w + x] = c ? 0xFF000000u | (unsigned)(p.b * 255 / 63) << 16 | (unsigned)(p.g * 255 / 63) << 8 | (unsigned)(p.r * 255 / 63) : 0;
            }
        }

        return true;
    }

    // The game stands still, and what the screen shows is its last frame: the sprite's pixels are
    // tinted there, and put back as they were afterwards.
    void highlight(int uid)
    {
        static int shown = 0;
        static BITMAP *kept = NULL;

        if(uid == shown)
            return;

        shown = uid;

        if(kept)
        {
            if(kept->w == screen->w && kept->h == screen->h)
                blit(kept, screen, 0, 0, 0, 0, kept->w, kept->h);

            destroy_bitmap(kept);
            kept = NULL;
        }

        if(!uid || !Playing)
            return;

        sprite *s = uid == Link.getUID() ? &Link : guys.getByUID(uid);

        if(!s) s = items.getByUID(uid);
        if(!s) s = Lwpns.getByUID(uid);
        if(!s) s = Ewpns.getByUID(uid);
        if(!s) return;

        BITMAP *mask = create_bitmap_ex(8, 256, zc_view_h);
        kept = create_bitmap_ex(8, screen->w, screen->h);
        blit(screen, kept, 0, 0, 0, 0, kept->w, kept->h);
        clear_bitmap(mask);

        const int s_x = q30_draw_cam_x, s_y = q30_draw_cam_y;
        const bool s_show = show_sprites;
        int cam_x = 0, cam_y = 0;

        if(q30_region_camera_used())
            q30_region_camera(0, 0, &cam_x, &cam_y);

        q30_draw_cam_x = cam_x;
        q30_draw_cam_y = cam_y;
        show_sprites = true;
        s->sprite::draw(mask);          // (its own tile: the kinds' ways of drawing can move it on)
        show_sprites = s_show;
        q30_draw_cam_x = s_x;
        q30_draw_cam_y = s_y;

        bool any = false;

        for(int y = 0; y < mask->h && !any; ++y)
            for(int x = 0; x < mask->w && !any; ++x)
                any = getpixel(mask, x, y) != 0;

        if(!any)                        // (nothing to see of it: where it is)
        {
            const int x = int(s->x + s->xofs) - cam_x, y = int(s->y + s->yofs) - int(s->z + s->zofs) - cam_y;
            rectfill(mask, x, y, x + 15, y + 15, 1);
        }

        // where updatescr() puts the picture
        const int up = (tmpscr->flags3 & fNOSUBSCR) && !(tmpscr->flags3 & fNOSUBSCROFFSET) ? playing_field_offset / 2 : 0;
        const int left = scrx + 32 - (screen_scale - 1) * 128, top = scry + 8 - (screen_scale - 1) * (zc_view_h / 2);
        const int tint = bestfit_color(RAMpal, 0, 25, 27);

        for(int y = 0; y < mask->h * screen_scale; ++y)
        {
            for(int x = 0; x < mask->w * screen_scale; ++x)
            {
                if(getpixel(mask, x / screen_scale, y / screen_scale) > 0)
                {
                    const int at_x = left + x, at_y = top + y - up * screen_scale;
                    putpixel(screen, at_x, at_y, trans_table.data[tint][getpixel(kept, at_x, at_y) & 0xFF]);
                }
            }
        }

        destroy_bitmap(mask);
    }

    void rest()
    {
        if(zcmusic != NULL)
            zcmusic_poll();

        ::rest(10);
    }

    bool leaving()
    {
        return Quit || close_button_quit;
    }
};

ZdbgHost zdbg_host;
bool zdbg_was_open = false;

// Whether run_script calls zdbg_command: only while the window is open and the quest has debug data.
void zdbg_refresh()
{
    zdbg_commands = zdbg_data && dbg30::wants_commands();
}

} // namespace

static void zdbg_command(long pc)
{
    const long s_arg1 = sarg1, s_arg2 = sarg2, s_cmp1 = zasm30_cmp_op1, s_cmp2 = zasm30_cmp_op2;
    dbg30::before_command((unsigned)pc);
    sarg1 = s_arg1;
    sarg2 = s_arg2;
    zasm30_cmp_op1 = s_cmp1;
    zasm30_cmp_op2 = s_cmp2;
    zasm30_dbg_pc = pc;
}

static void zdbg_script_starts()
{
    dbg30::script_starts();
}

void q30_debugger_quest_data(const unsigned char *bytes, size_t n)
{
    dbg30::load(bytes, n);
    zdbg_data = n > 0 && dbg30::has_data();
    zdbg_refresh();
}

std::string q30_script_trace()
{
    if(!zdbg_data || zasm30_run_depth <= 0)
        return "";

    return dbg30::trace(zdbg_host, ri);
}

void q30_script_printed(const std::string &text, bool error)
{
    if(!zasm30_ffscript_version)
        return;

    if(error)
        dbg30::script_error();

    dbg30::print(text, error);

    // "Log Stack Trace on Trace": in the log, after each line a script prints
    if(!error && zdbg_data && q30_log_print_traces && !text.empty() && text[text.size() - 1] == '\n')
    {
        const std::string t = q30_script_trace();

        if(!t.empty())
            al_trace("%s\n", t.c_str() + 1);
    }
}

bool q30_debugger_is_open()
{
    return dbg30::is_open();
}

void q30_debugger_show(bool on)
{
    if(on)
        dbg30::open(&zdbg_host);
    else
        dbg30::close();

    zdbg_was_open = dbg30::is_open();
    set_config_int("ZSCRIPT", "debugger", zdbg_was_open ? 1 : 0);
    zdbg_refresh();
}

// The system menu: true when it is to close, so that what was asked for can happen.
bool q30_debugger_state_asked()
{
    return dbg30::state_asked();
}

// Once a frame, and in the menu.
void q30_debugger_frame()
{
    static bool looked = false;

    if(!zasm30_ffscript_version)
    {
        if(zdbg_data)
            q30_debugger_quest_data(NULL, 0);
    }
    else if(!looked && Playing)
    {
        // (it was open when the player was last closed; a replay is never held up by it)
        looked = true;

        if(!replay_active() && get_config_int("ZSCRIPT", "debugger", 0) && !dbg30::is_open())
            q30_debugger_show(true);
    }

    if(!dbg30::is_open())
        return;

    dbg30::frame();
    zdbg_refresh();

    if(zdbg_was_open && !dbg30::is_open())      // its close button
    {
        zdbg_was_open = false;
        set_config_int("ZSCRIPT", "debugger", 0);
    }
}

void q30_debugger_exit()
{
    zdbg_was_open = false;
    dbg30::close();
    zdbg_refresh();
}

#else // no second window on this system

static void zdbg_command(long) {}
static void zdbg_script_starts() {}
void q30_debugger_quest_data(const unsigned char *, size_t) {}
std::string q30_script_trace() { return ""; }
void q30_script_printed(const std::string &, bool) {}
bool q30_debugger_is_open() { return false; }
void q30_debugger_show(bool) {}
bool q30_debugger_state_asked() { return false; }
void q30_debugger_frame() {}
void q30_debugger_exit() {}

#endif
