// See zq_writers.h.

#include "precompiled.h" //always first
#include <stdint.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "zdefs.h"
#include "zsys.h"
#include "qst.h"
#include "zq_class.h"
#include "zq_writers.h"
#include "zq_q255.h"
#include "zq_tile_refs.h"
#include "zq_zinfo.h"
#include "zqn_255.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

extern zinitdata zinit;
extern bool zq_batch_load;

#ifndef INTERNAL_VERSION
#define INTERNAL_VERSION 0xA721     // zquest.h; what ZQuest's own save mixes into the key
#endif

// ---- the registry ---------------------------------------------------------------------

namespace
{

struct Entry
{
    dword id;
    ZqPartWriter writer;
    const char *name;
    int priority;
};

std::vector<Entry> &registry()
{
    static std::vector<Entry> r;    // built on first use, whatever order files start in
    return r;
}

// Discards what is written: to ask a writer whether it takes a part without keeping it.
int dc_fclose(void *) { return 0; }
int dc_getc(void *) { return EOF; }
int dc_ungetc(int, void *) { return EOF; }
#pragma push_macro("long")  // packfile callbacks use the system's long (zcport/lp64.h)
#undef long
long dc_fread(void *, long, void *) { return 0; }
#pragma pop_macro("long")
int dc_putc(int c, void *) { return c & 0xFF; }
#pragma push_macro("long")  // packfile callbacks use the system's long (zcport/lp64.h)
#undef long
long dc_fwrite(const void *, long n, void *) { return n; }
#pragma pop_macro("long")
int dc_fseek(void *, int) { return -1; }
int dc_feof(void *) { return 1; }
int dc_ferror(void *) { return 0; }
const PACKFILE_VTABLE g_discard_vtable = { dc_fclose, dc_getc, dc_ungetc, dc_fread, dc_putc, dc_fwrite, dc_fseek, dc_feof, dc_ferror };

// Appends what is written to a std::vector<byte> (the user pointer).
int vc_putc(int c, void *user)
{
    ((std::vector<byte> *)user)->push_back((byte)c);
    return c & 0xFF;
}
#pragma push_macro("long")  // packfile callbacks use the system's long (zcport/lp64.h)
#undef long
long vc_fwrite(const void *p, long n, void *user)
{
    const byte *b = (const byte *)p;
    ((std::vector<byte> *)user)->insert(((std::vector<byte> *)user)->end(), b, b + n);
    return n;
}
#pragma pop_macro("long")
const PACKFILE_VTABLE g_vector_vtable = { dc_fclose, dc_getc, dc_ungetc, dc_fread, vc_putc, vc_fwrite, dc_fseek, dc_feof, dc_ferror };

} // namespace

namespace { std::vector<dword> &every_save_ids(); }
bool zqw_force_serialize = false;
bool zqw_lenient = false;
std::string zqw_last_error;

namespace
{
std::vector<void (*)()> &load_hooks()
{
    static std::vector<void (*)()> h;
    return h;
}
}

ZqLoadHookRegistration::ZqLoadHookRegistration(void (*fn)())
{
    load_hooks().push_back(fn);
}

void zq_writers_note_loaded()
{
    for(size_t i = 0; i < load_hooks().size(); ++i)
        load_hooks()[i]();
}

namespace
{
std::vector<std::pair<dword, void (*)(uint64_t *)> > &store_hashers()
{
    static std::vector<std::pair<dword, void (*)(uint64_t *)> > h;
    return h;
}
}

ZqStoreHashRegistration::ZqStoreHashRegistration(dword id, void (*fn)(uint64_t *h))
{
    store_hashers().push_back(std::make_pair(id, fn));
}

void zq_hash_store(dword id, uint64_t *h)
{
    for(size_t i = 0; i < store_hashers().size(); ++i)
        if(store_hashers()[i].first == id)
            store_hashers()[i].second(h);
}

void zq_hash_add(uint64_t *h, const void *data, size_t n)
{
    const unsigned char *b = (const unsigned char *)data;

    for(size_t i = 0; i < n; ++i)
    {
        *h ^= b[i];
        *h *= 1099511628211ULL;
    }
}

ZqEverySave::ZqEverySave(dword id)
{
    every_save_ids().push_back(id);
}

ZqWriterRegistration::ZqWriterRegistration(dword id, ZqPartWriter writer, const char *name, int priority)
{
    Entry e;
    e.id = id;
    e.writer = writer;
    e.name = name;
    e.priority = priority;
    std::vector<Entry> &r = registry();
    size_t at = 0;

    while(at < r.size() && r[at].priority >= priority)  // kept in priority order, ties by arrival
        ++at;

    r.insert(r.begin() + at, e);
}

// A section standing in for the open quest's own while a converter runs (zq_newer_convert_section):
// its id, and the section as a file holds it after the id (version, cversion, size, data).
static dword g_stand_in_id = 0;
static const std::vector<byte> *g_stand_in = NULL;

bool zq_part_versions(const ZqQuestPart &p, word *version, word *cversion)
{
    byte b[4];

    if(g_stand_in && p.id == g_stand_in_id && g_stand_in->size() >= 4)
        memcpy(b, &(*g_stand_in)[0], 4);
    else if(zq_part_is_raw(p.id) || !zq_part_read(p, 0, b, 4))
    {
        *version = *cversion = 0;
        return false;
    }

    *version = (word)(b[0] | (b[1] << 8));
    *cversion = (word)(b[2] | (b[3] << 8));
    return true;
}

namespace
{

ZqPartContext context_for(const ZqQuestPart &p)
{
    ZqPartContext ctx;
    ctx.part = &p;
    ctx.zelda_version = zq_quest_file.zelda_version;
    ctx.build = zq_quest_file.build;
    zq_part_versions(p, &ctx.version, &ctx.cversion);
    return ctx;
}

// During one save (zq_save_own_format_ex) each part's writers run once, into memory, and the
// save's later asks (the blocker check, needs_writing, the write itself) reuse that run: they
// used to run the writers up to four times per changed part. A writer may read other parts, so
// the runs are forgotten whenever the save replaces a part in the kept copy. A part's output
// past 16 MB isn't kept (the 32-bit build's memory): its write runs the writer again.
struct CachedRun
{
    const Entry *e;             // the writer that took the part (NULL: none)
    int rc;
    bool kept;                  // bytes holds the whole output
    std::vector<byte> bytes;
    std::string err;            // zqw_last_error after the run
};

bool g_run_cache_on = false;
std::map<const ZqQuestPart *, CachedRun> g_run_cache;
const size_t RUN_CACHE_LIMIT = 16u << 20;

const CachedRun *run_cached(const ZqQuestPart &p)
{
    std::map<const ZqQuestPart *, CachedRun>::iterator it = g_run_cache.find(&p);

    if(it != g_run_cache.end())
        return &it->second;

    CachedRun c;
    c.e = NULL;
    c.rc = ZQW_UNSUPPORTED;
    c.kept = false;
    ZqPartContext ctx = context_for(p);
    std::vector<Entry> &r = registry();
    const std::string before = zqw_last_error;

    for(size_t i = 0; i < r.size(); ++i)
    {
        if(r[i].id != p.id)
            continue;

        std::vector<byte> bytes;
        PACKFILE *f = zq_open_vector_sink(&bytes);

        if(!f)
            return NULL;

        zqw_last_error.clear();
        int rc = r[i].writer(f, ctx);
        pack_fclose(f);

        if(rc != ZQW_UNSUPPORTED)
        {
            c.e = &r[i];
            c.rc = rc;
            c.err = zqw_last_error;
            c.kept = bytes.size() <= RUN_CACHE_LIMIT;

            if(c.kept)
                c.bytes.swap(bytes);

            break;
        }
    }

    zqw_last_error = before;
    return &(g_run_cache[&p] = c);
}

// The writer that takes this part, or NULL. Asks each registered one in turn with a file
// that throws the bytes away; fake_pack_writing passes are the writers' own business.
const Entry *writer_for(const ZqQuestPart &p)
{
    if(g_run_cache_on)
    {
        const CachedRun *c = run_cached(p);

        if(c)
            return c->e;
    }

    ZqPartContext ctx = context_for(p);
    std::vector<Entry> &r = registry();

    for(size_t i = 0; i < r.size(); ++i)
    {
        if(r[i].id != p.id)
            continue;

        PACKFILE *f = zq_open_sink(&g_discard_vtable, NULL);

        if(!f)
            return NULL;

        int rc = r[i].writer(f, ctx);
        pack_fclose(f);

        if(rc != ZQW_UNSUPPORTED)
            return &r[i];
    }

    return NULL;
}

} // namespace

int zq_write_part(PACKFILE *f, const ZqQuestPart &p)
{
    if(g_run_cache_on)      // (inside a save: the part's writer already ran)
    {
        const CachedRun *c = run_cached(p);

        if(c && (c->kept || !c->e))
        {
            if(!c->e)
                return ZQW_UNSUPPORTED;

            if(!c->bytes.empty() && pack_fwrite(&c->bytes[0], (long)c->bytes.size(), f) != (long)c->bytes.size())
                return 3;   // (a write failure, as the writers' ZQW_WRITE_FAILED)

            zqw_last_error = c->err;
            return c->rc;
        }
    }

    ZqPartContext ctx = context_for(p);
    std::vector<Entry> &r = registry();

    for(size_t i = 0; i < r.size(); ++i)
    {
        if(r[i].id != p.id)
            continue;

        int rc = r[i].writer(f, ctx);

        if(rc != ZQW_UNSUPPORTED)
            return rc;
    }

    return ZQW_UNSUPPORTED;
}

std::string zq_part_name(const ZqQuestPart &p)
{
    if(p.id == ID_HEADER)
        return "the header";
    if(p.id == 0)
        return "the quest data (pre-1.93 format)";
    if(p.id == ZQ_PART_TAIL)
        return "the end of the file";

    char tag[5] = "????";

    for(int k = 0; k < 4; ++k)
    {
        char c = (char)(p.id >> (24 - 8 * k));
        tag[k] = (c >= 0x20 && c < 0x7F) ? c : '?';
    }

    word v, cv;
    zq_part_versions(p, &v, &cv);
    char buf[48];
    sprintf(buf, "%s v%d", tag, v);
    return buf;
}

// ---- ZQuest's own 2.53 writers, for parts at 2.53's own section version ---------------

namespace
{

struct Own253
{
    dword id;
    word version, cversion;
};

// 2.53's section versions (V_* and CV_* in zdefs.h)
const Own253 g_own253[] =
{
    { ID_RULES, V_RULES, CV_RULES }, { ID_STRINGS, V_STRINGS, CV_STRINGS }, { ID_MISC, V_MISC, CV_MISC },
    { ID_TILES, V_TILES, CV_TILES }, { ID_COMBOS, V_COMBOS, CV_COMBOS }, { ID_CSETS, V_CSETS, CV_CSETS },
    { ID_MAPS, V_MAPS, CV_MAPS }, { ID_DMAPS, V_DMAPS, CV_DMAPS }, { ID_DOORS, V_DOORS, CV_DOORS },
    { ID_ITEMS, V_ITEMS, CV_ITEMS }, { ID_WEAPONS, V_WEAPONS, CV_WEAPONS }, { ID_COLORS, V_COLORS, CV_COLORS },
    { ID_ICONS, V_ICONS, CV_ICONS }, { ID_INITDATA, V_INITDATA, CV_INITDATA }, { ID_GUYS, V_GUYS, CV_GUYS },
    { ID_MIDIS, V_MIDIS, CV_MIDIS }, { ID_CHEATS, V_CHEATS, CV_CHEATS }, { ID_COMBOALIASES, V_COMBOALIASES, CV_COMBOALIASES },
    { ID_LINKSPRITES, V_LINKSPRITES, CV_LINKSPRITES }, { ID_SUBSCREEN, V_SUBSCREEN, CV_SUBSCREEN },
    { ID_ITEMDROPSETS, V_ITEMDROPSETS, CV_ITEMDROPSETS }, { ID_FFSCRIPT, V_FFSCRIPT, CV_FFSCRIPT },
    { ID_SFX, V_SFX, CV_SFX }, { ID_FAVORITES, V_FAVORITES, CV_FAVORITES }
};

int write_own253(PACKFILE *f, const ZqPartContext &ctx)
{
    // Only where the quest's header is 2.53.0/2.53.1 (builds 31-33), or a 2.55 quest whose part
    // is at 2.53's version (2.55 reads those with 2.53's own readers). The same section version
    // in an older quest is read differently, keyed on the header: in a 2.10 quest the 2.53 tile
    // writer's section broke the sections after it on the round trip.
    bool is253 = ctx.zelda_version == 0x250 && ctx.build >= 31 && ctx.build <= 33;

    if(!is253 && ctx.zelda_version != 0x255)
        return ZQW_UNSUPPORTED;

    for(size_t i = 0; i < sizeof(g_own253) / sizeof(g_own253[0]); ++i)
    {
        const Own253 &o = g_own253[i];

        if(o.id != ctx.part->id)
            continue;

        if(ctx.version != o.version || ctx.cversion != o.cversion)
            return ZQW_UNSUPPORTED;

        return zq_write_253_section(f, o.id) ? ZQW_OK : ZQW_UNSUPPORTED;
    }

    return ZQW_UNSUPPORTED;
}

struct RegisterOwn253
{
    RegisterOwn253()
    {
        for(size_t i = 0; i < sizeof(g_own253) / sizeof(g_own253[0]); ++i)
            ZqWriterRegistration(g_own253[i].id, write_own253, "ZQuest's 2.53 writer, at 2.53's own version", 0);
    }
} g_register_own253;

} // namespace

// ---- saving -------------------------------------------------------------------------------

namespace
{

// Puts 'from' in place of 'to'. The old file is set aside first and comes back if the
// rename fails, so 'to' is never left missing.
bool replace_file(const char *from, const char *to)
{
    std::string bak = std::string(to) + ".zqsave.bak";
    remove(bak.c_str());
    FILE *t = fopen(to, "rb");
    bool had = t != NULL;

    if(t)
        fclose(t);

    if(had && rename(to, bak.c_str()) != 0)
        return false;

    if(rename(from, to) != 0)
    {
        if(had)
            rename(bak.c_str(), to);
        return false;
    }

    if(had)
        remove(bak.c_str());

    return true;
}

// The editor names' file beside a quest saved as quest_file (zq_zinfo.h): the bytes as they are,
// unpacked, as upstream's save writes it (pack_fopen_password(..., F_WRITE, "")). It goes to a
// temporary file first, which then replaces it.
bool write_zinfo_side(const char *quest_file, const std::vector<byte> &bytes, std::string &why)
{
    const std::string path = zq_zinfo_path(quest_file), tmp = path + ".zqsave.tmp";
    FILE *f = fopen(tmp.c_str(), "wb");
    bool ok = f != NULL && (bytes.empty() || fwrite(&bytes[0], 1, bytes.size(), f) == bytes.size());

    if(f && fclose(f) != 0)
        ok = false;

    if(ok && !replace_file(tmp.c_str(), path.c_str()))
        ok = false;

    remove(tmp.c_str());

    if(!ok)
        why = "The quest's editor names couldn't be written to " + path + ".";

    return ok;
}

bool copy_part(PACKFILE *f, const ZqQuestPart &p)
{
    if(!zq_part_is_raw(p.id) && pack_mputl((long)p.id, f) == EOF)
        return false;

    std::vector<byte> chunk(1 << 20);

    for(int64_t at = 0; at < p.length; at += (int64_t)chunk.size())
    {
        size_t n = (size_t)(p.length - at < (int64_t)chunk.size() ? p.length - at : (int64_t)chunk.size());

        if(!zq_part_read(p, at, &chunk[0], n) || pack_fwrite(&chunk[0], (long)n, f) != (long)n)
            return false;
    }

    return true;
}

} // namespace

namespace
{

// A pre-1.93 quest's header holds what its body is read with (rules, counts, flags), so when
// either changed both are written.
bool flat_pair_changed()
{
    if(zq_quest_file.zelda_version >= 0x193)
        return false;

    for(size_t i = 0; i < zq_quest_file.parts.size(); ++i)
    {
        const ZqQuestPart &p = zq_quest_file.parts[i];

        if((p.id == ID_HEADER || p.id == 0) && zq_part_changed(p))
            return true;
    }

    return false;
}

std::vector<dword> &every_save_ids()
{
    static std::vector<dword> ids;
    return ids;
}

bool every_save(dword id)
{
    for(size_t i = 0; i < every_save_ids().size(); ++i)
        if(every_save_ids()[i] == id)
            return true;

    return false;
}

bool needs_writing(const ZqQuestPart &p, bool flat_changed)
{
    if(zq_part_changed(p) || (flat_changed && (p.id == ID_HEADER || p.id == 0)))
        return true;

    // Every save, but only where the section's own writer takes the part: ZQuest's 2.53
    // fallback would just rewrite an unchanged section its own way.
    if(!every_save(p.id))
        return false;

    const Entry *e = writer_for(p);
    return e != NULL && e->priority > 0;
}

} // namespace

PACKFILE *zq_open_vector_sink(std::vector<byte> *out)
{
    return zq_open_sink(&g_vector_vtable, out);
}

bool zq_own_part_bytes(const ZqQuestPart &p, std::vector<byte> &out)
{
    out.clear();
    zq_note_midis();

    if(g_stand_in && p.id == g_stand_in_id)
    {
        out = *g_stand_in;
        return true;
    }

    if(!needs_writing(p, flat_pair_changed()))
    {
        if(p.length <= 0)
            return true;

        out.resize((size_t)p.length);
        return zq_part_read(p, 0, &out[0], out.size());
    }

    PACKFILE *f = zq_open_vector_sink(&out);

    if(!f)
        return false;

    int rc = zq_write_part(f, p);
    pack_fclose(f);
    size_t skip = zq_part_is_raw(p.id) ? 0 : 4;

    if(rc != ZQW_OK || out.size() < skip)
    {
        out.clear();
        return false;
    }

    out.erase(out.begin(), out.begin() + skip);
    return true;
}

void zq_own_format_blockers(std::vector<std::string> &names)
{
    names.clear();
    zq_absent_changed(names);       // changed data the version's file has no section for
    bool flat_changed = flat_pair_changed();

    for(size_t i = 0; i < zq_quest_file.parts.size(); ++i)
    {
        const ZqQuestPart &p = zq_quest_file.parts[i];

        if(!needs_writing(p, flat_changed))
            continue;

        if(!writer_for(p))
        {
            names.push_back(zq_part_name(p));
            continue;
        }

        // the writer takes this version: does it take this data? (a dry run, thrown away)
        PACKFILE *f = zq_open_sink(&g_discard_vtable, NULL);

        if(!f)
            continue;

        zqw_last_error.clear();
        int rc = zq_write_part(f, p);
        pack_fclose(f);

        if(rc != ZQW_OK)
            names.push_back(zq_part_name(p) + (zqw_last_error.empty() ? std::string("") : " (" + zqw_last_error + ")"));
    }
}

int zq_save_own_format(const char *filename, bool encode, std::string &why)
{
    return zq_save_own_format_ex(filename, encode, false, why);
}

namespace
{
int g_pack_override = -1;       // zq_save_own_format_packed: -1 as the quest's file, 0 or 1
}

int zq_save_own_format_packed(const char *filename, bool pack, std::string &why)
{
    g_pack_override = pack ? 1 : 0;
    int r = zq_save_own_format_ex(filename, false, false, why);
    g_pack_override = -1;
    return r;
}

// File > New for a version that wrote every section as the open quest's file has it (2.53.0 for
// ZQuest's 2.53.1 new quest): the header and the kept copy of the file say that version made it,
// so it saves as that version from now on. False (nothing changed) when there's no header to mark.
extern zquestheader header;

bool zq_new_quest_stamp(word zelda_version, byte build)
{
    const size_t at_version = 43, at_build = 45;    // in the header part: id string, section, version, size, then these
    ZqQuestPart *hp = NULL;

    for(size_t i = 0; i < zq_quest_file.parts.size() && !hp; ++i)
        if(zq_quest_file.parts[i].id == ID_HEADER)
            hp = &zq_quest_file.parts[i];

    if(!hp || hp->length < (int64_t)at_build + 1 || zq_quest_file.inexact)
        return false;

    std::vector<byte> b((size_t)hp->length);

    if(!zq_part_read(*hp, 0, &b[0], b.size()))
        return false;

    b[at_version] = (byte)(zelda_version & 0xFF);
    b[at_version + 1] = (byte)(zelda_version >> 8);
    b[at_build] = build;
    const word old_version = header.zelda_version;
    const byte old_build = header.build;
    header.zelda_version = zelda_version;
    header.build = build;

    if(!zq_part_rebase(ID_HEADER, b))
    {
        header.zelda_version = old_version;
        header.build = old_build;
        return false;
    }

    zq_quest_file.zelda_version = zelda_version;
    zq_quest_file.build = build;
    zq_sections_note_loaded();      // as if the file had been opened so
    return true;
}

bool zq_changed_since_save()
{
    std::vector<std::string> absent;
    zq_absent_changed(absent);

    if(!absent.empty())
        return true;

    for(size_t i = 0; i < zq_quest_file.parts.size(); ++i)
        if(zq_part_changed(zq_quest_file.parts[i]))
            return true;

    return false;
}

int zq_save_own_format_ex(const char *filename, bool encode, bool all_parts, std::string &why)
{
    zq_note_midis();

    if(zq_quest_file.parts.empty())
    {
        why = "ZQuest has no copy of this quest's file to start from.";
        return 1;
    }

    if(zq_quest_file.inexact)
    {
        why = "Parts of this quest's file were damaged when it was opened.";
        return 1;
    }

    // A 2.53 or older file holds 252 pages of tiles and most tile numbers in 16 bits, so a tile
    // past 65,519 can't go into it (zq_tile_refs.h). The tile editor keeps these quests within
    // that; this catches anything that got past it, rather than let a writer cut it short. It goes
    // first: no other version of these files holds such a tile either, so none is offered.
    if(!zq255_quest_is_newer() && !zq_tiles_fit_253(why))
    {
        why += ". This version's file holds tiles up to 65,519.";
        return 8;
    }

    // A save stores the map and screen the editor shows, as 2.53's save does (its init data
    // writer sets them), so the quest opens there next time. A batch run has no editor view and
    // keeps the quest's own, as opening the quest and saving it straight away would.
    if(!zq_batch_load)
    {
        zinit.last_map = (byte)Map.getCurrMap();
        zinit.last_screen = (byte)Map.getCurrScr();
    }

    // From here every writer run is kept for this save's later asks (run_cached).
    struct RunCacheScope
    {
        RunCacheScope() { g_run_cache.clear(); g_run_cache_on = !getenv("ZQ_NO_RUN_CACHE"); }     // (test switch: off)
        ~RunCacheScope() { g_run_cache_on = false; g_run_cache.clear(); }
    } run_cache_scope;

    std::vector<std::string> blockers;

    if(!all_parts)
        zq_own_format_blockers(blockers);

    if(!blockers.empty())
    {
        why = "These changed parts can't be written in this version yet: ";

        for(size_t i = 0; i < blockers.size(); ++i)
            why += (i ? ", " : "") + blockers[i];

        return 2;
    }

    // Everything goes to a temporary file beside the target first, which replaces the target
    // only once the whole save has worked: a save that fails part way leaves the quest's file
    // as it was. Encoded quests are first written decoded (tmpname), then encoded into it.
    bool encoded = encode && zq_quest_file.enc_method >= 0;
    char tmpname[64];
    std::string out_tmp = std::string(filename) + ".zqsave.tmp";
    const char *target = out_tmp.c_str();
    remove(out_tmp.c_str());

    if(encoded)
    {
        temp_name(tmpname);
        target = tmpname;
    }

    // (zq_save_own_format_packed: no password, as upstream stores its files)
    const bool packed = g_pack_override >= 0 ? g_pack_override == 1 : zq_quest_file.compressed;
    PACKFILE *f = pack_fopen_password(target, packed ? F_WRITE_PACKED : F_WRITE,
                                      (zq_quest_file.enc_method >= 0 && g_pack_override < 0) ? datapwd : "");

    if(!f)
    {
        why = "The file couldn't be written.";
        return 3;
    }

    int ret = 0;

    bool flat_changed = !all_parts && flat_pair_changed();

    for(size_t i = 0; i < zq_quest_file.parts.size() && !ret; ++i)
    {
        ZqQuestPart &p = zq_quest_file.parts[i];
        int rc = 0;

        // A changed part is written into the kept copy first, so the copy matches the file
        // from now on, then goes out like any other part.
        bool rewrite = all_parts ? writer_for(p) != NULL : needs_writing(p, flat_changed);
        zqw_last_error.clear();

        if(rewrite && !zq_part_replace(p, zq_write_part, &rc))
        {
            why = "Writing " + zq_part_name(p) + " failed" + (zqw_last_error.empty() ? std::string(".") : ": " + zqw_last_error + ".");
            ret = 5;
        }
        else if(!copy_part(f, p))
        {
            why = "Writing " + zq_part_name(p) + " failed.";
            ret = 4;
        }

        if(rewrite)
            g_run_cache.clear();    // a writer may read the part just replaced
    }

    pack_fclose(f);

    if(!ret && encoded)
    {
        int e = encode_file_007(tmpname, out_tmp.c_str(), ((INTERNAL_VERSION + rand()) & 0xffff) + 0x413F0000, ENC_STR, zq_quest_file.enc_method);

        if(e)
        {
            why = "Encoding the file failed.";
            ret = 6;
        }
    }

    if(encoded)
        delete_file(tmpname);

    // A quest that keeps its editor names beside it (zq_zinfo.h): the file it was opened with
    // goes beside the saved quest as it was, like any part nobody changed. One that had none
    // still has none (its own version's loader gives it no names, as before).
    std::vector<byte> side;

    if(!ret && zq_zinfo_side(&side, NULL) && !write_zinfo_side(filename, side, why))
        ret = 7;

    if(!ret && !replace_file(out_tmp.c_str(), filename))
    {
        why = "The saved file couldn't replace the old one.";
        ret = 7;
    }

    remove(out_tmp.c_str());

    // Only a save that worked is the starting point for the next one. After a failed save the
    // parts the user changed must still count as changed, or the next save would copy their
    // old bytes over the edits.
    if(!ret)
        zq_sections_note_loaded();

    return ret;
}

// ---- the rewrite check ----------------------------------------------------------------

namespace
{

// A write-only file comparing what is written with a part's original bytes (id first).
struct CompareSink
{
    const ZqQuestPart *part;
    int64_t pos;              // bytes written so far
    int64_t diff;             // first difference, -1 for none yet
    std::vector<byte> buf;      // the original bytes from buf_at
    int64_t buf_at;
};

int expected_byte(CompareSink *s, int64_t at)
{
    int64_t idlen = zq_part_is_raw(s->part->id) ? 0 : 4;

    if(at < idlen)
        return (int)((s->part->id >> (24 - 8 * at)) & 0xFF);

    int64_t off = at - idlen;

    if(off >= s->part->length)
        return -1;

    if(off < s->buf_at || off >= s->buf_at + (int64_t)s->buf.size())
    {
        size_t n = (size_t)(s->part->length - off < 65536 ? s->part->length - off : 65536);
        s->buf.resize(n);

        if(!zq_part_read(*s->part, off, &s->buf[0], n))
            return -1;

        s->buf_at = off;
    }

    return s->buf[(size_t)(off - s->buf_at)];
}

void cs_add(CompareSink *s, byte b)
{
    if(s->diff < 0 && expected_byte(s, s->pos) != b)
        s->diff = s->pos;

    ++s->pos;
}

int cs_fclose(void *) { return 0; }
int cs_getc(void *) { return EOF; }
int cs_ungetc(int, void *) { return EOF; }
#pragma push_macro("long")  // packfile callbacks use the system's long (zcport/lp64.h)
#undef long
long cs_fread(void *, long, void *) { return 0; }
#pragma pop_macro("long")
int cs_feof(void *) { return 1; }
int cs_ferror(void *) { return 0; }
int cs_fseek(void *, int) { return -1; }

int cs_putc(int c, void *user)
{
    cs_add((CompareSink *)user, (byte)c);
    return c & 0xFF;
}

#pragma push_macro("long")  // packfile callbacks use the system's long (zcport/lp64.h)
#undef long
long cs_fwrite(const void *p, long n, void *user)
{
    const byte *b = (const byte *)p;

    for(long i = 0; i < n; ++i)
        cs_add((CompareSink *)user, b[i]);

    return n;
}
#pragma pop_macro("long")

const PACKFILE_VTABLE g_compare_vtable = { cs_fclose, cs_getc, cs_ungetc, cs_fread, cs_putc, cs_fwrite, cs_fseek, cs_feof, cs_ferror };

} // namespace

int zq_rewrite_check(const char *filename, const char *report)
{
    FILE *out = fopen(report, "w");

    if(!out)
        return 1;

    int written = 0, identical = 0, unsupported = 0;
    fprintf(out, "quest version 0x%x build %d, encoding %d%s\n", zq_quest_file.zelda_version, zq_quest_file.build,
            zq_quest_file.enc_method, zq_quest_file.compressed ? ", compressed" : "");

    for(size_t i = 0; i < zq_quest_file.parts.size(); ++i)
    {
        const ZqQuestPart &p = zq_quest_file.parts[i];
        const Entry *e = writer_for(p);

        if(!e)
        {
            ++unsupported;
            fprintf(out, "NO WRITER  %s\n", zq_part_name(p).c_str());
            continue;
        }

        CompareSink sink;
        sink.part = &p;
        sink.pos = 0;
        sink.diff = -1;
        sink.buf_at = 0;
        PACKFILE *f = zq_open_sink(&g_compare_vtable, &sink);
        int rc = f ? zq_write_part(f, p) : 1;

        if(f)
            pack_fclose(f);

        int64_t expect = (zq_part_is_raw(p.id) ? 0 : 4) + p.length;
        bool same = rc == ZQW_OK && sink.diff < 0 && sink.pos == expect;
        ++written;

        if(same)
        {
            ++identical;
            fprintf(out, "IDENTICAL  %s  (%s)\n", zq_part_name(p).c_str(), e->name);
        }
        else
            fprintf(out, "DIFFERENT  %s  (%s): wrote %lld of %lld bytes, first difference at %lld, result %d\n",
                    zq_part_name(p).c_str(), e->name, sink.pos, expect, sink.diff, rc);
    }

    fprintf(out, "parts %d, written %d, identical %d, no writer %d\n", (int)zq_quest_file.parts.size(), written, identical, unsupported);
    fclose(out);
    return written == identical ? 0 : 1;
}

// ---- the round-trip check -------------------------------------------------------------

int load_quest(const char *filename, bool compressed, bool encrypted);   // zq_class.cpp

int zq_roundtrip_check(const char *filename, const char *report)
{
    FILE *out = fopen(report, "w");

    if(!out)
        return 1;

    // what each part holds now, and which parts the writers will encode
    std::vector<dword> ids;
    std::vector<uint64_t> before;
    std::vector<int> state;     // 0 compared, 1 its fingerprint failed, 2 nothing to compare
    std::vector<std::string> written;

    for(size_t i = 0; i < zq_quest_file.parts.size(); ++i)
    {
        const ZqQuestPart &p = zq_quest_file.parts[i];
        ids.push_back(p.id);
        before.push_back(p.fingerprint);
        state.push_back(!p.has_fingerprint ? 2 : (p.fingerprint_failed ? 1 : 0));

        if(writer_for(p))
            written.push_back(zq_part_name(p));
    }

    char tmpname[64];
    temp_name(tmpname);
    std::string rt = std::string("rt_") + tmpname;
    std::string why;
    zqw_force_serialize = true;
    int r = zq_save_own_format_ex(rt.c_str(), true, true, why);
    zqw_force_serialize = false;
    fprintf(out, "quest version 0x%x build %d: saved with %d parts encoded by writers: %s\n", zq_quest_file.zelda_version,
            zq_quest_file.build, (int)written.size(), r ? why.c_str() : "ok");

    for(size_t i = 0; i < written.size(); ++i)
        fprintf(out, "  encoded %s\n", written[i].c_str());

    int same = 0, different = 0;

    if(r == 0)
    {
        int lr = load_quest(rt.c_str(), true, true);

        if(lr != 0)
        {
            fprintf(out, "RELOAD FAILED: %d\n", lr);
            different = 1;
        }
        else
        {
            for(size_t i = 0; i < ids.size(); ++i)
            {
                const ZqQuestPart *now = NULL;

                for(size_t k = 0; k < zq_quest_file.parts.size() && !now; ++k)
                    if(zq_quest_file.parts[k].id == ids[i])
                        now = &zq_quest_file.parts[k];

                if(state[i] == 2)
                    continue;

                ZqQuestPart probe;
                probe.id = ids[i];
                bool ok = now && state[i] == 0 && now->has_fingerprint && !now->fingerprint_failed && now->fingerprint == before[i];

                if(ok)
                    ++same;
                else
                    ++different;

                fprintf(out, "%s  %s%s\n", ok ? "SAME     " : "DIFFERENT", now ? zq_part_name(*now).c_str() : zq_part_name(probe).c_str(),
                        state[i] == 1 ? " (its fingerprint failed at the first load)" : (now ? "" : " (missing after the reload)"));
            }
        }
    }
    else
        different = 1;

    fprintf(out, "same %d, different %d\n", same, different);
    fclose(out);
    delete_file(rt.c_str());
    remove(zq_zinfo_path(rt.c_str()).c_str());      // the editor names' file the save wrote beside it, if any
    return different ? 1 : 0;
}

// ---- saving as a newer version than the quest was made in ---------------------------------

namespace
{

struct NewerEntry
{
    dword id;
    ZqNewerWriter writer;
    const char *name;
};

std::vector<NewerEntry> &newer_registry()
{
    static std::vector<NewerEntry> r;   // built on first use, whatever order files start in
    return r;
}

dword tag_id(char a, char b, char c, char d)
{
    return ((dword)(byte)a << 24) | ((dword)(byte)b << 16) | ((dword)(byte)c << 8) | (dword)(byte)d;
}

// The sections of a newer file, in the order upstream writes them (zq_class.cpp,
// _save_unencoded_quest_int, the same in 2.55.17 and 3.0): header, editor names (ZINF), rules,
// strings, door sets, DMaps, misc, misc colours, icons, items, weapons, maps, combos, aliases,
// palettes, tiles, tunes, cheats, init data, enemies, Link's sprites, subscreens, scripts,
// sounds, drop sets, favorites, and in 3.0 only, music objects (AMUS).
std::vector<dword> newer_order(int target)
{
    std::vector<dword> o;
    o.push_back(ID_HEADER);
    o.push_back(tag_id('Z', 'I', 'N', 'F'));
    o.push_back(ID_RULES); o.push_back(ID_STRINGS); o.push_back(ID_DOORS); o.push_back(ID_DMAPS);
    o.push_back(ID_MISC); o.push_back(ID_COLORS); o.push_back(ID_ICONS); o.push_back(ID_ITEMS);
    o.push_back(ID_WEAPONS); o.push_back(ID_MAPS); o.push_back(ID_COMBOS); o.push_back(ID_COMBOALIASES);
    o.push_back(ID_CSETS); o.push_back(ID_TILES); o.push_back(ID_MIDIS); o.push_back(ID_CHEATS);
    o.push_back(ID_INITDATA); o.push_back(ID_GUYS); o.push_back(ID_LINKSPRITES); o.push_back(ID_SUBSCREEN);
    o.push_back(ID_FFSCRIPT); o.push_back(ID_SFX); o.push_back(ID_ITEMDROPSETS); o.push_back(ID_FAVORITES);

    if(target == ZQ_NEWER_30)
        o.push_back(tag_id('A', 'M', 'U', 'S'));

    return o;
}

std::string id_name(dword id)
{
    if(id == ID_HEADER)
        return "the header";

    char t[5];

    for(int k = 0; k < 4; ++k)
    {
        char c = (char)(id >> (24 - 8 * k));
        t[k] = (c >= 0x20 && c < 0x7F) ? c : '?';
    }

    t[4] = 0;
    std::string s = t;

    while(!s.empty() && s[s.size() - 1] == ' ')
        s.erase(s.size() - 1);

    return s;
}

// The parts of the open quest that a newer version has but the target's files don't have at
// all (3.0's music objects, AMUS, in a quest saved as 2.55.17): the target can't hold them.
std::vector<dword> parts_target_lacks(int target)
{
    std::vector<dword> order = newer_order(target), all = newer_order(ZQ_NEWER_30), lacks;

    for(size_t i = 0; i < zq_quest_file.parts.size(); ++i)
    {
        const dword id = zq_quest_file.parts[i].id;

        if(std::find(all.begin(), all.end(), id) != all.end() && std::find(order.begin(), order.end(), id) == order.end() &&
           std::find(lacks.begin(), lacks.end(), id) == lacks.end())
            lacks.push_back(id);
    }

    return lacks;
}

ZqNewerContext newer_context(dword id, int target)
{
    ZqNewerContext c;
    c.target = target;
    c.src_zelda_version = zq_quest_file.zelda_version;
    c.src_build = zq_quest_file.build;
    c.src_part = zq_find_part(id);
    c.src_version = c.src_cversion = 0;

    if(c.src_part)
        zq_part_versions(*c.src_part, &c.src_version, &c.src_cversion);

    return c;
}

const NewerEntry *newer_writer(dword id, int target)
{
    std::vector<NewerEntry> &r = newer_registry();
    ZqNewerContext c = newer_context(id, target);

    for(size_t i = 0; i < r.size(); ++i)
    {
        if(r[i].id != id)
            continue;

        PACKFILE *f = zq_open_sink(&g_discard_vtable, NULL);

        if(!f)
            return NULL;

        // ZQ_NEWER_TRACE=<file> (tests only): each writer asked, and what it said
        static FILE *trace = getenv("ZQ_NEWER_TRACE") && *getenv("ZQ_NEWER_TRACE") ? fopen(getenv("ZQ_NEWER_TRACE"), "w") : NULL;

        if(trace)
        {
            fprintf(trace, "%s: %s ...", id_name(id).c_str(), r[i].name);
            fflush(trace);
        }

        int rc = r[i].writer(f, c);
        pack_fclose(f);

        if(trace)
        {
            fprintf(trace, " %d\n", rc);
            fflush(trace);
        }

        if(rc != ZQW_UNSUPPORTED)
            return &r[i];
    }

    return NULL;
}

// ZQ_NEWER_PARTIAL=<upstream's own conversion of the same quest>, for testing some sections'
// newer writers before every section has one: a section with no writer is copied from that
// file, so the saved file is whole and only the sections that have writers are ours. ZQuest
// never sets it; the test scripts do.
struct RefSection
{
    dword id;
    int64_t at, length;   // in the copy: the whole section, id first (the header with its id string)
};

struct RefFile
{
    FILE *copy;
    std::string copy_name;
    std::vector<RefSection> sections;

    RefFile() : copy(NULL) {}
    ~RefFile()
    {
        if(copy)
            fclose(copy);

        if(!copy_name.empty())
            remove(copy_name.c_str());
    }

    const RefSection *find(dword id) const
    {
        for(size_t i = 0; i < sections.size(); ++i)
            if(sections[i].id == id)
                return &sections[i];

        return NULL;
    }
};

// Reads a 2.55/3.0 quest file (packed, no password: what upstream saves) into a temporary
// copy, section by section: the 31-byte id string and the header section first, then each
// section as id, version, cversion, size and that many bytes. Two sections carry one more field
// before their size: the rules their compat-rule version (4 bytes), the scripts their ZASM
// metadata version (2 bytes).
bool read_reference(const char *path, const char *copy_name, RefFile &ref)
{
    PACKFILE *f = pack_fopen_password(path, F_READ_PACKED, "");

    if(!f)
        return false;

    ref.copy_name = copy_name;
    ref.copy = fopen(copy_name, "w+b");

    if(!ref.copy)
    {
        pack_fclose(f);
        return false;
    }

    std::vector<byte> buf(1 << 16);
    int64_t pos = 0;
    bool ok = true;
    bool first = true;

    while(ok)
    {
        byte head[31 + 16];
        size_t lead = first ? 31 : 0;
        long got = pack_fread(head, (long)(lead + 8), f);

        if(got == 0 && !first)
            break;

        if(got != (long)(lead + 8))
        {
            ok = false;
            break;
        }

        const byte *h = head + lead;
        RefSection r;
        r.id = ((dword)h[0] << 24) | ((dword)h[1] << 16) | ((dword)h[2] << 8) | (dword)h[3];

        for(int k = 0; k < 4; ++k)
            if(h[k] < 0x20 || h[k] >= 0x7F)
                ok = false;

        if(!ok || (first && r.id != ID_HEADER))
        {
            ok = false;
            break;
        }

        size_t extra = r.id == ID_RULES ? 4 : r.id == ID_FFSCRIPT ? 2 : 0;
        size_t headlen = lead + 8 + extra + 4;

        if(pack_fread(head + lead + 8, (long)(extra + 4), f) != (long)(extra + 4))
        {
            ok = false;
            break;
        }

        const byte *z = head + lead + 8 + extra;
        int64_t size = (int64_t)z[0] | ((int64_t)z[1] << 8) | ((int64_t)z[2] << 16) | ((int64_t)z[3] << 24);
        r.at = pos;
        r.length = (int64_t)headlen + size;
        fwrite(head, 1, headlen, ref.copy);

        for(int64_t left = size; left > 0 && ok;)
        {
            long n = (long)(left < (int64_t)buf.size() ? left : (int64_t)buf.size());

            if(pack_fread(&buf[0], n, f) != n)
                ok = false;
            else
                fwrite(&buf[0], 1, (size_t)n, ref.copy);

            left -= n;
        }

        pos += r.length;
        ref.sections.push_back(r);
        first = false;
    }

    pack_fclose(f);
    return ok && !ref.sections.empty();
}

bool copy_reference_section(PACKFILE *f, const RefFile &ref, const RefSection &r)
{
    std::vector<byte> buf(1 << 16);
    _fseeki64(ref.copy, r.at, SEEK_SET);

    for(int64_t left = r.length; left > 0;)
    {
        size_t n = (size_t)(left < (int64_t)buf.size() ? left : (int64_t)buf.size());

        if(fread(&buf[0], 1, n, ref.copy) != n || pack_fwrite(&buf[0], (long)n, f) != (long)n)
            return false;

        left -= (int64_t)n;
    }

    return true;
}

} // namespace

const ZqQuestPart *zq_find_part(dword id)
{
    for(size_t i = 0; i < zq_quest_file.parts.size(); ++i)
        if(zq_quest_file.parts[i].id == id)
            return &zq_quest_file.parts[i];

    return NULL;
}

ZqNewerRegistration::ZqNewerRegistration(dword id, ZqNewerWriter writer, const char *name)
{
    NewerEntry e;
    e.id = id;
    e.writer = writer;
    e.name = name;
    newer_registry().push_back(e);
}

const char *zq_newer_target_name(int target)
{
    static char name[16];

    if(target != ZQ_NEWER_255)
        return "3.0 Nightly";

    snprintf(name, sizeof(name), "2.55.%d", zq_newer_255_release());
    return name;
}

bool zq_newer_upgrades(int target)
{
    if(zq_quest_file.zelda_version < 0x255)
        return false;

    // a part the target has no place for at all: never written older either
    if(!parts_target_lacks(target).empty())
        return false;

    std::vector<dword> order = newer_order(target);
    bool older = false;

    for(size_t i = 0; i < order.size(); ++i)
    {
        const ZqQuestPart *p = zq_find_part(order[i]);
        word v = 0, cv = 0, newest = 0, newest_cv = 0;
        zqn255_newest(order[i], target, &newest, &newest_cv);

        if(!p || !newest || !zq_part_versions(*p, &v, &cv))
            continue;

        if(v > newest)
            return false;

        if(v < newest)
            older = true;
    }

    return older;
}

bool zq_newer_section_bytes(dword id, int target, std::vector<byte> &out, std::string &why)
{
    out.clear();
    const NewerEntry *e = newer_writer(id, target);

    if(!e)
    {
        why = id_name(id) + " can't be written as " + zq_newer_target_name(target) + " yet";
        return false;
    }

    PACKFILE *f = zq_open_vector_sink(&out);

    if(!f)
    {
        why = "out of memory";
        return false;
    }

    zqw_last_error.clear();
    int rc = e->writer(f, newer_context(id, target));
    pack_fclose(f);

    if(rc != ZQW_OK)
    {
        why = id_name(id) + " can't be written as " + zq_newer_target_name(target) +
              (zqw_last_error.empty() ? std::string("") : ": " + zqw_last_error);
        out.clear();
        return false;
    }

    return true;
}

bool zq_newer_converting_file()
{
    return g_stand_in != NULL;
}

static word g_convert_to = 0, g_convert_to_cv = 0;
static bool g_convert_to_seen = false;

int zq_newer_convert_to(word *cversion)
{
    if(cversion)
        *cversion = g_convert_to_cv;

    g_convert_to_seen = true;
    return g_stand_in ? g_convert_to : 0;
}

bool zq_newer_convert_section_to(dword id, int target, const std::vector<byte> &section, word to_version, word to_cversion,
                                 std::vector<byte> &out, std::string &why)
{
    g_convert_to = to_version;
    g_convert_to_cv = to_cversion;
    g_convert_to_seen = false;
    bool ok = zq_newer_convert_section(id, target, section, out, why);
    g_convert_to = g_convert_to_cv = 0;

    // a converter that never asked wrote the target's newest format, not the one wanted
    if(ok && (!g_convert_to_seen || out.size() < 6 || (out[4] | (out[5] << 8)) != to_version))
    {
        char b[160];
        snprintf(b, sizeof(b), "%s of that format can't be converted to format %d", id_name(id).c_str(), (int)to_version);
        why = b;
        out.clear();
        ok = false;
    }

    return ok;
}

bool zq_newer_convert_section(dword id, int target, const std::vector<byte> &section, std::vector<byte> &out, std::string &why)
{
    out.clear();

    if(!zq_find_part(id) || section.size() < 8)
    {
        why = id_name(id) + " can't be converted";
        return false;
    }

    g_stand_in_id = id;
    g_stand_in = &section;
    const bool ok = zq_newer_section_bytes(id, target, out, why);
    g_stand_in = NULL;
    g_stand_in_id = 0;
    return ok;
}

int zq_save_newer(const char *filename, int target, std::string &why)
{
    std::vector<dword> order = newer_order(target);
    std::vector<std::string> missing;
    RefFile ref;
    const char *partial = getenv("ZQ_NEWER_PARTIAL");

    if(partial && *partial && !read_reference(partial, (std::string(filename) + ".ref.tmp").c_str(), ref))
    {
        why = std::string("ZQ_NEWER_PARTIAL: couldn't read ") + partial;
        return 3;
    }

    bool use_ref = !ref.sections.empty();

    // every section's writer first runs once into a file that throws the bytes away, so a
    // section that can't be written is known before anything is
    for(size_t i = 0; i < order.size(); ++i)
    {
        const NewerEntry *e = newer_writer(order[i], target);

        if(!e)
        {
            if(!use_ref)
                missing.push_back(id_name(order[i]));

            continue;
        }

        PACKFILE *f = zq_open_sink(&g_discard_vtable, NULL);

        if(!f)
            continue;

        zqw_last_error.clear();
        int rc = e->writer(f, newer_context(order[i], target));
        pack_fclose(f);

        if(rc != ZQW_OK)
            missing.push_back(id_name(order[i]) + (zqw_last_error.empty() ? std::string("") : " (" + zqw_last_error + ")"));
    }

    // A quest made in 2.55 or later whose parts are newer than the target holds (a 3.0 Nightly's,
    // saved as 2.55.17) is never written older: that isn't a converter still to be written.
    if(zq_quest_file.zelda_version >= 0x255)
    {
        std::vector<std::string> too_new;

        for(size_t i = 0; i < order.size(); ++i)
        {
            const ZqQuestPart *p = zq_find_part(order[i]);
            word v = 0, cv = 0, newest = 0, newest_cv = 0;

            zqn255_newest(order[i], target, &newest, &newest_cv);

            if(p && zq_part_versions(*p, &v, &cv) && newest && v > newest)
                too_new.push_back(id_name(order[i]));
        }

        // the editor names in a .zinfo file beside the quest (zq_zinfo.h): its section version
        int side_version = 0;
        word zv = 0, zcv = 0;
        zqn255_newest(tag_id('Z', 'I', 'N', 'F'), target, &zv, &zcv);

        if(zq_zinfo_side(NULL, &side_version) && side_version > (int)zv)
            too_new.push_back("ZINF (its .zinfo file)");

        // parts the target's files have no place for (AMUS as 2.55.17): they would be dropped
        std::vector<dword> lacks = parts_target_lacks(target);

        for(size_t i = 0; i < lacks.size(); ++i)
            too_new.push_back(id_name(lacks[i]));

        if(!too_new.empty())
        {
            why = std::string("It holds parts in versions newer than ") + zq_newer_target_name(target) + " holds: ";

            for(size_t i = 0; i < too_new.size(); ++i)
                why += (i ? ", " : "") + too_new[i];

            return 8;
        }
    }

    if(!missing.empty())
    {
        why = std::string("These parts can't be written as ") + zq_newer_target_name(target) + " yet: ";

        for(size_t i = 0; i < missing.size(); ++i)
            why += (i ? ", " : "") + missing[i];

        return 2;
    }

    // Upstream 2.55.17 and 3.0 both pack their quest files with no password and don't encode
    // them (_save_unencoded_quest_int: pack_fopen_password(..., F_WRITE_PACKED, "")).
    std::string out_tmp = std::string(filename) + ".zqsave.tmp";
    remove(out_tmp.c_str());
    // ZQ_NEWER_UNPACKED=1 (tests only): the quest data unpacked, to compare sections quickly
    const char *unpacked = getenv("ZQ_NEWER_UNPACKED");
    PACKFILE *f = pack_fopen_password(out_tmp.c_str(), unpacked && *unpacked == '1' ? F_WRITE : F_WRITE_PACKED, "");

    if(!f)
    {
        why = "The file couldn't be written.";
        return 3;
    }

    int ret = 0;
    std::string from_ref;
    // A 2.55 quest whose header keeps its editor names beside it: the target's save keeps the
    // header's flag (zqn_header) and writes the ZINF section to '<file>.zinfo' instead of the
    // quest file, unpacked (upstream's save_quest: if(header.external_zinfo) ... writezinfo).
    const dword zinfo_id = tag_id('Z', 'I', 'N', 'F');
    const bool side = zq_quest_file.zelda_version >= 0x255 && zq_zinfo_external();
    std::vector<byte> side_bytes;

    for(size_t i = 0; i < order.size() && !ret; ++i)
    {
        const NewerEntry *e = newer_writer(order[i], target);
        zqw_last_error.clear();

        if(side && order[i] == zinfo_id && e)
        {
            PACKFILE *sf = zq_open_vector_sink(&side_bytes);
            int rc = sf ? e->writer(sf, newer_context(order[i], target)) : 1;

            if(sf)
                pack_fclose(sf);

            if(rc != ZQW_OK)
            {
                why = "Writing " + id_name(order[i]) + " failed" + (zqw_last_error.empty() ? std::string(".") : ": " + zqw_last_error + ".");
                ret = 5;
            }

            continue;
        }

        if(!e && use_ref)
        {
            const RefSection *r = ref.find(order[i]);

            if(r)
                from_ref += (from_ref.empty() ? "" : " ") + id_name(order[i]);

            if(r && !copy_reference_section(f, ref, *r))
            {
                why = "Copying " + id_name(order[i]) + " from the reference failed.";
                ret = 5;
            }

            continue;
        }

        if(!e || e->writer(f, newer_context(order[i], target)) != ZQW_OK)
        {
            why = "Writing " + id_name(order[i]) + " failed" + (zqw_last_error.empty() ? std::string(".") : ": " + zqw_last_error + ".");
            ret = 5;
        }
    }

    pack_fclose(f);

    if(!ret && use_ref)
        why = "from the reference: " + from_ref;

    if(!ret && side && !write_zinfo_side(filename, side_bytes, why))
        ret = 7;

    if(!ret && !replace_file(out_tmp.c_str(), filename))
    {
        why = "The saved file couldn't replace the old one.";
        ret = 7;
    }

    remove(out_tmp.c_str());
    return ret;
}
