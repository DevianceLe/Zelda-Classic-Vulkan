// ZQuest's own command line jobs and tests (-resave, -qst-...): each loads a quest, does one thing to it
// without the window, writes what came of it and ends the program. The comment above each says what it takes.
// zquest.cpp's main() asks here once everything is set up and before it opens a quest of its own; the
// larger groups are in files of their own (zq_commands.cpp, zq_exports.cpp, zq_builds_old.cpp, zq_builds_192.cpp).

#include "precompiled.h" //always first

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "zc_alleg.h"
#include "zdefs.h"
#include "tiles.h"
#include "qst.h"
#include "zsys.h"
#include "zquest.h"
#include "zq_class.h"
#include "zq_misc.h"
#include "zq_files.h"
#include "zq_tiles.h"
#include "zq_custom.h"
#include "zq_strings.h"
#include "zq_subscr.h"
#include "ffscript.h"
#include "zq_q255.h"
#include "zq_writers.h"
#include "zq_tile_refs.h"
#include "zq_exports.h"
#include "zq_ui_profile.h"
#include "zq_hotkeys.h"
#include "zq_flags.h"
#include "zq_options.h"
#include "zq_lists.h"
#include "zq_sounds.h"

// Returns when the command line asks for none of them.
void zq_test_switches(int argc, char **argv)
{
    // -qst-new-build <name> <out.qst> (port/zqeditor/zq_builds_192.cpp)
    {
        extern int zq_builds_192_switches(int argc, char **argv);
        int r = zq_builds_192_switches(argc, argv);

        if(r >= 0)
            exit(r);
    }

    // -resave in.qst out.qsu: load a quest, write it unencoded and exit
    // (compares what the Allegro and the port builds save).
    int resave_arg = used_switch(argc,argv,"-resave");

    if(resave_arg && argc>resave_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[resave_arg+1],true,true);
        al_trace("-resave load: %d, version 0x%x build %d\n", ret, header.zelda_version, header.build);

        if(ret == qe_OK)
            ret = save_unencoded_quest(argv[resave_arg+2],false);

        al_trace("-resave result: %d\n", ret);
        exit(ret == 0 ? 0 : 3);
    }

    // -copy-qst, -package, -export-strings and 3.0's other jobs (port/zqeditor/zq_commands.cpp)
    {
        extern int zq_command_switches(int argc, char **argv);
        int r = zq_command_switches(argc, argv);

        if(r >= 0)
            exit(r);
    }

    // -qst-export, -qst-import, -qst-timed-save (port/zqeditor/zq_exports.cpp)
    {
        extern int zqx_test_switches(int argc, char **argv);
        int r = zqx_test_switches(argc, argv);

        if(r >= 0)
            exit(r);
    }

    // -qst-build-save, -qst-build-new, -qst-build-list (port/zqeditor/zq_builds_old.cpp)
    {
        extern int zq_builds_old_switches(int argc, char **argv);
        int r = zq_builds_old_switches(argc, argv);

        if(r >= 0)
            exit(r);
    }

    // -qst-own-save in.qst out.qst: loads the quest and saves it in its own version, not
    // encoded (ZQ_OWN_SAVE_ALL=1: every part through its writer), as File > Save does
    int own_save_arg = used_switch(argc,argv,"-qst-own-save");

    if(own_save_arg && argc>own_save_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_save_own_format_ex(const char *filename, bool encode, bool all_parts, std::string &why);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[own_save_arg+1],true,true);
        std::string why;

        if(ret == qe_OK)
            ret = zq_save_own_format_ex(argv[own_save_arg+2], getenv("ZQ_OWN_SAVE_ENCODE") != NULL, getenv("ZQ_OWN_SAVE_ALL") != NULL, why);

        al_trace("-qst-own-save result: %d %s\n", ret, why.c_str());
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-map-count in.qst out.qst N [N2 ...]: Quest > Map Count set to N (then N2 ...), as
    // picking it there does (OK to its question about layers), then a save in the quest's own
    // version (the newer UI's list in that dialog takes no test keys)
    int mapcount_arg = used_switch(argc,argv,"-qst-map-count");

    if(mapcount_arg && argc>mapcount_arg+3)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_save_own_format_ex(const char *filename, bool encode, bool all_parts, std::string &why);
        extern void zq_test_map_count(int count);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[mapcount_arg+1],true,true);
        std::string why;

        if(ret == qe_OK)
        {
            for(int a = mapcount_arg+3; a < argc && atoi(argv[a]) > 0; ++a)
                zq_test_map_count(atoi(argv[a]));

            ret = zq_save_own_format_ex(argv[mapcount_arg+2], true, false, why);
        }

        al_trace("-qst-map-count result: %d %s\n", ret, why.c_str());
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-lens-edit-test in.qst out.qst screen show: the 2.55/3.0 screen data editor's Lens
    // "shows" layers set on one screen (index into TheMaps), then a save in its own version
    int lensedit_arg = used_switch(argc,argv,"-qst-lens-edit-test");

    if(lensedit_arg && argc>lensedit_arg+4)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_save_own_format_ex(const char *filename, bool encode, bool all_parts, std::string &why);
        extern bool zq255_test_lens_edit(int index, int show);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[lensedit_arg+1],true,true);
        std::string why;

        if(ret == qe_OK)
            ret = zq255_test_lens_edit(atoi(argv[lensedit_arg+3]), atoi(argv[lensedit_arg+4])) ?
                  zq_save_own_format_ex(argv[lensedit_arg+2], true, false, why) : 9;

        al_trace("-qst-lens-edit-test result: %d %s\n", ret, why.c_str());
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-ffc-test in.qst out.qst report.txt screen slot to: FFC `slot` (0-127) made on one screen as
    // Place + Edit does, pasted in the slot before it, the screen's FFCs pasted on screen `to`, that
    // undone and done again, then a save in the quest's own version, read again: each step's FFCs
    int ffctest_arg = used_switch(argc,argv,"-qst-ffc-test");

    if(ffctest_arg && argc>ffctest_arg+6)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_save_own_format_ex(const char *filename, bool encode, bool all_parts, std::string &why);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[ffctest_arg+1],true,true);
        std::string why;
        FILE *out = fopen(argv[ffctest_arg+3], "w");
        const int from = atoi(argv[ffctest_arg+4]), slot = atoi(argv[ffctest_arg+5]), to = atoi(argv[ffctest_arg+6]);
        auto list = [&](const char *what)
        {
            for(int w = 0; out && w < 2; ++w)
            {
                const mapscr &m = TheMaps[w ? to : from];
                fprintf(out, "%s, screen %d (%d slots):", what, w ? to : from, m.ffc_count());

                for(int k = 0; k < m.ffc_count(); ++k)
                    if(m.ffc_used(k))
                        fprintf(out, " %d[combo %d cset %d at %d,%d size %d,%d link %d flags %d d7 %d]", k, m.ffdata[k], m.ffcset[k], (int)(m.ffx[k]/10000),
                                (int)(m.ffy[k]/10000), m.ffwidth[k], m.ffheight[k], m.fflink[k], (int)m.ffflags[k], (int)m.initd[k][7]);

                fprintf(out, "\n");
            }
        };

        if(ret == qe_OK && (!out || from < 0 || to < 0 || (size_t)from >= TheMaps.size() || (size_t)to >= TheMaps.size() || slot < 1 || slot >= Q30_MAXFFCS))
            ret = 9;

        if(ret == qe_OK)
        {
            fprintf(out, "FFCs a screen can have: %d\n", zq_ffc_slots());
            list("as loaded");

            if(slot < zq_ffc_slots())
            {
                Map.setCurrMap(from/MAPSCRS);
                Map.setCurrScr(from%MAPSCRS);
                Map.CurrScr()->valid |= mVALID;
                Map.RoomForFFC(slot);
                mapscr &m = *Map.CurrScr();
                m.ffdata[slot] = 5;
                m.ffcset[slot] = 3;
                m.ffx[slot] = 480000;
                m.ffy[slot] = 640000;
                m.fflink[slot] = slot;      // (the FFC before it)
                m.ffflags[slot] = ffOVERLAY;
                m.initd[slot][7] = 70000;

                if(slot < MAXFFCS)
                    m.numff |= 1<<slot;

                Map.CopyFFC(slot);
                Map.PasteOneFFC(slot-1);
                list("made and pasted");
                Map.Copy();
                Map.setCurrMap(to/MAPSCRS);
                Map.setCurrScr(to%MAPSCRS);
                Map.PasteFFCombos();
                list("FFCs pasted");
                Map.Uhuilai();
                list("undone");
                Map.Uhuilai();
                list("done again");
            }

            ret = zq_save_own_format_ex(argv[ffctest_arg+2], true, false, why);
            fprintf(out, "saved: %d %s\n", ret, why.c_str());

            if(ret == 0 && (ret = load_quest(argv[ffctest_arg+2],true,true)) == qe_OK)
                list("read again");
        }

        if(out)
            fclose(out);

        al_trace("-qst-ffc-test result: %d %s\n", ret, why.c_str());
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-move-test in.qst out.qst report.txt steps: combos and tiles moved, copied and undone, with
    // what each step changed (zq_moved.cpp). Then a save in the quest's own version
    int movetest_arg = used_switch(argc,argv,"-qst-move-test");
    
    if(movetest_arg && argc>movetest_arg+4)
    {
        extern int zq_move_test(const char *in, const char *out, const char *report, const char *steps);
        int ret = zq_move_test(argv[movetest_arg+1],argv[movetest_arg+2],argv[movetest_arg+3],argv[movetest_arg+4]);
        al_trace("-qst-move-test result: %d\n", ret);
        exit(ret == 0 ? 0 : 3);
    }
    
    // -qst-page-test in.qst out.qst report.txt: what the keys of 2.55's and 3.0's tile and combo pages do
    // (zq_page_tools.cpp), a save in the quest's own version, and what comes back
    int pagetest_arg = used_switch(argc,argv,"-qst-page-test");

    if(pagetest_arg && argc>pagetest_arg+3)
    {
        extern int zq_page_test(const char *in, const char *out, const char *report);
        int ret = zq_page_test(argv[pagetest_arg+1],argv[pagetest_arg+2],argv[pagetest_arg+3]);
        al_trace("-qst-page-test result: %d\n", ret);
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-lists-test in.qst out.qst report.txt: what 3.0's list windows do with items, sprites, enemies,
    // DMaps, sounds and MIDIs (zq_lists.cpp), a save in the quest's own version, and what comes back
    // (ZQ_TEST_SOUNDS=a.wav;b.ogg: sound files to load, too)
    int liststest_arg = used_switch(argc,argv,"-qst-lists-test");

    if(liststest_arg && argc>liststest_arg+3)
    {
        extern int zq_lists_test(const char *in, const char *out, const char *report);
        int ret = zq_lists_test(argv[liststest_arg+1],argv[liststest_arg+2],argv[liststest_arg+3]);
        al_trace("-qst-lists-test result: %d\n", ret);
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-favs-test in.qst out.qst report.txt: the favorites, the lists' places and the map tabs as
    // the quest has them, some changed, a save in the quest's own version, and what comes back
    int favstest_arg = used_switch(argc,argv,"-qst-favs-test");

    if(favstest_arg && argc>favstest_arg+3)
    {
        extern int zq_favs_test(const char *in, const char *out, const char *report);
        int ret = zq_favs_test(argv[favstest_arg+1],argv[favstest_arg+2],argv[favstest_arg+3]);
        al_trace("-qst-favs-test result: %d\n", ret);
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-init-edit-test in.qst out.qst report.txt [edit]: the generic, global and Hero scripts'
    // starting values, the level states and the save menus as the quest has them, each written
    // again; with edit some of each set. Then a save in the quest's own version
    int initedit_arg = used_switch(argc,argv,"-qst-init-edit-test");

    if(initedit_arg && argc>initedit_arg+3)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_save_own_format_ex(const char *filename, bool encode, bool all_parts, std::string &why);
        extern int zq_init_scripts_test(FILE *out, bool edit, std::string &why);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[initedit_arg+1],true,true);
        std::string why;
        FILE *out = fopen(argv[initedit_arg+3], "w");

        if(ret == qe_OK && !out)
            ret = 9;

        if(ret == qe_OK)
            ret = zq_init_scripts_test(out, argc>initedit_arg+4 && !strcmp(argv[initedit_arg+4],"edit"), why);

        if(ret == qe_OK)
            ret = zq_save_own_format_ex(argv[initedit_arg+2], true, false, why);

        if(out)
        {
            fprintf(out, "result %d %s\n", ret, why.c_str());
            fclose(out);
        }

        al_trace("-qst-init-edit-test result: %d %s\n", ret, why.c_str());
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-fix-test in.qst out.qst report.txt: Tools > Fix Tools' changes and the two reports of
    // 2.55 and 3.0, then a save in the quest's own version
    int fixtest_arg = used_switch(argc,argv,"-qst-fix-test");

    if(fixtest_arg && argc>fixtest_arg+3)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_save_own_format_ex(const char *filename, bool encode, bool all_parts, std::string &why);
        extern int zq_fix_tools_test(FILE *out);
        extern void zq_reports_test(FILE *out);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[fixtest_arg+1],true,true);
        std::string why;
        FILE *out = fopen(argv[fixtest_arg+3], "w");

        if(ret == qe_OK && !out)
            ret = 9;

        if(ret == qe_OK)
        {
            zq_reports_test(out);
            ret = zq_fix_tools_test(out);
        }

        if(ret == qe_OK)
            ret = zq_save_own_format_ex(argv[fixtest_arg+2], true, false, why);

        if(out)
        {
            fprintf(out, "result %d %s\n", ret, why.c_str());
            fclose(out);
        }

        al_trace("-qst-fix-test result: %d %s\n", ret, why.c_str());
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-package-test in.qst report.txt: File > Export > Package of that quest (zq_package.cpp)
    int packagetest_arg = used_switch(argc,argv,"-qst-package-test");

    if(packagetest_arg && argc>packagetest_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern bool zq_package_quest(const char *quest, std::string &where, std::string &why);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[packagetest_arg+1],true,true);
        std::string where, why;

        if(ret == qe_OK && !zq_package_quest(argv[packagetest_arg+1], where, why))
            ret = 8;

        if(FILE *out = fopen(argv[packagetest_arg+2], "w"))
        {
            fprintf(out, "result %d %s\nfolder %s\n", ret, why.c_str(), where.c_str());
            fclose(out);
        }

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-tileset-test in.qst out.qst report.txt flags: that quest as File > Load Tileset makes a new one of it
    // (zq_load_tileset.cpp; flags: 1 no maps, 2 no scripts, 4 no header, 8 and 16 the bug fix templates), saved in
    // its own version, then opened again and looked at once more
    int tilesettest_arg = used_switch(argc,argv,"-qst-tileset-test");

    if(tilesettest_arg && argc>tilesettest_arg+4)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_tileset_test(int flags, const char *report);
        extern int zq_save_own_format_ex(const char *filename, bool encode, bool all_parts, std::string &why);
        skip_quest_password = true;
        zq_batch_load = true;
        char **a = argv + tilesettest_arg;
        int ret = load_quest(a[1],true,true);
        std::string why;

        if(ret == qe_OK)
            ret = zq_tileset_test(atoi(a[4]), a[3]) ? 100 : 0;

        if(ret == 0 && zq_save_own_format_ex(a[2], true, false, why) != 0)
            ret = 101;

        if(ret == 0)
        {
            ret = load_quest(a[2],true,true);
            const std::string again = std::string(a[3]) + ".again.txt";

            if(ret == qe_OK)
                ret = zq_tileset_test(0, again.c_str()) ? 102 : 0;
        }

        al_trace("-qst-tileset-test result: %d %s\n", ret, why.c_str());
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-zasm-test in.qst out.qst report.txt most: the first scripts of each type (that many) as ZASM text and
    // back (zq_compile.cpp's zq_zasm_test), then a save in the quest's own version, opened again and looked at once more
    int zasmtest_arg = used_switch(argc,argv,"-qst-zasm-test");

    if(zasmtest_arg && argc>zasmtest_arg+4)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_zasm_test(const char *report, int most);
        extern int zq_save_own_format_ex(const char *filename, bool encode, bool all_parts, std::string &why);
        skip_quest_password = true;
        zq_batch_load = true;
        char **a = argv + zasmtest_arg;
        int ret = load_quest(a[1],true,true);
        std::string why;

        if(ret == qe_OK)
            ret = zq_zasm_test(a[3], atoi(a[4])) ? 100 : 0;

        if(ret == 0 && zq_save_own_format_ex(a[2], true, false, why) != 0)
            ret = 101;

        if(ret == 0)
        {
            ret = load_quest(a[2],true,true);
            const std::string again = std::string(a[3]) + ".again.txt";

            if(ret == qe_OK)
                ret = zq_zasm_test(again.c_str(), atoi(a[4])) ? 102 : 0;
        }

        al_trace("-qst-zasm-test result: %d %s\n", ret, why.c_str());
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-packs-test in.qst folder report.txt [out.qst]: File > Import and Export's packs (zq_packs.cpp)
    // written, read back and written again in that folder, then a save in the quest's own version
    int packstest_arg = used_switch(argc,argv,"-qst-packs-test");

    if(packstest_arg && argc>packstest_arg+3)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_save_own_format_ex(const char *filename, bool encode, bool all_parts, std::string &why);
        extern bool zq_packs_test(FILE *r, const std::string &dir);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[packstest_arg+1],true,true);
        std::string why;
        FILE *out = fopen(argv[packstest_arg+3], "w");

        if(ret == qe_OK && !out)
            ret = 9;

        if(ret == qe_OK && !zq_packs_test(out, argv[packstest_arg+2]))
            ret = 8;

        if(ret == qe_OK && argc>packstest_arg+4)
            ret = zq_save_own_format_ex(argv[packstest_arg+4], true, false, why);

        if(out)
        {
            fprintf(out, "result %d %s\n", ret, why.c_str());
            fclose(out);
        }

        al_trace("-qst-packs-test result: %d %s\n", ret, why.c_str());
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-triggers-test in.qst report.txt: the combo triggers in words, to the clipboard and back, and in the
    // diagram of each screen (zq_screen_triggers.cpp)
    int triggerstest_arg = used_switch(argc,argv,"-qst-triggers-test");

    if(triggerstest_arg && argc>triggerstest_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_triggers_test(FILE *out);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[triggerstest_arg+1],true,true);
        FILE *out = ret == qe_OK ? fopen(argv[triggerstest_arg+2], "w") : NULL;
        int bad = -1;

        if(out)
        {
            bad = zq_triggers_test(out);
            fprintf(out, "result %d\n", bad);
            fclose(out);
        }

        al_trace("-qst-triggers-test result: load %d, %d\n", ret, bad);
        exit(bad == 0 ? 0 : 3);
    }

    // -qst-hotkeys-test report.txt: the hotkeys of 2.55 and 3.0 (zq_hotkeys.cpp), what each runs, and the
    // strings' control codes against the reader's
    int hotkeystest_arg = used_switch(argc,argv,"-qst-hotkeys-test");

    if(hotkeystest_arg && argc>hotkeystest_arg+1)
    {
        extern int zq_string_codes_test(FILE *out);
        FILE *out = fopen(argv[hotkeystest_arg+1], "w");
        int bad = -1;

        if(out)
        {
            bad = zq_hotkeys_test(out) + zq_string_codes_test(out);
            fprintf(out, "result %d\n", bad);
            fclose(out);
        }

        al_trace("-qst-hotkeys-test result: %d\n", bad);
        exit(bad == 0 ? 0 : 3);
    }

    // -qst-undo-test in.qst report.txt: undo and redo in steps, and the init data for tests
    int undotest_arg = used_switch(argc,argv,"-qst-undo-test");

    if(undotest_arg && argc>undotest_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_undo_test(FILE *out);
        extern int zq_test_init_check(FILE *out);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[undotest_arg+1],true,true);
        FILE *out = fopen(argv[undotest_arg+2], "w");

        if(ret == qe_OK && !out)
            ret = 9;

        if(ret == qe_OK)
        {
            const int a = zq_undo_test(out), b = zq_test_init_check(out);
            ret = a ? a : b;
        }

        if(out)
        {
            fprintf(out, "result %d\n", ret);
            fclose(out);
        }

        al_trace("-qst-undo-test result: %d\n", ret);
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-maze-edit-test in.qst out.qst index flags wipe exit p1 p2 p3 p4: the Maze Path dialogs'
    // settings on one 3.0 screen (onPath, onMazeOptions; flags 1 lost, 2 loopy), then a save in its
    // own version
    int mazeedit_arg = used_switch(argc,argv,"-qst-maze-edit-test");

    if(mazeedit_arg && argc>mazeedit_arg+10)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_save_own_format_ex(const char *filename, bool encode, bool all_parts, std::string &why);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[mazeedit_arg+1],true,true);
        std::string why;

        if(ret == qe_OK)
        {
            const int index = atoi(argv[mazeedit_arg+3]), wipe = atoi(argv[mazeedit_arg+5]);

            if(index >= 0 && (size_t)index < TheMaps.size())
                TheMaps[index].valid |= mVALID;     // (drawn on, if it was an unused screen)

            if(index < 0 || (size_t)index >= TheMaps.size() || zq255_screen_maze_wipe(index, wipe) != wipe ||
               zq255_screen_maze_wipe(index, -1) != wipe)
                ret = 9;
            else
            {
                mapscr &m = TheMaps[index];
                m.flags |= fMAZE;
                m.flags10 = (m.flags10&~3) | (atoi(argv[mazeedit_arg+4])&3);
                m.exitdir = atoi(argv[mazeedit_arg+6]);

                for(int i=0; i<4; ++i)
                    m.path[i] = atoi(argv[mazeedit_arg+7+i]);

                ret = zq_save_own_format_ex(argv[mazeedit_arg+2], true, false, why);
            }
        }

        al_trace("-qst-maze-edit-test result: %d %s\n", ret, why.c_str());
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-string-edit-test in.qst out.qst A B C: as the string editor's Clear on string A
    // and Copy B / Paste over C do (zq_strings.cpp), then a save in the quest's own version
    int stredit_arg = used_switch(argc,argv,"-qst-string-edit-test");

    if(stredit_arg && argc>stredit_arg+5)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_save_own_format_ex(const char *filename, bool encode, bool all_parts, std::string &why);
        extern void zq255_string_cleared(int i);
        extern void zq255_string_copied(int from, int to);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[stredit_arg+1],true,true);
        const int a = atoi(argv[stredit_arg+3]), b = atoi(argv[stredit_arg+4]), c = atoi(argv[stredit_arg+5]);
        std::string why;

        if(ret == qe_OK && a > 0 && b > 0 && c > 0 && a < msg_count && b < msg_count && c < msg_count)
        {
            word pos = MsgStrings[a].listpos;
            memset((void*)(&MsgStrings[a]), 0, sizeof(MsgStr));
            MsgStrings[a].x = 24;
            MsgStrings[a].y = 32;
            MsgStrings[a].w = 24*8;
            MsgStrings[a].h = 3*8;
            MsgStrings[a].listpos = pos;
            zq255_string_cleared(a);
            word cpos = MsgStrings[c].listpos;
            MsgStrings[c] = MsgStrings[b];
            MsgStrings[c].listpos = cpos;   // (the list keeps its order)
            zq255_string_copied(b, c);
            ret = zq_save_own_format_ex(argv[stredit_arg+2], true, false, why);
        }
        else if(ret == qe_OK)
            ret = 9;

        al_trace("-qst-string-edit-test result: %d %s\n", ret, why.c_str());
        exit(ret == 0 ? 0 : 3);
    }

    // -qst-capture-check in.qst report.txt: loads the quest and checks that the copy kept
    // of its parts (port/zqeditor/zq_sections.h) puts the decoded file back together exactly
    int capture_arg = used_switch(argc,argv,"-qst-capture-check");

    if(capture_arg && argc>capture_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_sections_check(const char *filename, const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[capture_arg+1],true,true);
        al_trace("-qst-capture-check load: %d, version 0x%x build %d\n", ret, header.zelda_version, header.build);

        if(ret == qe_OK)
            ret = zq_sections_check(argv[capture_arg+1],argv[capture_arg+2]);

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-rewrite-check in.qst report.txt: every part of the quest through its writer for
    // the version it was made in, compared with the original bytes (port/zqeditor/zq_writers.h)
    int rewrite_arg = used_switch(argc,argv,"-qst-rewrite-check");

    if(rewrite_arg && argc>rewrite_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_rewrite_check(const char *filename, const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[rewrite_arg+1],true,true);

        if(ret == qe_OK)
            ret = zq_rewrite_check(argv[rewrite_arg+1],argv[rewrite_arg+2]);

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-dump-hashes in.qst report.txt: one hash per part and per map screen
    // (port/zqeditor/zq_tests.cpp), to see what a save changed
    int dump_arg = used_switch(argc,argv,"-qst-dump-hashes");

    if(dump_arg && argc>dump_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_dump_hashes(const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[dump_arg+1],true,true);

        if(ret == qe_OK)
            ret = zq_dump_hashes(argv[dump_arg+2]);
        else
        {
            FILE *out = fopen(argv[dump_arg+2], "w");
            if(out) { fprintf(out, "LOAD FAILED: %d\n", ret); fclose(out); }
        }

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-compare a.qst b.qst report.txt: both quests part by part (port/zqeditor/zq_tests.cpp)
    int compare_arg = used_switch(argc,argv,"-qst-compare");

    if(compare_arg && argc>compare_arg+3)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_compare_quests(const char *a, const char *b, const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        exit(zq_compare_quests(argv[compare_arg+1],argv[compare_arg+2],argv[compare_arg+3]) == 0 ? 0 : 3);
    }

    // -qst-save-as-build: Save As or New in one of the 3.0 builds (port/zqeditor/zq_builds_30.cpp)
    int build30_arg = used_switch(argc,argv,"-qst-save-as-build");

    if(build30_arg)
    {
        extern int zq_builds_30_cli(int argc, char **argv, int at);
        exit(zq_builds_30_cli(argc, argv, build30_arg));
    }

    // -qst-save-newer in.qst out.qst 255|30 report.txt: Save As a newer version, without the
    // dialogs (zq_writers.h); the report says what was saved or why not
    int newer_arg = used_switch(argc,argv,"-qst-save-newer");

    if(newer_arg && argc>newer_arg+4)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[newer_arg+1],true,true);
        std::string why;
        int target = atoi(argv[newer_arg+3]) == 30 ? ZQ_NEWER_30 : ZQ_NEWER_255;
        // "255.<n>": as the 2.55 release 2.55.<n> (port/zqeditor/zq_builds_255.cpp)
        const char *release = strchr(argv[newer_arg+3], '.');

        if(target == ZQ_NEWER_255 && release)
            zq_newer_set_255_release(atoi(release + 1));

        if(ret == qe_OK)
            ret = zq_save_newer(argv[newer_arg+2], target, why);
        else
            why = "the quest didn't load";

        FILE *out = fopen(argv[newer_arg+4], "w");

        if(out)
        {
            fprintf(out, "%s as %s: %s\n%s\n", argv[newer_arg+1], zq_newer_target_name(target), ret == 0 ? "SAVED" : "NOT SAVED", why.c_str());
            fclose(out);
        }

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-tile-check in.qst report.txt: the file's TILE section, read on its own, against
    // ZQuest's tile buffer, the tiles past 65,519 above all (port/zqeditor/zq_tests.cpp)
    int tilecheck_arg = used_switch(argc,argv,"-qst-tile-check");

    if(tilecheck_arg && argc>tilecheck_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_tile_check(const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[tilecheck_arg+1],true,true);

        if(ret == qe_OK)
            ret = zq_tile_check(argv[tilecheck_arg+2]);
        else
        {
            FILE *out = fopen(argv[tilecheck_arg+2], "w");
            if(out) { fprintf(out, "LOAD FAILED: %d\n", ret); fclose(out); }
        }

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-tile-limit-test in.qst report.txt: tile numbers past 65,519 stop a 2.53-or-older
    // save, and a newer quest's count as changes (port/zqeditor/zq_tests.cpp)
    int tiletest_arg = used_switch(argc,argv,"-qst-tile-limit-test");

    if(tiletest_arg && argc>tiletest_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_tile_limit_test(const char *filename, const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[tiletest_arg+1],true,true);

        if(ret == qe_OK)
            ret = zq_tile_limit_test(argv[tiletest_arg+1],argv[tiletest_arg+2]);

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-roundtrip-check in.qst report.txt: saves the quest in its own version with every
    // record encoded by the writers, reloads it, and compares the data (zq_writers.h)
    int roundtrip_arg = used_switch(argc,argv,"-qst-roundtrip-check");

    if(roundtrip_arg && argc>roundtrip_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_roundtrip_check(const char *filename, const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[roundtrip_arg+1],true,true);

        if(ret == qe_OK)
            ret = zq_roundtrip_check(argv[roundtrip_arg+1],argv[roundtrip_arg+2]);
        else
        {
            FILE *out = fopen(argv[roundtrip_arg+2], "w");    // a report even when the load fails
            if(out) { fprintf(out, "LOAD FAILED: %d\n", ret); fclose(out); }
        }

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-dump-record in.qst item|enemy id report.txt: a 2.55/3.0 item's or enemy's record,
    // field by field (for testing the record editor; zq_record_editor.cpp)
    int dumprec_arg = used_switch(argc,argv,"-qst-dump-record");

    if(dumprec_arg && argc>dumprec_arg+4)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_dump_record(int kind, int id, const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[dumprec_arg+1],true,true);

        if(ret == qe_OK)
        {
            const char *k = argv[dumprec_arg+2];
            ret = zq_dump_record(!strcmp(k,"item") ? 0 : !strcmp(k,"enemy") ? 1 : !strcmp(k,"dmap") ? 2 : !strcmp(k,"screen") ? 3 : !strcmp(k,"init") ? 4 : !strcmp(k,"misc") ? 5 : !strcmp(k,"strings") ? 6 : !strcmp(k,"subscreens") ? 7 : !strcmp(k,"rules") ? 9 :
                                 !strcmp(k,"music") ? 10 : !strcmp(k,"link") ? 11 : !strcmp(k,"zinfo") ? 12 : -1,
                                 atoi(argv[dumprec_arg+3]),argv[dumprec_arg+4]);
        }

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-dump-cpools in.qst report.txt: the combo pools, autocombos and scrolling region
    // ids ZQuest holds for a 2.55.17 / 3.0 quest (zq_cpool.cpp; for testing their editors)
    int dumpcp_arg = used_switch(argc,argv,"-qst-dump-cpools");

    if(dumpcp_arg && argc>dumpcp_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_dump_cpools(const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[dumpcp_arg+1],true,true);

        if(ret == qe_OK)
            ret = zq_dump_cpools(argv[dumpcp_arg+2]);

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-subscreen-render in.qst sub page out.bmp: a 2.55/3.0 subscreen page drawn as the
    // subscreen layout editor draws it (for comparing with the player's; zq_subscr_layout.cpp)
    int subrender_arg = used_switch(argc,argv,"-qst-subscreen-render");

    if(subrender_arg && argc>subrender_arg+4)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_subscreen_render(int sub, int page, const char *out);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[subrender_arg+1],true,true);

        if(ret == qe_OK)
            ret = zq_subscreen_render(atoi(argv[subrender_arg+2]),atoi(argv[subrender_arg+3]),argv[subrender_arg+4]);

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-subscreen-list in.qst report.txt: a 2.55/3.0 quest's subscreens (lists, settings,
    // pages) and its DMaps' subscreen numbers as text (zq_subscr_layout.cpp)
    int sublist_arg = used_switch(argc,argv,"-qst-subscreen-list");

    if(sublist_arg && argc>sublist_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_subscreen_list(const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[sublist_arg+1],true,true);

        if(ret == qe_OK)
            ret = zq_subscreen_list(argv[sublist_arg+2]);

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-subscreen-check in.qst report.txt: the subscreen layout editor's checks on a quest
    // (zq_subscr_layout.cpp)
    int subcheck_arg = used_switch(argc,argv,"-qst-subscreen-check");

    if(subcheck_arg && argc>subcheck_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_subscreen_check(const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[subcheck_arg+1],true,true);

        if(ret == qe_OK)
            ret = zq_subscreen_check(argv[subcheck_arg+2]);

        exit(ret);
    }

    // -qst-dump-combo in.qst id report.txt: one combo's fields, the 2.55/3.0 ones too
    // (for testing the combo editor; zq_combo_editor.cpp)
    int dumpcombo_arg = used_switch(argc,argv,"-qst-dump-combo");

    if(dumpcombo_arg && argc>dumpcombo_arg+3)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_dump_combo(int id, const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[dumpcombo_arg+1],true,true);

        if(ret == qe_OK)
            ret = zq_dump_combo(atoi(argv[dumpcombo_arg+2]),argv[dumpcombo_arg+3]);

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-dump-part in.qst ID out.bin: one part's kept bytes after its id (ID: FFSC, MISC...),
    // for comparing sections (port/zqeditor/zq_compile.cpp)
    int dumppart_arg = used_switch(argc,argv,"-qst-dump-part");

    if(dumppart_arg && argc>dumppart_arg+3)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_dump_part(const char *id, const char *out);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[dumppart_arg+1],true,true);

        if(ret == qe_OK)
            ret = zq_dump_part(argv[dumppart_arg+2],argv[dumppart_arg+3]);

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-compile in.qst out.qst quick|smart report.txt: compiles a 2.55/3.0 quest's buffer
    // with its generation's compiler, assigns the slots as Quick/Smart Assign does and saves
    // the quest in its own format (batch checks; zq_compile.cpp)
    int compile_arg = used_switch(argc,argv,"-qst-compile");

    if(compile_arg && argc>compile_arg+4)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_compile_batch(const char *out, const char *mode, const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[compile_arg+1],true,true);

        if(ret == qe_OK)
        {
            // the quest's own folder, as when it is opened: its scripts/ folder is an include path
            strncpy(filepath,argv[compile_arg+1],2047);
            filepath[2047]=0;
            ret = zq_compile_batch(argv[compile_arg+2],argv[compile_arg+3],argv[compile_arg+4]);
        }

        exit(ret);
    }

    // -qst-inst-dump in.qst out.txt: every placed script's run arguments and stored
    // variable values of a 3.0 quest, one per line (zq_compile_remap.cpp)
    int inst_arg = used_switch(argc,argv,"-qst-inst-dump");

    if(inst_arg && argc>inst_arg+2)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern bool zq_remap_dump(const char *path);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[inst_arg+1],true,true);
        exit(ret == qe_OK ? (zq_remap_dump(argv[inst_arg+2]) ? 0 : 3) : 2);
    }

    // -qst-set-fields in.qst out.qst list.txt report.txt: makes a test quest, with fields of its records and
    // placed scripts' exported variables set as the list says (zq_record_editor.cpp)
    int setf_arg = used_switch(argc,argv,"-qst-set-fields");

    if(setf_arg && argc>setf_arg+4)
    {
        extern bool skip_quest_password;
        extern bool zq_batch_load;
        extern int zq_save_own_format(const char *filename, bool encode, std::string &why);
        extern int zq_set_fields(const char *list, const char *report);
        skip_quest_password = true;
        zq_batch_load = true;
        int ret = load_quest(argv[setf_arg+1],true,true);
        std::string why;

        if(ret == qe_OK && zq_set_fields(argv[setf_arg+3],argv[setf_arg+4]))
            ret = 8;

        if(ret == qe_OK)
            ret = zq_save_own_format(argv[setf_arg+2], true, why);

        if(FILE *rep = fopen(argv[setf_arg+4], "a"))
        {
            fprintf(rep, "result %d %s\n", ret, why.c_str());
            fclose(rep);
        }

        exit(ret == 0 ? 0 : 3);
    }

    // -qst-sections in.qst report.txt: a quest's section versions against this build's
    int sections_arg = used_switch(argc,argv,"-qst-sections");

    if(sections_arg && argc>sections_arg+2)
    {
        extern int dump_quest_sections(const char *filename, const char *report);
        exit(dump_quest_sections(argv[sections_arg+1],argv[sections_arg+2]) == 0 ? 0 : 3);
    }
}
