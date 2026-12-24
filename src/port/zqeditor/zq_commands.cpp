// zq_commands.cpp - 3.0's jobs from the command line: ZQuest does one and closes, without a window.
//
//   -copy-qst in.qst out.qst                 opened and saved again, in the quest's own version
//   -unencrypt-qst in.qst out.qst            without the outer encoding
//   -uncompress-qst in.qst out.qst           without the compression as well
//   -package quest.qst "name"                File > Export > Package
//   -quick-assign quest.qst                  the quest's ZScript compiled and assigned as Quick Assign does,
//   -smart-assign quest.qst                  or as Smart Assign does
//   -export-strings in.qst out.tsv           -import-strings quest.qst in.tsv
//   -export-tiles in.qst out.ztileset page pages     -import-tiles quest.qst in.ztileset page
//   -export-combo in.qst out.zcombo first count      -import-combo quest.qst in.zcombo first
//   -export-guys in.qst out.guy              -import-guys quest.qst in.guy
//   -export-npc in.qst out.znpc number       -import-npc quest.qst in.znpc number
//   -export-doorset in.qst out.zdoors number         -import-doorset quest.qst in.zdoors number
//
// The names and arguments are upstream's (zq/commands.cpp). A job that changes a quest saves over it with a
// backup, as File > Save does. What went wrong is printed and in allegro.log; the exit code is 0 when it worked.
//
// Written for the port.

#include "precompiled.h" //always first

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "zc_alleg.h"
#include "zdefs.h"
#include "zquest.h"
#include "zq_class.h"
#include "qst.h"
#include "zq_exports.h"
#include "zq_q255_store.h"

extern bool zq_batch_load;
extern char *filepath;
extern int AutoBackupRetention;
int zq_save_own_format(const char *filename, bool encode, std::string &why);
int zq_compile_batch(const char *out, const char *mode, const char *report);
bool zq_package_quest_as(const char *quest, const char *as, std::string &where, std::string &why);

namespace
{

struct Job
{
    const char *name;
    int args;
    const char *usage;
    int kind;
};

enum { COPY, UNENCRYPT, UNCOMPRESS, PACKAGE, QUICK, SMART, OUT_STRINGS, IN_STRINGS, OUT_TILES, IN_TILES, OUT_COMBO, IN_COMBO, OUT_GUYS, IN_GUYS,
       OUT_NPC, IN_NPC, OUT_DOORS, IN_DOORS };

const Job jobs[] =
{
    { "-copy-qst", 2, "in.qst out.qst", COPY },
    { "-unencrypt-qst", 2, "in.qst out.qst", UNENCRYPT },
    { "-uncompress-qst", 2, "in.qst out.qst", UNCOMPRESS },
    { "-package", 2, "quest.qst \"name\"", PACKAGE },
    { "-quick-assign", 1, "quest.qst", QUICK },
    { "-smart-assign", 1, "quest.qst", SMART },
    { "-export-strings", 2, "in.qst out.tsv", OUT_STRINGS },
    { "-import-strings", 2, "quest.qst in.tsv", IN_STRINGS },
    { "-export-tiles", 4, "in.qst out.ztileset first_page pages", OUT_TILES },
    { "-import-tiles", 3, "quest.qst in.ztileset first_page", IN_TILES },
    { "-export-combo", 4, "in.qst out.zcombo first_combo count", OUT_COMBO },
    { "-import-combo", 3, "quest.qst in.zcombo first_combo", IN_COMBO },
    { "-export-guys", 2, "in.qst out.guy", OUT_GUYS },
    { "-import-guys", 2, "quest.qst in.guy", IN_GUYS },
    { "-export-npc", 3, "in.qst out.znpc number", OUT_NPC },
    { "-import-npc", 3, "quest.qst in.znpc number", IN_NPC },
    { "-export-doorset", 3, "in.qst out.zdoors number", OUT_DOORS },
    { "-import-doorset", 3, "quest.qst in.zdoors number", IN_DOORS }
};

void say(const std::string &text)
{
    printf("%s\n", text.c_str());
    fflush(stdout);
    al_trace("%s\n", text.c_str());
}

// The file's quest data as it is inside its encoding, to a file of its own.
bool copy_plain(const char *in, const char *out, bool compressed, std::string &why)
{
    int error = 0;
    char temp[2048];
    temp[0] = 0;

    if(!exists(in))
    {
        why = "there is no such file";
        return false;
    }

    PACKFILE *f = open_quest_file(&error, in, temp, true, true, false);

    if(!f)
    {
        why = "it can't be opened as a quest";
        return false;
    }

    PACKFILE *o = pack_fopen_password(out, compressed ? F_WRITE_PACKED : F_WRITE, "");
    bool good = o != NULL;

    if(o)
    {
        for(int c; good && (c = pack_getc(f)) != EOF;)
            good = pack_putc(c, o) == c;

        good = pack_fclose(o) == 0 && good;

        if(!good)
            delete_file(out);
    }

    pack_fclose(f);

    if(temp[0])
        delete_file(temp);

    if(!good)
        why = std::string(out) + " couldn't be written";

    return good;
}

// The open quest over its file (or to another one), in its own version, with a backup.
bool save(const char *path, std::string &why)
{
    ZqxBackup b;
    std::string w;

    if(AutoBackupRetention && exists(path) && !zqx_backup_start(path, zq255_quest_is_newer(), b, w))
        say("no backup was made: " + w);

    const bool ok = zq_save_own_format(path, true, why) == 0;
    zqx_backup_end(path, b, ok, AutoBackupRetention);

    if(!ok && why.empty())
        why = "it couldn't be saved";

    return ok;
}

bool compile(const char *quest, const char *mode, std::string &why)
{
    const std::string report = std::string(quest) + ".compile.txt";
    ZqxBackup b;
    std::string w;

    // (the quest's own folder, as when it is opened: its scripts folder is an include path)
    strncpy(filepath, quest, 2047);
    filepath[2047] = 0;

    if(AutoBackupRetention && !zqx_backup_start(quest, zq255_quest_is_newer(), b, w))
        say("no backup was made: " + w);

    const int ret = zq_compile_batch(quest, mode, report.c_str());
    zqx_backup_end(quest, b, ret == 0, AutoBackupRetention);

    if(FILE *f = fopen(report.c_str(), "r"))
    {
        char part[1024];

        while(fgets(part, sizeof(part), f))
            fputs(part, stdout);

        fclose(f);
        delete_file(report.c_str());
    }

    if(ret)
        why = ret == 2 ? "the quest's scripts aren't 2.55's or 3.0's" : "the scripts weren't compiled and assigned";

    return ret == 0;
}

bool work(const Job &j, char **a, std::string &why, std::string &note)
{
    if(j.kind == UNENCRYPT || j.kind == UNCOMPRESS)
        return copy_plain(a[0], a[1], j.kind == UNENCRYPT, why);

    const bool in = j.kind == IN_STRINGS || j.kind == IN_TILES || j.kind == IN_COMBO || j.kind == IN_GUYS || j.kind == IN_NPC || j.kind == IN_DOORS;

    if(in && !exists(a[1]))
    {
        why = std::string("there is no file ") + a[1];
        return false;
    }

    zq_batch_load = true;

    if(load_quest(a[0], true, true) != qe_OK)
    {
        why = "the quest didn't load";
        return false;
    }

    if(j.kind == COPY)
    {
        if(zq_save_own_format(a[1], true, why) == 0)
            return true;

        why = why.empty() ? "it couldn't be saved" : why;
        return false;
    }

    if(j.kind == PACKAGE)
    {
        const bool ok = zq_package_quest_as(a[0], a[1], note, why);
        return ok;
    }

    if(!zq255_quest_is_newer())
    {
        why = "this works with quests of 2.55 and 3.0 only";
        return false;
    }

    const int n = j.args > 2 ? atoi(a[2]) : 0, count = j.args > 3 ? atoi(a[3]) : 1;

    if(n < 0 || count < 1)
    {
        why = "the numbers can't be right";
        return false;
    }

    switch(j.kind)
    {
    case QUICK:       return compile(a[0], "quick", why);
    case SMART:       return compile(a[0], "smart", why);
    case OUT_STRINGS: return zqx_export_strings_tsv(a[1], why);
    case OUT_TILES:   return zqx_export_tiles(a[1], n, count, why);
    case OUT_COMBO:   return zqx_export_combo_pack(a[1], n, count, why);
    case OUT_GUYS:    return zqx_export_guys(a[1], why);
    case OUT_NPC:     return zqx_export_one(false, n, a[1], why);
    case OUT_DOORS:   return zqx_export_doors(a[1], n, 1, why);
    }

    bool ok = false;

    switch(j.kind)
    {
    case IN_STRINGS:  ok = zqx_import_strings_tsv(a[1], why, note); break;
    case IN_TILES:    ok = zqx_import_tiles(a[1], n * TILES_PER_PAGE, why, note); break;
    case IN_COMBO:    ok = zqx_import_combo_pack(a[1], n, 0, false, why, note); break;
    case IN_GUYS:     ok = zqx_import_guys(a[1], why, note); break;
    case IN_NPC:      ok = zqx_import_one(false, n, a[1], why, note); break;
    case IN_DOORS:    ok = zqx_import_doors(a[1], 0, 1, n, why, note); break;
    }

    return ok && save(a[0], why);
}

} // namespace

// The exit code of the job asked for, or -1 when there is none.
int zq_command_switches(int argc, char **argv)
{
    for(int i = 1; i < argc; ++i)
        for(size_t k = 0; k < sizeof(jobs) / sizeof(jobs[0]); ++k)
        {
            const Job &j = jobs[k];

            if(strcmp(argv[i], j.name))
                continue;

            if(i + j.args >= argc)
            {
                say(std::string("Usage: ") + j.name + " " + j.usage);
                return 1;
            }

            std::string why, note;
            const bool ok = work(j, argv + i + 1, why, note);
            say(std::string(j.name) + ": " + (ok ? "done" : "failed: " + why) + (ok && !note.empty() ? " (" + note + ")" : ""));
            return ok ? 0 : 1;
        }

    return -1;
}
