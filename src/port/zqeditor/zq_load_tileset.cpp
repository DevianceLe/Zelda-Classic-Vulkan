// File > Load Tileset, as the builds from 2.55.0 to 3.0 prerelease 91 have it (upstream's TilesetWizard,
// load_tileset and what the loader's TILESET_ flags leave out): a new quest that starts from another
// quest's tiles, combos, sounds and everything else, without
//   - its maps: one empty map is left, every DMap is on it;
//   - its scripts: the slots, their names and the script text are empty, and no DMap, item, enemy,
//     screen, freeform combo, combo, subscreen or save menu names one (or keeps what it handed to one);
//   - its header: the password, title, author and versions.
// The bug fix rule templates are File > New's (zq_new_quest.cpp). The new quest is in the version the
// tileset is in; Save As offers the newer ones.
//
// The second window ("Configure"): the header, the rulesets and rules, and the number of maps.
//
// Written for the port (no jwin or Allegro code).

#include "precompiled.h" //always first

#include <allegro.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_page.h"
#include "qst.h"
#include "tiles.h"
#include "zsys.h"
#include "jwinfsel.h"
#include "zq_misc.h"
#include "zq_class.h"
#include "zq_files.h"
#include "q30_triggers.h"
#include "zq_q255.h"
#include "zq_q255_store.h"
#include "zq_autocombo.h"
#include "zq_compile.h"
#include "zq_exports.h"
#include "zq_new_quest.h"
#include "zq_tape.h"
#include "zq_ask.h"
#include "zq_ui_profile.h"

extern bool saved, first_save;
extern zquestheader header;
void reset_map_tabs();                                                                 // zquest.cpp
extern itemdata *itemsbuf;
extern std::vector<mapscr> TheMaps;
extern std::string zScript;
extern std::map<int, std::pair<std::string, std::string> > ffcmap, globalmap, itemmap;
void reset_scripts();                                                                  // qst.cpp
std::string zc_quest_built_with(int zelda_version, int build);                         // port/game/quest_version.cpp
int zq_ui_rules_250();                                                                 // zq_ui_profiles_250_dialogs.cpp
bool zq_edit_rules_newer(int category, bool *shown);                                   // zq_rules_editor.cpp
int onHeader();

bool zq255_item_records_all(std::vector<std::vector<byte> > &recs, int *version);      // zqw_items.cpp
bool zq255_item_commit(int i, const std::vector<byte> &rec, std::string &why);
bool zq255_guy_records_all(std::vector<std::vector<byte> > &recs, int *version);       // zqw_guys.cpp
bool zq255_guy_commit(int i, const std::vector<byte> &rec, std::string &why);
bool zq255_dmap_records_all(std::vector<std::vector<byte> > &recs, int *version);      // zqw_maps.cpp
bool zq255_dmap_commit(int i, const std::vector<byte> &rec, std::string &why);
bool zq255_screen_records_all(std::vector<std::vector<byte> > &recs, int *version, std::vector<int> *indices);
bool zq255_screen_fields_apply(int index, int version, std::vector<byte> &rec);
void zq255_map_as_new(int map);
bool zq255_init_record(std::vector<byte> &rec, int *version);                          // zqw_init.cpp
bool zq255_init_commit(const std::vector<byte> &rec, std::string &why);
bool zq255_subs_record(std::vector<byte> &rec, int *version);
bool zq255_subs_section(std::vector<byte> &body, int *version, std::string &why);
bool zq255_subs_put_section(const std::vector<byte> &body, std::string &why);
bool zq255_misc_record(std::vector<byte> &rec, int *version);                          // zqw_basic.cpp
bool zq255_misc_commit(const std::map<std::string, TapeField> &edits, std::string &why);

namespace
{

enum { TS_MAPS = 1, TS_SCRIPTS = 2, TS_HEADER = 4, TS_BUGFIX = 8, TS_SCR_BUGFIX = 16 };

typedef bool (*Schema)(TapeParser &, int);

bool read(Schema schema, int v, const std::vector<byte> &rec, Tape &t)
{
    TapeParser p(rec.empty() ? NULL : &rec[0], rec.size(), 0, &t);
    return schema(p, v) && !p.bad;
}

void write(Schema schema, int v, const Tape &t, std::vector<byte> &rec)
{
    Tape out;
    TapeParser p(&t, &out);
    schema(p, v);
    rec.clear();
    out.encode(rec);
}

bool ends(const std::string &s, const char *with)
{
    const size_t n = strlen(with);
    return s.size() >= n && s.compare(s.size() - n, n, with) == 0;
}

// What a field is to a script of its record: 0 nothing; 1 which script; 2 what it is started with.
int script_field(const TapeField &f)
{
    const size_t dot = f.key.rfind('.');
    std::string k = dot == std::string::npos ? f.key : f.key.substr(dot + 1);

    if(k == "inst")
        return 2;

    if(f.kind == TK_BLOB)
        return 0;

    if(k == "script" || ends(k, "_script"))
        return 1;

    if(k == "argc" || k == "instc")
        return 2;

    while(!k.empty() && isdigit((byte)k[k.size() - 1]))
        k.erase(k.size() - 1);

    return k == "initd" || ends(k, "_initd") ? 2 : 0;
}

// Takes every script off a record; how many it had. touched: something of it changed.
int strip(Tape &t, bool take, bool *touched)
{
    int n = 0;

    for(size_t i = 0; i < t.f.size(); ++i)
    {
        TapeField &f = t.f[i];
        const int what = script_field(f);

        if(!what)
            continue;

        n += what == 1 && f.value > 0;

        if(take && (f.value || !f.bytes.empty()))
        {
            f.value = 0;
            f.bytes.clear();
            f.width = f.kind == TK_BLOB ? 0 : f.width;
            *touched = true;
        }
    }

    return n;
}

typedef bool (*GetAll)(std::vector<std::vector<byte> > &, int *);
typedef bool (*Put)(int, const std::vector<byte> &, std::string &);

bool of_records(GetAll all, Put put, Schema schema, const char *what, bool take, int &n, std::string &why)
{
    std::vector<std::vector<byte> > recs;
    int v = 0;

    if(!all(recs, &v))
    {
        why = std::string("its ") + what + " can't be read";
        return false;
    }

    for(size_t i = 0; i < recs.size(); ++i)
    {
        Tape t;
        bool touched = false;
        std::string w;

        if(recs[i].empty())
            continue;

        if(!read(schema, v, recs[i], t))
        {
            why = std::string("its ") + what + " can't be read (number " + std::to_string(i) + ")";
            return false;
        }

        n += strip(t, take, &touched);

        if(!touched)
            continue;

        write(schema, v, t, recs[i]);

        if(!put((int)i, recs[i], w))
        {
            why = std::string("its ") + what + " can't be changed (number " + std::to_string(i) + "): " + w;
            return false;
        }
    }

    return true;
}

bool of_screens(bool take, int &n, std::string &why)
{
    std::vector<std::vector<byte> > recs;
    std::vector<int> at;
    int v = 0;

    if(!zq255_screen_records_all(recs, &v, &at))
    {
        why = "its screens can't be read";
        return false;
    }

    for(size_t i = 0; i < recs.size(); ++i)
    {
        Tape t;

        if(recs[i].empty())
            continue;

        if((zq255.screen_fields.count(at[i]) && !zq255_screen_fields_apply(at[i], v, recs[i])) || !read(zq_tape_screen, v, recs[i], t))
        {
            why = "its screens can't be read (number " + std::to_string(at[i]) + ")";
            return false;
        }

        const Tape was = t;
        bool touched = false;
        n += strip(t, take, &touched);

        for(size_t k = 0; touched && k < t.f.size(); ++k)
            if(script_field(t.f[k]) && (t.f[k].value != was.f[k].value || t.f[k].bytes != was.f[k].bytes))
                zq255.screen_fields[at[i]][t.f[k].key] = t.f[k];
    }

    return true;
}

// the save menus' options (their generic scripts), within misc data's bytes
bool of_save_menus(bool take, int &n, std::string &why)
{
    std::vector<byte> rec;
    int v = 0;
    Tape t;

    if(!zq255_misc_record(rec, &v) || v < 17)
        return true;

    if(!read(zq_tape_misc, v, rec, t))
    {
        why = "its misc data can't be read";
        return false;
    }

    TapeField *f = t.find("save_menus");

    if(!f || f->bytes.empty())
        return true;

    const std::vector<byte> &b = f->bytes;
    std::vector<byte> out(1, b[0]);
    size_t pos = 1;
    bool touched = false;

    for(int i = 0; i < b[0]; ++i)
    {
        if(pos >= b.size())
            break;

        out.push_back(b[pos]);

        if(b[pos++])        // (an empty menu)
            continue;

        Tape m;
        TapeParser p(&b[pos], b.size() - pos, 0, &m);

        if(!zq_tape_save_menu(p, v) || p.bad)
        {
            why = "its save menus can't be read";
            return false;
        }

        pos += p.pos;
        n += strip(m, take, &touched);
        std::vector<byte> one;
        write(zq_tape_save_menu, v, m, one);
        out.insert(out.end(), one.begin(), one.end());
    }

    if(!touched)
        return true;

    out.insert(out.end(), b.begin() + (pos < b.size() ? pos : b.size()), b.end());
    f->bytes = out;
    f->width = (int)out.size();
    std::map<std::string, TapeField> edits = zq255.misc_fields;
    edits["save_menus"] = *f;
    std::string w;

    if(zq255_misc_commit(edits, w))
        return true;

    why = "its save menus can't be changed: " + w;
    return false;
}

bool of_subscreens(bool take, int &n, std::string &why)
{
    std::vector<byte> rec;
    int v = 0;
    std::string w;

    if(!zq255_subs_record(rec, &v))
        return true;        // (2.53's subscreens have none)

    Tape t;
    bool touched = false;

    if(!zq255_subs_section(rec, &v, w) || !read(zq_tape_subscreens, v, rec, t))
    {
        why = "its subscreens can't be read";
        return false;
    }

    n += strip(t, take, &touched);

    if(!touched)
        return true;

    write(zq_tape_subscreens, v, t, rec);

    if(zq255_subs_put_section(rec, w))
        return true;

    why = "its subscreens can't be changed: " + w;
    return false;
}

void of_combos(bool take, int &n)
{
    for(int i = 0; i < MAXCOMBOS; ++i)
    {
        const Q30Combo *c = zq255.combos[i];

        if(!c)
            continue;

        const int had = (c->script > 0) + (c->lift_weap.script > 0) + (c->misc_weap.script > 0);
        bool any = had || !c->script_inst_raw.empty() || !c->lift_weap.inst_raw.empty() || !c->misc_weap.inst_raw.empty();

        for(int q = 0; q < 8; ++q)
            any = any || c->initd[q] || c->lift_weap.initd[q] || c->misc_weap.initd[q];

        n += had;

        if(!take || !any)
            continue;

        Q30Combo *x = new Q30Combo(*c);
        x->script = 0;
        x->lift_weap.script = x->misc_weap.script = 0;
        x->script_inst_raw.clear();
        x->lift_weap.inst_raw.clear();
        x->misc_weap.inst_raw.clear();

        for(int q = 0; q < 8; ++q)
            x->initd[q] = x->lift_weap.initd[q] = x->misc_weap.initd[q] = 0;

        q30_combo_store(i, x);
    }
}

// init data: how the generic, global and Hero scripts start (scripts), what screens' scripts keep and
// the screen shown first (maps)
bool of_init(bool scripts, bool maps, std::string &why)
{
    static const char *const by_script[] = { "generic", "gen_doscript", "gen_exitstate", "gen_reloadstate", "gen_initd",
                                             "gen_eventstate", "gen_data", "gen_inst", "global_scripts", "hero_scripts" };
    std::vector<byte> rec;
    int v = 0;

    if(!zq255_init_record(rec, &v))
        return true;

    Tape t, now;

    if(!read(zq_tape_init, v, rec, t))
    {
        why = "its init data can't be read";
        return false;
    }

    for(size_t i = 0; i < t.f.size(); ++i)
    {
        TapeField f = t.f[i];
        bool gone = maps && f.key == "screen_data";

        for(size_t k = 0; scripts && k < sizeof(by_script) / sizeof(by_script[0]); ++k)
            gone = gone || f.key == by_script[k];

        if(gone)
            continue;       // (laid out again as an empty one)

        if(maps && (f.key == "last_map" || f.key == "last_screen"))
            f.value = 0;

        now.f.push_back(f);
    }

    std::vector<byte> out;
    write(zq_tape_init, v, now, out);
    std::string w;

    if(out == rec || zq255_init_commit(out, w))
        return true;

    why = "its init data can't be changed: " + w;
    return false;
}

// Every script the quest's data names, taken away or (take false) counted.
bool placed_scripts(bool take, int &n, std::string &why)
{
    n = 0;

    // ZQuest's own screens and items (2.53's have all there is here)
    for(size_t i = 0; i < TheMaps.size(); ++i)
        for(int m = 0; m < TheMaps[i].ffc_count(); ++m)
        {
            n += TheMaps[i].ffscript[m] > 0 && !zq255_quest_is_newer();

            if(!take || zq255_quest_is_newer())
                continue;

            TheMaps[i].ffscript[m] = 0;

            for(int q = 0; q < 8; ++q)
                TheMaps[i].initd[m][q] = 0;
        }

    if(!zq255_quest_is_newer())
    {
        for(int i = 0; i < MAXITEMS; ++i)
        {
            n += (itemsbuf[i].script > 0) + (itemsbuf[i].collect_script > 0);

            if(!take)
                continue;

            itemsbuf[i].script = itemsbuf[i].collect_script = 0;

            for(int q = 0; q < 8; ++q)
                itemsbuf[i].initiald[q] = 0;
        }

        return true;
    }

    if(!of_records(zq255_item_records_all, zq255_item_commit, zq_tape_item, "items", take, n, why) ||
       !of_records(zq255_guy_records_all, zq255_guy_commit, zq_tape_guy, "enemies", take, n, why) ||
       !of_records(zq255_dmap_records_all, zq255_dmap_commit, zq_tape_dmap, "DMaps", take, n, why) ||
       !of_screens(take, n, why) || !of_save_menus(take, n, why) || !of_subscreens(take, n, why))
        return false;

    of_combos(take, n);

    for(size_t i = 0; take && i < TheMaps.size(); ++i)
        for(int m = 0; m < TheMaps[i].ffc_count(); ++m)
        {
            TheMaps[i].ffscript[m] = 0;

            for(int q = 0; q < 8; ++q)
                TheMaps[i].initd[m][q] = 0;
        }

    return true;
}

bool clear_scripts(std::string &why)
{
    int n = 0;

    if(!placed_scripts(true, n, why))
        return false;

    if(zq255_quest_is_newer())
        return of_init(true, false, why) && (!zq_compile_available() || zq_compile_clear(why));

    reset_scripts();
    zScript.clear();

    for(std::map<int, std::pair<std::string, std::string> >::iterator i = ffcmap.begin(); i != ffcmap.end(); ++i)
        i->second.second.clear();

    for(std::map<int, std::pair<std::string, std::string> >::iterator i = itemmap.begin(); i != itemmap.end(); ++i)
        i->second.second.clear();

    for(std::map<int, std::pair<std::string, std::string> >::iterator i = globalmap.begin(); i != globalmap.end(); ++i)
        i->second.second = i->first ? "" : "~Init";

    return true;
}

bool clear_maps(std::string &why)
{
    static const byte no_regions[64] = { 0 };

    // (a newer quest's DMaps are whole records, which their scripts then come off; before the maps go, as
    // setMapCount2 puts ZQuest's own DMaps on the first map and nothing here would then know which weren't)
    if(zq255_quest_is_newer() && !zqx_dmaps_fit_maps(1, why))
        return false;

    if(map_count > 1 && !setMapCount2(1))
    {
        why = "its maps can't be taken away";
        return false;
    }

    Map.setCurrMap(0);
    Map.clearzcmap(0);
    zq255_map_as_new(0);

    for(int i = 0; i < MAPSCRS; ++i)
        Map.clearscr(i);

    if(zq255_quest_is_newer())
        zq_region_set_ids(0, no_regions);

    for(int i = 0; i < MAXDMAPS; ++i)
        DMaps[i].map = 0;

    reset_map_tabs();
    zinit.last_map = zinit.last_screen = 0;
    return of_init(false, true, why);
}

void clear_header()
{
    memset(header.title, 0, sizeof(header.title));
    memset(header.author, 0, sizeof(header.author));
    memset(header.version, 0, sizeof(header.version));
    memset(header.minver, 0, sizeof(header.minver));
    set_questpwd("", false);
    header.dirty_password = false;
}

// The open quest, just loaded, as a new one. False (why): it was left part way.
bool make_new(int flags, std::string &why)
{
    // (the maps first: the scripts of the screens that go with them needn't be taken off one by one)
    if((flags & TS_MAPS) && !clear_maps(why))
        return false;

    if((flags & TS_SCRIPTS) && !clear_scripts(why))
        return false;

    if(flags & TS_HEADER)
        clear_header();

    if((flags & (TS_BUGFIX | TS_SCR_BUGFIX)) && zq255_quest_is_newer() &&
       !zq_apply_rule_templates(((flags & TS_BUGFIX) ? zqrtCOMPAT : 0) | ((flags & TS_SCR_BUGFIX) ? zqrtZS_COMPAT : 0), why))
        return false;

    return true;
}

bool unpacked(const char *path)
{
    const char *ext = get_extension(path);
    return stricmp(ext, "qsu") == 0 || (strlen(ext) == 3 && ustrnicmp(ext, "qu", 2) == 0 && isdigit((byte)ext[2]));
}

// upstream's second page
void configure()
{
    ZqAsk a;
    a.title = "New Quest";
    a.text = "Configure your quest. All of this can be done later too, from the Quest menu.";
    a.buttons.push_back("Header");
    a.buttons.push_back("Rulesets");
    a.buttons.push_back("Rule Templates");
    a.buttons.push_back("Quest Rules");
    a.buttons.push_back("OK");
    ZqAskNum count = { "Map Count", map_count, 1, MAXMAPS2, false };
    a.nums.push_back(count);
    const bool newer = zq255_quest_is_newer();

    if(!newer)
        a.buttons.erase(a.buttons.begin() + 1, a.buttons.begin() + 3);      // (2.55's and 3.0's)

    for(;;)
    {
        const int k = zq_ask(a), what = k > 0 && !newer ? k + 2 : k;

        if(what == 0)
            onHeader();
        else if(what == 1)
            zq_pick_ruleset();
        else if(what == 2)
            zq_pick_rule_templates();
        else if(what == 3)
        {
            bool shown = false;

            if(!newer)
                zq_ui_rules_250();
            else
                zq_edit_rules_newer(-1, &shown);
        }
        else
            break;
    }

    int n = a.nums[0].value;

    if(n < map_count)
    {
        ZqAsk b;
        b.title = "Map Count";
        b.text = "Maps " + std::to_string(n + 1) + " to " + std::to_string(map_count) + " and all their screens go.";
        b.buttons.push_back("Remove them");
        b.buttons.push_back("Keep them");

        if(zq_ask(b) != 0)
            n = map_count;
    }

    if(n != map_count)
        setMapCount2(n);
}

int load_tileset()
{
    restore_mouse();

    if(checksave() == 0)
        return D_O_K;

    ZqAsk a;
    a.title = "Load Tileset";
    a.text = "Starts a new quest from another quest's tiles, combos, sounds and the rest of its data. The other quest itself "
             "doesn't change.";
    a.help = "The bug fixes are the rule templates of 2.55 and 3.0: they switch the rules off that keep old bugs.";
    ZqAskCheck checks[] = { { "Apply bug fixes", true }, { "Apply script bug fixes", true }, { "Clear tileset maps", false },
                            { "Clear tileset scripts", false }, { "Clear tileset header (title, author, password)", true } };
    a.checks.assign(checks, checks + 5);
    a.buttons.push_back("Choose the quest...");
    a.buttons.push_back("Cancel");

    if(zq_ask(a) != 0)
        return D_O_K;

    static EXT_LIST list[] =
    {
        { (char *)"Quest Files (*.qst)", (char *)"qst" },
        { (char *)"Quest Templates (*.zqt)", (char *)"zqt" },
        { (char *)"Unencrypted Quest Files (*.qsu)", (char *)"qsu" },
        { (char *)"All Files (*.*)", NULL },
        { NULL, NULL }
    };

    if(!getname("Load Tileset", NULL, list, datapath, false))
        return D_O_K;

    const int flags = (a.checks[0].on ? TS_BUGFIX : 0) | (a.checks[1].on ? TS_SCR_BUGFIX : 0) | (a.checks[2].on ? TS_MAPS : 0) |
                      (a.checks[3].on ? TS_SCRIPTS : 0) | (a.checks[4].on ? TS_HEADER : 0);
    const bool plain = unpacked(temppath);
    const int ret = load_quest(temppath, !plain, !plain);
    std::string why;
    const bool made = ret == qe_OK && make_new(flags, why);

    if(ret != qe_OK && ret != qe_cancel)
        zq_tell("Load Tileset", std::string("Unable to load ") + get_filename(temppath) + ": " + qst_error[ret] + ".");
    else if(ret == qe_OK && !made)
        zq_tell("Load Tileset", "The new quest isn't as you asked: " + why + ". Please start again, without that part cleared.");

    filepath[0] = 0;
    first_save = false;
    saved = ret != qe_OK;
    last_timed_save[0] = 0;
    setup_combo_animations();
    setup_combo_animations2();
    Map.setCurrMap(vbound(zinit.last_map, 0, map_count - 1));
    Map.setCurrScr(zinit.last_screen);
    Map.setCanPaste(false);
    Map.setCanUndo(false);
    rebuild_trans_table();
    rebuild_string_list();
    const std::string built = zc_quest_built_with(header.zelda_version, header.build);
    set_window_title((std::string(ZQ_WINDOW_NAME " - Untitled Quest") + (built.empty() ? "" : " (ZC " + built + ")")).c_str());
    refresh(rALL);
    zq_ui_follow_quest();

    if(made)
        configure();

    refresh(rALL);
    return D_O_K;
}

void add_actions()
{
    zq_ui_add_action("@load_tileset", load_tileset, 0);
}

zq_ui_registrar registrar(add_actions);

} // namespace

int onLoadTileset() { return load_tileset(); }

// -qst-tileset-test (zquest.cpp): the open quest as Load Tileset makes it with those flags (the bits
// above); the report says what was there and what is left. 0: nothing of what was to go is left.
int zq_tileset_test(int flags, const char *report)
{
    FILE *f = fopen(report, "w");

    if(!f)
        return 1;

    int bad = 0;

    for(int pass = 0; pass < 2; ++pass)
    {
        int n = 0, used = 0, on_maps = 0;
        std::string why;

        if(pass && !make_new(flags, why))
        {
            fprintf(f, "NOT MADE: %s\n", why.c_str());
            ++bad;
            break;
        }

        if(!placed_scripts(false, n, why))
        {
            fprintf(f, "NOT COUNTED: %s\n", why.c_str());
            ++bad;
        }

        for(size_t i = 0; i < TheMaps.size(); ++i)
            used += (TheMaps[i].valid & mVALID) != 0;

        for(int i = 0; i < MAXDMAPS; ++i)
            on_maps += DMaps[i].map != 0;

        int slots = 0;

        for(int t = 0; zq_compile_available() && t < ZQS_COUNT; ++t)
            for(std::map<int, std::string>::const_iterator i = zq_slot_names(t).begin(); i != zq_slot_names(t).end(); ++i)
                slots += !i->second.empty() && i->second != "~Init";

        fprintf(f, "%s: maps %d, screens used %d, DMaps not on map 1: %d; placed scripts %d, slots with a name %d, script text %d; title \"%s\", author \"%s\"\n",
                pass ? "after" : "before", map_count, used, on_maps, n, slots, (int)zScript.size(), header.title, header.author);

        if(!pass)
            continue;

        if(flags & TS_MAPS)
            bad += map_count != 1 || used || on_maps;

        if(flags & TS_SCRIPTS)
            bad += n || slots || !zScript.empty();

        if(flags & TS_HEADER)
            bad += header.title[0] || header.author[0];
    }

    fprintf(f, "%s\n", bad ? "NOT AS ASKED" : "as asked");
    fclose(f);
    return bad ? 2 : 0;
}
