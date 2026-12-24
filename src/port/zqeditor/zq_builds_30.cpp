// The 3.0 builds ZQuest can save a quest as or start a new quest in (zq_builds.h).
//
// Upstream's 3.0 builds are its 3.0.0-prerelease.N tags on main (its site's 3.0 nightlies, 247 of
// them to 2026-12-23) and the commit our 3.0 Nightly writers followed first (ef321f8, between 236 and
// 237). tools/zq_gen_30_builds.py reads every one's section versions, cversions, compat rule
// version, ZASM metadata version and header writer from upstream's history (240 to 247, which the
// local copy of it doesn't hold, from a list of what changed) and groups the runs of builds that
// write quests alike (zq_builds_30_table.h): each run is one entry here, named by the date of its
// first build. 248 builds, 93 formats.
//
// Save As a build: the quest is written as 3.0 Nightly (zq_save_newer, every section in the newest
// format, with upstream's conversions of an older quest made), then each section whose version
// the build doesn't have is laid out again in the build's own version, the way that build's
// reader reads it: the record schemas of zq_tape.h (fields by name; a field the build doesn't
// have is left out, one it has that the newest doesn't gets the reader's default), the combo
// encoder of zqw_combos.cpp, and small steps for the rules, scripts and header. A section with
// no way down yet, or a record that would lose a script, stops the save with the reason. The
// newest entry is the 3.0 Nightly Save As and New as they were.
//
// New in a build: the 3.0 tileset wizard (Cambria from the builds that have it, Classic), the
// tileset made a quest of that build through its Save As, then the wizard's rules.

#include "precompiled.h" //always first

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zsys.h"
#include "qst.h"
#include "zq_class.h"
#include "jwin.h"
#include "zq_sections.h"
#include "zq_writers.h"
#include "zqn_255.h"
#include "q255.h"
#include "zq_tape.h"
#include "zq_builds.h"
#include "zq_zinfo.h"

extern FONT *lfont;
extern int q255_header_version[3];          // the open quest's program version (q255_basic.cpp)
extern std::string q255_header_version_text;
extern long zasm30_stream_len;
extern ffscript *ffscripts[512];
extern ffscript *itemscripts[256];
extern ffscript *guyscripts[256];
extern ffscript *wpnscripts[256];
extern ffscript *globalscripts[NUMSCRIPTGLOBAL];
extern ffscript *linkscripts[3];
extern ffscript *screenscripts[256];

// zqw_combos.cpp
bool zq30_combos_down(const std::vector<byte> &body, word from_v, word to_v, int weap_v, std::vector<byte> &out,
                      std::string &why);
// q255_scripts.cpp
bool q255_ffscript_meta_spans(const byte *data, size_t size, word v, std::vector<size_t> &meta_v_at,
                              std::vector<std::pair<size_t, size_t> > &spans, std::vector<std::pair<size_t, size_t> > *attrs,
                              std::vector<size_t> *arg3_at);
// q255_*.cpp: the player's section readers, for the tests' walk check (ZQ30_WALK_CHECK)
int q255_read_rules(Q255Section &s);
int q255_read_strings(Q255Section &s);
int q255_read_misc(Q255Section &s);
int q255_read_combos(Q255Section &s);
int q255_read_guys(Q255Section &s);
int q255_read_initdata(Q255Section &s);
int q255_read_linksprites(Q255Section &s);
int q255_read_subscreens(Q255Section &s);
int q255_read_items(Q255Section &s);
int q255_read_maps(Q255Section &s);
int q255_read_dmaps(Q255Section &s);
int q255_read_csets(Q255Section &s);
int q255_read_tiles(Q255Section &s);
int q255_read_weapons(Q255Section &s);
int q255_read_sfx(Q255Section &s);
int q255_read_midis(Q255Section &s);
int q255_read_ffscript(Q255Section &s);
extern zquestheader header;
// zq_builds_30_new.cpp
bool zq30_new_quest(const zq_build &b, int fmt);
bool zq30_new_from(int fmt, const char *version_name, int which, int ruleset, bool bugfix, bool zs_bugfix, std::string &why);
// zq_builds_30_maps.cpp
void zq30_maps_read(dword id, word v, const std::vector<byte> &data);
bool zq30_maps_step(dword id, word &v, int to, std::vector<byte> &data, std::string &why);
void (*zq30_dmap_prep(void (*next)(Tape &, int), int from, int to))(Tape &, int);

int zq30_format_count();
int zq30_save_as(int fmt, const char *path, std::string &why);
static long run_order(int f);

namespace
{

#include "zq_builds_30_table.h"

const int NFMT = (int)(sizeof(zq30_formats) / sizeof(zq30_formats[0]));

// what zq_save_newer writes for 3.0 (zq_newer_30_maps, zq_newer_30_compat)
const int NEWEST_MAPS = 42, NEWEST_COMPAT = 126;
int g_newer_maps = NEWEST_MAPS, g_newer_compat = NEWEST_COMPAT;

enum
{
    S_HEADER, S_RULES, S_STRINGS, S_MISC, S_TILES, S_COMBOS, S_CSETS, S_MAPS, S_DMAPS, S_DOORS, S_ITEMS, S_WEAPONS,
    S_COLORS, S_ICONS, S_INITDATA, S_GUYS, S_MIDIS, S_CHEATS, S_COMBOALIASES, S_LINKSPRITES, S_SUBSCREEN,
    S_ITEMDROPSETS, S_FFSCRIPT, S_SFX, S_FAVORITES, S_ZINFO, S_ADVMUSIC, S_SECTIONS,
    S_COMPATRULE = S_SECTIONS, S_METADATA, S_COMPILESETTING, S_WEAP_DATA, S_SCRIPT_CONFIG
};

dword tag(char a, char b, char c, char d)
{
    return ((dword)(byte)a << 24) | ((dword)(byte)b << 16) | ((dword)(byte)c << 8) | (dword)(byte)d;
}

dword section_id(int k)
{
    static const dword ids[S_SECTIONS] = {
        ID_HEADER, ID_RULES, ID_STRINGS, ID_MISC, ID_TILES, ID_COMBOS, ID_CSETS, ID_MAPS, ID_DMAPS, ID_DOORS, ID_ITEMS,
        ID_WEAPONS, ID_COLORS, ID_ICONS, ID_INITDATA, ID_GUYS, ID_MIDIS, ID_CHEATS, ID_COMBOALIASES, ID_LINKSPRITES,
        ID_SUBSCREEN, ID_ITEMDROPSETS, ID_FFSCRIPT, ID_SFX, ID_FAVORITES, 0, 0 };

    if(k == S_ZINFO)
        return tag('Z', 'I', 'N', 'F');

    if(k == S_ADVMUSIC)
        return tag('A', 'M', 'U', 'S');

    return ids[k];
}

int section_index(dword id)
{
    for(int k = 0; k < S_SECTIONS; ++k)
        if(section_id(k) == id)
            return k;

    return -1;
}

std::string sec_name(dword id)
{
    if(id == ID_HEADER)
        return "the header";

    char t[5] = { (char)(id >> 24), (char)(id >> 16), (char)(id >> 8), (char)id, 0 };
    std::string s = t;

    while(!s.empty() && s[s.size() - 1] == ' ')
        s.erase(s.size() - 1);

    return s;
}

int newest_format()
{
    return NFMT - 1;
}

std::string format_name(int f)
{
    return std::string("3.0 Nightly ") + zq30_formats[f].date;
}

// ---- a 3.0 quest file as sections ----------------------------------------------------------

struct Sec
{
    dword id;
    word v, cv;
    std::vector<byte> extra;    // RULE: the compat rule version (4 bytes); FFSC: the ZASM metadata version (2)
    std::vector<byte> data;
};

struct File30
{
    byte idstr[31];
    std::vector<Sec> secs;
};

word le16(const std::vector<byte> &b, size_t at)
{
    return (word)(b[at] | (b[at + 1] << 8));
}

dword le32(const std::vector<byte> &b, size_t at)
{
    return (dword)b[at] | ((dword)b[at + 1] << 8) | ((dword)b[at + 2] << 16) | ((dword)b[at + 3] << 24);
}

void put16(std::vector<byte> &b, word v)
{
    b.push_back((byte)v);
    b.push_back((byte)(v >> 8));
}

void put32(std::vector<byte> &b, dword v)
{
    put16(b, (word)v);
    put16(b, (word)(v >> 16));
}

bool read_file(const char *path, File30 &out)
{
    PACKFILE *f = pack_fopen_password(path, F_READ_PACKED, "");

    if(!f)
        return false;

    bool ok = pack_fread(out.idstr, 31, f) == 31;

    for(bool first = true; ok; first = false)
    {
        byte h[8];
        long got = pack_fread(h, 8, f);

        if(got == 0 && !first)
            break;

        if(got != 8)
        {
            ok = false;
            break;
        }

        Sec s;
        s.id = ((dword)h[0] << 24) | ((dword)h[1] << 16) | ((dword)h[2] << 8) | (dword)h[3];
        s.v = (word)(h[4] | (h[5] << 8));
        s.cv = (word)(h[6] | (h[7] << 8));
        const size_t extra = s.id == ID_RULES ? 4 : s.id == ID_FFSCRIPT ? 2 : 0;
        s.extra.resize(extra);
        byte z[4];

        if((extra && pack_fread(&s.extra[0], (long)extra, f) != (long)extra) || pack_fread(z, 4, f) != 4)
        {
            ok = false;
            break;
        }

        const dword size = (dword)z[0] | ((dword)z[1] << 8) | ((dword)z[2] << 16) | ((dword)z[3] << 24);
        s.data.resize(size);

        if(size && pack_fread(&s.data[0], (long)size, f) != (long)size)
        {
            ok = false;
            break;
        }

        out.secs.push_back(s);
    }

    pack_fclose(f);
    return ok && !out.secs.empty() && out.secs[0].id == ID_HEADER;
}

bool write_file(const char *path, const File30 &in)
{
    std::vector<byte> b(in.idstr, in.idstr + 31);

    for(size_t i = 0; i < in.secs.size(); ++i)
    {
        const Sec &s = in.secs[i];
        b.push_back((byte)(s.id >> 24));
        b.push_back((byte)(s.id >> 16));
        b.push_back((byte)(s.id >> 8));
        b.push_back((byte)s.id);
        put16(b, s.v);
        put16(b, s.cv);
        b.insert(b.end(), s.extra.begin(), s.extra.end());
        put32(b, (dword)s.data.size());
        b.insert(b.end(), s.data.begin(), s.data.end());
    }

    PACKFILE *f = pack_fopen_password(path, F_WRITE_PACKED, "");

    if(!f)
        return false;

    const bool ok = pack_fwrite(&b[0], (long)b.size(), f) == (long)b.size();
    pack_fclose(f);
    return ok;
}

// ---- record schemas: a record laid out again in another version ---------------------------

typedef bool (*Schema)(TapeParser &, int);

// Whether the field is a script's (a script number, its run arguments or instance values): a
// record whose script data an older layout would drop is refused, never written without it.
bool script_key(const std::string &k)
{
    // a run argument count and an instance value count only shape what follows
    if((k.size() >= 5 && k.compare(k.size() - 5, 5, ".argc") == 0) || (k.size() >= 6 && k.compare(k.size() - 6, 6, ".instc") == 0))
        return false;

    return k.find("script") != std::string::npos || k.find("initd") != std::string::npos ||
           k.compare(0, 3, "sc.") == 0 || k.find(".sc.") != std::string::npos || k.find(".inst") != std::string::npos;
}

// Script fields by their names before prerelease 205's script configs (one script, its run
// arguments, its instance values in a group of their own: "sc.action.script"), as the older
// records name them ("script", "initd0"). Pairs of the newer name's end and the older one's.
static const char *const g_config_names[][2] = {
    { "sc.action.script", "script" }, { "sc.pickup.script", "collect_script" }, { "sc.sprite.script", "sprite_script" },
    { "sc.active.script", "script" }, { "sc.asub.script", "asub_script" }, { "sc.psub.script", "psub_script" },
    { "sc.onmap.script", "onmap_script" }, { "sc.script", "script" } };

bool ends_with(const std::string &s, const std::string &e)
{
    return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0;
}

void alias(Tape &t, const TapeField &f, const std::string &key)
{
    if(t.find(key.c_str()))
        return;

    TapeField x = f;
    x.key = key;
    t.f.push_back(x);
}

// Older run arguments that several newer script configs share (upstream's readers give each of
// them the one array): an item's InitD (its action, pickup and sprite scripts), a DMap's
// subscreen InitD (its active and passive subscreen scripts). The older array holds the
// arguments of the first of them with a script, else the first's.
struct SharedArgs
{
    const char *older;          // "initd" + N
    const char *configs[3];     // newer configs, in that order (NULL ends)
};

static const SharedArgs g_shared_args[] = {
    { "initd", { "sc.action", "sc.pickup", "sc.sprite" } },
    { "sub_initd", { "sc.asub", "sc.psub", NULL } } };

void shared_args_newer(Tape &t, const SharedArgs &s)
{
    const char *from = NULL;

    for(int c = 0; c < 3 && s.configs[c]; ++c)
    {
        const TapeField *f = t.find((std::string(s.configs[c]) + ".script").c_str());

        if(!f)
            return;     // not a tape of this kind

        if(!from && f->value != 0)
            from = s.configs[c];
    }

    if(!from || from == s.configs[0])
        return;         // the first's: the general names below

    for(int q = 0; q < 8; ++q)
    {
        char k[48], o[32];
        snprintf(k, sizeof(k), "%s.initd%d", from, q);
        snprintf(o, sizeof(o), "%s%d", s.older, q);
        const TapeField *f = t.find(k);

        if(f)
        {
            const TapeField copy = *f;
            alias(t, copy, o);
        }
        else if(!t.find(o))
        {
            TapeField x;            // past the config's run argument count: 0
            x.key = o;
            x.value = 0;
            t.f.push_back(x);
        }
    }
}

// an older weapon's script and run arguments ("w.script", "w.initd3": items before 63, enemies
// before 54) and the newer weapon data's ("wd.sc.script", or "wd.script" before its version 5)
void weapon_aliases(Tape &t, const TapeField &f, bool newer)
{
    const std::string &k = f.key;

    if(newer)
    {
        if(k == "wd.sc.script" || k == "wd.script")
            alias(t, f, "w.script");
        else if(k.compare(0, 8, "wd.initd") == 0 || k.compare(0, 11, "wd.sc.initd") == 0)
            alias(t, f, "w." + k.substr(k.rfind("initd")));
    }
    else if(k == "w.script")
    {
        alias(t, f, "wd.sc.script");
        alias(t, f, "wd.script");
    }
    else if(k.compare(0, 7, "w.initd") == 0)
    {
        alias(t, f, "wd.sc." + k.substr(2));
        alias(t, f, "wd." + k.substr(2));
    }
}

// newer: the tape holds the newer layout's fields and gets the older names beside them (or the
// other way round)
void add_config_aliases(Tape &t, bool newer)
{
    const size_t n = t.f.size();

    if(newer)
        for(size_t s = 0; s < sizeof(g_shared_args) / sizeof(g_shared_args[0]); ++s)
            shared_args_newer(t, g_shared_args[s]);
    else if(t.find("collect_script"))
    {
        // an older item's one InitD is each of its newer configs' (sc.action's below)
        for(int q = 0; q < 8; ++q)
        {
            char k[16];
            snprintf(k, sizeof(k), "initd%d", q);

            if(const TapeField *f = t.find(k))
            {
                const TapeField copy = *f;
                char a[32];
                snprintf(a, sizeof(a), "sc.pickup.initd%d", q);
                alias(t, copy, a);
                snprintf(a, sizeof(a), "sc.sprite.initd%d", q);
                alias(t, copy, a);
            }
        }
    }

    for(size_t i = 0; i < n; ++i)
    {
        const TapeField f = t.f[i];
        const std::string &k = f.key;

        for(size_t q = 0; q < sizeof(g_config_names) / sizeof(g_config_names[0]); ++q)
        {
            const std::string a = newer ? g_config_names[q][0] : g_config_names[q][1];
            const std::string b = newer ? g_config_names[q][1] : g_config_names[q][0];

            if(k == a)
                alias(t, f, b);
        }

        // run arguments: "sc.action.initd3" and "initd3", "sc.asub.initd3" and "sub_initd3",
        // "sc.onmap.initd3" and "onmap_initd3"; inside a group (weapon data, FFCs):
        // "wd.sc.initd3" and "wd.initd3", "ffc2.sc.script" and "ffc2.script"
        static const char *const pre[][2] = { { "sc.action.", "" }, { "sc.active.", "" }, { "sc.asub.", "sub_" }, { "sc.psub.", "sub_" },
                                              { "sc.onmap.", "onmap_" }, { "sc.", "" } };
        const size_t d = k.rfind(".initd");
        const size_t at = d == std::string::npos ? k.find("initd") : d + 1;

        if(newer)
        {
            for(size_t q = 0; q < sizeof(pre) / sizeof(pre[0]); ++q)
                if(k.compare(0, strlen(pre[q][0]), pre[q][0]) == 0 && k.compare(strlen(pre[q][0]), 5, "initd") == 0)
                {
                    alias(t, f, std::string(pre[q][1]) + k.substr(strlen(pre[q][0])));
                    break;
                }

            const size_t sc = k.find(".sc.");

            if(sc != std::string::npos && sc > 0 && k.compare(0, 3, "sc.") != 0)
                alias(t, f, k.substr(0, sc) + "." + k.substr(sc + 4));
        }
        else
        {
            if(at == 0 || (at != std::string::npos && at > 0 && k[at - 1] == '_'))
                for(size_t q = 0; q < sizeof(pre) / sizeof(pre[0]); ++q)
                    if(k.compare(0, at, pre[q][1]) == 0 && strlen(pre[q][1]) == at)
                        alias(t, f, std::string(pre[q][0]) + k.substr(at));

            const size_t dot = k.find('.');

            if(dot != std::string::npos && dot > 0 && (ends_with(k, ".script") || k.find(".initd") != std::string::npos) &&
               k.compare(0, 3, "sc.") != 0 && k.find(".sc.") == std::string::npos)
                alias(t, f, k.substr(0, dot) + ".sc." + k.substr(dot + 1));
        }

        weapon_aliases(t, f, newer);
    }
}

// A script settings container of the init data (version 50 on) that holds nothing: its run
// arguments all 0 and no instance values (global and hero scripts), or no instance values
// (generic scripts).
bool blank_config_blob(const std::string &key, const std::vector<byte> &b)
{
    size_t at = 0;
    bool bad = false;

    struct R
    {
        const std::vector<byte> &b;
        size_t &at;
        bool &bad;
        uint64_t get(int n)
        {
            if(bad || at + n > b.size()) { bad = true; return 0; }
            uint64_t v = 0;
            for(int k = 0; k < n; ++k) v |= (uint64_t)b[at + k] << (8 * k);
            at += n;
            return v;
        }
    } r = { b, at, bad };

    if(key == "global_scripts" || key == "hero_scripts")
    {
        const size_t n = (size_t)r.get(2);

        for(size_t q = 0; q < n && !bad; ++q)
        {
            const size_t argc = (size_t)r.get(2);

            for(size_t a = 0; a < argc && a < 8 && !bad; ++a)
                if(r.get(4))
                    return false;

            if(r.get(2))
                return false;
        }

        return !bad && at == b.size();
    }

    if(key == "gen_inst")
    {
        if(!r.get(2))
            return !bad;

        const bool pairs = r.get(1) != 0;
        const size_t count = (size_t)r.get(2);

        for(size_t q = 0; q < count && !bad; ++q)
        {
            if(pairs)
                r.get(2);

            if(r.get(4))
                return false;
        }

        return !bad && at == b.size();
    }

    return false;
}

// zqn255_tape_rebuild, and a field whose kind changed between the versions converted: a bit
// string (from format 47 on, the init data's starting items) and a fixed bit field.
bool tape_rebuild(Schema schema, const Tape &src, int v, std::vector<byte> &out)
{
    Tape t;
    const TapeIndex index(src);
    TapeParser p(&src, &t, &index);

    if(!schema(p, v) || p.bad)
        return false;

    for(size_t i = 0; i < t.f.size(); ++i)
    {
        TapeField &f = t.f[i];
        const TapeField *from = index.find(f.key);

        if(!from)
            continue;

        if(f.kind == TK_BITFIELD && from->kind == TK_BITSTR)
        {
            std::vector<byte> bits = zq_bitstr_bits(from->bytes);
            bits.resize((size_t)f.width, 0);
            f.bytes = bits;
        }
        else if(f.kind == TK_BITSTR && from->kind == TK_BITFIELD)
            f.bytes = zq_bitstr_store(from->bytes, (unsigned)from->bytes.size() * 8);
    }

    out.clear();
    t.encode(out);
    return true;
}

// ---- music before prerelease 157 ---------------------------------------------------------
//
// From 157 the quest's music is a list of music objects (AMUS): a DMap (format 25 on) and a
// screen (map format 37 on) name one by its number (a screen: -1 its DMap's, 0 none). Before, a
// DMap held a MIDI number (0 none, 1 overworld, 2 dungeon, 3 level 9, 4 on the quest's tunes)
// and a music file with its track, loop and crossfade, a screen only a MIDI number (-1 its
// DMap's). Upstream's loader makes one music object of each older DMap's and screen's
// (convert_from_old_midi_id); this goes back.

struct Music
{
    std::string name, path;
    long loop_start, loop_end, xfade_in, xfade_out;
    int track, midi;
};

std::vector<Music> g_music;        // the quest's music objects while a save runs
bool g_music_read = false;
std::string g_music_error;         // what a record's music couldn't be written as

bool read_music(const std::vector<byte> &d)
{
    g_music.clear();

    if(d.size() < 2)
        return false;

    const size_t n = le16(d, 0);
    size_t at = 2;

    for(size_t q = 0; q < n; ++q)
    {
        Music m;

        if(at + 2 > d.size())
            return false;

        const size_t nl = le16(d, at);
        at += 2;

        if(at + nl + 1 > d.size())
            return false;

        m.name.assign((const char *)&d[at], nl);
        at += nl;
        const size_t pl = d[at++];

        if(at + pl > d.size())
            return false;

        m.path.assign((const char *)&d[at], pl);
        at += pl;
        m.loop_start = m.loop_end = m.xfade_in = m.xfade_out = 0;
        m.track = 0;

        if(pl)
        {
            if(at + 17 > d.size())
                return false;

            m.loop_start = (long)(int32_t)le32(d, at);
            m.loop_end = (long)(int32_t)le32(d, at + 4);
            m.xfade_in = (long)(int32_t)le32(d, at + 8);
            m.xfade_out = (long)(int32_t)le32(d, at + 12);
            m.track = d[at + 16];
            at += 17;
        }

        if(at + 2 > d.size())
            return false;

        m.midi = (short)le16(d, at);
        at += 2;
        g_music.push_back(m);
    }

    return at == d.size();
}

// a music object's MIDI as the older number (convert_from_old_midi_id the other way): -1 when
// none fits (the game over tune)
int old_midi(int midi)
{
    switch(midi)
    {
    case 0: return 0;
    case -5: return 1;      // overworld
    case -1: return 2;      // dungeon
    case -4: return 3;      // level 9
    }

    return midi > 0 && midi + 3 <= 255 ? midi + 3 : -1;
}

void set_num(Tape &t, const char *key, int64_t v)
{
    if(TapeField *f = t.find(key))
        f->value = v;
    else
    {
        TapeField x;
        x.key = key;
        x.value = v;
        t.f.push_back(x);
    }
}

// a DMap's music for a format before 25
void prep_dmap_music(Tape &t, int rec)
{
    const int n = (int)t.get("music");
    Music none;
    none.loop_start = none.loop_end = none.xfade_in = none.xfade_out = 0;
    none.track = none.midi = 0;
    const Music &m = n > 0 && n <= (int)g_music.size() ? g_music[(size_t)n - 1] : none;
    const int midi = old_midi(m.midi);

    if(midi < 0 || m.path.size() > 55)
    {
        char b[96];
        snprintf(b, sizeof(b), "DMap %d's music (%s) has no older form", rec, midi < 0 ? "its MIDI" : "its file name");
        g_music_error = b;
        return;
    }

    set_num(t, "midi", midi);
    std::vector<byte> text(56, 0);

    if(!m.path.empty())
        memcpy(&text[0], m.path.data(), m.path.size());

    if(TapeField *f = t.find("tmusic"))
        f->bytes = text;
    else
    {
        TapeField x;
        x.key = "tmusic";
        x.kind = TK_TEXT;
        x.width = 56;
        x.bytes = text;
        t.f.push_back(x);
    }

    set_num(t, "tmusictrack", m.track);
    set_num(t, "loop_start", m.loop_start);
    set_num(t, "loop_end", m.loop_end);
    set_num(t, "xfade_in", m.xfade_in);
    set_num(t, "xfade_out", m.xfade_out);
}

// a screen's music for a map format before 37: a MIDI only
void prep_screen_music(Tape &t, int rec)
{
    const int n = (int)(int32_t)t.get("music", -1);
    int sm = n < 0 ? -1 : 0;

    if(n > 0)
    {
        const Music *m = n <= (int)g_music.size() ? &g_music[(size_t)n - 1] : NULL;
        sm = m && m->path.empty() ? old_midi(m->midi) : -1;

        if(!m || !m->path.empty() || sm < 0)
        {
            char b[96];
            snprintf(b, sizeof(b), "screen %d plays %s, which a screen before map format 37 can't", rec,
                     m && !m->path.empty() ? "a music file" : "music with no older form");
            g_music_error = b;
            return;
        }
    }

    set_num(t, "screen_midi", sm);
}

void (*g_prep)(Tape &, int) = NULL;     // a record's last change before it is laid out again
int g_prep_rec = 0;

// One record (or whole section) at data[at...] of version from, laid out in version to. *end:
// where it ended. weap_v: the build's weapon data version.
bool rebuild(Schema schema, const std::vector<byte> &data, size_t at, int from, int to, int weap_v, size_t *end,
             std::vector<byte> &out, std::string &lost)
{
    Tape t;
    TapeParser p(data.empty() ? NULL : &data[0], data.size(), at, &t);

    if(!schema(p, from) || p.bad)
        return false;

    *end = p.pos;

    if(g_prep)
        g_prep(t, g_prep_rec);

    std::vector<std::pair<std::string, int64_t> > own_versions;     // (weapon data's, for the way back)

    for(size_t i = 0; i < t.f.size(); ++i)
    {
        const std::string &k = t.f[i].key;

        if(weap_v >= 0 && k.size() >= 8 && k.compare(k.size() - 8, 8, ".version") == 0 && t.f[i].kind == TK_HIDDEN &&
           t.f[i].value > weap_v)
        {
            own_versions.push_back(std::make_pair(k, t.f[i].value));
            t.f[i].value = weap_v;
        }
    }

    // the record's own fields: the older names added beside them are only for the older layout
    const size_t own = t.f.size();
    add_config_aliases(t, true);

    if(!tape_rebuild(schema, t, to, out))
        return false;

    // what of the script data comes back when the older record is read and laid out as the newer
    Tape back, up;
    TapeParser q(out.empty() ? NULL : &out[0], out.size(), 0, &back);

    if(!schema(q, to) || q.bad)
        return false;

    // laid out as the newer again with the weapon data in its own version, so its script data is
    // compared by the newer names ("wd.sc.script", not the older layout's "wd.script")
    for(size_t i = 0; i < own_versions.size(); ++i)
        for(size_t j = 0; j < back.f.size(); ++j)
            if(back.f[j].key == own_versions[i].first && back.f[j].kind == TK_HIDDEN)
                back.f[j].value = own_versions[i].second;

    add_config_aliases(back, false);

    std::vector<byte> again;

    if(!tape_rebuild(schema, back, from, again))
        return false;

    TapeParser r(again.empty() ? NULL : &again[0], again.size(), 0, &up);

    if(!schema(r, from) || r.bad)
        return false;

    const TapeIndex ui(up);

    for(size_t i = 0; i < own && lost.empty(); ++i)
    {
        const TapeField &f = t.f[i];

        if(!script_key(f.key))
            continue;

        const TapeField *g = ui.find(f.key);

        if(!g || g->value != f.value || g->bytes != f.bytes)
        {
            bool blank = f.value == 0 || (ends_with(f.key, ".argc") && !g);

            for(size_t j = 0; j < f.bytes.size() && blank; ++j)
                blank = f.bytes[j] == 0;

            if(!blank && blank_config_blob(f.key, f.bytes))
                blank = true;

            // a run argument of a config with a script comes back as it was, 0 included: the one
            // array an older layout's configs share (an item's InitD) would otherwise hand this
            // script another script's arguments
            if(blank && f.bytes.empty())
            {
                const size_t d = f.key.rfind(".initd");

                if(d != std::string::npos && d > 0)
                {
                    const TapeField *sc = t.find((f.key.substr(0, d) + ".script").c_str());

                    if(sc && sc->value != 0 && (g ? g->value : 0) != f.value)
                        blank = false;
                }
            }

            if(!blank)
                lost = f.key;
        }
    }

    return true;
}

bool refuse(std::string &why, const Sec &s, int to, const char *what)
{
    char b[256];
    snprintf(b, sizeof(b), "%s (format %d to %d): %s", sec_name(s.id).c_str(), (int)s.v, to, what);
    why = b;
    return false;
}

bool lost_script(std::string &why, const Sec &s, int to, int rec, const std::string &key)
{
    char b[256];
    snprintf(b, sizeof(b), "record %d holds script data (%s) that format %d can't hold yet", rec, key.c_str(), to);
    return refuse(why, s, to, b);
}

bool whole_section(Schema schema, Sec &s, int to, int weap_v, std::string &why)
{
    size_t end = 0;
    std::vector<byte> out;
    std::string lost;

    if(!rebuild(schema, s.data, 0, s.v, to, weap_v, &end, out, lost) || end != s.data.size())
        return refuse(why, s, to, "it doesn't read as its format says");

    if(!lost.empty())
        return lost_script(why, s, to, 0, lost);

    s.data.swap(out);
    return true;
}

// count (a word), then that many records
bool counted_records(Schema schema, Sec &s, int to, int weap_v, std::string &why)
{
    if(s.data.size() < 2)
        return refuse(why, s, to, "it is too short");

    const int count = le16(s.data, 0);
    std::vector<byte> out(s.data.begin(), s.data.begin() + 2);
    size_t at = 2;

    for(int i = 0; i < count; ++i)
    {
        size_t end = at;
        std::vector<byte> rec;
        std::string lost;

        g_prep_rec = i;

        if(!rebuild(schema, s.data, at, s.v, to, weap_v, &end, rec, lost))
            return refuse(why, s, to, "a record doesn't read as its format says");

        if(!lost.empty())
            return lost_script(why, s, to, i, lost);

        out.insert(out.end(), rec.begin(), rec.end());
        at = end;
    }

    if(at != s.data.size())
        return refuse(why, s, to, "it has bytes past its last record");

    s.data.swap(out);
    return true;
}

// the enemies: 512 names of 64 bytes, then 512 records
bool guy_records(Sec &s, int to, int weap_v, std::string &why)
{
    const size_t names = 64 * (size_t)MAXGUYS;

    if(s.data.size() < names)
        return refuse(why, s, to, "it is too short");

    std::vector<byte> out(s.data.begin(), s.data.begin() + names);
    size_t at = names;

    for(int i = 0; i < MAXGUYS; ++i)
    {
        size_t end = at;
        std::vector<byte> rec;
        std::string lost;

        if(!rebuild(zq_tape_guy, s.data, at, s.v, to, weap_v, &end, rec, lost))
            return refuse(why, s, to, "an enemy doesn't read as its format says");

        if(!lost.empty())
            return lost_script(why, s, to, i, lost);

        out.insert(out.end(), rec.begin(), rec.end());
        at = end;
    }

    if(at != s.data.size())
        return refuse(why, s, to, "it has bytes past its last enemy");

    s.data.swap(out);
    return true;
}

// the items: a count; before version 67 that many names of 64 bytes; the records (with their
// names from 67)
bool item_records(Sec &s, int to, int weap_v, std::string &why)
{
    if(s.data.size() < 2)
        return refuse(why, s, to, "it is too short");

    const int count = le16(s.data, 0);

    if(s.v < 67 && to >= 67)
        return refuse(why, s, to, "an older item format than the newest's");

    // from 67 (pr.161) each item's name is a counted string in its record; before, a table of
    // 64-byte names follows the count
    const bool names_out = s.v >= 67 && to < 67;
    size_t at = 2 + (s.v < 67 ? 64 * (size_t)count : 0);

    if(at > s.data.size())
        return refuse(why, s, to, "it is too short");

    std::vector<byte> out(s.data.begin(), s.data.begin() + at), recs;

    for(int i = 0; i < count; ++i)
    {
        size_t end = at;
        std::vector<byte> rec;
        std::string lost;

        if(!rebuild(zq_tape_item, s.data, at, s.v, to, weap_v, &end, rec, lost))
            return refuse(why, s, to, "an item doesn't read as its format says");

        if(!lost.empty())
            return lost_script(why, s, to, i, lost);

        if(names_out)
        {
            Tape t;
            TapeParser p(&s.data[0], s.data.size(), at, &t);
            zq_tape_item(p, s.v);
            const TapeField *nf = t.find("name");
            std::vector<byte> nm(64, 0);

            if(nf)
                memcpy(&nm[0], nf->bytes.empty() ? NULL : &nf->bytes[0], nf->bytes.size() < 63 ? nf->bytes.size() : 63);

            out.insert(out.end(), nm.begin(), nm.end());
        }

        recs.insert(recs.end(), rec.begin(), rec.end());
        at = end;
    }

    if(at != s.data.size())
        return refuse(why, s, to, "it has bytes past its last item");

    out.insert(out.end(), recs.begin(), recs.end());
    s.data.swap(out);
    return true;
}

// the maps: a count; each map's valid byte, then (when valid) its auto layers, auto palette (36
// on) and region ids (31 on), and its 136 screens
bool map_records(Sec &s, int to, int weap_v, std::string &why)
{
    // before 37 a screen's music is a MIDI number, not 3.0's music list's; before 34 the screen
    // states moved; before 31 the region ids are the DMaps'
    // before 31 the region ids are the DMaps'; 34 widened the screen states to 32 bits (the low 16
    // are the older ones, the loader sets the rest for an older map)
    if(to < 37 && !g_music_read)
        return refuse(why, s, to, "its music objects (AMUS) couldn't be read");

    if(s.data.size() < 2)
        return refuse(why, s, to, "it is too short");

    const int maps = le16(s.data, 0);
    std::vector<byte> out(s.data.begin(), s.data.begin() + 2);
    size_t at = 2;

    for(int m = 0; m < maps; ++m)
    {
        if(at >= s.data.size())
            return refuse(why, s, to, "it is too short");

        const byte valid = s.data[at++];
        out.push_back(valid);

        if(!valid)
            continue;

        const size_t head = 12 + 2 + 64;

        if(at + head > s.data.size())
            return refuse(why, s, to, "it is too short");

        // the auto layer combos; the auto palette from 36; the region ids from 31
        out.insert(out.end(), s.data.begin() + at, s.data.begin() + at + 12);

        if(to >= 36)
            out.insert(out.end(), s.data.begin() + at + 12, s.data.begin() + at + 14);

        if(to >= 31)
            out.insert(out.end(), s.data.begin() + at + 14, s.data.begin() + at + head);

        at += head;

        for(int j = 0; j < 136; ++j)
        {
            size_t end = at;
            std::vector<byte> rec;
            std::string lost;

            g_prep = to < 37 && s.v >= 37 ? prep_screen_music : NULL;
            g_prep_rec = m * 136 + j;
            g_music_error.clear();
            const bool read_ok = rebuild(zq_tape_screen, s.data, at, s.v, to, weap_v, &end, rec, lost);
            g_prep = NULL;

            if(read_ok && !g_music_error.empty())
                return refuse(why, s, to, g_music_error.c_str());

            if(!read_ok)
                return refuse(why, s, to, "a screen doesn't read as its format says");

            if(!lost.empty())
                return lost_script(why, s, to, m * 136 + j, lost);

            out.insert(out.end(), rec.begin(), rec.end());
            at = end;
        }
    }

    if(at != s.data.size())
        return refuse(why, s, to, "it has bytes past its last map");

    s.data.swap(out);
    return true;
}

// the editor names (readzinfo): item, combo type and map flag names with help (a word count, then
// a name and help text each), counter and weapon names (a word count, then names); from 4 the
// enemy type names, from 5 the level item names: 5 to 4 to 3 leave the last part out. ctypes: the
// most combo type names the build takes (its cMAX; 0: as many as there are). Builds before pr.129
// have 183 combo types: from pr.61 their readzinfo refuses more, and the quest doesn't open; before
// that the names past it are read past the end of its table. The 3.0 Nightly writes 184.
bool zinfo_down(Sec &s, int to, int ctypes, std::string &why)
{
    const std::vector<byte> &d = s.data;
    size_t at = 0;
    bool bad = false;

    struct W
    {
        const std::vector<byte> &d;
        size_t &at;
        bool &bad;
        size_t get(int n)
        {
            if(bad || at + n > d.size()) { bad = true; return 0; }
            size_t v = 0;
            for(int k = 0; k < n; ++k) v |= (size_t)d[at + k] << (8 * k);
            at += n;
            return v;
        }
        void skip(size_t n) { if(bad || at + n > d.size()) bad = true; else at += n; }
    } w = { d, at, bad };

    size_t ct_count_at = 0, ct_cut = 0, ct_end = 0, ct_n = 0;   // (the combo type names past ctypes)

    for(int b = 0; b < 5; ++b)
    {
        const size_t count_at = at;
        const size_t n = w.get(2);

        for(size_t q = 0; q < n && !bad; ++q)
        {
            if(b == 1 && ctypes > 0 && q == (size_t)ctypes)
                ct_cut = at;

            w.skip(w.get(1));

            if(b < 3)
                w.skip(w.get(2));
        }

        if(b == 1 && ctypes > 0 && n > (size_t)ctypes)
            ct_count_at = count_at, ct_end = at, ct_n = n;
    }

    size_t end3 = at;
    const size_t ne = w.get(2);

    for(size_t q = 0; q < ne && !bad; ++q)
        w.skip(w.get(1));

    size_t end4 = at;

    if(bad || s.v != 5 || (to != 4 && to != 3))
        return refuse(why, s, to, "its editor names aren't laid out as expected");

    if(ct_n)
    {
        // each name past them is empty (a 0 length and a 0 help length) or the save stops
        for(size_t i = ct_cut; i < ct_end; ++i)
            if(s.data[i])
                return refuse(why, s, to, "its editor names name a combo type that build doesn't have");

        s.data.erase(s.data.begin() + ct_cut, s.data.begin() + ct_end);
        s.data[ct_count_at] = (byte)ctypes;
        s.data[ct_count_at + 1] = (byte)(ctypes >> 8);
        end3 -= ct_end - ct_cut;
        end4 -= ct_end - ct_cut;
    }

    s.data.resize(to == 4 ? end4 : end3);
    return true;
}

// ZQ30_WALK_CHECK=1 (tests only): each section laid out again is walked by the player's reader
// of its version, reading nothing into the quest; what didn't read to its end is reported
std::string g_walk_report;

void walk_check(const Sec &s)
{
    const char *on = getenv("ZQ30_WALK_CHECK");

    if(!on || *on != '1')
        return;

    typedef int (*Reader)(Q255Section &);
    Reader r = NULL;

    switch(section_index(s.id))
    {
    case S_RULES: r = q255_read_rules; break;
    case S_STRINGS: r = q255_read_strings; break;
    case S_MISC: r = q255_read_misc; break;
    case S_COMBOS: r = q255_read_combos; break;
    case S_GUYS: r = q255_read_guys; break;
    case S_INITDATA: r = q255_read_initdata; break;
    case S_LINKSPRITES: r = q255_read_linksprites; break;
    case S_SUBSCREEN: r = q255_read_subscreens; break;
    case S_ITEMS: r = q255_read_items; break;
    case S_MAPS: r = q255_read_maps; break;
    case S_DMAPS: r = q255_read_dmaps; break;
    case S_CSETS: r = q255_read_csets; break;
    case S_TILES: r = q255_read_tiles; break;
    case S_WEAPONS: r = q255_read_weapons; break;
    case S_SFX: r = q255_read_sfx; break;
    case S_MIDIS: r = q255_read_midis; break;
    case S_FFSCRIPT: r = q255_read_ffscript; break;
    default: return;
    }

    Q255Section q;
    q.data = s.data.empty() ? NULL : &s.data[0];
    q.size = s.data.size();
    q.pos = 0;
    q.version = s.v;
    q.cversion = s.cv;
    q.meta = s.id == ID_FFSCRIPT && s.extra.size() == 2 ? s.extra[0] | (s.extra[1] << 8) : -1;
    q.keep = false;
    q.header = &header;
    const int ret = r(q);
    char b[160];
    snprintf(b, sizeof(b), "%s%s v%d: %s (%d of %d bytes)", g_walk_report.empty() ? "" : "; ", sec_name(s.id).c_str(),
             (int)s.v, ret == 0 && !q.failed && q.pos == q.size ? "walks" : "DOESN'T WALK", (int)q.pos, (int)q.size);
    g_walk_report += b;
}

bool quest_has_scripts()
{
    if(zasm30_stream_len > 1)
        return true;

    ffscript **tables[] = { ffscripts, itemscripts, guyscripts, wpnscripts, screenscripts };
    const int sizes[] = { 512, 256, 256, 256, 256 };

    for(int t = 0; t < 5; ++t)
        for(int i = 0; i < sizes[t]; ++i)
            if(tables[t][i] && tables[t][i][0].command != 0xFFFF)
                return true;

    for(int i = 0; i < NUMSCRIPTGLOBAL; ++i)
        if(globalscripts[i] && globalscripts[i][0].command != 0xFFFF)
            return true;

    for(int i = 0; i < 3; ++i)
        if(linkscripts[i] && linkscripts[i][0].command != 0xFFFF)
            return true;

    return false;
}

// One section, from the newest format to the build's.
bool down_section(Sec &s, const Zq30Format &F, std::string &why)
{
    const int k = section_index(s.id);

    if(k < 0)
        return refuse(why, s, 0, "a section this build doesn't know");

    const int to = F.v[k];
    const int weap_v = F.v[S_WEAP_DATA];

    if(s.id == ID_RULES)
    {
        s.extra.clear();
        put32(s.extra, (dword)F.v[S_COMPATRULE]);
    }

    // the scripts' metadata is laid out as its version (the extra word) says: 7 to 6 leaves out
    // each script's info and setup text, 6 to 5 lays its attribute labels out as three fixed lists
    // (q255_ffscript_meta_spans finds them)
    if(s.id == ID_FFSCRIPT && s.extra.size() == 2 && le16(s.extra, 0) != F.v[S_METADATA])
    {
        std::vector<size_t> meta_v_at;
        std::vector<std::pair<size_t, size_t> > spans;

        std::vector<std::pair<size_t, size_t> > attrs;
        std::vector<size_t> arg3_at;
        const int want = F.v[S_METADATA];
        const bool walked = le16(s.extra, 0) == 7 &&
            q255_ffscript_meta_spans(s.data.empty() ? NULL : &s.data[0], s.data.size(), s.v, meta_v_at, spans, &attrs, &arg3_at);

        // before 24 (pr.21) commands have no third argument: it goes, when it is 0 (commands
        // that use it came with 24)
        if(walked && s.v >= 24 && s.v < 27 && F.v[k] < 24)
            for(size_t i = 0; i < arg3_at.size(); ++i)
            {
                if(le32(s.data, arg3_at[i]))
                    return refuse(why, s, F.v[k], "a script command uses a third argument, which that format has no room for");

                spans.push_back(std::make_pair(arg3_at[i], arg3_at[i] + 4));
            }

        // no script holds a meta at all: any layout reads the section alike
        if(walked && meta_v_at.empty() && spans.empty())
        {
            s.extra.clear();
            put16(s.extra, (word)F.v[S_METADATA]);
        }
        else if(!walked || want < 5 || want > 6 || (want == 5 && attrs.size() != meta_v_at.size()))
        {
            char b[96];
            snprintf(b, sizeof(b), "its scripts' metadata layout %d to %d isn't written yet", (int)le16(s.extra, 0),
                     F.v[S_METADATA]);
            return refuse(why, s, F.v[k], b);
        }

        // every change in file order: a meta_v word set to the layout, a span left out (layout 7's
        // info and setup) or, for layout 5, an attribute label list laid out as 10, 8 and 8 labels
        // with their help (attributes, attribytes, attrishorts; labels past those are editor text
        // the layout has no room for)
        struct Change
        {
            size_t at, end;
            int kind;       // 0 meta_v, 1 leave out, 2 label list
        };

        std::vector<Change> ch;

        for(size_t i = 0; i < meta_v_at.size(); ++i)
        {
            Change c = { meta_v_at[i], meta_v_at[i] + 2, 0 };
            ch.push_back(c);
        }

        for(size_t i = 0; i < spans.size(); ++i)
        {
            Change c = { spans[i].first, spans[i].second, 1 };
            ch.push_back(c);
        }

        for(size_t i = 0; want == 5 && i < attrs.size(); ++i)
        {
            Change c = { attrs[i].first, attrs[i].second, 2 };
            ch.push_back(c);
        }

        for(size_t i = 1; i < ch.size(); ++i)
            for(size_t j = i; j > 0 && ch[j].at < ch[j - 1].at; --j)
                std::swap(ch[j], ch[j - 1]);

        std::vector<byte> out;
        size_t from = 0;

        for(size_t i = 0; i < ch.size(); ++i)
        {
            const Change &c = ch[i];

            if(c.at < from)
                return refuse(why, s, F.v[k], "its scripts' metadata isn't laid out as expected");

            out.insert(out.end(), s.data.begin() + from, s.data.begin() + c.at);

            if(c.kind == 0)
                put16(out, (word)want);
            else if(c.kind == 2)
            {
                // the list: a count, then each label (a byte count) and help (a word count)
                size_t at = c.at + 2;
                const size_t n = le16(s.data, c.at);

                for(size_t q = 0; q < 26; ++q)
                {
                    if(q < n && at < c.end)
                    {
                        const size_t ll = s.data[at];
                        const size_t hl = le16(s.data, at + 1 + ll);
                        out.insert(out.end(), s.data.begin() + at, s.data.begin() + at + 1 + ll + 2 + hl);
                        at += 1 + ll + 2 + hl;
                    }
                    else
                    {
                        out.push_back(0);
                        put16(out, 0);
                    }
                }
            }

            from = c.end;
        }

        out.insert(out.end(), s.data.begin() + from, s.data.end());

        if(le16(s.extra, 0) != want)
        {
            s.data.swap(out);
            s.extra.clear();
            put16(s.extra, (word)want);
        }
    }

    if(!zq30_maps_step(s.id, s.v, to, s.data, why))
        return false;

    // a section the newest save wrote in an older format than the build's (3.0 writes scripts last
    // compiled by an old compiler in the old layout): the build reads it as it is
    if(to < s.v)
    {
        bool ok = false;

        switch(k)
        {
        case S_COMBOS:
        {
            std::vector<byte> out;
            std::string w;

            if(to < 45 || !zq30_combos_down(s.data, s.v, (word)to, weap_v, out, w))
                return refuse(why, s, to, w.empty() ? "not written yet" : w.c_str());

            s.data.swap(out);
            ok = true;
            break;
        }

        case S_RULES:
            // 18 added the compile settings after the rules
            if(s.v == 18 && to == 17)
            {
                if(s.data.size() < 106 || s.data.size() != 106 + 6 * (size_t)le16(s.data, 104))
                    return refuse(why, s, to, "its compile settings aren't laid out as expected");

                if(le16(s.data, 104))
                    return refuse(why, s, to, "it has compile settings, which this build doesn't have");

                s.data.resize(100);
                ok = true;
            }

            break;

        case S_INITDATA: ok = whole_section(zq_tape_init, s, to, weap_v, why); if(!ok) return false; break;
        case S_MISC: ok = whole_section(zq_tape_misc, s, to, weap_v, why); if(!ok) return false; break;
        case S_STRINGS: ok = whole_section(zq_tape_strings, s, to, weap_v, why); if(!ok) return false; break;
        case S_SUBSCREEN: ok = whole_section(zq_tape_subscreens, s, to, weap_v, why); if(!ok) return false; break;
        case S_LINKSPRITES: ok = whole_section(zq_tape_link, s, to, weap_v, why); if(!ok) return false; break;
        case S_DMAPS:
            if(to < 25 && !g_music_read)
                return refuse(why, s, to, "its music objects (AMUS) couldn't be read");

            g_prep = to < 25 && s.v >= 25 ? prep_dmap_music : NULL;
            g_prep = zq30_dmap_prep(g_prep, s.v, to);
            g_music_error.clear();
            ok = counted_records(zq_tape_dmap, s, to, weap_v, why);
            g_prep = NULL;

            if(ok && !g_music_error.empty())
                return refuse(why, s, to, g_music_error.c_str());

            if(!ok) return false;
            break;
        case S_GUYS: ok = guy_records(s, to, weap_v, why); if(!ok) return false; break;
        case S_ITEMS: ok = item_records(s, to, weap_v, why); if(!ok) return false; break;
        case S_MAPS: ok = map_records(s, to, weap_v, why); if(!ok) return false; break;

        case S_ZINFO: ok = zinfo_down(s, to, F.last_n < 129 ? 183 : 0, why); if(!ok) return false; break;

        case S_WEAPONS:
        {
            // 9 (pr.166) moved each sprite's name into its record as a counted string; 8 has a
            // table of 64-byte names first, then the records (misc, CSets, frames, speed, type,
            // script, tile: 11 bytes each); qst_weapons.cpp
            if(s.v != 9 || to != 8 || s.data.size() < 2)
                break;

            const size_t count = le16(s.data, 0);
            std::vector<byte> names, recs;
            size_t at = 2;

            for(size_t q = 0; q < count && at < s.data.size(); ++q)
            {
                const size_t n = s.data[at];

                if(at + 1 + n + 11 > s.data.size())
                    return refuse(why, s, to, "a weapon sprite doesn't read as its format says");

                std::vector<byte> nm(64, 0);
                memcpy(&nm[0], &s.data[at + 1], n < 63 ? n : 63);
                names.insert(names.end(), nm.begin(), nm.end());
                recs.insert(recs.end(), s.data.begin() + at + 1 + n, s.data.begin() + at + 1 + n + 11);
                at += 1 + n + 11;
            }

            if(at != s.data.size() || recs.size() != count * 11)
                return refuse(why, s, to, "it has bytes past its last weapon sprite");

            std::vector<byte> out(s.data.begin(), s.data.begin() + 2);
            out.insert(out.end(), names.begin(), names.end());
            out.insert(out.end(), recs.begin(), recs.end());
            s.data.swap(out);
            ok = true;
            break;
        }

        case S_SFX:
        {
            // 9 (pr.160): a count, then each sound's type (0 none, 1 WAV, 2 OGG), name and data,
            // WAV as Allegro 5 holds it (depth, channel setup, rate, frames, signed samples).
            // 8: which of sounds 1-255 there are (32 bytes of bits), their 36-byte names, then each
            // as an old Allegro SAMPLE (bits, stereo, rate, priority, frames, loop, param, unsigned
            // samples). Upstream reads 8 into 9 by flipping the sign bit; this does it back.
            if(s.v != 9 || to != 8 || s.data.size() < 2)
                break;

            const size_t count = le16(s.data, 0);
            size_t at = 2;
            std::vector<byte> flags(32, 0), names, bodies;

            for(size_t q = 0; q < count; ++q)
            {
                const size_t id = q + 1;

                if(at + 2 > s.data.size())
                    return refuse(why, s, to, "a sound doesn't read as its format says");

                const byte type = s.data[at++];
                const size_t nl = s.data[at++];

                if(at + nl > s.data.size())
                    return refuse(why, s, to, "a sound doesn't read as its format says");

                std::vector<byte> nm(36, 0);
                memcpy(&nm[0], &s.data[at], nl < 35 ? nl : 35);
                at += nl;

                if(type == 0)
                    continue;

                if(type != 1)
                    return refuse(why, s, to, "an OGG sound, which format 8 has no room for");

                if(id > 255 || at + 10 > s.data.size())
                    return refuse(why, s, to, id > 255 ? "a sound past 255, which format 8 has no room for" :
                                  "a sound doesn't read as its format says");

                const byte depth = s.data[at], conf = s.data[at + 1];
                const dword freq = le32(s.data, at + 2), frames = le32(s.data, at + 6);
                at += 10;
                const int base = depth & ~8, channels = (conf >> 4) + (conf & 0xF);
                const bool is_unsigned = (depth & 8) != 0;

                if(base > 1 || channels < 1 || channels > 2)
                    return refuse(why, s, to, "a sound with more than 16 bits or two channels, which format 8 has no room for");

                const size_t bytes = (size_t)frames * channels * (base ? 2 : 1);

                if(at + bytes > s.data.size())
                    return refuse(why, s, to, "a sound doesn't read as its format says");

                flags[(id - 1) >> 3] |= (byte)(1 << ((id - 1) & 7));
                names.insert(names.end(), nm.begin(), nm.end());
                put32(bodies, base ? 16 : 8);
                put32(bodies, channels == 2 ? 1 : 0);
                put32(bodies, freq);
                put32(bodies, 128);     // priority, Allegro's default
                put32(bodies, frames);
                put32(bodies, 0);       // loop start
                put32(bodies, frames);  // loop end
                put32(bodies, 0);       // param

                // the old format stores the data as 16-bit words: an odd last byte isn't stored
                for(size_t b = 0; b < (bytes & ~(size_t)1); ++b)
                {
                    byte x = s.data[at + b];

                    // the sign bit: each byte of 8-bit samples, the high byte of 16-bit ones
                    if(!is_unsigned && (!base || (b & 1)))
                        x ^= 0x80;

                    bodies.push_back(x);
                }

                at += bytes;
            }

            if(at != s.data.size())
                return refuse(why, s, to, "it has bytes past its last sound");

            std::vector<byte> out(flags);
            out.insert(out.end(), names.begin(), names.end());
            out.insert(out.end(), bodies.begin(), bodies.end());
            s.data.swap(out);
            ok = true;
            break;
        }

        case S_MIDIS:
        {
            // 5 (pr.157): which tunes there are as a bit string, a count, then each tune's title
            // as a counted string; 4: 32 bytes of bits for 252 tunes and 36-byte titles. The rest
            // of each tune (start, loop, volume, flags, format, the MIDI: its divisions, then 32
            // tracks of a big-endian length and data) is alike.
            if(s.v != 5 || to != 4)
                break;

            Tape bt;
            TapeParser bp(s.data.empty() ? NULL : &s.data[0], s.data.size(), 0, &bt);
            bp.bitstr("bits", "tunes", TL_NONE);

            if(bp.bad || bp.pos + 2 > s.data.size())
                return refuse(why, s, to, "its tunes aren't laid out as expected");

            const std::vector<byte> bits = zq_bitstr_bits(bt.f[0].bytes);
            size_t at = bp.pos;
            const size_t count = le16(s.data, at);
            at += 2;
            std::vector<byte> flags(32, 0), body;

            for(size_t q = 0; q < count; ++q)
            {
                if(q / 8 >= bits.size() || !((bits[q / 8] >> (q & 7)) & 1))
                    continue;

                if(q >= 252)
                    return refuse(why, s, to, "a tune past 252, which format 4 has no room for");

                if(at + 2 > s.data.size())
                    return refuse(why, s, to, "a tune doesn't read as its format says");

                const size_t tl = le16(s.data, at);
                at += 2;

                if(at + tl + 16 + 2 > s.data.size())
                    return refuse(why, s, to, "a tune doesn't read as its format says");

                std::vector<byte> title(36, 0);
                memcpy(&title[0], &s.data[at], tl < 35 ? tl : 35);
                at += tl;
                const size_t start = at;
                at += 4 + 4 + 4 + 2 + 2 + 1 + 1 + 2;

                for(int c = 0; c < 32 && at + 4 <= s.data.size(); ++c)
                {
                    const size_t len = ((size_t)s.data[at] << 24) | ((size_t)s.data[at + 1] << 16) |
                                       ((size_t)s.data[at + 2] << 8) | (size_t)s.data[at + 3];
                    at += 4 + ((int32_t)len > 0 ? len : 0);
                }

                if(at > s.data.size())
                    return refuse(why, s, to, "a tune doesn't read as its format says");

                flags[q >> 3] |= (byte)(1 << (q & 7));
                body.insert(body.end(), title.begin(), title.end());
                body.insert(body.end(), s.data.begin() + start, s.data.begin() + at);
            }

            if(at != s.data.size())
                return refuse(why, s, to, "it has bytes past its last tune");

            std::vector<byte> out(flags);
            out.insert(out.end(), body.begin(), body.end());
            s.data.swap(out);
            ok = true;
            break;
        }

        case S_TILES:
            // 4 (pr.188) marks the format the .ztileset exports share; a quest's tiles read alike
            // in 3 and 4 (qst_tiles.cpp: only "section_version > 2" decides)
            ok = s.v == 4 && to == 3;
            break;

        case S_FFSCRIPT:
            // a quest with no scripts, 31 to 30 with the metadata layout kept (7): its slots are
            // laid out alike (31 adds fields to exported variables only)
            // 26 down to 22 (pr.77, 45, 21, 12): the slots and the section around them alike, but
            // for each command's third argument from 24 (left out with the metadata above)
            if(s.v == 26 && to >= 22 && to < 26)
                ok = true;
            else if(to == 30 && F.v[S_METADATA] >= 6 && !quest_has_scripts())
                ok = true;
            else
                return refuse(why, s, to, "its scripts can't be written in that format yet");

            break;

        default:
            break;
        }

        if(!ok)
            return refuse(why, s, to, "not written yet");

        s.v = (word)to;
    }

    // cversions: the build's own until 3.0 deprecated them (pr.98), the version again after
    s.cv = F.first_n < 98 ? (word)F.cv[k] : s.v;

    return true;
}

// our own program, as the version string's build metadata (zqn_basic.cpp's version_string_30)
std::string our_meta()
{
    std::string meta;
#ifdef ZPLAYER_WINDOW_TITLE
    for(const char *p = ZPLAYER_WINDOW_TITLE; *p; ++p)
    {
        char ch = *p;
        bool ok = (ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch == '.' || ch == '-';
        meta += ok ? ch : '-';
    }
#endif
    return meta;
}

// The header as the build writes it: its version string names the build's first prerelease (and
// this program as build metadata), "a nightly" (isStableRelease), before pr.92 the module name,
// before pr.98 the header's own cversion.
bool down_header(Sec &h, const Zq30Format &F, std::string &why)
{
    std::vector<byte> &d = h.data;
    // the version string is last (a length byte, then its characters): the 3.0 Nightly save's own,
    // "3.0.0" and this program as build metadata (zqn_basic.cpp's version_string_30)
    std::string meta = our_meta();
    std::string had = "3.0.0" + (meta.empty() ? std::string("") : "+" + meta);

    if(had.size() > 44)
        had.resize(44);

    const size_t fixed = 1 + 1 + 6 + 256 + 256 + 1024;     // nightly, zinfo, time zone, time, date, module

    if(d.size() < fixed + 1 + had.size() + 1)
    {
        why = "the header isn't laid out as expected";
        return false;
    }

    const size_t at = d.size() - 1 - had.size();

    if(d[at] != had.size() || memcmp(&d[at + 1], had.data(), had.size()) != 0)
    {
        why = "the header isn't laid out as expected";
        return false;
    }

    char num[32];
    snprintf(num, sizeof(num), "%d", F.first_n);
    std::string vs = std::string("3.0.0-prerelease.") + num + "+" + (meta.empty() ? std::string(F.date) : meta);

    if(vs.size() > 44)
        vs.resize(44);

    d.resize(at);
    d.push_back((byte)vs.size());
    d.insert(d.end(), vs.begin(), vs.end());
    d[at - 1] = 1;      // a nightly (isStableRelease: false)

    if(F.first_n < 92)
    {
        // the module the data came from, as 2.55 and 3.0 wrote it until modules were removed
        const size_t mod = at - fixed;
        memset(&d[mod], 0, 1024);
        static const char m[] = "modules/classic.zmod";
        memcpy(&d[mod], m, sizeof(m) - 1);
    }

    h.cv = F.first_n < 98 ? (word)F.cv[S_HEADER] : h.v;
    return true;
}

// The compat rule version of a quest made in 3.0, as its own save would store it; 0 for others.
int quest_compat()
{
    const ZqQuestPart *p = zq_find_part(ID_RULES);
    std::vector<byte> b;

    if(!p || zq_quest_file.zelda_version < 0x255 || q255_header_version[0] != 3 || !zq_own_part_bytes(*p, b) ||
       b.size() < 8 || le16(b, 0) < 17)
        return 0;

    return (int)le32(b, 4);
}

int save_as_format(int fmt, const char *path, std::string &why)
{
    if(fmt < 0 || fmt >= NFMT)
    {
        why = "no such build";
        return 3;
    }

    const Zq30Format &F = zq30_formats[fmt];

    // a quest made in 2.55 or later: never written in a format older than its own sections
    if(zq_quest_file.zelda_version >= 0x255)
    {
        std::string too_new;

        for(size_t i = 0; i < zq_quest_file.parts.size(); ++i)
        {
            const ZqQuestPart &p = zq_quest_file.parts[i];
            const int k = section_index(p.id);
            word v = 0, cv = 0;

            if(k <= 0 || !zq_part_versions(p, &v, &cv))
                continue;

            if(!F.v[k] || v > F.v[k])
                too_new += (too_new.empty() ? "" : ", ") + sec_name(p.id);
        }

        // rules decided in prerelease 242 or later, which an older build would forget
        const int compat = quest_compat();

        if(compat > 122 && compat > F.v[S_COMPATRULE] && zq_made_order_30() > run_order(fmt))
            too_new += (too_new.empty() ? "" : ", ") + sec_name(ID_RULES) + " (compat rule version " + std::to_string(compat) + ")";

        // the editor names in a .zinfo file beside the quest (zq_zinfo.h): its section version
        int side_v = 0;

        if(zq_zinfo_side(NULL, &side_v) && (!F.v[S_ZINFO] || side_v > F.v[S_ZINFO]))
            too_new += (too_new.empty() ? "" : ", ") + std::string("ZINF (its .zinfo file)");

        if(!too_new.empty())
        {
            why = "It holds parts in versions newer than " + format_name(fmt) + " holds: " + too_new;
            return 8;
        }
    }

    if(fmt == newest_format())
        return zq_save_newer(path, ZQ_NEWER_30, why);

    std::string tmp = std::string(path) + ".z30.tmp";
    remove(tmp.c_str());
    // the maps and rules as the build has them, if it has less than the newest one's
    g_newer_maps = F.v[S_MAPS] < 41 ? 41 : F.v[S_MAPS];
    g_newer_compat = F.v[S_COMPATRULE] < 122 ? 122 : F.v[S_COMPATRULE];
    int ret = zq_save_newer(tmp.c_str(), ZQ_NEWER_30, why);
    g_newer_maps = NEWEST_MAPS;
    g_newer_compat = NEWEST_COMPAT;

    if(ret)
    {
        remove(tmp.c_str());
        remove(zq_zinfo_path(tmp.c_str()).c_str());
        return ret;
    }

    // A quest that keeps its editor names beside it: the 3.0 Nightly save wrote them next to the
    // temporary file (zq_zinfo_path) as one ZINF section, unpacked (upstream's writezinfo). The
    // build's own ZQuest writes the same section to the same file, in its own ZINF version: it is
    // laid out again below with the quest's sections.
    const std::string side_tmp = zq_zinfo_path(tmp.c_str());
    Sec side;
    bool has_side = false;
    {
        std::vector<byte> b;
        FILE *sf = fopen(side_tmp.c_str(), "rb");

        if(sf)
        {
            byte buf[4096];
            size_t n;

            while((n = fread(buf, 1, sizeof(buf), sf)) > 0)
                b.insert(b.end(), buf, buf + n);

            fclose(sf);
            remove(side_tmp.c_str());
            has_side = true;

            if(b.size() < 12 || b.size() - 12 != le32(b, 8))
            {
                remove(tmp.c_str());
                why = "its .zinfo file couldn't be read back";
                return 3;
            }

            side.id = ((dword)b[0] << 24) | ((dword)b[1] << 16) | ((dword)b[2] << 8) | (dword)b[3];
            side.v = le16(b, 4);
            side.cv = le16(b, 6);
            side.data.assign(b.begin() + 12, b.end());
        }
    }

    File30 q;

    if(!read_file(tmp.c_str(), q))
    {
        remove(tmp.c_str());
        why = "the 3.0 Nightly file couldn't be read back";
        return 3;
    }

    remove(tmp.c_str());
    g_music_read = true;    // none: no music objects
    g_music.clear();

    for(size_t i = 0; i < q.secs.size(); ++i)
        if(q.secs[i].id == section_id(S_ADVMUSIC))
            g_music_read = read_music(q.secs[i].data);

    for(size_t i = 0; i < q.secs.size(); ++i)
        zq30_maps_read(q.secs[i].id, q.secs[i].v, q.secs[i].data);

    std::vector<Sec> kept;
    std::string fails;
    g_walk_report.clear();

    for(size_t i = 0; i < q.secs.size(); ++i)
    {
        Sec &s = q.secs[i];
        const int k = section_index(s.id);
        std::string w;

        if(k == S_HEADER)
        {
            if(!down_header(s, F, w))
                fails += (fails.empty() ? "" : "; ") + w;

            kept.push_back(s);
            continue;
        }

        // a section the build doesn't have: 3.0's music objects before pr.157, whose music the
        // DMaps and screens take back (prep_dmap_music, prep_screen_music)
        if(k >= 0 && !F.v[k])
        {
            if(k != S_ADVMUSIC && s.data.size() > 2 && (s.data[0] || s.data[1]))
                fails += (fails.empty() ? "" : "; ") + sec_name(s.id) + ": the build has no place for it";

            continue;
        }

        if(!down_section(s, F, w))
            fails += (fails.empty() ? "" : "; ") + w;
        else
            walk_check(s);

        kept.push_back(s);
    }

    if(has_side)
    {
        std::string w = "it isn't a ZINF section";

        if(side.id != section_id(S_ZINFO) || !down_section(side, F, w))
            fails += (fails.empty() ? "" : "; ") + w + " (its .zinfo file)";
    }

    if(!fails.empty())
    {
        why = "These parts can't be written as " + format_name(fmt) + " yet: " + fails;
        return 2;
    }

    q.secs.swap(kept);
    std::string out_tmp = std::string(path) + ".zqsave.tmp";
    remove(out_tmp.c_str());

    if(!write_file(out_tmp.c_str(), q))
    {
        remove(out_tmp.c_str());
        why = "The file couldn't be written.";
        return 3;
    }

    // the editor names' file beside the saved quest, as the build writes it: the section alone,
    // unpacked, first to a temporary file that then replaces it
    if(has_side)
    {
        const std::string side_path = zq_zinfo_path(path), side_out = side_path + ".zqsave.tmp";
        std::vector<byte> b;
        b.push_back((byte)(side.id >> 24));
        b.push_back((byte)(side.id >> 16));
        b.push_back((byte)(side.id >> 8));
        b.push_back((byte)side.id);
        put16(b, side.v);
        put16(b, side.cv);
        put32(b, (dword)side.data.size());
        b.insert(b.end(), side.data.begin(), side.data.end());
        FILE *sf = fopen(side_out.c_str(), "wb");
        bool ok = sf != NULL && fwrite(&b[0], 1, b.size(), sf) == b.size();

        if(sf && fclose(sf) != 0)
            ok = false;

        if(ok)
        {
            remove(side_path.c_str());
            ok = rename(side_out.c_str(), side_path.c_str()) == 0;
        }

        if(!ok)
        {
            remove(side_out.c_str());
            remove(out_tmp.c_str());
            why = "The quest's editor names couldn't be written to " + side_path + ".";
            return 7;
        }
    }

    remove(path);

    if(rename(out_tmp.c_str(), path) != 0)
    {
        remove(out_tmp.c_str());
        why = "The saved file couldn't replace the old one.";
        return 7;
    }

    return 0;
}

bool save_as_build(const zq_build &b, const char *path)
{
    std::string why;
    const int ret = save_as_format(b.tag, path, why);

    if(ret)
    {
        std::string a = why.size() > 300 ? why.substr(0, 300) + "..." : why;
        jwin_alert("Save Quest As", ("The quest couldn't be saved as " + b.name + ".").c_str(), a.c_str(), NULL, "O&K",
                   NULL, 'k', 0, lfont);
    }

    return ret == 0;
}

bool make_new_build(const zq_build &b)
{
    return zq30_new_quest(b, b.tag);
}

// the run whose section and compat rule versions are the quest's own (the newest such run), or the
// oldest run that holds them all
int format_of_parts()
{
    int exact = -1, holds = -1;
    const int compat = quest_compat();

    for(int f = 0; f < NFMT; ++f)
    {
        bool same = compat == zq30_formats[f].v[S_COMPATRULE], fits = compat <= zq30_formats[f].v[S_COMPATRULE];

        for(size_t i = 0; i < zq_quest_file.parts.size(); ++i)
        {
            const ZqQuestPart &p = zq_quest_file.parts[i];
            const int k = section_index(p.id);
            word v = 0, cv = 0;

            if(k <= 0 || !zq_part_versions(p, &v, &cv))
                continue;

            if(v != zq30_formats[f].v[k])
                same = false;

            if(v > zq30_formats[f].v[k])
                fits = false;
        }

        if(same)
            exact = f;

        if(fits && holds < 0)
            holds = f;
    }

    return exact >= 0 ? exact : holds;
}

} // namespace

int zq30_format_count()
{
    return NFMT;
}

int zq_newer_30_maps()
{
    return g_newer_maps;
}

int zq_newer_30_compat()
{
    return g_newer_compat;
}

int zq_rule_30_since(int rule)
{
    // upstream's 5e80a9f51 (prerelease 242), e068f74a4 (243), 2e9025732 (244), and 467dc6ad0 and
    // 52b2314a6 (245)
    static const int since[5] = { 123, 124, 125, 126, 126 };
    return rule >= 492 && rule <= 496 ? since[rule - 492] : 0;
}

int zq30_save_as(int fmt, const char *path, std::string &why)
{
    return save_as_format(fmt, path, why);
}

const char *zq30_format_first(int fmt)
{
    return fmt >= 0 && fmt < NFMT ? zq30_formats[fmt].first : "";
}

const char *zq30_format_last(int fmt)
{
    return fmt >= 0 && fmt < NFMT ? zq30_formats[fmt].last : "";
}

bool zq30_format_has_cambria(int fmt)
{
    // upstream added Cambria to File > New on 2024-12-31 (bc449928e): prerelease 84 on
    // (its files are Git LFS objects upstream's history doesn't hold: the 3.0 Nightly one stands in)
    return fmt >= 0 && fmt < NFMT && (*zq30_formats[fmt].cambria || zq30_formats[fmt].last_n >= 84);
}

// File > New's tilesets in the run's last build: 0 Classic, 1 Cambria (a git blob, "" none)
const char *zq30_format_tileset(int fmt, int which)
{
    return fmt >= 0 && fmt < NFMT ? (which == 1 ? zq30_formats[fmt].cambria : zq30_formats[fmt].classic) : "";
}

int zq30_format_compat(int fmt)
{
    return fmt >= 0 && fmt < NFMT ? zq30_formats[fmt].v[S_COMPATRULE] : 0;
}

int zq30_format_init_version(int fmt)
{
    return fmt >= 0 && fmt < NFMT ? zq30_formats[fmt].v[S_INITDATA] : 0;
}

const char *zq30_format_date(int fmt)
{
    return fmt >= 0 && fmt < NFMT ? zq30_formats[fmt].date : "";
}

// The oldest run Save As and New are done for: every run from it to the newest has a way down for
// each of its sections (checked for all 89 runs, prerelease 1 on: Save As and New, each opened
// again; with zq_builds_30_maps.cpp's map, DMap and palette steps).
const char *const OLDEST_OFFERED = "2023-11-12";

// Orders within the 3.0 builds (gen 0x300 only compares with itself): the prerelease number,
// 1 to 247; our 3.0 Nightly (what 247 writes) is 248. A catalog entry stands for its run of
// builds and takes the run's last number, so a quest made in any build of the run is offered it;
// the newest run is our 3.0 Nightly's.
static const long ORDER_NIGHTLY = 248;

static long run_order(int f)
{
    return f == newest_format() ? ORDER_NIGHTLY : (long)zq30_formats[f].last_n;
}

// The order of upstream's 3.0.0-prerelease.n (1 to 247; 248: our 3.0 Nightly), whether or not
// the catalog lists its run: what the 3.0 interface profiles sort by.
long zq30_order_of_prerelease(int n)
{
    return (long)n;
}

void zq_builds_30(std::vector<zq_build> &out)
{
    for(int f = 0; f < NFMT; ++f)
    {
        if(strcmp(zq30_formats[f].date, OLDEST_OFFERED) < 0)
            continue;

        zq_build b;
        b.name = format_name(f);
        b.order = run_order(f);
        b.gen = 0x300;
        b.tag = f;
        b.save_as = save_as_build;
        b.make_new = make_new_build;
        out.push_back(b);
    }
}

long zq_made_order_30()
{
    if(zq_quest_file.zelda_version < 0x255 || q255_header_version[0] != 3)
        return -1;

    // the quest's own prerelease number, as its header names it ("3.0.0-prerelease.N+...")
    const char *p = strstr(q255_header_version_text.c_str(), "prerelease.");
    const int n = p ? atoi(p + 11) : 0;

    if(n >= 1 && n < ORDER_NIGHTLY)
        return zq30_order_of_prerelease(n);

    // no number (our 3.0 Nightly's own saves, "3.0.0+..."): the run its section versions are,
    // by its first number
    int f = format_of_parts();

    if(f < 0)
        f = newest_format();

    return f == newest_format() ? ORDER_NIGHTLY : (long)zq30_formats[f].first_n;
}

// -qst-save-as-build "<name>" in.qst out.qst report.txt (tests): loads the quest and saves it as
// that 3.0 build, without the dialogs. -qst-save-as-build list report.txt: the builds.
int zq_builds_30_cli(int argc, char **argv, int at)
{
    extern bool skip_quest_password;
    extern bool zq_batch_load;
    skip_quest_password = true;
    zq_batch_load = true;

    if(argc > at + 2 && !strcmp(argv[at + 1], "list"))
    {
        FILE *out = fopen(argv[at + 2], "w");

        for(int f = 0; out && f < NFMT; ++f)
            fprintf(out, "%s\t%s\t%s\t%d\n", format_name(f).c_str(), zq30_formats[f].first, zq30_formats[f].last,
                    zq30_formats[f].count);

        if(out)
            fclose(out);

        return 0;
    }

    // -qst-save-as-build new "<name>" 0|1 out.qst report.txt: File > New in that build (0 Classic,
    // 1 Cambria; bug fixes on, the tileset's own rules), saved as that build
    if(argc > at + 5 && !strcmp(argv[at + 1], "new"))
    {
        int fmt = -1;

        for(int f = 0; f < NFMT; ++f)
            if(format_name(f) == argv[at + 2] || !strcmp(zq30_formats[f].first, argv[at + 2]))
                fmt = f;

        std::string why = "no such 3.0 build";
        int ret = 3;

        if(fmt >= 0)
            why.clear();

        if(fmt >= 0 && zq30_new_from(fmt, format_name(fmt).c_str(), atoi(argv[at + 3]), 0, true, true, why))
            ret = save_as_format(fmt, argv[at + 4], why);

        FILE *out = fopen(argv[at + 5], "w");

        if(out)
        {
            fprintf(out, "new %s (%s): %s\nmade order %ld\n%s\n", argv[at + 2], atoi(argv[at + 3]) ? "Cambria" : "Classic",
                    ret == 0 ? "SAVED" : "NOT SAVED", zq_made_order_30(), why.c_str());

            if(!g_walk_report.empty())
                fprintf(out, "walk: %s\n", g_walk_report.c_str());

            fclose(out);
        }

        return ret == 0 ? 0 : 3;
    }

    if(argc <= at + 4)
        return 3;

    int fmt = -1;

    for(int f = 0; f < NFMT; ++f)
        if(format_name(f) == argv[at + 1] || !strcmp(zq30_formats[f].first, argv[at + 1]))
            fmt = f;

    int ret = 3;
    std::string why = "no such 3.0 build";
    long made = -1;

    if(fmt >= 0)
    {
        ret = load_quest(argv[at + 2], true, true);

        if(ret == qe_OK)
        {
            made = zq_made_order_30();
            why.clear();
            ret = save_as_format(fmt, argv[at + 3], why);
        }
        else
            why = "the quest didn't load";
    }

    FILE *out = fopen(argv[at + 4], "w");

    if(out)
    {
        fprintf(out, "%s as %s: %s\nmade order %ld\n%s\n", argv[at + 2], argv[at + 1], ret == 0 ? "SAVED" : "NOT SAVED",
                made, why.c_str());

        if(!g_walk_report.empty())
            fprintf(out, "walk: %s\n", g_walk_report.c_str());
        fclose(out);
    }

    return ret == 0 ? 0 : 3;
}
