// One script as a ZASM text file: "Import ZASM Script", which every 2.55 and the 3.0 builds up to
// prerelease 101 have, and "Export ZASM Script" (upstream's onImportZASM and onExportZASM, zquest.cpp).
//
// Import asks for the file first, then for the script's type, slot and name; what the file says about
// itself is there already. The script goes into the slot it is given, whatever is in it, and the rest
// of the quest's scripts stay as they are. A 2.55 quest's next compile leaves it in its slot.
//
// The text is read and written by the quest's own generation's compiler program (zq_compile.cpp).
//
// Written for the port (no jwin or Allegro code).

#include "precompiled.h" //always first

#include <allegro.h>

#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_misc.h"
#include "zcport/ui.h"
#include "zq_ask.h"
#include "zq_compile.h"
#include "zq_imgui_fit.h"
#include "zq_ui_profile.h"

#include <imgui.h>

int onImportZASM();
int onExportZASM();

namespace
{

struct ZasmEd
{
    bool open, import, focus, ok, close;
    int type, slot;             // slot: as in the tables of names; -1: none picked
    char name[256];
    std::vector<std::pair<std::string, int> > scripts;      // export: this type's

    ZasmEd() : open(false), import(false), focus(false), ok(false), close(false), type(0), slot(0) { name[0] = 0; }
};

ZasmEd g_ed;

std::string slot_text(int type, int id)
{
    const std::map<int, std::string> &names = zq_slot_names(type);
    const std::map<int, std::string>::const_iterator it = names.find(id);
    char l[16];
    // (upstream counts from 1, the global ones from 0)
    snprintf(l, sizeof(l), "%d: ", id + zq_slot_type(type).offset);
    return std::string(l) + (it == names.end() || it->second.empty() ? std::string(zq_zasm_has(type, id) ? "(no name)" : "<none>") : it->second);
}

void fill_scripts(ZasmEd &e)
{
    e.scripts.clear();

    for(int id = 0; id < zq_slot_type(e.type).slots; ++id)
        if(zq_zasm_has(e.type, id))
            e.scripts.push_back(std::make_pair(slot_text(e.type, id), id));

    e.slot = e.scripts.empty() ? -1 : e.scripts[0].second;
}

void set_type(ZasmEd &e, int type)
{
    e.type = type < 0 || type >= ZQS_COUNT ? 0 : type;
    e.slot = 0;

    if(!e.import)
        fill_scripts(e);
}

void zasm_layer(void *)
{
    ZasmEd &e = g_ed;

    if(!e.open)
        return;

    const float sc = zcui::scale();
    zq_fit_next_window(400 * sc, 210 * sc);

    if(e.focus)
    {
        ImGui::SetNextWindowFocus();
        e.focus = false;
    }

    bool open = true;

    if(ImGui::Begin(e.import ? "Import ZASM###zqzasm" : "Export ZASM###zqzasm", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        zq_keep_window_inside(400 * sc, 210 * sc);
        const float wide = 250 * sc;
        ImGui::SetNextItemWidth(wide);

        if(ImGui::BeginCombo("Script Type", zq_slot_type(e.type).name, ImGuiComboFlags_HeightLarge))
        {
            for(int t = 0; t < ZQS_COUNT; ++t)
                if(ImGui::Selectable(zq_slot_type(t).name, t == e.type) && t != e.type)
                    set_type(e, t);

            ImGui::EndCombo();
        }

        ImGui::SetNextItemWidth(wide);

        if(ImGui::BeginCombo("Script Slot", e.slot < 0 ? "(None)" : slot_text(e.type, e.slot).c_str(), ImGuiComboFlags_HeightLarge))
        {
            const int count = e.import ? zq_slot_type(e.type).slots : (int)e.scripts.size();
            ImGuiListClipper clip;
            clip.Begin(count);

            if(ImGui::IsWindowAppearing() && e.import)
                clip.IncludeItemByIndex(e.slot);

            while(clip.Step())
                for(int q = clip.DisplayStart; q < clip.DisplayEnd; ++q)
                {
                    const int id = e.import ? q : e.scripts[q].second;
                    ImGui::PushID(q);

                    if(ImGui::Selectable(e.import ? slot_text(e.type, id).c_str() : e.scripts[q].first.c_str(), id == e.slot))
                        e.slot = id;

                    if(id == e.slot && ImGui::IsWindowAppearing())
                        ImGui::SetScrollHereY(0.5f);

                    ImGui::PopID();
                }

            ImGui::EndCombo();
        }

        if(e.import)
        {
            ImGui::SetNextItemWidth(wide);
            ImGui::InputText("Script Name", e.name, sizeof(e.name));
        }

        ImGui::Spacing();
        ImGui::BeginDisabled(e.slot < 0 || (e.import && !e.name[0]));

        if(ImGui::Button("Confirm", ImVec2(90 * sc, 0)))
            e.ok = true;

        ImGui::EndDisabled();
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

// Shows the window until a button was pressed. False: cancelled.
bool ask_slot(ZasmEd &e)
{
    e.open = e.focus = true;
    e.ok = e.close = false;
    const int layer = zcui::add_layer(zasm_layer, NULL, 590);
    zcui::begin_session();

    for(;;)
    {
        zcui::wait_frame(100);
        zcui::Lock lock;

        if(e.ok || e.close)
            break;
    }

    e.open = false;
    zcui::end_session();
    zcui::remove_layer(layer);
    return e.ok;
}

int import_zasm()
{
    if(!zcui::available() || !getname("Import Script (.zasm)", "zasm", NULL, datapath, false))
        return D_O_K;

    const std::string file = temppath;
    FILE *f = fopen(file.c_str(), "rb");

    if(!f)
    {
        zq_tell("Error", "Cannot open specified file!");
        return D_O_K;
    }

    fclose(f);
    ZqZasmScript script;
    std::string why;

    if(!zq_zasm_read(file, script, why))
    {
        zq_tell("Error", "Failed to parse specified file!\n\n" + why);
        return D_O_K;
    }

    ZasmEd &e = g_ed;
    e.import = true;
    set_type(e, script.type);
    snprintf(e.name, sizeof(e.name), "%s", script.type < 0 ? "" : script.name.c_str());

    while(ask_slot(e))
    {
        if(zq_zasm_put(e.type, e.slot, e.name, script, why))
            break;

        zq_tell("Error", why);
    }

    return D_O_K;
}

int export_zasm()
{
    if(!zcui::available())
        return D_O_K;

    ZasmEd &e = g_ed;
    e.import = false;
    set_type(e, ZQS_FFC);

    while(ask_slot(e))
    {
        if(!getname("Export Script (.zasm)", "zasm", NULL, datapath, false))
            continue;

        std::string file = temppath, why;

        if(file.size() < 5 || ustricmp(file.c_str() + file.size() - 5, ".zasm") != 0)
            file += ".zasm";

        if(exists(file.c_str()))
        {
            ZqAsk a;
            a.title = "Confirm Overwrite";
            a.text = file + "\nalready exists. Write over existing file?";
            a.buttons.push_back("Yes");
            a.buttons.push_back("No");

            if(zq_ask(a) != 0)
                continue;
        }

        if(zq_zasm_text(e.type, e.slot, file, why))
            break;

        zq_tell("Error", why);
    }

    return D_O_K;
}

void add_actions()
{
    zq_ui_add_action("@import_zasm", import_zasm, 0x255);
    zq_ui_add_action("@export_zasm", export_zasm, 0x255);
}

zq_ui_registrar g_actions(add_actions);

} // namespace

int onImportZASM() { return import_zasm(); }
int onExportZASM() { return export_zasm(); }
