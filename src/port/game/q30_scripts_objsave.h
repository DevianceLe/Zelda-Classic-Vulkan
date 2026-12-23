// What a 3.0 quest's scripts made, in its saved games: class objects, arrays and stacks that the
// global variables (or Screen->D[], Screen->Data[] and a generic script's Data[]) still lead to, and
// those made global with GlobalObject(); and what each generic script was set to. Upstream's
// gamedata::save_objects and load_objects, save_genscript and load_genscript. Included once, by
// ffscript.cpp.
//
// Like the screen data (q30_scripts_save.h), it lives in one extra array at the end of
// game->globalRAM: the save format stays as it is, a save without it loads as before, and a 2.53
// quest never gets it. The array is one flat list of numbers, written and read in the same order.

#ifndef ZC_Q30_SCRIPTS_OBJSAVE_H
#define ZC_Q30_SCRIPTS_OBJSAVE_H

static const long Z30_OBJSAVE_MAGIC = 0x5133304F;     // "Q30O"
static const long Z30_OBJSAVE_VERSION = 1;

static bool z30_objsave_type(long type)     // (upstream's can_restore_object_type)
{
    return type == Z30O_OBJECT || type == Z30O_ARRAY || type == Z30O_STACK;
}

static ZScriptArray *z30_objsave_array(gamedata *g)
{
    for(size_t i = g->globalRAM.size(); i > 0; --i)
    {
        ZScriptArray &a = g->globalRAM[i - 1];

        if(a.Size() >= 2 && a[0] == Z30_OBJSAVE_MAGIC)
            return &a;
    }

    return NULL;
}

// ZC_Q30_OBJSAVELOG: each object a save gets or brings back (diagnostics only).
static void z30_objsave_log(const char *when, const char *kind, long id, long size)
{
    static const bool log = getenv("ZC_Q30_OBJSAVELOG") != NULL;

    if(log)
        al_trace("q30 objects: %s: %s %ld, size %ld\n", when, kind, id, size);
}

// ---- writing --------------------------------------------------------------------------------------

struct Z30ObjWriter
{
    std::vector<long> v;

    void put(long n) { v.push_back(n); }

    void list(const std::vector<long> &l)
    {
        put((long)l.size());
        v.insert(v.end(), l.begin(), l.end());
    }

    void bytes(const std::vector<byte> &l)      // (up to the last that isn't 0)
    {
        size_t n = l.size();

        while(n > 0 && !l[n - 1])
            --n;

        put((long)n);
        v.insert(v.end(), l.begin(), l.begin() + n);
    }
};

static bool z30_objsave_exists(long id)
{
    return id && (zasm30_object(id) || zasm30_counted_slot(id) || zasm30_stacks.count(id));    // (global arrays are saved with the game)
}

// The member arrays of an object of a quest from before arrays were objects (version 25 to 27).
static bool z30_objsave_old_array(long ptr)
{
    return !zasm30_gc_arrays() && ptr > 0 && zasm30_heap_slot(ptr / 10000) && zasm30_array_live(ptr / 10000);
}

static void z30_objsave_reach(long id, std::set<long> &live, std::vector<long> &work)
{
    if(id && !live.count(id) && (z30_objsave_exists(id) || z30_objsave_old_array(id)))
    {
        live.insert(id);
        work.push_back(id);
    }
}

// Every object a loaded game could still get at (upstream's find_script_objects_reachable_from_global_roots).
static void z30_objsave_live(std::set<long> &live)
{
    std::vector<long> work;

    for(size_t n = 0; n < zasm30_objects.size(); ++n)
        if(zasm30_objects[n].live && zasm30_objects[n].own == Z30_OWN_GLOBAL)
            z30_objsave_reach(zasm30_objects[n].id, live, work);

    for(std::map<long, byte>::const_iterator it = zasm30_global_types.begin(); it != zasm30_global_types.end(); ++it)
        if(z30_objsave_type(it->second))
            z30_objsave_reach(get_register(GD(it->first)), live, work);

    for(Zasm30EngineSlots::const_iterator it = zasm30_engine_slots.begin(); it != zasm30_engine_slots.end(); ++it)
        if(it->first.store < 0)
            z30_objsave_reach(it->second.id, live, work);

    std::vector<long> held;

    for(size_t g = 0; g < game->globalRAM.size(); ++g)      // the global arrays that hold objects
    {
        const long slot = MAX_ZCARRAY_SIZE + (long)g;
        const byte holds = zasm30_array_holds(slot);

        for(dword n = 0; holds && n < game->globalRAM[g].Size(); ++n)
            if(zasm30_elem_type(slot, holds, (long)n))
                z30_objsave_reach(game->globalRAM[g][n], live, work);
    }

    while(!work.empty())
    {
        const long id = work.back();
        work.pop_back();

        if(z30_objsave_old_array(id))
            continue;

        held.clear();
        zasm30_held(id, held);

        for(size_t n = 0; n < held.size(); ++n)
            z30_objsave_reach(held[n], live, work);
    }
}

static void z30_objsave_put_elems(Z30ObjWriter &w, long slot, const ZScriptArray &a)
{
    std::map<long, std::vector<byte> >::const_iterator types = zasm30_slot_elems.find(slot);
    w.put(zasm30_array_holds(slot));
    w.bytes(types != zasm30_slot_elems.end() ? types->second : std::vector<byte>());
    w.put((long)a.Size());

    for(dword n = 0; n < a.Size(); ++n)
        w.put(a[n]);
}

// q30_states_flush_for_save: the game is being copied to its save slot.
void zasm30_objects_store(gamedata *g)
{
    if(!zasm30_ffscript_version || g != game)
        return;

    Z30ObjWriter w;
    w.put(Z30_OBJSAVE_MAGIC);
    w.put(Z30_OBJSAVE_VERSION);
    const size_t empty = w.v.size() + 6;        // (what is written when there is nothing)

    // the generic scripts
    std::vector<int> generic;

    for(int q = 1; q < Q30_GENERIC_SLOTS; ++q)
        if(q30_generic_scripts[q])
            generic.push_back(q);

    w.put((long)generic.size());

    for(size_t n = 0; n < generic.size(); ++n)
    {
        const Zasm30Generic &s = zasm30_generic[generic[n]];
        w.put(generic[n]);
        w.put(s.run);
        w.put(s.exit_state);
        w.put(s.reload_state);
        w.put((long)s.event_state);

        for(int d = 0; d < 8; ++d)
            w.put(s.initd[d]);

        w.list(s.data);
    }

    std::set<long> live;
    z30_objsave_live(live);

    // which global variables hold objects
    w.put((long)zasm30_global_types.size());

    for(std::map<long, byte>::const_iterator it = zasm30_global_types.begin(); it != zasm30_global_types.end(); ++it)
    {
        w.put(it->first);
        w.put(it->second);
    }

    // the global arrays: their ids, and what they hold
    std::vector<long> globals;

    for(size_t n = 0; zasm30_gc_arrays() && n < g->globalRAM.size(); ++n)
        if(MAX_ZCARRAY_SIZE + (long)n < Z30_LOCALRAM_SIZE && !zasm30_slot_aid.empty() && zasm30_slot_aid[MAX_ZCARRAY_SIZE + n])
            globals.push_back((long)n);

    w.put((long)globals.size());

    for(size_t n = 0; n < globals.size(); ++n)
    {
        const long slot = MAX_ZCARRAY_SIZE + globals[n];
        std::map<long, std::vector<byte> >::const_iterator types = zasm30_slot_elems.find(slot);
        w.put(globals[n]);
        w.put(zasm30_slot_aid[slot]);
        w.put(zasm30_array_holds(slot));
        w.bytes(types != zasm30_slot_elems.end() ? types->second : std::vector<byte>());
    }

    // the objects, each with its kind and id
    std::vector<long> ids(live.begin(), live.end());
    w.put((long)ids.size());

    for(size_t n = 0; n < ids.size(); ++n)
    {
        const long id = ids[n];

        if(const Zasm30Object *o = zasm30_object(id))
        {
            z30_objsave_log("saved", "object", id, (long)o->data.size());
            w.put(Z30O_OBJECT);
            w.put(id);
            w.put(o->own == Z30_OWN_GLOBAL);
            w.put(o->nvars);
            // (a destructor's place in the one list of commands all of a 3.0 quest's scripts share)
            w.put(o->code == zasm30_stream ? (long)o->destructor : 0);
            w.put(o->script_type);
            w.put(o->script);
            w.put(o->script_index);
            w.bytes(o->types);
            w.list(o->data);
        }
        else if(zasm30_stacks.count(id))
        {
            std::map<long, std::vector<byte> >::const_iterator types = zasm30_stack_types.find(id);
            z30_objsave_log("saved", "stack", id, (long)zasm30_stacks[id].size());
            w.put(Z30O_STACK);
            w.put(id);
            w.bytes(types != zasm30_stack_types.end() ? types->second : std::vector<byte>());
            w.list(zasm30_stacks[id]);
        }
        else
        {
            const long slot = zasm30_gc_arrays() ? zasm30_counted_slot(id) : id / 10000;
            z30_objsave_log("saved", "array", id, (long)localRAM[slot].Size());
            w.put(Z30O_ARRAY);
            w.put(id);
            z30_objsave_put_elems(w, slot, localRAM[slot]);
        }
    }

    // and the places in the engine's own arrays that hold one
    size_t at = w.v.size();
    long count = 0;
    w.put(0);

    for(Zasm30EngineSlots::const_iterator it = zasm30_engine_slots.begin(); it != zasm30_engine_slots.end(); ++it)
    {
        if(it->first.store >= 0)
            continue;

        ++count;
        w.put(it->first.store);
        w.put(it->first.key);
        w.put(it->first.index);
        w.put(it->second.type);
        w.put(it->second.id);
    }

    w.v[at] = count;
    ZScriptArray *a = z30_objsave_array(g);

    if(!a)
    {
        if(w.v.size() < empty)
            return;

        g->globalRAM.resize(g->globalRAM.size() + 1);
        a = &g->globalRAM.back();
    }

    if(a->Size() != (dword)w.v.size())      // (only to a new size: see states_flush)
        a->Resize((dword)w.v.size());

    for(size_t n = 0; n < w.v.size(); ++n)
        (*a)[(dword)n] = w.v[n];
}

// ---- reading --------------------------------------------------------------------------------------

struct Z30ObjReader
{
    const ZScriptArray &a;
    dword at;
    bool bad;

    Z30ObjReader(const ZScriptArray &from) : a(from), at(2), bad(false) {}

    long get()
    {
        if(at < a.Size())
            return a[at++];

        bad = true;
        return 0;
    }

    long count(long each = 1)       // (never more than there is left)
    {
        const long n = get();

        if(n < 0 || (dword)n > (a.Size() - at) / (dword)each)
        {
            bad = true;
            return 0;
        }

        return n;
    }

    void list(std::vector<long> &l)
    {
        l.resize(count());

        for(size_t n = 0; n < l.size(); ++n)
            l[n] = get();
    }

    void bytes(std::vector<byte> &l)
    {
        l.resize(count());

        for(size_t n = 0; n < l.size(); ++n)
            l[n] = (byte)get();
    }
};

// An id from the save is in use again.
static bool z30_objsave_take_id(long id)
{
    return id >= 60001 && zasm30_ids_live.insert(id).second;
}

static bool z30_objsave_restore(const Zasm30Object &from)
{
    long n;

    if(zasm30_gc_arrays())
    {
        if(!z30_objsave_take_id(from.id))
            return false;

        n = (long)zasm30_objects.size();
        zasm30_objects.push_back(from);
        zasm30_obj_refs[from.id] = 0;
    }
    else        // (these ids say where an object is)
    {
        n = from.id - Z30_OBJECT_BASE;

        if(n < 0 || n > 1000000 || (n < (long)zasm30_objects.size() && zasm30_objects[n].live))
            return false;

        while((long)zasm30_objects.size() <= n)
        {
            zasm30_free_objects.push_back((long)zasm30_objects.size());
            zasm30_objects.push_back(Zasm30Object());
        }

        zasm30_free_objects.erase(std::find(zasm30_free_objects.begin(), zasm30_free_objects.end(), n));
        zasm30_objects[n] = from;
    }

    zasm30_object_ids[from.id] = n;

    if(from.destructor)
        zasm30_exact = zasm30_gc_arrays();

    return true;
}

// What refers to an object once the game is loaded: counted if the object is there, else none.
static long z30_objsave_ref(long id, byte type)
{
    if(!type)
        return id;

    if(!z30_objsave_type(type) || !id)
        return 0;

    if(z30_objsave_exists(id))
        zasm30_ref_inc(id);
    else if(!zasm30_gc_arrays() ? type != Z30O_ARRAY : !zasm30_aid_slot.count(id))     // (a global array: never counted)
        return 0;

    return id;
}

static void z30_objsave_ref_elems(long slot, ZScriptArray &a)
{
    const byte holds = zasm30_array_holds(slot);

    for(dword n = 0; holds && n < a.Size(); ++n)
    {
        const byte type = zasm30_elem_type(slot, holds, (long)n);

        if(type && a[n] && !z30_objsave_ref(a[n], type))
        {
            a[n] = 0;

            if(holds == Z30O_UNTYPED)
                zasm30_elem_set_type(slot, (long)n, Z30O_NONE);
        }
    }
}

static void z30_objsave_read(Z30ObjReader &r)
{
    // the generic scripts
    for(long n = r.count(); n > 0 && !r.bad; --n)
    {
        const long q = r.get();
        Zasm30Generic s;
        s.loaded = true;
        s.run = r.get() != 0;
        s.exit_state = (word)r.get();
        s.reload_state = (word)r.get();
        s.event_state = (dword)r.get();

        for(int d = 0; d < 8; ++d)
            s.initd[d] = r.get();

        r.list(s.data);

        if(!r.bad && q >= 1 && q < Q30_GENERIC_SLOTS && q30_generic_scripts[q])
            zasm30_generic[q] = s;
    }

    for(long n = r.count(2); n > 0 && !r.bad; --n)
    {
        const long g = r.get();
        zasm30_global_types[g] = (byte)r.get();
    }

    // the global arrays take their ids back (zasm30_arrays_load_globals gave them new ones)
    const long globals = r.count(4);

    if(globals && zasm30_gc_arrays())
        for(size_t n = 0; n < game->globalRAM.size() && MAX_ZCARRAY_SIZE + (long)n < Z30_LOCALRAM_SIZE; ++n)
            zasm30_arr_unbind(MAX_ZCARRAY_SIZE + (long)n);

    for(long n = globals; n > 0 && !r.bad; --n)
    {
        const long slot = MAX_ZCARRAY_SIZE + r.get(), id = r.get();
        const byte holds = (byte)r.get();
        std::vector<byte> types;
        r.bytes(types);

        if(r.bad || !zasm30_gc_arrays() || slot < MAX_ZCARRAY_SIZE || slot - MAX_ZCARRAY_SIZE >= (long)game->globalRAM.size()
           || slot >= Z30_LOCALRAM_SIZE || !z30_objsave_take_id(id))
            continue;

        zasm30_arr_bind(slot, id);

        if(holds)
        {
            zasm30_object_arrays.insert(slot);
            zasm30_slot_type[slot] = holds;
            zasm30_slot_elems[slot] = types;
        }
    }

    // the objects themselves first, then what each refers to (and then the free ids, lowest first)
    std::vector<long> objects, arrays, stacks;

    for(long n = r.count(4); n > 0 && !r.bad; --n)
    {
        const long kind = r.get(), id = r.get();

        if(kind == Z30O_OBJECT)
        {
            Zasm30Object o;
            o.live = true;
            o.id = id;
            o.own = r.get() ? Z30_OWN_GLOBAL : Z30_OWN_NONE;
            o.nvars = r.get();
            o.destructor = (dword)r.get();
            o.script_type = (byte)r.get();
            o.script = (word)r.get();
            o.script_index = r.get();
            r.bytes(o.types);
            r.list(o.data);

            if(r.bad || o.nvars < 0 || o.nvars > (long)o.data.size())
                break;

            o.types.resize(o.nvars, 0);

            if(!zasm30_stream || o.destructor >= (dword)zasm30_stream_len || !o.destructor
               || zasm30_stream[o.destructor - 1].command != Z30C_STARTDESTRUCTOR)
                o.destructor = 0;
            else
                o.code = zasm30_stream;

            z30_objsave_log("loaded", "object", id, (long)o.data.size());

            if(z30_objsave_restore(o))
                objects.push_back(id);
            else
                al_trace("q30: the saved object %ld's id is taken\n", id);
        }
        else if(kind == Z30O_STACK)
        {
            std::vector<byte> types;
            std::vector<long> data;
            r.bytes(types);
            r.list(data);

            if(!r.bad && (z30_objsave_take_id(id) || (!zasm30_gc_arrays() && !zasm30_stacks.count(id))))
            {
                zasm30_stacks[id].swap(data);

                if(zasm30_gc_arrays())
                    zasm30_obj_refs[id] = 0;
                else if(zasm30_next_stack <= id)
                    zasm30_next_stack = id + 1;

                if(!types.empty())
                    zasm30_stack_types[id].swap(types);

                stacks.push_back(id);
            }
        }
        else if(kind == Z30O_ARRAY)
        {
            const byte holds = (byte)r.get();
            std::vector<byte> types;
            std::vector<long> data;
            r.bytes(types);
            r.list(data);

            if(r.bad)
                break;

            const long slot = zasm30_gc_arrays() ? zasm30_heap_find() : id / 10000;

            if(!zasm30_heap_slot(slot) || zasm30_array_live(slot) || (zasm30_gc_arrays() && !z30_objsave_take_id(id)))
                continue;

            ZScriptArray &a = localRAM[slot];
            a.Resize((dword)data.size());

            for(size_t k = 0; k < data.size(); ++k)
                a[(dword)k] = data[k];

            zasm30_empty_array[slot] = data.empty();
            arrayOwner[slot] = 255;
            zasm30_array_inst[slot] = NULL;
            zasm30_gc_array[slot] = true;

            if(!zasm30_gc_arrays())
                continue;

            zasm30_arr_bind(slot, id);
            zasm30_slot_refs[slot] = 0;

            if(holds)
            {
                zasm30_object_arrays.insert(slot);
                zasm30_slot_type[slot] = holds;
                zasm30_slot_elems[slot] = types;
            }

            arrays.push_back(id);
        }
        else
            r.bad = true;
    }

    if(zasm30_gc_arrays())
    {
        zasm30_id_freelist.clear();

        for(long id = 61000; id >= 60001; --id)
            if(!zasm30_ids_live.count(id))
                zasm30_id_freelist.push_back(id);
    }

    // A restored object is held by the autorelease pool, as a new one is, until the first script
    // that runs waits: what a global variable or another object leads to has its references by then.
    const std::vector<long> *kinds[] = { &objects, &arrays, &stacks };

    for(int k = 0; k < 3; ++k)
        for(size_t n = 0; n < kinds[k]->size(); ++n)
            zasm30_autorelease((*kinds[k])[n]);

    for(std::map<long, byte>::const_iterator it = zasm30_global_types.begin(); it != zasm30_global_types.end(); ++it)
        if(it->second && it->first >= 0 && it->first <= ZASM30_GD_LAST && get_register(GD(it->first)))
            set_register(GD(it->first), z30_objsave_ref(get_register(GD(it->first)), it->second));

    for(size_t n = 0; n < objects.size(); ++n)
    {
        Zasm30Object *o = zasm30_object(objects[n]);

        for(size_t k = 0; o && k < o->data.size(); ++k)
        {
            const byte type = k >= (size_t)o->nvars ? (byte)Z30O_ARRAY : o->types[k];

            if(type && (zasm30_gc_arrays() || k < (size_t)o->nvars))
                o->data[k] = z30_objsave_ref(o->data[k], type);
        }
    }

    for(size_t n = 0; n < arrays.size(); ++n)
        if(const long slot = zasm30_counted_slot(arrays[n]))
            z30_objsave_ref_elems(slot, localRAM[slot]);

    for(size_t n = 0; n < game->globalRAM.size() && MAX_ZCARRAY_SIZE + (long)n < Z30_LOCALRAM_SIZE; ++n)
        if(zasm30_array_holds(MAX_ZCARRAY_SIZE + (long)n))
            z30_objsave_ref_elems(MAX_ZCARRAY_SIZE + (long)n, game->globalRAM[n]);

    for(size_t n = 0; n < stacks.size(); ++n)
    {
        std::vector<long> &data = zasm30_stacks[stacks[n]];

        for(size_t k = 0; k < data.size(); ++k)
            if(const byte type = z30_stack_type(stacks[n], (long)k))
                data[k] = z30_objsave_ref(data[k], type);
    }

    for(long n = r.count(5); n > 0 && !r.bad; --n)
    {
        const long store = r.get(), key = r.get(), index = r.get();
        const byte type = (byte)r.get();
        const long id = r.get(), now = z30_objsave_ref(id, type);

        if(now)
        {
            Zasm30EngineRef e;
            e.type = type;
            e.id = now;
            zasm30_engine_slots[zasm30_engine_slot(store, key, index)] = e;
        }
        else if(store == Z30E_SCREEN_D && key >= 0 && key < MAXDMAPS * MAPSCRSNORMAL && index >= 0 && index < 8)
            game->screen_d[key][index] = 0;
        else if(store == Z30E_SCREEN_DATA && index >= 0 && index < z30_scrdata_size((int)key))
            z30_scrdata_set((int)key, index, 0);
        else if(store == Z30E_GENERIC_DATA && key >= 1 && key < Q30_GENERIC_SLOTS && index >= 0 && index < (long)zasm30_generic[key].data.size())
            zasm30_generic[key].data[index] = 0;
    }
}

// init_game (zelda.cpp), once the global arrays and variables are there and before any script runs:
// a new game starts with none of these, a loaded one with those its save has.
void zasm30_objects_load(bool first)
{
    if(!zasm30_ffscript_version)
        return;

    z30_reset_script_objects();
    z30_scrdata_game_init(first);
    zasm30_global_types.clear();

    if(!first)
        z30_override_load();

    ZScriptArray *a = first ? NULL : z30_objsave_array(game);

    if(!a || (*a)[1] != Z30_OBJSAVE_VERSION)
        return;

    // (a copy: what it brings back can write to globalRAM)
    ZScriptArray from;
    from.Resize(a->Size());

    for(dword n = 0; n < a->Size(); ++n)
        from[n] = (*a)[n];

    Z30ObjReader r(from);
    z30_objsave_read(r);

    if(r.bad)
        al_trace("q30: the script objects in this save end early (%d of %d numbers read)\n", (int)r.at, (int)from.Size());
}

#endif
