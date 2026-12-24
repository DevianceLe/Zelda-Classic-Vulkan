// ZQuest's File > Import and Export entries of 2.55 and 3.0 for parts of a quest: tile packs (.ztile),
// combo packs (.zcombo), 2.55's combo alias packs (.zalias), door sets (.zdoors) and the strings as a
// table (.tsv). What upstream's onExport_Tilepack and the rest of zq_files.cpp and their dialogs in
// zquest.cpp do; the files are written and read in zq_exports.cpp.
//
// Upstream's door set export writes the first set whatever is typed in; here it writes the sets asked
// for.
//
// Written for the port (no jwin or Allegro code).

#include "precompiled.h" //always first

#include <stdint.h>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_misc.h"
#include "zq_files.h"
#include "tiles.h"
#include "zsys.h"
#include "zq_ask.h"
#include "zq_exports.h"
#include "zq_q255.h"

extern bool saved;
// zq_files.cpp: what a file came to (note: what the user should know after it, why: what stopped it)
void zq_newer_file_done(bool saving, const char *path, bool ok, const std::string &why, const std::string &note);

namespace
{

ZqAskNum number(const char *label, int value, int lo, int hi)
{
    ZqAskNum n = { label, value, lo, hi, false };
    return n;
}

// The window's numbers and ticks; false: nothing is to be done.
bool ask_pack(const char *title, const char *text, const char *button, std::vector<ZqAskNum> &nums, std::vector<ZqAskCheck> *checks = NULL)
{
    restore_mouse();
    ZqAsk a;
    a.title = title;
    a.text = text;
    a.nums = nums;

    if(checks)
        a.checks = *checks;

    a.buttons.push_back(button);
    a.buttons.push_back("Cancel");

    if(zq_ask(a) != 0)
        return false;

    nums = a.nums;

    if(checks)
        *checks = a.checks;

    return true;
}

// "Save" with the first one and how many; first and count start at what was asked for last.
bool ask_range(const char *title, const char *text, int all, int &first, int &count)
{
    std::vector<ZqAskNum> n;
    n.push_back(number("First", first, 0, all - 1));
    n.push_back(number("Count", count, 1, all));

    if(!ask_pack(title, text, "Save...", n))
        return false;

    first = n[0].value;
    count = n[1].value;

    if(count > all - first)
        count = all - first;

    return true;
}

int done(bool saving, bool ok, const std::string &why, const std::string &note = "")
{
    if(ok && !saving)
        saved = false;

    zq_newer_file_done(saving, temppath, ok, why, note);
    refresh(rALL);
    return D_O_K;
}

int import_tiles(int dest)
{
    if(!getname("Load Tile Pack (.ztile)", "ztile", NULL, datapath, false))
        return D_O_K;

    std::string why, note;
    const bool ok = zqx_import_tiles(temppath, dest, why, note);

    if(ok)
        register_blank_tiles();

    return done(false, ok, why, note);
}

int import_combos(int dest, int skip, bool only_blank)
{
    if(!getname("Load Combo Pack (.zcombo)", "zcombo", NULL, datapath, false))
        return D_O_K;

    std::string why, note;
    const bool ok = zqx_import_combo_pack(temppath, dest, skip, only_blank, why, note);
    return done(false, ok, why, note);
}

int import_aliases(int dest)
{
    if(!getname("Load Combo Alias Pack (.zalias)", "zalias", NULL, datapath, false))
        return D_O_K;

    std::string why, note;
    const bool ok = zqx_import_aliases(temppath, dest, why, note);
    return done(false, ok, why, note);
}

} // namespace

// ---- tiles ----------------------------------------------------------------------------------------

int onExport_Tilepack()
{
    static int first = 0, count = 1;

    if(!ask_range("Save Tile Pack", "", zq_tile_limit(), first, count) ||
       !getname("Save Tile Pack (.ztile)", "ztile", NULL, datapath, false))
        return D_O_K;

    std::string why;
    const bool ok = zqx_export_tile_pack(temppath, first, count, why);
    return done(true, ok, why);
}

int onImport_Tilepack()
{
    return import_tiles(-1);
}

int onImport_Tilepack_To()
{
    static int dest = 0;
    std::vector<ZqAskNum> n(1, number("Starting at", dest, 0, zq_tile_limit() - 1));

    if(!ask_pack("Load Tile Pack To", "The pack's tiles go to this tile and those after it.", "Load...", n))
        return D_O_K;

    dest = n[0].value;
    return import_tiles(dest);
}

// ---- combos ---------------------------------------------------------------------------------------

int onExport_Combopack()
{
    static int first = 0, count = 1;

    if(!zq255_quest_is_newer() || !ask_range("Save Combo Pack", "", MAXCOMBOS, first, count) ||
       !getname("Save Combo Pack (.zcombo)", "zcombo", NULL, datapath, false))
        return D_O_K;

    std::string why;
    const bool ok = zqx_export_combo_pack(temppath, first, count, why);
    return done(true, ok, why);
}

int onImport_Combopack()
{
    static bool keep = false;

    if(!zq255_quest_is_newer())
        return D_O_K;

    std::vector<ZqAskNum> n;
    std::vector<ZqAskCheck> c(1);
    c[0].label = "Don't overwrite combos that aren't blank";
    c[0].on = keep;

    if(!ask_pack("Load Combo Pack (1:1)", "Each of the pack's combos goes to its own number.", "Load...", n, &c))
        return D_O_K;

    keep = c[0].on;
    return import_combos(-1, 0, keep);
}

int onImport_Combopack_To()
{
    static bool keep = false;
    static int dest = 0, skip = 0;

    if(!zq255_quest_is_newer())
        return D_O_K;

    std::vector<ZqAskNum> n;
    n.push_back(number("Starting at", dest, 0, MAXCOMBOS - 1));
    n.push_back(number("Skip", skip, 0, MAXCOMBOS - 1));
    std::vector<ZqAskCheck> c(1);
    c[0].label = "Don't overwrite combos that aren't blank";
    c[0].on = keep;

    if(!ask_pack("Load Combo Pack To", "The pack's combos go to the first number and those after it. With Skip, the quest's combos up to "
                 "that number stay as they are (0: none).", "Load...", n, &c))
        return D_O_K;

    dest = n[0].value;
    skip = n[1].value;
    keep = c[0].on;
    return import_combos(dest, skip, keep);
}

// ---- combo aliases --------------------------------------------------------------------------------

int onExport_Comboaliaspack()
{
    static int first = 0, count = 1;

    if(!ask_range("Save Combo Alias Pack", "", MAXCOMBOALIASES, first, count) ||
       !getname("Save Combo Alias Pack (.zalias)", "zalias", NULL, datapath, false))
        return D_O_K;

    std::string why;
    const bool ok = zqx_export_aliases(temppath, first, count, why);
    return done(true, ok, why);
}

int onImport_Comboaliaspack()
{
    return import_aliases(-1);
}

int onImport_Comboaliaspack_To()
{
    static int dest = 0;
    std::vector<ZqAskNum> n(1, number("Starting at", dest, 0, MAXCOMBOALIASES - 1));

    if(!ask_pack("Load Combo Alias Pack To", "The pack's combo aliases go to this alias and those after it.", "Load...", n))
        return D_O_K;

    dest = n[0].value;
    return import_aliases(dest);
}

// ---- door sets ------------------------------------------------------------------------------------

int onExport_Doorset()
{
    static int first = 0, count = 1;

    if(!door_combo_set_count)
    {
        zq_tell("Save Door Sets", "This quest has no door sets.");
        return D_O_K;
    }

    if(first >= door_combo_set_count)
        first = 0;

    if(count > door_combo_set_count)
        count = door_combo_set_count;

    if(!ask_range("Save Door Sets", "", door_combo_set_count, first, count) ||
       !getname("Save Door Sets (.zdoors)", "zdoors", NULL, datapath, false))
        return D_O_K;

    std::string why;
    const bool ok = zqx_export_doors(temppath, first, count, why);
    return done(true, ok, why);
}

int onImport_Doorset()
{
    static int first = 0, count = 1, dest = 0;
    std::vector<ZqAskNum> n;
    n.push_back(number("First", first, 0, MAXDOORCOMBOSETS - 1));
    n.push_back(number("Count", count, 1, MAXDOORCOMBOSETS));
    n.push_back(number("Dest", dest, 0, MAXDOORCOMBOSETS - 1));

    if(!ask_pack("Load Door Sets", "First is the number the first of them had in the quest the file is from, Dest the one it gets in this "
                 "quest.", "Load...", n))
        return D_O_K;

    first = n[0].value;
    count = n[1].value;
    dest = n[2].value;

    if(!getname("Load Door Sets (.zdoors)", "zdoors", NULL, datapath, false))
        return D_O_K;

    std::string why, note;
    const bool ok = zqx_import_doors(temppath, first, count, dest, why, note);
    return done(false, ok, why, note);
}

// ---- strings as a table ---------------------------------------------------------------------------

int onExport_StringsTSV()
{
    if(!zq255_quest_is_newer() || !getname("Export Strings (.tsv)", "tsv", NULL, datapath, false))
        return D_O_K;

    std::string why;
    const bool ok = zqx_export_strings_tsv(temppath, why);
    return done(true, ok, why);
}

int onImport_StringsTSV()
{
    if(!zq255_quest_is_newer() || !getname("Import Strings (.tsv)", "tsv", NULL, datapath, false))
        return D_O_K;

    std::string why, note;
    const bool ok = zqx_import_strings_tsv(temppath, why, note);

    if(ok)
        rebuild_string_list();

    return done(false, ok, why, note);
}

// -qst-packs-test in.qst folder report.txt (zquest.cpp): each file written from the quest, read back into
// it at the same place, and written again: the two files are to be the same. With changed data where the
// file's place matters.
bool zq_packs_test(FILE *r, const std::string &dir)
{
    bool all = true;
    std::string why, note;
    const std::string a = dir + "/a", b = dir + "/b";

    struct Same
    {
        static bool files(const std::string &x, const std::string &y)
        {
            FILE *f = fopen(x.c_str(), "rb"), *g = fopen(y.c_str(), "rb");
            bool same = f && g;

            while(same)
            {
                const int c = fgetc(f), d = fgetc(g);
                same = c == d;

                if(c == EOF)
                    break;
            }

            if(f) fclose(f);
            if(g) fclose(g);
            return same;
        }
    };

#define STEP(name, call) { why.clear(); note.clear(); const bool ok = (call); all = all && ok; \
        fprintf(r, "%-26s %s%s%s\n", name, ok ? "ok" : "FAILED", (why.empty() && note.empty()) ? "" : ": ", ok ? note.c_str() : why.c_str()); }
#define SAME(name, ext) { const bool ok = Same::files(a + ext, b + ext); all = all && ok; fprintf(r, "%-26s %s\n", name, ok ? "the same" : "DIFFERENT"); }

    STEP("tiles saved", zqx_export_tile_pack((a + ".ztile").c_str(), 100, 300, why));
    STEP("tiles loaded 1:1", zqx_import_tiles((a + ".ztile").c_str(), -1, why, note));
    STEP("tiles saved again", zqx_export_tile_pack((b + ".ztile").c_str(), 100, 300, why));
    SAME("tiles", ".ztile");

    STEP("aliases saved", zqx_export_aliases((a + ".zalias").c_str(), 0, 60, why));
    STEP("aliases loaded to 500", zqx_import_aliases((a + ".zalias").c_str(), 500, why, note));
    STEP("aliases loaded 1:1", zqx_import_aliases((a + ".zalias").c_str(), -1, why, note));
    STEP("aliases saved again", zqx_export_aliases((b + ".zalias").c_str(), 0, 60, why));
    SAME("aliases", ".zalias");

    if(door_combo_set_count)
    {
        const int n = door_combo_set_count;
        STEP("door sets saved", zqx_export_doors((a + ".zdoors").c_str(), 0, n, why));
        STEP("door sets loaded", zqx_import_doors((a + ".zdoors").c_str(), 0, n, 0, why, note));
        STEP("last one after them", zqx_import_doors((a + ".zdoors").c_str(), n - 1, 1, n, why, note));
        fprintf(r, "%-26s %d, was %d\n", "door sets now", (int)door_combo_set_count, n);
        STEP("door sets saved again", zqx_export_doors((b + ".zdoors").c_str(), 0, n, why));
        // (the count of all the quest's sets in the head has changed: the last one goes again)
        door_combo_set_count = (word)n;
        STEP("door sets saved again", zqx_export_doors((b + ".zdoors").c_str(), 0, n, why));
        SAME("door sets", ".zdoors");
    }

    if(!zq255_quest_is_newer())
        return all;

    STEP("combos saved", zqx_export_combo_pack((a + ".zcombo").c_str(), 1, 700, why));
    STEP("combos loaded 1:1", zqx_import_combo_pack((a + ".zcombo").c_str(), -1, 0, false, why, note));
    STEP("combos saved again", zqx_export_combo_pack((b + ".zcombo").c_str(), 1, 700, why));
    SAME("combos", ".zcombo");
    STEP("combos, only blank ones", zqx_import_combo_pack((a + ".zcombo").c_str(), 60000, 60010, true, why, note));
    STEP("combos, again", zqx_import_combo_pack((a + ".zcombo").c_str(), 60000, 0, true, why, note));

    STEP("strings saved", zqx_export_strings_tsv((a + ".tsv").c_str(), why));
    STEP("strings loaded", zqx_import_strings_tsv((a + ".tsv").c_str(), why, note));
    STEP("strings saved again", zqx_export_strings_tsv((b + ".tsv").c_str(), why));
    SAME("strings", ".tsv");
#undef STEP
#undef SAME
    return all;
}
