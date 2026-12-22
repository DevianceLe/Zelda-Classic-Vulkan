// Arrays as script objects for 3.0 quests compiled at ZScript version 28 on (upstream's
// ZScriptVersion::gc_arrays(), zc/scripting/script_object.cpp and array_manager.cpp).
// Included once, from ffscript.cpp, after the 3.0 heap code.
//
// From version 28 a script's array pointer is the array's object id from the shared pool
// (zasm30_object_id_new: 60001 up, a freed id is the next one given out), not slot * 10000. The
// arrays stay in this engine's slots (heap slots Z30_HEAP_FIRST up, global arrays at
// MAX_ZCARRAY_SIZE + n); zasm30_aptr turns a pointer into its slot at every array site, and
// zasm30_aval a slot into the pointer a script sees. Older quests (and every 2.53 quest) keep
// slot * 10000, exactly as before.
//
// Heap arrays are reference counted as upstream: a new one starts with one reference, held by the
// autorelease pool, which lets go at the end of each script run (run_script); STORE_OBJECT,
// SET_OBJECT, REF_INC / REF_DEC / REF_REMOVE / REF_AUTORELEASE and MARK_TYPE_STACK move the
// counts as upstream's handlers do. An array whose count reaches 0 is freed (its id handed out
// again) once a mark from the scripts' variables (not their registers) finds nothing else that
// refers to it: this engine does not count the references array elements and class fields hold,
// so that check stands in for them. The mark-and-sweep collector (zasm30_collect) still frees
// what nothing reaches, as upstream's collector does for cycles.
//
// Class objects, files, directories and stacks are counted the same way (zasm30_obj_refs), and a
// class field the compiler types as an object (ZCLASS_MARK_TYPE) holds a reference, as do an
// object's member arrays. Whatever reaches 0 goes before the next object id is given out (or at
// the end of the run), in the order it reached 0, so ids are handed out again as upstream's are.
// The check that nothing else refers to it marks from the scripts' typed stack slots only: the id
// a variable that left scope leaves behind in its slot keeps nothing alive.
//
// That check takes any number that looks like an id for a reference, so an object a script only
// remembers in an int can outlive upstream's. IsValidObject asks about just such ids, so it looks
// only where upstream counts references (zasm30_object_valid): the arrays made to hold objects
// (zasm30_object_arrays) and the engine's own, which take both.

static inline bool zasm30_gc_arrays() { return zasm30_zscript_version >= 28; }

struct Zasm30Internal;
static const Zasm30Internal *zasm30_internal(long id);
static void zasm30_internals_forget();
static long zasm30_iarr_proxy(long id);

static std::map<long, long> zasm30_aid_slot;    // array id -> slot
static std::vector<long> zasm30_slot_aid;       // slot -> array id (0: none)
static std::vector<long> zasm30_slot_refs;      // slot -> reference count (heap arrays)
static std::vector<long> zasm30_pool;           // upstream's autorelease pool (ids, in order)
static std::set<long> zasm30_pool_set;
static std::vector<long> zasm30_dead;           // ids whose count reached 0, to be checked (in order)
static std::map<long, long> zasm30_obj_refs;    // class objects, files, directories, stacks: counts
static bool zasm30_mark_no_regs = false;        // zasm30_mark_script: leave the registers out
static bool zasm30_mark_held = false;           // zasm30_collect_mark: only what holds an object uncounted
static std::set<long> zasm30_object_arrays;     // slots of the arrays made to hold objects

// upstream's script_object_type: what an array, a field or a stack entry was made to hold
enum { Z30O_NONE, Z30O_BITMAP, Z30O_DIR, Z30O_FILE, Z30O_PALDATA, Z30O_RNG, Z30O_STACK, Z30O_WEBSOCKET, Z30O_OBJECT,
       Z30O_ARRAY, Z30O_UNTYPED, Z30O_WEAPONDATA };

static std::map<long, byte> zasm30_slot_type;                   // those arrays' slots -> that type
static std::map<long, std::vector<byte> > zasm30_slot_elems;    // an untyped array's slot -> which elements are objects
static bool zasm30_exact = false;       // the counts alone say when an object goes (zasm30_let_go)

static void zasm30_script_owned_forget();

static void zasm30_arrays_size()
{
    if(zasm30_slot_aid.empty())
    {
        zasm30_slot_aid.assign(Z30_LOCALRAM_SIZE, 0);
        zasm30_slot_refs.assign(Z30_LOCALRAM_SIZE, 0);
    }
}

// Forget every array id (a new game or quest; the ids themselves start again elsewhere).
static void zasm30_arrays_forget()
{
    zasm30_aid_slot.clear();
    if(!zasm30_slot_aid.empty())
    {
        std::fill(zasm30_slot_aid.begin(), zasm30_slot_aid.end(), 0);
        std::fill(zasm30_slot_refs.begin(), zasm30_slot_refs.end(), 0);
    }
    zasm30_pool.clear();
    zasm30_pool_set.clear();
    zasm30_dead.clear();
    zasm30_obj_refs.clear();
    zasm30_object_arrays.clear();
    zasm30_slot_type.clear();
    zasm30_slot_elems.clear();
    zasm30_script_owned_forget();
    zasm30_exact = false;
    zasm30_internals_forget();
}

static void zasm30_arr_bind(long slot, long id)
{
    zasm30_arrays_size();
    if(slot <= 0 || slot >= Z30_LOCALRAM_SIZE || !id)
        return;
    zasm30_slot_aid[slot] = id;
    zasm30_aid_slot[id] = slot;
}

// The slot an array pointer names (what ArrayH takes); 0 if none.
long zasm30_aptr(long v)
{
    if(!zasm30_gc_arrays())
        return v / 10000;

    std::map<long, long>::const_iterator it = zasm30_aid_slot.find(v);

    if(it != zasm30_aid_slot.end())
        return it->second;

    if(zasm30_internal(v))      // an internal array (below): a proxy slot ArrayH reads through
        return zasm30_iarr_proxy(v);

    // a pointer this engine made before it had ids (none should be left): its slot has no id
    if(v > 0 && v % 10000 == 0)
    {
        const long p = v / 10000;

        if(p < Z30_LOCALRAM_SIZE && (zasm30_slot_aid.empty() || !zasm30_slot_aid[p]))
            return p;
    }

    return 0;
}

// The pointer a script sees for an array's slot.
long zasm30_aval(long slot)
{
    if(!zasm30_gc_arrays() || slot <= 0)
        return slot * 10000;

    zasm30_arrays_size();

    if(slot < Z30_LOCALRAM_SIZE && zasm30_slot_aid[slot])
        return zasm30_slot_aid[slot];

    return slot * 10000;
}

// A heap array is gone (zasm30_free_array): its id is free again.
static void zasm30_arr_unbind(long slot)
{
    if(zasm30_slot_aid.empty() || slot <= 0 || slot >= Z30_LOCALRAM_SIZE || !zasm30_slot_aid[slot])
        return;

    const long id = zasm30_slot_aid[slot];
    zasm30_slot_aid[slot] = 0;
    zasm30_slot_refs[slot] = 0;
    zasm30_object_arrays.erase(slot);
    zasm30_slot_type.erase(slot);
    zasm30_slot_elems.erase(slot);
    zasm30_aid_slot.erase(id);

    if(zasm30_pool_set.erase(id))
        zasm30_pool.erase(std::find(zasm30_pool.begin(), zasm30_pool.end(), id));

    zasm30_object_id_free(id);
}

// A new heap array (zasm30_new_array): an id, one reference, in the autorelease pool.
static long zasm30_arr_new(long slot)
{
    const long id = zasm30_object_id_new();

    if(!id)
        return slot * 10000;

    zasm30_arr_bind(slot, id);
    zasm30_slot_refs[slot] = 1;
    zasm30_pool.push_back(id);
    zasm30_pool_set.insert(id);
    return id;
}

// The heap slot a counted reference names (0: not a counted array; global arrays never go).
static long zasm30_counted_slot(long id)
{
    if(!zasm30_gc_arrays() || !id)
        return 0;

    std::map<long, long>::const_iterator it = zasm30_aid_slot.find(id);

    if(it == zasm30_aid_slot.end() || !zasm30_heap_slot(it->second))
        return 0;

    return it->second;
}

static long *zasm30_obj_count(long id)
{
    if(!id || zasm30_obj_refs.empty())
        return NULL;

    std::map<long, long>::iterator it = zasm30_obj_refs.find(id);
    return it == zasm30_obj_refs.end() ? NULL : &it->second;
}

static void zasm30_pool_remove(long id)
{
    if(zasm30_pool_set.erase(id))
        zasm30_pool.erase(std::find(zasm30_pool.begin(), zasm30_pool.end(), id));
}

static long zasm30_obj_refcount(long id);
static void zasm30_let_go(long id);     // (below: its last reference went)

static void zasm30_ref_dec(long id)
{
    const long p = zasm30_counted_slot(id);

    if(p)
    {
        if(zasm30_slot_refs[p] > 0 && --zasm30_slot_refs[p] == 0)
            zasm30_let_go(id);
        return;
    }

    long *c = zasm30_obj_count(id);

    if(c && *c > 0 && --*c == 0)
        zasm30_let_go(id);
}

// Give a counted reference to the autorelease pool: it lives until the run ends (upstream's
// script_object_transfer_ref_to_autorelease_pool, for what is popped or was an argument).
static void zasm30_ref_to_pool(long id)
{
    if(zasm30_obj_refcount(id) < 0)
        return;

    if(zasm30_pool_set.insert(id).second)
        zasm30_pool.push_back(id);
    else
        zasm30_ref_dec(id);
}

static void zasm30_ref_inc(long id)
{
    const long p = zasm30_counted_slot(id);
    long *c = p ? &zasm30_slot_refs[p] : zasm30_obj_count(id);

    if(!c)
        return;

    // the first reference that keeps it takes it out of the autorelease pool
    if(++*c == 2 && zasm30_pool_set.count(id))
    {
        zasm30_pool_remove(id);
        zasm30_ref_dec(id);
    }
}

static void zasm30_autorelease(long id)
{
    const long p = zasm30_counted_slot(id);
    long *c = p ? &zasm30_slot_refs[p] : zasm30_obj_count(id);

    if(c && !zasm30_pool_set.count(id))
    {
        zasm30_pool.push_back(id);
        zasm30_pool_set.insert(id);
        ++*c;
    }
}

// A new class object, file, directory or stack (version 28 on): one reference, in the pool.
static void zasm30_obj_new(long id)
{
    if(!zasm30_gc_arrays() || !id)
        return;

    zasm30_obj_refs[id] = 1;
    zasm30_pool.push_back(id);
    zasm30_pool_set.insert(id);
}

// An object is gone, however it went (zasm30_object_id_free): forget its count.
static void zasm30_obj_forget(long id)
{
    if(zasm30_obj_refs.erase(id))
        zasm30_pool_remove(id);
}

static long zasm30_obj_refcount(long id)
{
    const long p = zasm30_counted_slot(id);

    if(p)
        return zasm30_slot_refs[p];

    long *c = zasm30_obj_count(id);
    return c ? *c : -1;
}

// ---- what arrays hold (upstream's ArrayManager: set, push, pop, resize) ------------------------
// An array made to hold objects counts every element; an untyped one those the compiler says are
// objects as they are written.
static byte zasm30_array_holds(long slot)
{
    if(zasm30_slot_type.empty())
        return Z30O_NONE;

    std::map<long, byte>::const_iterator it = zasm30_slot_type.find(slot);
    return it == zasm30_slot_type.end() ? (byte)Z30O_NONE : it->second;
}

static ZScriptArray *zasm30_slot_array(long slot)
{
    if(zasm30_heap_slot(slot))
        return zasm30_array_live(slot) ? &localRAM[slot] : NULL;

    const long g = slot - MAX_ZCARRAY_SIZE;
    return g >= 0 && g < (long)game->globalRAM.size() ? &game->globalRAM[g] : NULL;
}

static byte zasm30_elem_type(long slot, byte holds, long index)
{
    if(holds != Z30O_UNTYPED)
        return holds;

    std::map<long, std::vector<byte> >::const_iterator it = zasm30_slot_elems.find(slot);
    return it != zasm30_slot_elems.end() && index >= 0 && index < (long)it->second.size() ? it->second[index] : (byte)Z30O_NONE;
}

static void zasm30_elem_set_type(long slot, long index, byte type)
{
    std::vector<byte> &e = zasm30_slot_elems[slot];

    if(index >= (long)e.size())
    {
        if(!type)
            return;

        e.resize(index + 1, 0);
    }

    e[index] = type;
}

// Before `value` (an object of `type`, or none) goes into an element.
static void zasm30_elem_write(long slot, long index, long value, byte type)
{
    const byte holds = zasm30_array_holds(slot);
    ZScriptArray *a = holds ? zasm30_slot_array(slot) : NULL;

    if(!a || index < 0 || index >= (long)a->Size())
        return;

    if(holds != Z30O_UNTYPED || type)
        zasm30_ref_inc(value);

    if(zasm30_elem_type(slot, holds, index))
        zasm30_ref_dec((*a)[index]);

    if(holds == Z30O_UNTYPED)
        zasm30_elem_set_type(slot, index, type);
}

// After an element was put in at `index` (the ones from there on moved up).
static void zasm30_elem_pushed(long slot, long index, long value, byte type)
{
    const byte holds = zasm30_array_holds(slot);

    if(holds == Z30O_UNTYPED)
    {
        std::vector<byte> &e = zasm30_slot_elems[slot];

        if(index < (long)e.size())
            e.insert(e.begin() + index, 0);

        if(type)
        {
            zasm30_ref_inc(value);
            zasm30_elem_set_type(slot, index, type);
        }
    }
    else if(holds)
        zasm30_ref_inc(value);
}

// After the element at `index`, which was `value`, was taken out (the ones past it moved down).
static void zasm30_elem_popped(long slot, long index, long value)
{
    const byte holds = zasm30_array_holds(slot);

    if(!holds)
        return;

    const byte type = zasm30_elem_type(slot, holds, index);

    if(holds == Z30O_UNTYPED)
    {
        std::vector<byte> &e = zasm30_slot_elems[slot];

        if(index < (long)e.size())
            e.erase(e.begin() + index);
    }

    if(type)
        zasm30_ref_to_pool(value);
}

// Before an array becomes `size` long: what is past that lets go.
static void zasm30_elems_cut(long slot, long size)
{
    const byte holds = zasm30_array_holds(slot);
    ZScriptArray *a = holds ? zasm30_slot_array(slot) : NULL;

    if(!a || size >= (long)a->Size())
        return;

    std::vector<long> gone;

    for(long n = size < 0 ? 0 : size; n < (long)a->Size(); ++n)
        if(zasm30_elem_type(slot, holds, n))
            gone.push_back((*a)[n]);

    if(holds == Z30O_UNTYPED)
    {
        std::vector<byte> &e = zasm30_slot_elems[slot];

        if((long)e.size() > size)
            e.resize(size);
    }

    for(size_t n = 0; n < gone.size(); ++n)
        zasm30_ref_dec(gone[n]);
}

// ---- a function call's arguments (upstream's zs_vargs_pos_is_object) ----------------------------
static void zasm30_mark_type_varg(long type)
{
    Zasm30Frame &f = zasm30_frame();

    if(f.vargs.empty())
        return;

    const long at = (long)f.vargs.size() - 1;

    if(type && f.vargpos.insert(at).second)
        zasm30_ref_inc(f.vargs[at]);
    else if(!type && f.vargpos.erase(at))
        zasm30_ref_dec(f.vargs[at]);
}

// A command takes the arguments: the objects among them live until the run ends at least.
static void zasm30_take_vargs(std::vector<long> &args, std::set<long> *objects = NULL)
{
    Zasm30Frame &f = zasm30_frame();
    args.clear();
    args.swap(f.vargs);

    if(objects)
        *objects = f.vargpos;

    std::set<long> pos;
    pos.swap(f.vargpos);

    for(std::set<long>::const_iterator it = pos.begin(); it != pos.end(); ++it)
        if(*it < (long)args.size())
            zasm30_ref_to_pool(args[*it]);
}

// ---- the script's typed stack slots (upstream's ri->stack_pos_is_object) ---------------------
static void zasm30_store_object(long offset, long id)
{
    std::set<long> &objs = zasm30_frame().objpos;
    const long old = SH::read_stack(offset);
    zasm30_ref_inc(id);

    if(objs.count(offset))
        zasm30_ref_dec(old);
    else
        objs.insert(offset);

    SH::write_stack(offset, id);

    if(zasm30_pool_set.count(id))
    {
        zasm30_pool_remove(id);
        zasm30_ref_dec(id);
    }
}

static void zasm30_script_objects_end(long owner);      // ffscript.cpp

static void zasm30_ref_change(long arg, bool inc)
{
    long id;

    if(arg == -1)
        id = zasm30_frame().thiskey;
    else
    {
        const long offset = get_register(D(4)) + arg;

        if(!zasm30_frame().objpos.count(offset))
            return;

        id = SH::read_stack(offset);
    }

    if(inc)
        zasm30_ref_inc(id);
    else
        zasm30_ref_dec(id);
}

static void zasm30_ref_remove(long arg)
{
    const long offset = get_register(D(4)) + arg;
    std::set<long> &objs = zasm30_frame().objpos;

    if(!objs.count(offset))
        return;

    const long id = SH::read_stack(offset);
    objs.erase(offset);
    zasm30_ref_dec(id);
}

static void zasm30_mark_type_stack(long type, long arg)
{
    const long offset = get_register(D(4)) + arg;

    if(type)
        zasm30_frame().objpos.insert(offset);
    else
        zasm30_frame().objpos.erase(offset);
}

// ---- freeing what reached 0 ------------------------------------------------------------------
static void zasm30_mark(long v, std::vector<long> &work);   // ffscript.cpp
static void zasm30_collect_mark();      // the mark half of zasm30_collect
static bool zasm30_reached(long id);    // ffscript.cpp: did the last mark reach this object?
static bool zasm30_free_handle(long id);    // q30_scripts_cmds.h: a file, directory or stack goes

// An object goes: what it holds lets go first, each with everything only it held (upstream's
// delete_script_object). A class's destructor runs before that, and can keep its object.
static bool zasm30_run_destructor(long id);     // ffscript.cpp
static void zasm30_stack_held(long id, std::vector<long> &held);    // q30_scripts_cmds.h
static bool zasm30_dropping = false;    // zasm30_drop puts what reached 0 in its own order

// What an object holds (upstream's get_retained_ids).
static void zasm30_held(long id, std::vector<long> &held)
{
    if(const long p = zasm30_counted_slot(id))
    {
        const byte holds = zasm30_array_holds(p);
        ZScriptArray *a = holds ? zasm30_slot_array(p) : NULL;

        for(long n = 0; a && n < (long)a->Size(); ++n)
            if(zasm30_elem_type(p, holds, n))
                held.push_back((*a)[n]);
        return;
    }

    if(const Zasm30Object *o = zasm30_object(id))
    {
        for(size_t k = 0; k < o->data.size(); ++k)
            if(k >= (size_t)o->nvars || (k < o->types.size() && o->types[k]))
                held.push_back(o->data[k]);
        return;
    }

    zasm30_stack_held(id, held);
}

// The object itself, with nothing said to what it held.
static void zasm30_erase(long id)
{
    if(const long p = zasm30_counted_slot(id))
    {
        if(zasm30_slot_aid[p] && zasm30_array_live(p))
            zasm30_free_array(p);
        return;
    }

    const long n = zasm30_object_index(id);

    if(n >= 0 && n < (long)zasm30_objects.size())
    {
        zasm30_objects[n] = Zasm30Object();
        zasm30_free_objects.push_back(n);
        zasm30_object_ids.erase(id);
        if(id != Z30_OBJECT_BASE + n)
            zasm30_object_id_free(id);
        return;
    }

    zasm30_free_handle(id);
}

static void zasm30_ref_bump(long id, int by)
{
    const long p = zasm30_counted_slot(id);

    if(long *c = p ? &zasm30_slot_refs[p] : zasm30_obj_count(id))
        *c += by;
}

struct Zasm30Drop
{
    long id;
    std::vector<long> held;
    size_t k;
};

static std::vector<long> zasm30_drop_ids;       // the objects going now: a collection inside a destructor leaves them alone

static void zasm30_drop_begin(long id, std::vector<Zasm30Drop> &drops)
{
    const Zasm30Object *o = zasm30_object(id);

    if(o && o->own == Z30_OWN_GLOBAL)       // (it lives on)
        return;

    // (one reference more while it goes: whatever a destructor does can't bring it to 0 again)
    zasm30_ref_bump(id, 1);

    if(o && o->destructor && zasm30_run_destructor(id) && zasm30_obj_refcount(id) > 1)
    {
        zasm30_ref_bump(id, -1);            // its destructor kept it: it goes with its next last reference
        return;
    }

    zasm30_drop_ids.push_back(id);
    drops.push_back(Zasm30Drop());
    drops.back().id = id;
    drops.back().k = 0;
    zasm30_held(id, drops.back().held);
}

// (A list of objects can be any length: a call inside a call for each ran out of stack.)
static void zasm30_drop(long id)
{
    const bool exact = zasm30_exact, inside = zasm30_dropping;
    std::vector<Zasm30Drop> drops;
    zasm30_dropping = true;
    zasm30_drop_begin(id, drops);

    while(!drops.empty())
    {
        Zasm30Drop &d = drops.back();

        if(d.k < d.held.size())
        {
            const long next = d.held[d.k++];
            const size_t first = zasm30_dead.size();
            zasm30_ref_dec(next);

            if(zasm30_dead.size() > first)      // that was the last one
            {
                zasm30_dead.resize(first);

                if(exact || !zasm30_reached(next))
                    zasm30_drop_begin(next, drops);     // (`d` can be gone from here)
            }
            continue;
        }

        const long gone = d.id;
        drops.pop_back();
        zasm30_drop_ids.pop_back();
        zasm30_erase(gone);
    }

    zasm30_dropping = inside;
}

static void zasm30_release_now(long id)
{
    if(zasm30_obj_refcount(id) >= 0)
        zasm30_drop(id);
}

// Its last reference went. Once a quest has made an object with a destructor it goes at once, as
// upstream's always do: a destructor must run then, not some time later. Otherwise it waits for
// zasm30_free_dead, whose mark also finds what refers to it without being counted.
static void zasm30_let_go(long id)
{
    if(zasm30_exact && !zasm30_dropping)
        zasm30_release_now(id);
    else
        zasm30_dead.push_back(id);
}

// Free what reached 0 and that nothing else refers to, in the order it reached 0 (so the last one
// freed is the next id given out, as upstream's). Runs before an object id is given out and at the
// end of a script run.
static void zasm30_free_dead()
{
    if(zasm30_dead.empty())
        return;

    static bool busy = false;

    if(busy)
        return;

    // (a mark costs about as much as a collection: at most 16 a frame; the rest wait their turn,
    // and the collector frees whatever is left once 1000 more objects are made)
    static int marks_frame = -1, marks = 0;

    if(frame != marks_frame)
    {
        marks_frame = frame;
        marks = 0;
    }

    bool any = false;

    for(size_t n = 0; n < zasm30_dead.size() && !any; ++n)
        if(zasm30_obj_refcount(zasm30_dead[n]) == 0)
            any = true;

    if(!any)
    {
        zasm30_dead.clear();
        return;
    }

    if(++marks > 16)
    {
        if(zasm30_dead.size() > 4096)
            zasm30_dead.erase(zasm30_dead.begin(), zasm30_dead.end() - 4096);
        return;
    }

    busy = true;
    std::vector<long> dead;
    dead.swap(zasm30_dead);

    zasm30_mark_no_regs = true;
    zasm30_collect_mark();
    zasm30_mark_no_regs = false;

    for(size_t n = 0; n < dead.size(); ++n)
    {
        const long id = dead[n];

        if(zasm30_obj_refcount(id) == 0 && !zasm30_reached(id))
            zasm30_release_now(id);
    }

    // (what reached 0 while those went, and nothing reached, goes too)
    while(!zasm30_dead.empty())
    {
        std::vector<long> more;
        more.swap(zasm30_dead);

        for(size_t n = 0; n < more.size(); ++n)
            if(zasm30_obj_refcount(more[n]) == 0 && !zasm30_reached(more[n]))
                zasm30_release_now(more[n]);
    }

    busy = false;
}

// The kind of object an array was made to hold (upstream's script_object_type; 0: none).
static void zasm30_array_type(long id, long type)
{
    const long p = zasm30_gc_arrays() ? zasm30_aptr(id) : 0;

    if(p > 0 && type > 0)
    {
        zasm30_object_arrays.insert(p);
        zasm30_slot_type[p] = (byte)type;
    }
}

// The elements of the arrays made to hold objects that are alive themselves: those equal to `id`
// (true: there is one), or every one marked (`work`).
static bool zasm30_object_array_elements(long id, std::vector<long> *work)
{
    for(std::set<long>::const_iterator it = zasm30_object_arrays.begin(); it != zasm30_object_arrays.end(); ++it)
    {
        const long p = *it, g = p - MAX_ZCARRAY_SIZE;
        const bool heap = zasm30_heap_slot(p);

        if(heap ? zasm30_slot_refs[p] <= 0 : (g < 0 || g >= (long)game->globalRAM.size()))
            continue;

        ZScriptArray &a = heap ? localRAM[p] : game->globalRAM[g];

        for(dword m = 0; m < a.Size(); ++m)
        {
            if(work)
                zasm30_mark(a[m], *work);
            else if(a[m] == id)
                return true;
        }
    }

    return false;
}

// IsValidObject(): a class object that exists. Upstream frees one as its last reference goes, so
// one that only numbers still name is gone: it goes here too, whatever else let go with it.
static bool zasm30_object_valid(long id)
{
    const Zasm30Object *o = zasm30_object(id);

    if(!o)
        return false;

    if(!zasm30_gc_arrays() || o->own != Z30_OWN_NONE)
        return true;

    const bool counted = zasm30_obj_refcount(id) != 0;

    if(counted ? zasm30_dead.empty() : zasm30_object_array_elements(id, NULL))
        return true;

    zasm30_mark_no_regs = zasm30_mark_held = true;
    zasm30_collect_mark();
    zasm30_mark_no_regs = zasm30_mark_held = false;

    std::vector<long> dead, others;
    dead.swap(zasm30_dead);

    if(!counted && std::find(dead.begin(), dead.end(), id) == dead.end())
        dead.push_back(id);

    while(!dead.empty())
    {
        for(size_t n = 0; n < dead.size(); ++n)
        {
            if(zasm30_object_index(dead[n]) < 0)
                others.push_back(dead[n]);      // (an array, a file...: as ever, zasm30_free_dead)
            else if(zasm30_obj_refcount(dead[n]) == 0 && !zasm30_reached(dead[n]))
                zasm30_release_now(dead[n]);
        }

        dead.clear();
        dead.swap(zasm30_dead);     // (what reached 0 while those went)
    }

    zasm30_dead.swap(others);
    return zasm30_object(id) != NULL;
}

// ---- objects a script or a sprite owns (upstream's own_script_object) ---------------------------
// From ZScript version 28 on the owner's reference is counted. OwnObject() and the ->Own() of the
// built-in objects: until the script ends.
static std::map<long, long> zasm30_script_owned;    // id -> the frame's owner number
static long zasm30_owner_next = 0;

static void zasm30_script_owned_forget()
{
    zasm30_script_owned.clear();
}

static void zasm30_own_by_script(long id)
{
    Zasm30Frame &f = zasm30_frame();

    if(!f.owner)
        f.owner = ++zasm30_owner_next;

    if(zasm30_script_owned.insert(std::make_pair(id, f.owner)).second)
        zasm30_ref_inc(id);
    else
        zasm30_script_owned[id] = f.owner;
}

// (GlobalObject(), or a sprite takes it)
static void zasm30_disown_script(long id)
{
    if(zasm30_script_owned.erase(id))
        zasm30_ref_dec(id);
}

// A script's frame ends (it quits, or starts again): what it owned and the objects its stack,
// its arguments and its own variables hold let go, in that order (upstream's
// deallocateAllScriptOwned and take_script_object_refs).
static void zasm30_release_frame(Zasm30Frame &f)
{
    std::vector<long> ids;

    if(f.owner)
    {
        const long owner = f.owner;
        f.owner = 0;
        zasm30_script_objects_end(owner);       // (class objects of quests from before counting)

        for(std::map<long, long>::iterator it = zasm30_script_owned.begin(); it != zasm30_script_owned.end(); )
        {
            if(it->second == owner)
            {
                ids.push_back(it->first);
                zasm30_script_owned.erase(it++);
            }
            else
                ++it;
        }
    }

    if(zasm30_gc_arrays() && !f.wstack.empty())
    {
        for(std::set<long>::const_iterator it = f.objpos.begin(); it != f.objpos.end(); ++it)
            if(*it >= 0 && *it < (long)f.wstack.size())
                ids.push_back(f.wstack[*it]);

        for(size_t s = 0; s < f.saved_vargs.size(); ++s)
            for(std::set<long>::const_iterator it = f.saved_vargpos[s].begin(); it != f.saved_vargpos[s].end(); ++it)
                if(*it < (long)f.saved_vargs[s].size())
                    ids.push_back(f.saved_vargs[s][*it]);

        for(std::set<long>::const_iterator it = f.vargpos.begin(); it != f.vargpos.end(); ++it)
            if(*it < (long)f.vargs.size())
                ids.push_back(f.vargs[*it]);

        for(std::set<long>::const_iterator it = f.instpos.begin(); it != f.instpos.end(); ++it)
            ids.push_back(f.inst[*it]);
    }

    f.objpos.clear();
    f.instpos.clear();
    f.vargpos.clear();
    f.vargs.clear();
    f.saved_vargs.clear();
    f.saved_vargpos.clear();

    for(size_t n = 0; n < ids.size(); ++n)
        zasm30_ref_dec(ids[n]);
}

// The end of a script run: the autorelease pool lets go (upstream's run_script).
static void zasm30_drain_pool()
{
    if(!zasm30_gc_arrays())
        return;

    if(!zasm30_pool.empty())
    {
        std::vector<long> ids;
        ids.swap(zasm30_pool);
        zasm30_pool_set.clear();

        for(size_t n = 0; n < ids.size(); ++n)
            zasm30_ref_dec(ids[n]);
    }

    zasm30_free_dead();
}

// A saved game is loaded: the quest's global arrays take the ids they had (60001 up, in order,
// as when the global script first made them).
void zasm30_arrays_load_globals(long count)
{
    if(!zasm30_gc_arrays())
        return;

    zasm30_object_ids_reset();
    zasm30_arrays_forget();

    for(long n = 0; n < count; ++n)
    {
        zasm30_arr_bind(MAX_ZCARRAY_SIZE + n, zasm30_object_id_new());
        zasm30_object_arrays.insert(MAX_ZCARRAY_SIZE + n);      // (the save doesn't say which hold objects)
    }
}

// ---- internal arrays (LOAD_INTERNAL_ARRAY / LOAD_INTERNAL_ARRAY_REF, version 28 on) ----------
// An engine array a script holds as an array (SizeOfArray(Screen->D), an npc's Misc[] passed to
// a function, a range for over one): upstream's find_or_create_internal_script_array. Each
// (register, ref) pair gets one pool id, kept for good; its elements are read and written through
// the register itself (with the ref and the index in place), so every bound and side effect is
// the register's own. Its size comes from the register's own index check (z30_array_index), or
// from the table below for the registers 2.53 already had.
void set_register(const long arg, const long value);

struct Zasm30Internal { long var, refreg, ref; bool expired; };    // expired: its sprite is gone

// ---- objects in the engine's own arrays (upstream's engine_object_slot_set, and what its internal
// arrays' untyped elements keep) ----
// Each element that holds one counts it, by the actual place: every screen has its own D[], every
// npc its own Misc[]. What a script writes says whether it is an object; the write itself goes
// through set_register as any other does.
enum { Z30E_SCREEN_D = -1, Z30E_SCREEN_DATA = -2, Z30E_GENERIC_DATA = -3 };     // (else the register)

struct Zasm30EngineSlot
{
    long store, key, index;

    bool operator<(const Zasm30EngineSlot &o) const
    {
        return store != o.store ? store < o.store : key != o.key ? key < o.key : index < o.index;
    }
};

struct Zasm30EngineRef { byte type; long id; };
typedef std::map<Zasm30EngineSlot, Zasm30EngineRef> Zasm30EngineSlots;
static Zasm30EngineSlots zasm30_engine_slots;
static bool zasm30_engine_regs = false;     // some of them are registers' (sprites' arrays and data)
static byte zasm30_store_type = 0;          // the object type of the value being written

static Zasm30EngineSlot zasm30_engine_slot(long store, long key, long index)
{
    Zasm30EngineSlot s;
    s.store = store;
    s.key = key;
    s.index = index;
    return s;
}

// After `value` was written there.
void zasm30_engine_slot_written(long store, long key, long index, long value)
{
    const byte type = zasm30_store_type;
    zasm30_store_type = 0;

    if(!type && zasm30_engine_slots.empty())
        return;

    const Zasm30EngineSlot s = zasm30_engine_slot(store, key, index);
    Zasm30EngineSlots::iterator it = zasm30_engine_slots.find(s);
    const long old = it != zasm30_engine_slots.end() ? it->second.id : 0;

    if(type)
    {
        Zasm30EngineRef r;
        r.type = type;
        r.id = value;
        zasm30_engine_slots[s] = r;
        zasm30_ref_inc(value);
    }
    else if(it != zasm30_engine_slots.end())
        zasm30_engine_slots.erase(it);

    if(old)
        zasm30_ref_dec(old);
}

// Elements from `size` on are gone (all of a store's with a key: size 0).
void zasm30_engine_slots_cut(long store, long key, long size)
{
    std::vector<long> gone;
    Zasm30EngineSlots::iterator it = zasm30_engine_slots.lower_bound(zasm30_engine_slot(store, key, size));

    while(it != zasm30_engine_slots.end() && it->first.store == store && it->first.key == key)
    {
        gone.push_back(it->second.id);
        zasm30_engine_slots.erase(it++);
    }

    for(size_t n = 0; n < gone.size(); ++n)
        zasm30_ref_dec(gone[n]);
}

static byte zasm30_engine_slot_type(long store, long key, long index)
{
    Zasm30EngineSlots::const_iterator it = zasm30_engine_slots.find(zasm30_engine_slot(store, key, index));
    return it != zasm30_engine_slots.end() ? it->second.type : (byte)Z30O_NONE;
}

// The register an untyped engine array goes by (0: none, -1: not such an array).
static long zasm30_engine_ref_register(long var)
{
    switch(var)
    {
    case Z30R_SPRITE_MISCD:
        return Z30R_REFSPRITE;
    case Z30R_NPCMISCD: case Z30R_NPCINITD: case Z30R_NPCDD: case Z30R_NPCHITBY:
        return Z30R_REFNPC;
    case Z30R_LWPNMISCD: case Z30R_LWPNINITD:
        return Z30R_REFLWPN;
    case Z30R_EWPNMISCD: case Z30R_EWPNINITD:
        return Z30R_REFEWPN;
    case Z30R_ITEMMISCD: case Z30R_ITEMSPRITEINITD:
        return Z30R_REFITEM;
    case Z30R_FFMISCD: case Z30R_FFINITDD:
        return Z30R_REFFFC;
    case Z30R_IDATAINITDD: case Z30R_IDATAATTRIB: case Z30R_IDATACOLLECTINITD: case Z30R_IDATASPRITEINITD: case Z30R_IDATAWPNINITD:
    case Z30R_IDATAMISCD:
        return Z30R_REFITEMDATA;
    case Z30R_COMBODATAINITD:
        return Z30R_REFCOMBODATA;
    case Z30R_GENDATAINITD:
        return Z30R_REFGENERICDATA;
    case Z30R_MAPDATAINITDARRAY:
        return Z30R_REFMAPDATA;
    case Z30R_DMAPINITD: case Z30R_DMAPDATASUBINITD: case Z30R_DMAPDATAPSUBINITD: case Z30R_DMAPDATAMAPINITD:
        return Z30R_REFDMAPDATA;
    case Z30R_SUBDATAINITD:
        return Z30R_REFSUBSCREENDATA;
    case Z30R_SUBWIDGPRESSINITD:
        return Z30R_REFSUBSCREENWIDG;
    case Z30R_WEAPDATA_INITD:
        return Z30R_REFWEAPDATA;
    case Z30R_LINKMISCD: case Z30R_SCREENINITD: case Z30R_GAMEGENERICD: case Z30R_GAMEEVENTDATA:
        return 0;
    }

    return -1;
}

// set_register, for a write to one of those: true when it did the whole write.
static bool zasm30_engine_reg_set(const long arg, const long value)
{
    static bool inside = false;

    if(inside || arg == Z30R_SDD || arg == Z30R_SCREENSCRDATA || arg == Z30R_MAPDATASCRDATA || arg == Z30R_GENDATADATA)
        return false;       // (those say so where they write)

    const byte type = zasm30_store_type;
    const long refreg = zasm30_engine_ref_register(arg);
    zasm30_store_type = 0;

    if(refreg < 0)
    {
        if(type && arg == Z30R_MAPDATAMISCD)
            Z_scripterrlog("This array can't hold objects\n");
        return false;
    }

    const long ref = refreg ? get_register(refreg) : arg == Z30R_SCREENINITD ? currmap * MAPSCRS + currscr : 0, index = ri->d[0] / 10000;
    inside = true;
    set_register(arg, value);
    inside = false;

    if(type)
        zasm30_engine_regs = true;

    zasm30_store_type = type;
    zasm30_engine_slot_written(arg, ref, index, value);
    return true;
}

// A sprite's arrays go with it.
static void zasm30_engine_sprite_gone(long uid)
{
    if(!zasm30_engine_regs)
        return;

    static const long arrays[] = { Z30R_SPRITE_MISCD, Z30R_NPCMISCD, Z30R_NPCINITD, Z30R_NPCDD, Z30R_NPCHITBY, Z30R_LWPNMISCD, Z30R_LWPNINITD,
                                   Z30R_EWPNMISCD, Z30R_EWPNINITD, Z30R_ITEMMISCD, Z30R_ITEMSPRITEINITD };

    for(size_t n = 0; n < sizeof(arrays) / sizeof(arrays[0]); ++n)
        zasm30_engine_slots_cut(arrays[n], uid, 0);
}

static void zasm30_engine_ffc_gone(long i)
{
    if(!zasm30_engine_regs)
        return;

    zasm30_engine_slots_cut(Z30R_FFMISCD, i, 0);
    zasm30_engine_slots_cut(Z30R_FFINITDD, i, 0);

    // (ffc->Misc[] goes by the FFC's number as a sprite)
    std::set<long> refs;
    Zasm30EngineSlots::const_iterator it = zasm30_engine_slots.lower_bound(zasm30_engine_slot(Z30R_SPRITE_MISCD, LONG_MIN, LONG_MIN));

    for(; it != zasm30_engine_slots.end() && it->first.store == Z30R_SPRITE_MISCD; ++it)
    {
        int screen = -1, index = -1;

        if(zasm30_ffc_from_ref(it->first.key, &screen, &index) && index == i)
            refs.insert(it->first.key);
    }

    for(std::set<long>::const_iterator r = refs.begin(); r != refs.end(); ++r)
        zasm30_engine_slots_cut(Z30R_SPRITE_MISCD, *r, 0);
}
static std::map<long, Zasm30Internal> zasm30_internals;     // id -> which engine array
enum { Z30_IARR_PROXY = -1000, Z30_IARR_RING = 8 };
static long zasm30_iarr_ring[Z30_IARR_RING];                // proxy slot -> id
static int zasm30_iarr_next = 0;
bool zasm30_size_probe = false;     // z30_array_index: record the size, log nothing
long zasm30_probed_size = -1;

static long zasm30_iarr_access(const Zasm30Internal &ia, long index, bool write, long value, byte type = 0)
{
    long oldref = 0;

    if(ia.refreg)
    {
        oldref = get_register(ia.refreg);
        set_register(ia.refreg, ia.ref);
    }

    const long oldidx = ri->d[0];
    ri->d[0] = index * 10000;
    long ret = 0;

    if(write)
    {
        zasm30_store_type = type;       // (an object: zasm30_engine_slot_written)
        set_register(ia.var, value);
        zasm30_store_type = 0;
    }
    else
        ret = get_register(ia.var);

    ri->d[0] = oldidx;

    if(ia.refreg)
        set_register(ia.refreg, oldref);

    return ret;
}

static long zasm30_plain_size(long var);

static long zasm30_iarr_size(const Zasm30Internal &ia)
{
    zasm30_size_probe = true;
    zasm30_probed_size = -1;
    zasm30_iarr_access(ia, 214747, false, 0);
    zasm30_size_probe = false;

    if(zasm30_probed_size >= 0)
        return zasm30_probed_size;

    return zasm30_plain_size(ia.var);
}

// The size of an engine array whose register doesn't give it, 0 for any other register.
static long zasm30_plain_size(long var)
{
    switch(var)
    {
    case NPCMISCD: case LWPNMISCD: case EWPNMISCD: case ITEMMISCD: case LINKMISCD: case NPCDD:
        return 32;
    case FFMISCD:
        return 16;
    case FFINITDD: case Z30R_NPCINITD: case SDD:
        return 8;
    case COMBODD:
        return q30_region_on() ? q30_region_num_rpos() : 176;
    case COMBODDM:
        return 176;
    // (the other arrays whose registers don't give their size: upstream's sizes, as its
    // ArrayRegistrars have them; an element past what this engine keeps reads 0 or -1)
    case Z30R_MUSICUPDATEFLAGS:
        return 2;
    case SCREENEFLAGSD: case Z30R_MAPDATASCREENEFLAGSD:
        return 3;
    case SCRDOORD: case Z30R_COMBODGENFLAGARR: case Z30R_HEROLIFTFLAGS: case Z30R_MAPDATASIDEWARPDMAP:
    case Z30R_MAPDATASIDEWARPID: case Z30R_MAPDATASIDEWARPOVFLAGS: case Z30R_MAPDATASIDEWARPSC:
    case Z30R_MAPDATASIDEWARPTYPE: case Z30R_MAPDATATILEWARPDMAP: case Z30R_MAPDATATILEWARPOVFLAGS:
    case Z30R_MAPDATATILEWARPSCREEN: case Z30R_MAPDATATILEWARPTYPE: case Z30R_MAPDATAWARPRETX: case Z30R_MAPDATAWARPRETY:
    case Z30R_SCREENDATASIDEWARPOVFLAGS: case Z30R_SCREENDATASWARPRETSQR: case Z30R_SCREENDATATILEWARPOVFLAGS:
    case Z30R_SCREENDATATWARPRETSQR: case Z30R_SCREENDATAWARPRETX: case Z30R_SCREENDATAWARPRETY:
    case Z30R_SCREENSIDEWARPID:
        return 4;
    case Z30R_EWPNBURNLIGHTOFFSET: case Z30R_EWPNBURNLIGHTRADIUS: case Z30R_EWPNSPRITES: case Z30R_GAMELAYERZTHRESHOLDS:
    case Z30R_GENDATAEXITSTATE: case Z30R_GENDATARELOADSTATE: case Z30R_LWPNBURNLIGHTOFFSET:
    case Z30R_LWPNBURNLIGHTRADIUS: case Z30R_LWPNSPRITES: case Z30R_NPCSHIELD:
        return 5;
    case Z30R_MAPDATALAYERMAP: case Z30R_MAPDATALAYEROPACITY: case Z30R_MAPDATALAYERSCREEN: case Z30R_MOUSEARR:
    case Z30R_SCREENDATALAYERMAP: case Z30R_SCREENDATALAYERSCREEN:
        return 6;
    case Z30R_SCREENDATALAYERINVIS:
        return 7;
    case IDATAINITDD: case Z30R_COMBODATAINITD: case Z30R_COMBODATTRIBYTES: case Z30R_COMBODATTRISHORTS:
    case Z30R_DMAPDATAGRID: case Z30R_DMAPDATAMAPINITD: case Z30R_DMAPINITD: case Z30R_EWPNINITD: case Z30R_GENDATAINITD:
    case Z30R_HEROSTEPS: case Z30R_ITEMSPRITEINITD: case Z30R_LWPNINITD: case Z30R_MAPDATAINITDARRAY:
    case Z30R_MAPDATAMISCD: case Z30R_SCREENINITD:
        return 8;
    case SCREENFLAGSD: case Z30R_DROPSETITEMS: case Z30R_IDATAATTRIB: case Z30R_IDATASPRITE: case Z30R_MAPDATAENEMY:
    case Z30R_NPCSCRDEFENSED: case Z30R_SCREENDATAENEMY:
        return 10;
    case Z30R_MAPDATAFLAGS: case Z30R_SPRITE_MOVE_FLAGS:
        return 11;
    case Z30R_EWPNFLAGS: case Z30R_LWPNFLAGS:
        return 14;
    case Z30R_COMBODUSRFLAGARR: case Z30R_IDATAFLAGS: case Z30R_NPCBEHAVIOUR:
        return 16;
    case SCREENSTATED: case Z30R_GENDATAEVENTSTATE: case Z30R_LINKHITBY: case Z30R_NPCHITBY:
        return 17;
    case Z30R_BUTTONHELD: case Z30R_BUTTONINPUT: case Z30R_BUTTONPRESS: case Z30R_DISABLEBUTTON:
        return 18;
    case Z30R_COMBODATTRIBUTES: case Z30R_SETGAMEOVERELEMENT: case Z30R_SETGAMEOVERSTRING:   // (SAVESC_LAST)
        return 24;
    case Z30R_NPCDEFENSED:     // (edefLAST255: q30_scripts_live.h has the ones past 2.53's)
        return 41;
    case Z30R_GAMESCROLLING:
        return 31;
    case FFFLAGSD: case Z30R_DMAPDATAFLAGARR: case Z30R_JOYPADPRESS: case Z30R_SCREENEXSTATED:
        return 32;
    case Z30R_NPCFLAGS:
        return 64;
    case Z30R_GAMESUSPEND:
        return 68;
    case Z30R_SCREEN_FLAG:
        return 88;
    case GAMECOUNTERD: case GAMEDCOUNTERD: case GAMEMCOUNTERD:
        return 107;
    case Z30R_DISABLEKEY: case Z30R_KEYINPUT: case Z30R_KEYPRESS: case Z30R_READKEY:
        return 127;
    case GAMEGUYCOUNT: case Z30R_SCREENDATASECRETCOMBO: case Z30R_SCREENDATASECRETCSET: case Z30R_SCREENDATASECRETFLAG:
        return 128;
    case Z30R_LINKDEFENCE:
        return 146;
    case COMBOCD: case COMBOFD: case COMBOID: case COMBOSD: case COMBOTD: case Z30R_COMBODATAD: case Z30R_COMBOED:
    case Z30R_MAPDATACOMBOCD: case Z30R_MAPDATACOMBODATAD: case Z30R_MAPDATACOMBODD: case Z30R_MAPDATACOMBOED:
    case Z30R_MAPDATACOMBOFD: case Z30R_MAPDATACOMBOID: case Z30R_MAPDATACOMBOPOSSTATE: case Z30R_MAPDATACOMBOSD:
    case Z30R_MAPDATACOMBOTD: case Z30R_SCREENCOMBOPOSSTATE:
        return 176;
    case GAMEGENERICD: case Z30R_GAMEBOTTLEST: case Z30R_GAMEGSWITCH: case Z30R_GAMEMISCSPR: case Z30R_GAMETRIGGROUPS:
    case Z30R_PALDATAB: case Z30R_PALDATACOLOR: case Z30R_PALDATAG: case Z30R_PALDATAR:
        return 256;
    case DMAPCOMPASSD: case DMAPCONTINUED: case DMAPFLAGSD: case DMAPLEVELD: case DMAPMAP: case DMAPMIDID:
    case DMAPOFFSET: case GAMELITEMSD: case GAMELKEYSD: case Z30R_DMAPLEVELPAL: case Z30R_GAMELSWITCH:
    case Z30R_GAMEOVERRIDEITEMS:
        return 512;
    case Z30R_FFRULE:
        return 694;
    case LINKITEMD: case Z30R_DISABLEDITEM: case Z30R_DMAPDATADISABLEDITEMS: case Z30R_HEROITEMCOOLDOWN:
        return 1024;
    }

    return 0;
}

// get_register and set_register, index (D0) negative: the array's size when the register is one of
// those arrays, the index reaches back into it and the quest's rules let it count from the end
// (upstream's resolveIndex); else 0.
static long zasm30_neg_index_size(long var)
{
    const long size = zasm30_plain_size(var), index = ri->d[0] / 10000;
    return size > 0 && index < 0 && size + index >= 0 && !q30_compat_rule(487) ? size : 0;
}

static const Zasm30Internal *zasm30_internal(long id)
{
    if(zasm30_internals.empty())
        return NULL;

    std::map<long, Zasm30Internal>::const_iterator it = zasm30_internals.find(id);
    return it == zasm30_internals.end() || it->second.expired ? NULL : &it->second;
}

// The proxy slot ArrayH takes for an internal array's id (see zasm30_aptr).
static long zasm30_iarr_proxy(long id)
{
    const int k = zasm30_iarr_next;
    zasm30_iarr_next = (zasm30_iarr_next + 1) % Z30_IARR_RING;
    zasm30_iarr_ring[k] = id;
    return Z30_IARR_PROXY - k;
}

static bool zasm30_is_iarr_proxy(long ptr)
{
    return ptr <= Z30_IARR_PROXY && ptr > Z30_IARR_PROXY - Z30_IARR_RING;
}

static const Zasm30Internal *zasm30_iarr_of(long ptr)
{
    return zasm30_is_iarr_proxy(ptr) ? zasm30_internal(zasm30_iarr_ring[Z30_IARR_PROXY - ptr]) : NULL;
}

// The array as a whole (what ArrayH::getArray hands commands that read or write it all): a copy,
// written back when the command is done (zasm30_iarr_write_back), so a whole-array write
// (ArrayCopy into Screen->D, a string or a file's bytes read into one) reaches the engine array as
// upstream's ArrayManager::set does it, element by element through the register.
static ZScriptArray zasm30_iarr_copies[Z30_IARR_RING];
static std::vector<long> zasm30_iarr_before[Z30_IARR_RING];    // the elements as copied
static long zasm30_iarr_copy_id[Z30_IARR_RING];                // whose copy is out (0 = none)
static bool zasm30_iarr_out = false;

static ZScriptArray &zasm30_iarr_copy(long ptr)
{
    const int k = Z30_IARR_PROXY - ptr;
    ZScriptArray &a = zasm30_iarr_copies[k];
    std::vector<long> &before = zasm30_iarr_before[k];
    const Zasm30Internal *ia = zasm30_iarr_of(ptr);
    const long size = ia ? zasm30_iarr_size(*ia) : 0;
    a.Resize(size);
    before.resize(size);

    for(long n = 0; n < size; ++n)
        before[n] = a[n] = zasm30_iarr_access(*ia, n, false, 0);

    zasm30_iarr_copy_id[k] = ia ? zasm30_iarr_ring[k] : 0;
    zasm30_iarr_out = zasm30_iarr_out || ia;
    return a;
}

// After every command: the elements a command changed in a copy go to the engine array.
void zasm30_iarr_write_back()
{
    if(!zasm30_iarr_out)
        return;

    zasm30_iarr_out = false;

    for(int k = 0; k < Z30_IARR_RING; ++k)
    {
        const long id = zasm30_iarr_copy_id[k];
        zasm30_iarr_copy_id[k] = 0;
        const Zasm30Internal *ia = id ? zasm30_internal(id) : NULL;

        if(!ia)
            continue;

        const Zasm30Internal at = *ia;
        const ZScriptArray &a = zasm30_iarr_copies[k];
        const std::vector<long> &before = zasm30_iarr_before[k];

        for(size_t n = 0; n < before.size() && n < a.Size(); ++n)
            if(a[n] != before[n])
                zasm30_iarr_access(at, (long)n, true, a[n]);
    }
}

static long zasm30_iarr_get(long ptr, long index)
{
    const Zasm30Internal *ia = zasm30_iarr_of(ptr);
    return ia ? zasm30_iarr_access(*ia, index, false, 0) : 0;
}

static byte zasm30_iarr_type = 0;       // ... the element zasm30_iarr_set writes next

static void zasm30_iarr_set(long ptr, long index, long value)
{
    const byte type = zasm30_iarr_type;
    zasm30_iarr_type = 0;

    if(const Zasm30Internal *ia = zasm30_iarr_of(ptr))
    {
        const Zasm30Internal at = *ia;
        zasm30_iarr_access(at, index, true, value, type);
    }
}

// The current screen's place in game->screen_d (get_register's SDD).
static long zasm30_screen_d_key()
{
    return (get_currdmap() << 7) + get_currscr() - (DMaps[get_currdmap()].type == dmOVERW ? 0 : DMaps[get_currdmap()].xoff);
}

// Whether an element of any array is an object, for ArrayCopy (upstream's get_object_type).
static byte zasm30_ptr_elem_type(long ptr, long index)
{
    const Zasm30Internal *ia = zasm30_iarr_of(ptr);

    if(!ia)
        return zasm30_elem_type(ptr, zasm30_array_holds(ptr), index);

    if(zasm30_engine_slots.empty())
        return Z30O_NONE;

    switch(ia->var)
    {
    case Z30R_SDD: return zasm30_engine_slot_type(Z30E_SCREEN_D, zasm30_screen_d_key(), index);
    case Z30R_SCREENSCRDATA: return zasm30_engine_slot_type(Z30E_SCREEN_DATA, currmap * MAPSCRS + currscr, index);
    case Z30R_MAPDATASCRDATA: return zasm30_engine_slot_type(Z30E_SCREEN_DATA, ia->ref - 1, index);
    case Z30R_GENDATADATA: return zasm30_engine_slot_type(Z30E_GENERIC_DATA, ia->ref, index);
    }

    return Z30O_NONE;
}

static long zasm30_iarr_len(long ptr)
{
    const Zasm30Internal *ia = zasm30_iarr_of(ptr);
    return ia ? zasm30_iarr_size(*ia) : -1;
}

static void zasm30_load_internal_array(bool with_ref, const ffscript *cmd)
{
    if(!zasm30_gc_arrays())
    {
        set_register(sarg1, 0);
        return;
    }

    long refreg = 0;

    if(with_ref)
    {
        std::map<const ffscript *, Zasm30Literal>::const_iterator it = zasm30_literals.find(cmd);

        if(it != zasm30_literals.end() && !it->second.vec.empty())
            refreg = it->second.vec[0];
    }

    const long ref = refreg ? get_register(refreg) : 0;

    for(std::map<long, Zasm30Internal>::const_iterator it = zasm30_internals.begin(); it != zasm30_internals.end(); ++it)
    {
        if(!it->second.expired && it->second.var == sarg2 && it->second.ref == ref && it->second.refreg == refreg)
        {
            set_register(sarg1, it->first);
            return;
        }
    }

    const long id = zasm30_object_id_new();

    if(id)
    {
        Zasm30Internal ia;
        ia.var = sarg2;
        ia.refreg = refreg;
        ia.ref = ref;
        ia.expired = false;
        zasm30_internals[id] = ia;
        zasm30_obj_refs[id] = 1;        // (the engine's own reference: until its sprite is gone)
    }

    set_register(sarg1, id);
}

// A sprite is gone: the arrays scripts hold of it (its Misc[], its InitD[]) are valid no more, and
// their ids go with the last reference (upstream's expire_internal_script_arrays; a weapon keeps
// the ones of both kinds until then).
static void zasm30_internals_expire(long uid)
{
    std::vector<long> gone;

    for(std::map<long, Zasm30Internal>::iterator it = zasm30_internals.begin(); it != zasm30_internals.end(); ++it)
    {
        Zasm30Internal &ia = it->second;

        if(ia.expired || ia.ref != uid)
            continue;

        if(ia.refreg == REFNPC || ia.refreg == REFLWPN || ia.refreg == REFEWPN || ia.refreg == REFITEM || ia.refreg == Z30R_REFSPRITE)
        {
            ia.expired = true;
            gone.push_back(it->first);
        }
    }

    for(size_t n = 0; n < gone.size(); ++n)
        zasm30_ref_dec(gone[n]);
}

// The last reference to an id went: true if it was such an array's. (One whose sprite lives keeps
// the engine's reference, so it isn't let go here.)
static bool zasm30_internal_free(long id)
{
    std::map<long, Zasm30Internal>::iterator it = zasm30_internals.find(id);

    if(it == zasm30_internals.end())
        return false;

    if(it->second.expired)
    {
        zasm30_internals.erase(it);
        zasm30_object_id_free(id);
    }

    return true;
}

static void zasm30_internals_forget()
{
    zasm30_internals.clear();
    zasm30_engine_slots.clear();
    zasm30_engine_regs = false;
    zasm30_store_type = zasm30_iarr_type = 0;
}
