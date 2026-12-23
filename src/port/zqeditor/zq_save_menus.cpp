// ZQuest's save menu editor for 3.0 quests (Dear ImGui): the 32 menus misc data holds from version
// 17 on, which scripts open and which can stand in for the Game Over and F6 menus. A port of
// upstream's list (SaveMenuListerDialog, src/zq/dialog/info_lister.cpp); a menu's own window
// (SaveMenuDialog, src/zq/dialog/save_menu_editor.cpp) is the record editor over that menu's fields
// (zq_edit_save_menu, zq_record_editor.cpp; the fields: zq_tape_save_menu). Upstream sets the
// Game Over and F6 menus in its quest rules dialog; here they are below the list.
//
// The menus are one field of misc data ("save_menus"), kept with its other edits
// (zq255.misc_fields) and written in the quest's own version.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro
// code).

#include "precompiled.h" //always first

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zcport/ui.h"
#include "zq_imgui_fit.h"
#include "zq_q255_store.h"
#include "zq_tape.h"

#include <imgui.h>

extern bool saved;
bool zq255_misc_record(std::vector<byte> &rec, int *version);                // zqw_basic.cpp
bool zq255_misc_commit(const std::map<std::string, TapeField> &edits, std::string &why);
bool zq_edit_save_menu(std::vector<byte> &bytes, int v, const char *title);  // zq_record_editor.cpp

namespace
{

const int NUM_MENUS = 32;       // upstream's NUM_SAVE_MENUS

struct MenuEd
{
    bool open, close, want_ok, focus, busy;
    int v;
    int sel, copied;            // from 0; copied -1: nothing
    int want_edit;              // a menu to open, from 0 (-1: none)
    ZqSaveMenus m;
    std::string error;

    MenuEd() : open(false), close(false), want_ok(false), focus(false), busy(false), v(0), sel(0), copied(-1), want_edit(-1) {}
};

MenuEd g_ed;

// A menu's name and its options' texts.
void outline(const std::vector<byte> &menu, int v, std::string &name, std::vector<std::string> &options)
{
    name.clear();
    options.clear();

    if(menu.empty())
        return;

    Tape t;
    TapeParser p(&menu[0], menu.size(), 0, &t);

    if(!zq_tape_save_menu(p, v))
        return;

    if(const TapeField *f = t.find("name"))
        name.assign(f->bytes.begin(), f->bytes.end());

    for(int q = 0; q < (int)t.get("opts"); ++q)
    {
        char k[32];
        snprintf(k, sizeof(k), "opt%d.text", q);

        if(const TapeField *f = t.find(k))
            options.push_back(std::string(f->bytes.begin(), f->bytes.end()));
    }
}

// upstream's savemenus list: the name, or "zz01"
std::string label_of(int q, const std::string &name)
{
    char l[320];

    if(name.empty())
        snprintf(l, sizeof(l), "zz%02d (%03d)", q + 1, q + 1);
    else
        snprintf(l, sizeof(l), "%s (%03d)", name.c_str(), q + 1);

    return l;
}

// The menu that stands in for one of the player's own: only menus with options can.
void used_for(const char *label, int &which)
{
    MenuEd &e = g_ed;
    std::string name, cur = "[Default] (000)";
    std::vector<std::string> options;

    if(which > 0 && (size_t)which <= e.m.menus.size())
    {
        outline(e.m.menus[which - 1], e.v, name, options);
        cur = label_of(which - 1, name);

        if(options.empty())
            cur += " (no options: the player uses its own)";
    }

    ImGui::SetNextItemWidth(300.0f * zcui::scale());

    if(!ImGui::BeginCombo(label, cur.c_str(), ImGuiComboFlags_HeightLarge))
        return;

    if(ImGui::Selectable("[Default] (000)", which == 0))
        which = 0;

    for(size_t q = 0; q < e.m.menus.size(); ++q)
    {
        outline(e.m.menus[q], e.v, name, options);

        if(options.empty())
            continue;

        ImGui::PushID((int)q);

        if(ImGui::Selectable(label_of((int)q, name).c_str(), which == (int)q + 1))
            which = (int)q + 1;

        ImGui::PopID();
    }

    ImGui::EndCombo();
}

void menus_layer(void *)
{
    MenuEd &e = g_ed;

    if(!e.open || e.busy)
        return;

    const float sc = zcui::scale();
    zq_fit_next_window(620 * sc, 520 * sc);

    if(e.focus)
    {
        ImGui::SetNextWindowFocus();
        e.focus = false;
    }

    bool open = true;

    if(ImGui::Begin("Save Menus###zqsavemenus", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        zq_keep_window_inside(620 * sc, 520 * sc);
        const float row = ImGui::GetFrameHeightWithSpacing();
        const float bottom = row * (e.error.empty() ? 4 : 5) + ImGui::GetStyle().ItemSpacing.y;
        std::string name;
        std::vector<std::string> options;

        if(ImGui::BeginChild("menus", ImVec2(300 * sc, -bottom), ImGuiChildFlags_Borders))
            for(int q = 0; q < (int)e.m.menus.size(); ++q)
            {
                outline(e.m.menus[q], e.v, name, options);
                ImGui::PushID(q);

                if(ImGui::Selectable(label_of(q, name).c_str(), q == e.sel, ImGuiSelectableFlags_AllowDoubleClick))
                {
                    e.sel = q;

                    if(ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                        e.want_edit = q;
                }

                ImGui::PopID();
            }

        ImGui::EndChild();
        ImGui::SameLine();

        if(ImGui::BeginChild("menu", ImVec2(0, -bottom), ImGuiChildFlags_Borders))
        {
            outline(e.m.menus[e.sel], e.v, name, options);

            if(e.m.menus[e.sel].empty())
                ImGui::TextDisabled("[Empty]");
            else if(options.empty())
                ImGui::TextDisabled("[Invalid - No Options]");

            for(size_t q = 0; q < options.size(); ++q)
                ImGui::TextUnformatted(options[q].empty() ? "(no text)" : options[q].c_str());
        }

        ImGui::EndChild();
        const bool empty = e.m.menus[e.sel].empty();

        if(ImGui::Button("Edit"))
            e.want_edit = e.sel;

        ImGui::SameLine();
        ImGui::BeginDisabled(empty);

        if(ImGui::Button("Copy"))
            e.copied = e.sel;

        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(e.copied < 0 || e.copied >= (int)e.m.menus.size());

        if(ImGui::Button("Paste"))
            e.m.menus[e.sel] = std::vector<byte>(e.m.menus[e.copied]);

        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(empty);

        if(ImGui::Button("Clear"))
            ImGui::OpenPopup("clear");

        ImGui::EndDisabled();

        if(ImGui::BeginPopup("clear"))
        {
            outline(e.m.menus[e.sel], e.v, name, options);
            ImGui::Text("Clear Save Menu #%d, '%s'?", e.sel + 1, name.c_str());

            if(ImGui::Button("Yes"))
            {
                e.m.menus[e.sel].clear();
                ImGui::CloseCurrentPopup();
            }

            ImGui::SameLine();

            if(ImGui::Button("No"))
                ImGui::CloseCurrentPopup();

            ImGui::EndPopup();
        }

        if(e.copied >= 0)
        {
            ImGui::SameLine();
            ImGui::TextDisabled("Copied: %d", e.copied + 1);
        }

        used_for("Game Over menu", e.m.game_over);
        used_for("F6 menu", e.m.f6);

        if(!e.error.empty())
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.4f, 1.0f), "%s", e.error.c_str());

        if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
            e.want_ok = true;

        ImGui::SameLine();

        if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)))
            e.close = true;

        if(!ImGui::IsAnyItemActive() && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) &&
           ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            e.close = true;
    }

    ImGui::End();

    if(!open)
        e.close = true;
}

// The quest's save menus with what was edited so far, and that field as the quest was loaded with it.
bool current(ZqSaveMenus &m, TapeField &loaded, int &v)
{
    std::vector<byte> rec;

    if(!zq255_misc_record(rec, &v) || v < 17)
        return false;

    Tape t;
    TapeParser p(rec.empty() ? NULL : &rec[0], rec.size(), 0, &t);

    if(!zq_tape_misc(p, v))
        return false;

    const TapeField *f = t.find("save_menus");

    if(!f)
        return false;

    loaded = *f;
    std::map<std::string, TapeField>::const_iterator e = zq255.misc_fields.find("save_menus");
    return m.read(e == zq255.misc_fields.end() ? loaded.bytes : e->second.bytes, v);
}

// OK: the menus into the quest.
bool commit(const ZqSaveMenus &m, const TapeField &loaded, std::string &why)
{
    std::map<std::string, TapeField> edits = zq255.misc_fields;
    std::map<std::string, TapeField>::const_iterator was = edits.find("save_menus");
    TapeField f = loaded;
    f.bytes = m.write();
    f.width = (int)f.bytes.size();

    if(f.bytes == (was == edits.end() ? loaded.bytes : was->second.bytes))
        return true;        // nothing changed

    if(f.bytes == loaded.bytes)
        edits.erase("save_menus");
    else
        edits["save_menus"] = f;

    if(!zq255_misc_commit(edits, why))
        return false;

    saved = false;
    return true;
}

} // namespace

// Quest > Misc Data > Save Menus. *shown: false when the open quest can't hold any (the caller says
// why).
bool zq_edit_save_menus(bool *shown)
{
    ZqSaveMenus m;
    TapeField loaded;
    int v = 0;
    *shown = current(m, loaded, v);

    if(!*shown || !zcui::available())
        return false;

    // a quest can hold fewer than there can be: the rest are empty (left out again unless one is used)
    const size_t had = m.menus.size();

    if(m.menus.size() < (size_t)NUM_MENUS)
        m.menus.resize(NUM_MENUS);

    {
        zcui::Lock lock;

        if(g_ed.open)
            return false;

        const int sel = g_ed.sel;
        g_ed = MenuEd();
        g_ed.open = g_ed.focus = true;
        g_ed.v = v;
        g_ed.m = m;
        g_ed.sel = sel >= 0 && sel < (int)m.menus.size() ? sel : 0;
    }

    const int layer = zcui::add_layer(menus_layer, NULL, 590);
    zcui::begin_session();
    bool accepted = false;

    for(;;)
    {
        zcui::wait_frame(100);
        bool done, ok;
        int edit;
        {
            zcui::Lock lock;
            done = g_ed.close;
            ok = g_ed.want_ok;
            edit = g_ed.want_edit;
            g_ed.want_ok = false;
            g_ed.want_edit = -1;
            m = g_ed.m;

            if(edit >= 0 && !done)
                g_ed.busy = true;
        }

        if(edit >= 0 && !done)
        {
            std::vector<byte> bytes = m.menus[edit];
            char title[64];
            snprintf(title, sizeof(title), "Save Menu %d", edit + 1);
            const bool changed = zq_edit_save_menu(bytes, v, title);
            zcui::Lock lock;

            if(changed)
                g_ed.m.menus[edit] = bytes;

            g_ed.busy = false;
            g_ed.focus = true;
            continue;
        }

        if(ok)
        {
            while(m.menus.size() > had && m.menus.back().empty())
                m.menus.pop_back();

            std::string why;

            if(commit(m, loaded, why))
            {
                accepted = true;
                break;
            }

            zcui::Lock lock;
            g_ed.error = "Can't keep this: " + why + ".";
        }

        if(done || !zcui::available())
            break;
    }

    zcui::end_session();
    zcui::remove_layer(layer);
    zcui::Lock lock;
    g_ed.open = false;
    return accepted;
}

// The save menus' names for other lists (a script's exported variable that is one): "" for an empty
// menu. None where the quest can't hold any.
std::vector<std::string> zq_save_menu_names()
{
    std::vector<std::string> out, options;
    ZqSaveMenus m;
    TapeField loaded;
    int v = 0;

    if(!current(m, loaded, v))
        return out;

    for(size_t q = 0; q < m.menus.size(); ++q)
    {
        std::string name;
        outline(m.menus[q], v, name, options);
        out.push_back(name);
    }

    return out;
}
