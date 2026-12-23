// ZQuest's Quest > Test (Dear ImGui): saves the quest and starts the player at a DMap and screen of
// it, in a game of its own that never touches the player's saves. A port of upstream's window
// (TestQstDialog, src/zq/dialog/test_quest_dlg.cpp): the DMap that fits the screen being edited, the
// return square Link starts on, init data of its own for tests (what it changes is kept in ZQuest's
// settings, field by field, so it goes along with later changes of the quest's), saving first,
// starting again whenever the quest is saved, and a recording of the test.
//
// The player's side is its -test switch (zelda.cpp).
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro
// code).

#include "precompiled.h" //always first

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <map>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_class.h"
#include "zcport/ui.h"
#include "zq_compile_proc.h"
#include "zq_imgui_fit.h"
#include "zq_q255_store.h"
#include "zq_tape.h"

#include <imgui.h>

extern bool saved, first_save;
extern char *filepath;
int onSave();
int onSaveAs();
bool zq255_init_record(std::vector<byte> &rec, int *version);                                // zqw_init.cpp
bool zq_edit_init_for_tests(std::vector<byte> &rec);                                         // zq_record_editor.cpp

namespace
{

struct TestEd
{
    bool open, close, want_ok, focus, busy;
    int dmap, screen, square;
    int init;                   // 0: the quest's, else the number of a set of its own
    int want_init;              // 1: edit the one picked, 2: a new one
    bool has_init;              // (2.55 and 3.0 quests)
    bool auto_save, auto_restart, record;
    std::vector<std::string> init_names;
    std::string error;

    TestEd() : open(false), close(false), want_ok(false), focus(false), busy(false), dmap(0), screen(0), square(0), init(0), want_init(0),
               has_init(false), auto_save(true), auto_restart(false), record(false) {}
};

TestEd g_ed;
int g_last_init = 0, g_last_square = 0;
std::string g_last_quest;

// ---- init data for tests: the fields that differ from the quest's, as text ---------------------------

bool read_init(const std::vector<byte> &rec, int v, Tape &t)
{
    if(rec.empty())
        return false;

    TapeParser p(&rec[0], rec.size(), 0, &t);
    return zq_tape_init(p, v) && p.pos == rec.size();
}

bool is_number(int kind)
{
    return kind == TK_INT || kind == TK_HIDDEN || kind == TK_FLAGS || kind == TK_ENUM;
}

std::string difference(const std::vector<byte> &base, const std::vector<byte> &changed, int v)
{
    Tape a, b;
    std::string out;

    if(!read_init(base, v, a) || !read_init(changed, v, b))
        return out;

    TapeIndex was(a);

    for(size_t i = 0; i < b.f.size(); ++i)
    {
        const TapeField &f = b.f[i];
        const TapeField *w = was.find(f.key);

        if(w && w->value == f.value && w->bytes == f.bytes)
            continue;

        if(!out.empty())
            out += ' ';

        out += f.key + "=";
        char n[32];

        if(is_number(f.kind))
        {
            snprintf(n, sizeof(n), "%d", (int)f.value);
            out += n;
            continue;
        }

        out += 'x';

        for(size_t k = 0; k < f.bytes.size(); ++k)
        {
            snprintf(n, sizeof(n), "%02x", f.bytes[k]);
            out += n;
        }
    }

    return out;
}

// The quest's init data with those fields put in (fields its version doesn't have are left out).
bool with_difference(const std::vector<byte> &base, const std::string &diff, int v, std::vector<byte> &out)
{
    Tape t;

    if(!read_init(base, v, t))
        return false;

    std::map<std::string, std::string> put;

    for(size_t at = 0; at < diff.size();)
    {
        size_t end = diff.find(' ', at);

        if(end == std::string::npos)
            end = diff.size();

        const std::string one = diff.substr(at, end - at);
        const size_t eq = one.find('=');

        if(eq != std::string::npos && eq > 0)
            put[one.substr(0, eq)] = one.substr(eq + 1);

        at = end + 1;
    }

    // twice: a field can add others
    for(int pass = 0; pass < 2; ++pass)
    {
        for(size_t i = 0; i < t.f.size(); ++i)
        {
            TapeField &f = t.f[i];
            std::map<std::string, std::string>::const_iterator x = put.find(f.key);

            if(x == put.end())
                continue;

            if(is_number(f.kind))
                f.value = atoi(x->second.c_str());
            else if(!x->second.empty() && x->second[0] == 'x')
            {
                std::vector<byte> bytes;

                for(size_t k = 1; k + 1 < x->second.size(); k += 2)
                    bytes.push_back((byte)strtoul(x->second.substr(k, 2).c_str(), NULL, 16));

                f.bytes = bytes;
            }
        }

        Tape laid;
        TapeParser p(&t, &laid);

        if(!zq_tape_init(p, v))
            return false;

        t = laid;
    }

    out.clear();
    t.encode(out);
    Tape check;
    return read_init(out, v, check);
}

// ---- the settings, under upstream's names ------------------------------------------------------------

std::string quest_section()
{
    std::string name = filepath ? filepath : "";
    const size_t cut = name.find_last_of("/\\");

    if(cut != std::string::npos)
        name = name.substr(cut + 1);

    return "qst " + name;
}

std::string init_key(int n, bool name)
{
    char k[40];
    snprintf(k, sizeof(k), name ? "test_init_data_%d_name" : "test_init_data_%d", n);
    return k;
}

std::string init_text(int n)
{
    return get_config_string(quest_section().c_str(), init_key(n, false).c_str(), "");
}

std::vector<std::string> init_names()
{
    std::vector<std::string> out;

    for(int n = 1; n < 100 && !init_text(n).empty(); ++n)
    {
        std::string name = get_config_string(quest_section().c_str(), init_key(n, true).c_str(), "");

        if(name.empty())
        {
            char l[32];
            snprintf(l, sizeof(l), "Init Data %d", n);
            name = l;
        }

        out.push_back(name);
    }

    return out;
}

// The DMap the screen being edited is most likely played on (upstream's calculate_test_dmap): one of
// this map's that shows the screen, with its palette if there is one.
int test_dmap()
{
    int dmap = -1;
    const int pal = Map.getcolor();
    const int column = Map.getCurrScr() & 15;

    for(int q = 0; q < MAXDMAPS; ++q)
    {
        const ::dmap &d = DMaps[q];

        if(d.map != Map.getCurrMap())
            continue;

        if((d.type & dmfTYPE) != dmOVERW && (column < d.xoff || column >= d.xoff + 8))
            continue;

        if(dmap < 0)
            dmap = q;

        if(pal == d.color)
            return q;
    }

    return dmap < 0 ? 0 : dmap;
}

std::string dmap_label(int q)
{
    char l[64];
    char name[33];
    memcpy(name, DMaps[q].name, 32);
    name[32] = 0;
    snprintf(l, sizeof(l), "%3d: %s", q, name);
    return l;
}

// ---- the window ----------------------------------------------------------------------------------------

void test_layer(void *)
{
    TestEd &e = g_ed;

    if(!e.open || e.busy)
        return;

    const float sc = zcui::scale();
    zq_fit_next_window(440 * sc, 380 * sc);

    if(e.focus)
    {
        ImGui::SetNextWindowFocus();
        e.focus = false;
    }

    bool open = true;

    if(ImGui::Begin("Test Quest###zqtestquest", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        zq_keep_window_inside(440 * sc, 380 * sc);
        const float wide = 280 * sc;
        ImGui::SetNextItemWidth(wide);

        if(ImGui::BeginCombo("Start DMap", dmap_label(e.dmap).c_str(), ImGuiComboFlags_HeightLarge))
        {
            ImGuiListClipper clip;
            clip.Begin(MAXDMAPS);

            if(ImGui::IsWindowAppearing())
                clip.IncludeItemByIndex(e.dmap);

            while(clip.Step())
                for(int q = clip.DisplayStart; q < clip.DisplayEnd; ++q)
                {
                    ImGui::PushID(q);

                    if(ImGui::Selectable(dmap_label(q).c_str(), q == e.dmap))
                        e.dmap = q;

                    if(q == e.dmap && ImGui::IsWindowAppearing())
                        ImGui::SetScrollHereY(0.5f);

                    ImGui::PopID();
                }

            ImGui::EndCombo();
        }

        ImGui::SetNextItemWidth(90 * sc);

        const int one = 1, row = 16;        // (InputInt shows a hex number with eight digits)

        if(ImGui::InputScalar("Start Screen (hex)", ImGuiDataType_S32, &e.screen, &one, &row, "%02X", ImGuiInputTextFlags_CharsHexadecimal))
            e.screen = e.screen < 0 ? 0 : e.screen > 0x7F ? 0x7F : e.screen;

        ImGui::SetNextItemWidth(90 * sc);
        ImGui::Combo("Return Square", &e.square, "A\0B\0C\0D\0");

        if(e.has_init)
        {
            if(e.init > (int)e.init_names.size())
                e.init = 0;

            ImGui::SetNextItemWidth(wide);

            if(ImGui::BeginCombo("Init Data", e.init ? e.init_names[e.init - 1].c_str() : "<default>"))
            {
                for(int q = 0; q <= (int)e.init_names.size(); ++q)
                {
                    ImGui::PushID(q);

                    if(ImGui::Selectable(q ? e.init_names[q - 1].c_str() : "<default>", q == e.init))
                        e.init = q;

                    ImGui::PopID();
                }

                ImGui::EndCombo();
            }

            ImGui::BeginDisabled(!e.init);

            if(ImGui::Button("Edit Test Init Data"))
                e.want_init = 1;

            ImGui::EndDisabled();
            ImGui::SameLine();

            if(ImGui::Button("Create Test Init Data"))
                e.want_init = 2;
        }

        ImGui::Separator();
        ImGui::Checkbox("Auto-Save", &e.auto_save);
        ImGui::SetItemTooltip("Save before opening test mode. The player plays the quest file: changes that aren't saved aren't in it.");
        ImGui::Checkbox("Auto-Restart", &e.auto_restart);
        ImGui::SetItemTooltip("Restart player when qst is saved.");
        ImGui::Checkbox("Record", &e.record);
        ImGui::SetItemTooltip("Save a recording of the test in the replays folder.");

        if(!e.error.empty())
            ImGui::TextWrapped("%s", e.error.c_str());

        ImGui::Separator();

        if(ImGui::Button("Test", ImVec2(90 * sc, 0)))
            e.want_ok = true;

        if(ImGui::IsWindowAppearing())
            ImGui::SetItemDefaultFocus();

        ImGui::SameLine();

        if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)))
            e.close = true;

        if(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false) &&
           !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))
            e.close = true;
    }

    ImGui::End();

    if(!open)
        e.close = true;
}

// Edits the set picked (or a new one, over the quest's own) and keeps what differs.
void edit_init(int n, std::string &why)
{
    std::vector<byte> base, rec;
    int v = 0;

    if(!zq255_init_record(base, &v))
        return;

    if(n <= 0 || !with_difference(base, init_text(n), v, rec))
        rec = base;

    if(!zq_edit_init_for_tests(rec))
        return;

    const std::string diff = difference(base, rec, v);

    if(n <= 0)
    {
        if(diff.empty())
        {
            why = "Nothing differs from the quest's init data: no test init data made.";
            return;
        }

        n = (int)init_names().size() + 1;
        char name[32];
        snprintf(name, sizeof(name), "Init Data %d", n);
        set_config_string(quest_section().c_str(), init_key(n, true).c_str(), name);
    }

    // (an empty text would end the list)
    set_config_string(quest_section().c_str(), init_key(n, false).c_str(), diff.empty() ? "VERSION=0" : diff.c_str());
    zcui::Lock lock;
    g_ed.init_names = init_names();
    g_ed.init = n;
}

} // namespace

// Starts the player on the open quest, as saved. init: a test init data set (0: the quest's own).
bool zq_test_start(int dmap, int screen, int square, int init, bool restart, bool record, std::string &why)
{
    std::vector<std::string> args;
    char n[32];
    args.push_back("-test");
    args.push_back(zq_full_path(filepath));
    snprintf(n, sizeof(n), "%d", dmap);
    args.push_back(n);
    snprintf(n, sizeof(n), "%d", screen);
    args.push_back(n);
    snprintf(n, sizeof(n), "%d", square);
    args.push_back(n);

    if(init > 0)
    {
        std::vector<byte> base, rec;
        int v = 0;

        if(!zq255_init_record(base, &v) || !with_difference(base, init_text(init), v, rec))
            return why = "the test init data can't be used with this quest", false;

        const std::string file = zq_temp_dir() + "zq_test_init.dat";
        FILE *f = fopen(file.c_str(), "wb");

        if(!f)
            return why = file + " can't be written", false;

        const byte head[6] = { 'Z', 'C', 'T', 'I', (byte)v, (byte)(v >> 8) };
        const bool ok = fwrite(head, 1, 6, f) == 6 && fwrite(&rec[0], 1, rec.size(), f) == rec.size();

        if(fclose(f) != 0 || !ok)
            return why = file + " can't be written", false;

        args.push_back("-test-init-data");
        args.push_back(file);
    }

    if(restart)
        args.push_back("-test-auto-restart");

    if(record)
    {
        const std::string folder = zq_program_dir() + "replays";
        zq_make_dir(folder);
        snprintf(n, sizeof(n), "/test_%d.zcr", (int)time(NULL));
        args.push_back("-record");
        args.push_back(folder + n);
    }

    return zq_start_player(args, why);
}

// Quest > Test.
int onTestQst()
{
    if(!first_save)     // a quest that isn't a file yet
    {
        onSaveAs();

        if(!first_save)
            return D_O_K;
    }

    if(!zcui::available())
        return D_O_K;

    {
        zcui::Lock lock;

        if(g_ed.open)
            return D_O_K;

        if(g_last_quest != filepath)
        {
            g_last_quest = filepath;
            g_last_init = g_last_square = 0;
        }

        std::vector<byte> rec;
        g_ed = TestEd();
        g_ed.open = g_ed.focus = true;
        g_ed.dmap = test_dmap();
        g_ed.screen = Map.getCurrScr() > 0x7F ? 0x7F : Map.getCurrScr();
        g_ed.square = g_last_square;
        g_ed.has_init = zq255_init_record(rec, NULL);
        g_ed.auto_save = get_config_int("zquest", "test_mode_auto_save", 1) != 0;
        g_ed.auto_restart = get_config_int("zquest", "test_mode_auto_restart", 0) != 0;
        g_ed.record = get_config_int("zquest", "test_mode_record", 0) != 0;

        if(g_ed.has_init)
        {
            g_ed.init_names = init_names();
            g_ed.init = g_last_init <= (int)g_ed.init_names.size() ? g_last_init : 0;
        }
    }

    const int layer = zcui::add_layer(test_layer, NULL, 590);
    zcui::begin_session();
    TestEd now;

    for(;;)
    {
        zcui::wait_frame(100);
        {
            zcui::Lock lock;
            now = g_ed;
            g_ed.want_ok = false;
            g_ed.want_init = 0;

            if(now.want_init && !now.close)
                g_ed.busy = true;
        }

        if(now.want_init && !now.close)
        {
            std::string why;
            edit_init(now.want_init == 1 ? now.init : 0, why);
            zcui::Lock lock;
            g_ed.error = why;
            g_ed.busy = false;
            g_ed.focus = true;
            continue;
        }

        if(now.want_ok || now.close || !zcui::available())
            break;
    }

    zcui::end_session();
    zcui::remove_layer(layer);
    {
        zcui::Lock lock;
        g_ed.open = false;
    }

    set_config_int("zquest", "test_mode_auto_save", now.auto_save ? 1 : 0);
    set_config_int("zquest", "test_mode_auto_restart", now.auto_restart ? 1 : 0);
    set_config_int("zquest", "test_mode_record", now.record ? 1 : 0);
    g_last_init = now.init;
    g_last_square = now.square;

    if(!now.want_ok || now.close)
        return D_O_K;

    if(!saved && now.auto_save)
    {
        onSave();

        if(!saved)      // (refused, or cancelled)
            return D_O_K;
    }

    std::string why;

    if(!zq_test_start(now.dmap, now.screen, now.square, now.init, now.auto_restart, now.record, why))
        jwin_alert("Test Quest", "The player couldn't be started:", why.c_str(), NULL, "O&K", NULL, 'k', 0, lfont);

    return D_O_K;
}

// For the test switch -qst-test-init: what a changed record leaves as text, and that text put back in
// (0: the same record again).
int zq_test_init_check(FILE *out)
{
    std::vector<byte> base, rec, again;
    int v = 0;
    Tape t;

    if(!zq255_init_record(base, &v) || !read_init(base, v, t))
        return 1;

    int changed = 0;

    for(size_t i = 0; i < t.f.size(); ++i)
        if((t.f[i].kind == TK_INT || t.f[i].kind == TK_ENUM) && i % 7 == 0)
        {
            t.f[i].value = t.f[i].value == 1 ? 2 : 1;
            ++changed;
        }
        else if(t.f[i].kind == TK_BITSTR && t.f[i].bytes.size() > 8)
        {
            t.f[i].bytes.back() ^= 1;
            ++changed;
        }

    t.encode(rec);
    const std::string diff = difference(base, rec, v);
    const bool ok = with_difference(base, diff, v, again) && again == rec;
    fprintf(out, "init data %d, %d fields changed: %s\n%s\n", v, changed, ok ? "the same again" : "DIFFERENT", diff.c_str());
    return ok ? 0 : 2;
}
