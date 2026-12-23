// The generic scripts' starting values, the global and Hero scripts' setup and the levels' switch
// states of a 2.55 or 3.0 quest's init data (zq_init_scripts.h).
//
// The init data's tape keeps these as the bytes the quest has (zq_tape.cpp), because upstream
// writes them as sparse containers: a size, then either a value for every index up to the last
// one set or only the ones set, each after its index (p_putbvec and p_putbmap,
// src/zalleg/packfile.h). Here they are read into plain maps, shown, and written the same way
// again when they changed. Before version 37 all of a generic script's values are one record
// (upstream's readinitdata). The tabs follow upstream ZQuest's InitGenscriptWizard and level
// states (src/dialog/init_data.cpp) and its GlobalInitDDialog (src/zq/dialog/global_initd.cpp).
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro
// code).

#include "precompiled.h" //always first

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zcport/ui.h"
#include "zq_init_scripts.h"
#include "zq_inst_vars.h"

#include <imgui.h>

namespace
{

const int GENERIC_SLOTS = 512;      // upstream's NUMSCRIPTSGENERIC
const int GLOBAL_SLOTS = 8, HERO_SLOTS = 5;     // its NUMSCRIPTGLOBAL and NUMSCRIPTHERO
const unsigned MAX_DATA = 214748;   // the largest array a script can have

// ---- the containers -------------------------------------------------------------------------------

struct In
{
    const std::vector<byte> &b;
    size_t pos;
    bool bad;

    explicit In(const std::vector<byte> &bytes) : b(bytes), pos(0), bad(false) {}

    unsigned u(int width)
    {
        unsigned v = 0;

        if(bad || (size_t)width > b.size() - pos)
        {
            bad = true;
            return 0;
        }

        for(int k = 0; k < width; ++k)
            v |= (unsigned)b[pos + k] << (8 * k);

        pos += width;
        return v;
    }
};

void put(std::vector<byte> &o, unsigned v, int width)
{
    for(int k = 0; k < width; ++k)
        o.push_back((byte)(v >> (8 * k)));
}

// The start of a container: its size, whether each value comes after its index, how many follow.
struct Head
{
    unsigned size, count;
    bool pairs;

    Head(In &in, int key_width) : size(0), count(0), pairs(false)
    {
        size = in.u(key_width);

        if(!size)
            return;

        pairs = in.u(1) != 0;
        count = in.u(key_width);
    }

    unsigned key(In &in, int key_width, unsigned q) const { return pairs ? in.u(key_width) : q; }
};

void put_head(std::vector<byte> &o, int key_width, unsigned size, bool pairs, unsigned count)
{
    put(o, size, key_width);
    put(o, pairs ? 1 : 0, 1);
    put(o, count, key_width);
}

// upstream's choice between the two layouts: n values set, the last at last - 1, each value_size
// bytes in its memory
bool as_pairs(size_t n, size_t last, int key_width, size_t value_size)
{
    return n * (value_size + key_width) <= last * value_size;
}

// numbers of value_width bytes by index
bool get_numbers(In &in, int key_width, int value_width, std::map<unsigned, unsigned> &out, unsigned *size)
{
    const Head h(in, key_width);
    *size = h.size;

    for(unsigned q = 0; q < h.count && !in.bad; ++q)
    {
        const unsigned k = h.key(in, key_width, q), v = in.u(value_width);

        if(v && !in.bad)
            out[k] = v;
    }

    return !in.bad;
}

void put_numbers(std::vector<byte> &o, int key_width, int value_width, const std::map<unsigned, unsigned> &m, unsigned size)
{
    const unsigned last = m.empty() ? 0 : m.rbegin()->first + 1;
    const bool pairs = as_pairs(m.size(), last, key_width, value_width);
    put_head(o, key_width, size, pairs, pairs ? (unsigned)m.size() : last);

    if(pairs)
        for(std::map<unsigned, unsigned>::const_iterator it = m.begin(); it != m.end(); ++it)
        {
            put(o, it->first, key_width);
            put(o, it->second, value_width);
        }
    else
        for(unsigned q = 0; q < last; ++q)
        {
            std::map<unsigned, unsigned>::const_iterator it = m.find(q);
            put(o, it == m.end() ? 0 : it->second, value_width);
        }
}

std::map<unsigned, unsigned> numbers_of(const Tape &t, const char *key, int value_width, unsigned *size)
{
    std::map<unsigned, unsigned> m;
    *size = 0;

    if(const TapeField *f = t.find(key))
    {
        In in(f->bytes);

        if(!get_numbers(in, 2, value_width, m, size))
            m.clear();
    }

    return m;
}

void set_bytes(TapeField &f, std::vector<byte> &b)
{
    f.bytes.swap(b);
    f.width = (int)f.bytes.size();
}

// One container of the generic scripts: 'value' writes a script's part of it, 'none' says it has
// none. value_size: what upstream's type for it takes in memory (its 64-bit Windows build).
template<class None, class Value>
void put_generic(TapeField &f, const ZqGenericStarts &all, size_t value_size, None none, Value value)
{
    In in(f.bytes);
    const unsigned had = in.u(2);
    unsigned n = 0, last = 0;

    for(ZqGenericStarts::const_iterator it = all.begin(); it != all.end(); ++it)
        if(!none(it->second))
        {
            ++n;
            last = (unsigned)it->first + 1;
        }

    const unsigned size = had >= last && had ? had : (unsigned)GENERIC_SLOTS;
    const bool pairs = as_pairs(n, last, 2, value_size);
    std::vector<byte> o;
    put_head(o, 2, size, pairs, pairs ? n : last);
    static const ZqGenericStart empty;

    if(pairs)
    {
        for(ZqGenericStarts::const_iterator it = all.begin(); it != all.end(); ++it)
            if(!none(it->second))
            {
                put(o, (unsigned)it->first, 2);
                value(o, it->second);
            }
    }
    else
        for(unsigned q = 0; q < last; ++q)
        {
            ZqGenericStarts::const_iterator it = all.find((int)q);
            value(o, it == all.end() ? empty : it->second);
        }

    set_bytes(f, o);
}

bool no_initd(const ZqGenericStart &g)
{
    for(int q = 0; q < 8; ++q)
        if(g.initd[q])
            return false;

    return true;
}

void put_initd(std::vector<byte> &o, const ZqGenericStart &g)
{
    int n = 0, last = 0;

    for(int q = 0; q < 8; ++q)
        if(g.initd[q])
        {
            ++n;
            last = q + 1;
        }

    const bool pairs = as_pairs(n, last, 1, 4);
    put_head(o, 1, 8, pairs, pairs ? n : last);

    for(int q = 0; q < last; ++q)
    {
        if(pairs && !g.initd[q])
            continue;

        if(pairs)
            put(o, q, 1);

        put(o, (unsigned)g.initd[q], 4);
    }
}

void put_data(std::vector<byte> &o, const ZqGenericStart &g)
{
    if(!g.data_size)
    {
        put(o, 0, 4);
        return;
    }

    std::map<unsigned, unsigned> m;

    for(std::map<unsigned, int32_t>::const_iterator it = g.data.begin(); it != g.data.end(); ++it)
        if(it->second && it->first < g.data_size)
            m[it->first] = (unsigned)it->second;

    put_numbers(o, 4, 4, m, g.data_size);
}

bool get_data(In &in, ZqGenericStart &g)
{
    std::map<unsigned, unsigned> m;

    if(!get_numbers(in, 4, 4, m, &g.data_size))
        return false;

    for(std::map<unsigned, unsigned>::const_iterator it = m.begin(); it != m.end(); ++it)
        g.data[it->first] = (int32_t)it->second;

    return true;
}

// ---- before version 37: a record per script -------------------------------------------------------

bool old_starts(const std::vector<byte> &b, ZqGenericStarts &out, unsigned *slots)
{
    In in(b);
    const unsigned n = in.u(2);
    *slots = n;

    for(unsigned q = 1; q < n && !in.bad; ++q)
    {
        const unsigned flags = in.u(1);

        if(!(flags & 2))
            continue;

        ZqGenericStart g;
        g.run = (flags & 1) != 0;
        g.exit = in.u(2);
        g.reload = in.u(2);

        for(int d = 0; d < 8; ++d)
            g.initd[d] = (int32_t)in.u(4);

        g.data_size = in.u(4);
        const unsigned count = in.u(4);

        for(unsigned d = 0; d < count && !in.bad; ++d)
            if(const unsigned v = in.u(4))
                g.data[d] = (int32_t)v;

        g.events = in.u(4);
        out[(int)q] = g;
    }

    return !in.bad;
}

void put_old_starts(TapeField &f, const ZqGenericStarts &all, unsigned slots)
{
    if(!all.empty() && (unsigned)all.rbegin()->first >= slots)
        slots = GENERIC_SLOTS;

    std::vector<byte> o;
    put(o, slots, 2);

    for(unsigned q = 1; q < slots; ++q)
    {
        ZqGenericStarts::const_iterator it = all.find((int)q);

        if(it == all.end())
        {
            put(o, 0, 1);
            continue;
        }

        const ZqGenericStart &g = it->second;
        put(o, g.run ? 3 : 2, 1);
        put(o, g.exit, 2);
        put(o, g.reload, 2);

        for(int d = 0; d < 8; ++d)
            put(o, (unsigned)g.initd[d], 4);

        put(o, g.data_size, 4);
        put(o, g.data_size, 4);

        for(unsigned d = 0; d < g.data_size; ++d)
        {
            std::map<unsigned, int32_t>::const_iterator v = g.data.find(d);
            put(o, v == g.data.end() ? 0 : (unsigned)v->second, 4);
        }

        put(o, g.events, 4);
    }

    set_bytes(f, o);
}

bool same_part(const ZqGenericStarts &a, const ZqGenericStarts &b, bool (*same)(const ZqGenericStart &, const ZqGenericStart &))
{
    static const ZqGenericStart empty;
    std::set<int> slots;

    for(ZqGenericStarts::const_iterator it = a.begin(); it != a.end(); ++it)
        slots.insert(it->first);

    for(ZqGenericStarts::const_iterator it = b.begin(); it != b.end(); ++it)
        slots.insert(it->first);

    for(std::set<int>::const_iterator q = slots.begin(); q != slots.end(); ++q)
    {
        ZqGenericStarts::const_iterator x = a.find(*q), y = b.find(*q);

        if(!same(x == a.end() ? empty : x->second, y == b.end() ? empty : y->second))
            return false;
    }

    return true;
}

} // namespace

ZqGenericStart::ZqGenericStart() : run(false), exit(0), reload(0), events(0), data_size(0)
{
    memset(initd, 0, sizeof(initd));
}

bool ZqGenericStart::operator==(const ZqGenericStart &o) const
{
    return run == o.run && exit == o.exit && reload == o.reload && events == o.events && data_size == o.data_size &&
           data == o.data && inst == o.inst && memcmp(initd, o.initd, sizeof(initd)) == 0;
}

bool zq_has_generic_tab(const Tape &t)
{
    return t.find("gen_doscript") || t.find("generic");
}

bool zq_generic_starts(const Tape &t, ZqGenericStarts &out)
{
    out.clear();

    if(const TapeField *old = t.find("generic"))
    {
        unsigned slots;
        return old_starts(old->bytes, out, &slots);
    }

    const TapeField *run = t.find("gen_doscript");

    if(!run)
        return false;

    const std::vector<byte> bits = zq_bitstr_bits(run->bytes);

    for(size_t q = 0; q < bits.size(); ++q)
        if(bits[q])
            out[(int)q].run = true;

    static const struct { const char *key; int width; unsigned ZqGenericStart::*to; } parts[3] =
    {
        { "gen_exitstate", 2, &ZqGenericStart::exit },
        { "gen_reloadstate", 2, &ZqGenericStart::reload },
        { "gen_eventstate", 4, &ZqGenericStart::events }
    };

    for(int i = 0; i < 3; ++i)
    {
        unsigned size;
        const std::map<unsigned, unsigned> m = numbers_of(t, parts[i].key, parts[i].width, &size);

        for(std::map<unsigned, unsigned>::const_iterator it = m.begin(); it != m.end(); ++it)
            out[(int)it->first].*parts[i].to = it->second;
    }

    if(const TapeField *f = t.find("gen_initd"))
    {
        In in(f->bytes);
        const Head h(in, 2);

        for(unsigned q = 0; q < h.count && !in.bad; ++q)
        {
            const unsigned slot = h.key(in, 2, q);
            unsigned size;
            std::map<unsigned, unsigned> m;

            if(!get_numbers(in, 1, 4, m, &size))
                return false;

            for(std::map<unsigned, unsigned>::const_iterator it = m.begin(); it != m.end(); ++it)
                if(it->first < 8)
                    out[(int)slot].initd[it->first] = (int32_t)it->second;
        }
    }

    if(const TapeField *f = t.find("gen_data"))
    {
        In in(f->bytes);
        const Head h(in, 2);

        for(unsigned q = 0; q < h.count && !in.bad; ++q)
        {
            const unsigned slot = h.key(in, 2, q);
            ZqGenericStart g;

            if(!get_data(in, g))
                return false;

            if(g.data_size)
            {
                out[(int)slot].data_size = g.data_size;
                out[(int)slot].data.swap(g.data);
            }
        }
    }

    if(const TapeField *f = t.find("gen_inst"))
    {
        In in(f->bytes);
        const Head h(in, 2);

        for(unsigned q = 0; q < h.count && !in.bad; ++q)
        {
            const unsigned slot = h.key(in, 2, q);
            const size_t n = (size_t)in.u(4) * 6;

            if(in.bad || n > f->bytes.size() - in.pos)
                return false;

            if(n)
                out[(int)slot].inst.assign(f->bytes.begin() + in.pos, f->bytes.begin() + in.pos + n);

            in.pos += n;
        }
    }

    return true;
}

bool zq_put_generic_starts(Tape &t, const ZqGenericStarts &now)
{
    ZqGenericStarts was;

    if(!zq_generic_starts(t, was))
        return false;

    if(TapeField *old = t.find("generic"))
    {
        static const ZqGenericStart empty;
        ZqGenericStarts dummy, set;
        unsigned slots = 0;
        old_starts(old->bytes, dummy, &slots);

        for(ZqGenericStarts::const_iterator it = now.begin(); it != now.end(); ++it)
            if(it->first > 0 && (was.count(it->first) || !(it->second == empty)))
                set.insert(*it);

        if(!same_part(was, set, [](const ZqGenericStart &a, const ZqGenericStart &b) { return a == b; }))
            put_old_starts(*old, set, slots);

        return true;
    }

    if(!same_part(was, now, [](const ZqGenericStart &a, const ZqGenericStart &b) { return a.run == b.run; }))
    {
        TapeField *f = t.find("gen_doscript");
        std::vector<byte> bits, b;

        for(ZqGenericStarts::const_iterator it = now.begin(); it != now.end(); ++it)
            if(it->second.run && it->first >= 0)
            {
                bits.resize(it->first + 1, 0);
                bits[it->first] = 1;
            }

        b = zq_bitstr_store(bits, zq_bitstr_size(f->bytes));
        set_bytes(*f, b);
    }

    TapeField *f = t.find("gen_exitstate");

    if(f && !same_part(was, now, [](const ZqGenericStart &a, const ZqGenericStart &b) { return a.exit == b.exit; }))
        put_generic(*f, now, 2, [](const ZqGenericStart &g) { return !g.exit; },
                    [](std::vector<byte> &o, const ZqGenericStart &g) { put(o, g.exit, 2); });

    f = t.find("gen_reloadstate");

    if(f && !same_part(was, now, [](const ZqGenericStart &a, const ZqGenericStart &b) { return a.reload == b.reload; }))
        put_generic(*f, now, 2, [](const ZqGenericStart &g) { return !g.reload; },
                    [](std::vector<byte> &o, const ZqGenericStart &g) { put(o, g.reload, 2); });

    f = t.find("gen_eventstate");

    if(f && !same_part(was, now, [](const ZqGenericStart &a, const ZqGenericStart &b) { return a.events == b.events; }))
        put_generic(*f, now, 4, [](const ZqGenericStart &g) { return !g.events; },
                    [](std::vector<byte> &o, const ZqGenericStart &g) { put(o, g.events, 4); });

    f = t.find("gen_initd");

    if(f && !same_part(was, now, [](const ZqGenericStart &a, const ZqGenericStart &b)
                                 { return memcmp(a.initd, b.initd, sizeof(a.initd)) == 0; }))
        put_generic(*f, now, 40, no_initd, put_initd);

    f = t.find("gen_data");

    if(f && !same_part(was, now, [](const ZqGenericStart &a, const ZqGenericStart &b)
                                 { return a.data_size == b.data_size && a.data == b.data; }))
        put_generic(*f, now, 32, [](const ZqGenericStart &g) { return !g.data_size; }, put_data);

    f = t.find("gen_inst");

    if(f && !same_part(was, now, [](const ZqGenericStart &a, const ZqGenericStart &b) { return a.inst == b.inst; }))
        put_generic(*f, now, 16, [](const ZqGenericStart &g) { return g.inst.empty(); },
                    [](std::vector<byte> &o, const ZqGenericStart &g)
                    {
                        put(o, (unsigned)(g.inst.size() / 6), 4);
                        o.insert(o.end(), g.inst.begin(), g.inst.end());
                    });

    return true;
}

// ---- level states ---------------------------------------------------------------------------------

bool zq_has_level_states(const Tape &t)
{
    return t.find("lvlswitches") != NULL;
}

bool zq_level_states(const Tape &t, std::map<int, unsigned> &out)
{
    out.clear();

    if(!zq_has_level_states(t))
        return false;

    unsigned size;
    const std::map<unsigned, unsigned> m = numbers_of(t, "lvlswitches", 4, &size);

    for(std::map<unsigned, unsigned>::const_iterator it = m.begin(); it != m.end(); ++it)
        out[(int)it->first] = it->second;

    return true;
}

void zq_put_level_states(Tape &t, const std::map<int, unsigned> &now)
{
    TapeField *f = t.find("lvlswitches");

    if(!f)
        return;

    unsigned size;
    const std::map<unsigned, unsigned> was = numbers_of(t, "lvlswitches", 4, &size);
    std::map<unsigned, unsigned> m;

    for(std::map<int, unsigned>::const_iterator it = now.begin(); it != now.end(); ++it)
        if(it->second && it->first >= 0 && it->first < MAXLEVELS)
            m[(unsigned)it->first] = it->second;

    if(m == was)
        return;

    std::vector<byte> o;
    put_numbers(o, 2, 4, m, size ? size : (unsigned)MAXLEVELS);
    set_bytes(*f, o);
}

// ---- global and Hero scripts ----------------------------------------------------------------------

bool zq_has_global_tab(const Tape &t)
{
    return t.find("global_scripts") || t.find("hero_scripts");
}

bool zq_script_starts(const Tape &t, bool hero, std::vector<ZqScriptStart> &out)
{
    out.clear();
    const TapeField *f = t.find(hero ? "hero_scripts" : "global_scripts");

    if(!f)
        return false;

    In in(f->bytes);
    const unsigned n = in.u(2);

    for(unsigned q = 0; q < n && q < (unsigned)(hero ? HERO_SLOTS : GLOBAL_SLOTS) && !in.bad; ++q)
    {
        ZqScriptStart s;
        const unsigned args = in.u(2);

        for(unsigned a = 0; a < args && a < 8; ++a)
            s.args.push_back((int32_t)in.u(4));

        const size_t len = (size_t)in.u(2) * 6;

        if(in.bad || len > f->bytes.size() - in.pos)
            return false;

        s.inst.assign(f->bytes.begin() + in.pos, f->bytes.begin() + in.pos + len);
        in.pos += len;
        out.push_back(s);
    }

    return !in.bad;
}

void zq_put_script_starts(Tape &t, bool hero, const std::vector<ZqScriptStart> &now)
{
    TapeField *f = t.find(hero ? "hero_scripts" : "global_scripts");

    if(!f)
        return;

    std::vector<byte> o;
    put(o, (unsigned)now.size(), 2);

    for(size_t q = 0; q < now.size(); ++q)
    {
        put(o, (unsigned)now[q].args.size(), 2);

        for(size_t a = 0; a < now[q].args.size(); ++a)
            put(o, (unsigned)now[q].args[a], 4);

        put(o, (unsigned)(now[q].inst.size() / 6), 2);
        o.insert(o.end(), now[q].inst.begin(), now[q].inst.end());
    }

    set_bytes(*f, o);
}

// ---- the tabs -------------------------------------------------------------------------------------

namespace
{

void tip(const char *text)
{
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");

    if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
    {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

struct BitName
{
    const char *name, *help;
};

// upstream's GEN_EXSTATE_ bits
const BitName g_states[5] =
{
    { "Reload", "When loading from the save select screen" },
    { "Continue", "When using the 'Continue' option" },
    { "Change Screen", "When changing to a new screen" },
    { "Change DMap", "When changing to a new dmap" },
    { "Change Level", "When changing to a new dmap level" }
};

// its GENSCR_EVENT_ numbers
const BitName g_events[17] =
{
    { "Init", "When loading the game" },
    { "Continue", "When using the 'Continue' option" },
    { "FFC Preload", "Just before FFC scripts run 'On Screen Init'" },
    { "Change Screen", "When changing to a new screen" },
    { "Change DMap", "When changing to a new dmap" },
    { "Change Level", "When changing to a new dmap level" },
    { "Hero Hit 1", "When the Hero is hit, before applying ring defense" },
    { "Hero Hit 2", "When the Hero is hit, after applying ring defense" },
    { "Collect Item", "When an item is collected" },
    { "Enemy Drop Item 1", "When an enemy is deciding whether or not to drop an item" },
    { "Enemy Drop Item 2", "When an enemy has dropped an item" },
    { "Enemy Death", "When an enemy is dying" },
    { "Enemy Hit 1", "When an enemy is hit, before applying defenses" },
    { "Enemy Hit 2", "When an enemy is hit, after applying defenses" },
    { "Post Collect Item", "After an item is collected (After the holdup animation completes, if held)" },
    { "Hero Fall", "After the Hero falls in a Pitfall" },
    { "Hero Drown", "After the Hero drowns" }
};

bool bits_field(const char *id, const BitName *names, int count, unsigned &bits)
{
    bool changed = false;
    ImGui::PushID(id);

    for(int q = 0; q < count; ++q)
    {
        bool on = ((bits >> q) & 1) != 0;

        if(ImGui::Checkbox(names[q].name, &on))
        {
            bits = on ? (bits | (1u << q)) : (bits & ~(1u << q));
            changed = true;
        }

        tip(names[q].help);
    }

    ImGui::PopID();
    return changed;
}

bool initd_fields(const char *id, int type, int slot, int32_t *initd)
{
    bool changed = false;

    for(int q = 0; q < 8; ++q)
        if(zq_initd_field(id, type, slot, q, initd[q]))
            changed = true;

    return changed;
}

bool data_field(ZqGenericStart &g)
{
    bool changed = false;
    int size = (int)g.data_size;
    ImGui::SetNextItemWidth(120.0f * zcui::scale());

    if(ImGui::InputInt("Data size", &size))
    {
        g.data_size = size < 0 ? 0 : (unsigned)size > MAX_DATA ? MAX_DATA : (unsigned)size;
        g.data.erase(g.data.lower_bound(g.data_size), g.data.end());
        changed = true;
    }

    tip("The starting size of the script's 'Data' array.");

    if(!g.data_size)
        return changed;

    if(ImGui::BeginChild("data", ImVec2(0, 180.0f * zcui::scale()), ImGuiChildFlags_Borders))
    {
        ImGuiListClipper clip;
        clip.Begin((int)g.data_size);

        while(clip.Step())
            for(int q = clip.DisplayStart; q < clip.DisplayEnd; ++q)
            {
                std::map<unsigned, int32_t>::const_iterator it = g.data.find((unsigned)q);
                int32_t v = it == g.data.end() ? 0 : it->second;
                char l[32];
                snprintf(l, sizeof(l), "Data[%d]", q);

                if(zq_script_number(l, v, -1))
                {
                    if(v)
                        g.data[(unsigned)q] = v;
                    else
                        g.data.erase((unsigned)q);

                    changed = true;
                }
            }
    }

    ImGui::EndChild();
    return changed;
}

} // namespace

void zq_generic_tab(Tape &t, int &picked)
{
    ZqGenericStarts all;

    if(!zq_generic_starts(t, all))
    {
        ImGui::TextDisabled("(the generic scripts' settings can't be read)");
        return;
    }

    // the slots with a script, and those with something set for one that is gone
    std::vector<int> slots;

    for(int q = 1; q < GENERIC_SLOTS; ++q)
        if(zq_slot_info_kept(ZQS_GENERIC, q) || all.count(q))
            slots.push_back(q);

    if(slots.empty())
    {
        ImGui::TextDisabled("(the quest has no generic scripts)");
        return;
    }

    bool have = false;

    for(size_t i = 0; i < slots.size() && !have; ++i)
        have = slots[i] == picked;

    if(!have)
        picked = slots[0];

    const float sc = zcui::scale();

    if(ImGui::BeginChild("list", ImVec2(220 * sc, 0), ImGuiChildFlags_Borders))
        for(size_t i = 0; i < slots.size(); ++i)
        {
            const ZqSlotInfo *s = zq_slot_info_kept(ZQS_GENERIC, slots[i]);
            char l[220];
            snprintf(l, sizeof(l), "%d: %.160s##g%d", slots[i], s ? s->name.c_str() : "(no script)", slots[i]);

            if(ImGui::Selectable(l, slots[i] == picked))
                picked = slots[i];
        }

    ImGui::EndChild();
    ImGui::SameLine();

    if(ImGui::BeginChild("script"))
    {
        ZqGenericStart g = all.count(picked) ? all[picked] : ZqGenericStart();
        bool changed = false;
        ImGui::PushID(picked);

        if(ImGui::Checkbox("Run from Start", &g.run))
            changed = true;

        tip("Script will run when starting a new save");
        ImGui::Spacing();

        if(ImGui::BeginTable("states", 2, ImGuiTableFlags_SizingStretchSame))
        {
            ImGui::TableNextColumn();
            ImGui::TextUnformatted("Exit States");
            tip("Under any of these conditions, the script will STOP running.");
            changed = bits_field("exit", g_states, 5, g.exit) || changed;
            ImGui::TableNextColumn();
            ImGui::TextUnformatted("Reload States");
            tip("Under any of these conditions, if the script is currently running, it will be reset to the start of the script.");
            changed = bits_field("reload", g_states, 5, g.reload) || changed;
            ImGui::EndTable();
        }

        if(ImGui::CollapsingHeader("InitD and variables", ImGuiTreeNodeFlags_DefaultOpen))
        {
            char id[32];
            snprintf(id, sizeof(id), "gen%d", picked);
            changed = initd_fields(id, ZQS_GENERIC, picked, g.initd) || changed;

            if(t.find("gen_inst"))
                changed = zq_inst_vars_field(id, ZQS_GENERIC, picked, g.inst) || changed;
        }

        if(ImGui::CollapsingHeader("Event Listens"))
        {
            ImGui::TextWrapped("If the script calls 'WaitEvent()', these events will trigger it.");

            if(ImGui::BeginTable("events", 2, ImGuiTableFlags_SizingStretchSame))
            {
                unsigned low = g.events & 0x1FF, high = g.events >> 9;
                ImGui::TableNextColumn();
                bool ch = bits_field("ev", g_events, 9, low);
                ImGui::TableNextColumn();
                ch = bits_field("ev2", g_events + 9, 8, high) || ch;

                if(ch)
                {
                    g.events = low | (high << 9);
                    changed = true;
                }

                ImGui::EndTable();
            }
        }

        if(ImGui::CollapsingHeader("Starting data", g.data_size ? ImGuiTreeNodeFlags_DefaultOpen : 0))
            changed = data_field(g) || changed;

        ImGui::PopID();

        if(changed)
        {
            if(g == ZqGenericStart())
                all.erase(picked);
            else
                all[picked] = g;

            zq_put_generic_starts(t, all);
        }
    }

    ImGui::EndChild();
}

void zq_global_tab(Tape &t)
{
    for(int hero = 0; hero < 2; ++hero)
    {
        std::vector<ZqScriptStart> all;

        if(!zq_script_starts(t, hero != 0, all))
            continue;

        ImGui::SeparatorText(hero ? "Hero scripts" : "Global scripts");
        const int type = hero ? ZQS_HERO : ZQS_GLOBAL;
        bool any = false, changed = false;

        for(int q = 1; q < (hero ? HERO_SLOTS : GLOBAL_SLOTS); ++q)     // (upstream's dialog starts at 1 too)
        {
            const ZqSlotInfo *s = zq_slot_info_kept(type, q);

            if(!s)
                continue;

            any = true;
            char l[220], id[32];
            snprintf(l, sizeof(l), "%d: %.160s###%s%d", q, s->name.c_str(), hero ? "hero" : "global", q);
            snprintf(id, sizeof(id), "%s%d", hero ? "hero" : "global", q);

            if(!ImGui::CollapsingHeader(l))
                continue;

            ImGui::PushID(id);
            ImGui::Indent();
            ZqScriptStart x = (size_t)q < all.size() ? all[q] : ZqScriptStart();
            int32_t initd[8] = { 0 };

            for(size_t a = 0; a < x.args.size() && a < 8; ++a)
                initd[a] = x.args[a];

            bool ch = initd_fields(id, type, q, initd);

            if(ch)
                x.args.assign(initd, initd + 8);

            ch = zq_inst_vars_field(id, type, q, x.inst) || ch;

            if(ch)
            {
                if((size_t)q >= all.size())
                {
                    ZqScriptStart none;
                    none.args.assign(8, 0);
                    all.resize(q + 1, none);

                    if(x.args.empty())
                        x.args.assign(8, 0);
                }

                all[q] = x;
                changed = true;
            }

            ImGui::Unindent();
            ImGui::PopID();
        }

        if(!any)
            ImGui::TextDisabled(hero ? "(no Hero scripts)" : "(no global scripts)");

        if(changed)
            zq_put_script_starts(t, hero != 0, all);
    }
}

void zq_level_states_button(Tape &t, int level)
{
    std::map<int, unsigned> all;

    if(!zq_level_states(t, all))
        return;

    unsigned bits = all.count(level) ? all[level] : 0;
    int n = 0;

    for(unsigned b = bits; b; b &= b - 1)
        ++n;

    char l[48];

    if(n)
        snprintf(l, sizeof(l), "%d set", n);
    else
        snprintf(l, sizeof(l), "None");

    ImGui::PushID(level);

    if(ImGui::SmallButton(l))
        ImGui::OpenPopup("states");

    if(ImGui::BeginPopup("states"))
    {
        ImGui::Text("Level %d: the switch states it starts with", level);
        bool changed = false;

        if(ImGui::BeginTable("s", 4))
        {
            for(int q = 0; q < 32; ++q)
            {
                ImGui::TableNextColumn();
                bool on = ((bits >> q) & 1) != 0;
                snprintf(l, sizeof(l), "State %d", q);

                if(ImGui::Checkbox(l, &on))
                {
                    bits = on ? (bits | (1u << q)) : (bits & ~(1u << q));
                    changed = true;
                }
            }

            ImGui::EndTable();
        }

        ImGui::EndPopup();

        if(changed)
        {
            all[level] = bits;
            zq_put_level_states(t, all);
        }
    }

    ImGui::PopID();
}

// ---- test switch (-qst-init-edit-test in.qst out.qst report.txt [edit]) -----------------------------

bool zq255_init_record(std::vector<byte> &rec, int *version);                          // zqw_init.cpp
bool zq255_init_commit(const std::vector<byte> &rec, std::string &why);
bool zq255_misc_record(std::vector<byte> &rec, int *version);                          // zqw_basic.cpp
bool zq255_misc_commit(const std::map<std::string, TapeField> &edits, std::string &why);

namespace
{

bool init_tape(Tape &t, int &v, std::vector<byte> &rec)
{
    if(!zq255_init_record(rec, &v))
        return false;

    TapeParser p(rec.empty() ? NULL : &rec[0], rec.size(), 0, &t);
    return zq_tape_init(p, v) && p.pos == rec.size();
}

void report_same(FILE *out, const Tape &a, const Tape &b)
{
    static const char *const keys[] = { "generic", "gen_doscript", "gen_exitstate", "gen_reloadstate", "gen_eventstate", "gen_initd",
                                        "gen_data", "gen_inst", "lvlswitches", "global_scripts", "hero_scripts" };

    for(size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
    {
        const TapeField *x = a.find(keys[i]), *y = b.find(keys[i]);

        if(x && y)
            fprintf(out, "  %s: %d bytes, written again %s\n", keys[i], (int)x->bytes.size(),
                    x->bytes == y->bytes ? "the same" : "DIFFERENT");
    }
}

void list_menus(FILE *out, const ZqSaveMenus &m, int v)
{
    fprintf(out, "save menus: %d, game over %d, F6 %d\n", (int)m.menus.size(), m.game_over, m.f6);

    for(size_t q = 0; q < m.menus.size(); ++q)
    {
        if(m.menus[q].empty())
            continue;

        Tape t;
        TapeParser p(&m.menus[q][0], m.menus[q].size(), 0, &t);
        const bool ok = zq_tape_save_menu(p, v) && p.pos == m.menus[q].size();
        std::vector<byte> again;
        t.encode(again);
        fprintf(out, "  menu %d (%s, written again %s):", (int)q + 1, ok ? "read" : "NOT READ",
                again == m.menus[q] ? "the same" : "DIFFERENT");

        for(size_t i = 0; i < t.f.size(); ++i)
            if(t.f[i].kind == TK_CSTR)
                fprintf(out, " %s='%s'", t.f[i].key.c_str(), std::string(t.f[i].bytes.begin(), t.f[i].bytes.end()).c_str());
            else if(t.f[i].kind == TK_BLOB)
                fprintf(out, " %s=%db", t.f[i].key.c_str(), (int)t.f[i].bytes.size());
            else if(t.f[i].value)
                fprintf(out, " %s=%d", t.f[i].key.c_str(), (int)t.f[i].value);

        fprintf(out, "\n");
    }
}

void set_text(Tape &t, const char *key, const char *text)
{
    if(TapeField *f = t.find(key))
        f->bytes.assign(text, text + strlen(text));
}

void set_num(Tape &t, const char *key, int64_t v)
{
    if(TapeField *f = t.find(key))
        f->value = v;
}

Tape menu_again(const Tape &t, int v)
{
    Tape o;
    TapeParser p(&t, &o);
    zq_tape_save_menu(p, v);
    return o;
}

} // namespace

// What the quest open has of all this; each container written again (it should come out as it was);
// and with edit, some of everything set. 0: done.
int zq_init_scripts_test(FILE *out, bool edit, std::string &why)
{
    Tape t;
    std::vector<byte> rec;
    int v = 0;

    if(!init_tape(t, v, rec))
        return why = "no init data", 1;

    fprintf(out, "init data %d\n", v);
    ZqGenericStarts g;
    std::map<int, unsigned> levels;
    std::vector<ZqScriptStart> s[2];
    const bool generic = zq_generic_starts(t, g), lev = zq_level_states(t, levels);
    fprintf(out, "generic scripts with something set: %d%s\n", (int)g.size(), generic ? "" : " (NOT READ)");

    for(ZqGenericStarts::const_iterator it = g.begin(); it != g.end(); ++it)
    {
        const ZqGenericStart &x = it->second;
        fprintf(out, "  %d: run %d exit %x reload %x events %x initd %d %d %d %d %d %d %d %d data %u (", it->first, x.run ? 1 : 0, x.exit,
                x.reload, x.events, x.initd[0], x.initd[1], x.initd[2], x.initd[3], x.initd[4], x.initd[5], x.initd[6], x.initd[7], x.data_size);

        for(std::map<unsigned, int32_t>::const_iterator d = x.data.begin(); d != x.data.end(); ++d)
            fprintf(out, " %u=%d", d->first, d->second);

        fprintf(out, " ) variables %d\n", (int)(x.inst.size() / 6));
    }

    if(lev)
    {
        fprintf(out, "levels with switch states: %d:", (int)levels.size());

        for(std::map<int, unsigned>::const_iterator it = levels.begin(); it != levels.end(); ++it)
            fprintf(out, " %d=%x", it->first, it->second);

        fprintf(out, "\n");
    }

    for(int h = 0; h < 2; ++h)
        if(zq_script_starts(t, h != 0, s[h]))
        {
            fprintf(out, "%s scripts: %d:", h ? "Hero" : "global", (int)s[h].size());

            for(size_t q = 0; q < s[h].size(); ++q)
            {
                fprintf(out, " [");

                for(size_t a = 0; a < s[h][q].args.size(); ++a)
                    fprintf(out, "%s%d", a ? " " : "", s[h][q].args[a]);

                fprintf(out, "; %d variables]", (int)(s[h][q].inst.size() / 6));
            }

            fprintf(out, "\n");
        }

    // emptied and filled again
    Tape again = t;
    zq_put_generic_starts(again, ZqGenericStarts());
    zq_put_generic_starts(again, g);
    zq_put_level_states(again, std::map<int, unsigned>());
    zq_put_level_states(again, levels);

    for(int h = 0; h < 2; ++h)
        zq_put_script_starts(again, h != 0, s[h]);

    report_same(out, t, again);

    // the save menus
    std::vector<byte> mrec;
    int mv = 0;
    ZqSaveMenus m;
    Tape mt;
    const TapeField *mf = NULL;

    if(zq255_misc_record(mrec, &mv) && mv >= 17)
    {
        TapeParser p(&mrec[0], mrec.size(), 0, &mt);
        zq_tape_misc(p, mv);
        mf = mt.find("save_menus");
        const bool ok = mf && m.read(mf->bytes, mv);
        fprintf(out, "misc data %d, save menus %s, written again %s\n", mv, ok ? "read" : "NOT READ",
                ok && m.write() == mf->bytes ? "the same" : "DIFFERENT");
        list_menus(out, m, mv);
    }
    else
        fprintf(out, "misc data %d: no save menus\n", mv);

    if(!edit)
        return 0;

    if(generic)
    {
        ZqGenericStart x;
        x.run = true;
        x.exit = 0x11;
        x.reload = 2;
        x.events = 0x10001;
        x.initd[0] = 12345;
        x.initd[7] = -10000;
        x.data_size = 10;
        x.data[3] = 50000;
        g[1] = x;
        x.initd[1] = 70000;
        x.data_size = 0;
        x.data.clear();
        g[300] = x;
        g[2].reload = 0x1F;
        zq_put_generic_starts(t, g);
    }

    if(lev)
    {
        levels[3] = 0x80000001u;
        levels[500] = 2;
        zq_put_level_states(t, levels);
    }

    for(int h = 0; h < 2; ++h)
        if(!s[h].empty())
        {
            ZqScriptStart &x = s[h][s[h].size() > 2 ? 2 : s[h].size() - 1];
            x.args.assign(8, 0);
            x.args[4] = 990000 + h;
            zq_put_script_starts(t, h != 0, s[h]);
        }

    std::vector<byte> now;
    Tape laid;
    TapeParser p(&t, &laid);
    zq_tape_init(p, v);
    laid.encode(now);

    if(!zq255_init_commit(now, why))
        return 2;

    if(mf)
    {
        if(m.menus.size() < 4)
            m.menus.resize(4);

        Tape menu = menu_again(Tape(), mv);
        set_text(menu, "name", "Test menu");
        set_num(menu, "opts", 2);
        set_num(menu, "txts", 1);
        set_num(menu, "flags", 3);
        menu = menu_again(menu, mv);
        set_text(menu, "opt0.text", "GO ON");
        set_num(menu, "opt0.flags", 2);
        set_text(menu, "opt1.text", "SAVE AND QUIT");
        set_num(menu, "opt1.flags", 9);
        set_num(menu, "opt1.sc.script", 1);
        set_num(menu, "opt1.sc.initd2", 30000);
        set_text(menu, "txt0.text", "WHAT NOW?");
        std::vector<byte> bytes;
        menu.encode(bytes);
        m.menus[3] = bytes;
        m.f6 = 4;
        TapeField f = *mf;
        f.bytes = m.write();
        f.width = (int)f.bytes.size();
        std::map<std::string, TapeField> edits;
        edits["save_menus"] = f;

        if(!zq255_misc_commit(edits, why))
            return 3;
    }

    return 0;
}
