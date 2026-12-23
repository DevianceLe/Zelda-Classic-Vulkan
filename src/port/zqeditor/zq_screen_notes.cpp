// ZQuest's Screen > Browse Notes for 2.55 and 3.0 quests (Dear ImGui): every screen with notes, with a
// filter, the notes of the one picked, Edit (the screen data editor at its Notes tab) and Goto. A port
// of upstream's BrowseNotesDialog (src/zq/dialog/screen_notes.cpp).
//
// The notes are a field of each screen's record, so the screens are read a few at a time while the
// window is up.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro
// code).

#include "precompiled.h" //always first

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <chrono>
#include <map>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_class.h"
#include "zq_misc.h"
#include "zcport/ui.h"
#include "zq_imgui_fit.h"
#include "zq_q255_store.h"
#include "zq_tape.h"

#include <imgui.h>

bool zq255_screen_record(int index, std::vector<byte> &rec, int *version);      // zqw_maps.cpp
int zq255_map_version();                                                        // zqw_maps.cpp
bool zq_edit_screen_notes(int index);                                           // zq_record_editor.cpp

namespace
{

struct NotesEd
{
    bool open, close, focus, busy;
    int read, all;              // screens read so far, of all
    int sel;                    // a screen (-1: none)
    int want_edit, want_goto;   // (-1: no)
    int here;                   // the screen shown behind the window
    char filter[256];
    std::map<int, std::string> notes;

    NotesEd() : open(false), close(false), focus(false), busy(false), read(0), all(0), sel(-1), want_edit(-1), want_goto(-1), here(0)
    {
        filter[0] = 0;
    }
};

NotesEd g_ed;

std::string lower(const std::string &s)
{
    std::string o = s;

    for(size_t i = 0; i < o.size(); ++i)
        o[i] = (char)tolower((unsigned char)o[i]);

    return o;
}

// A screen's notes as they are now ("": none, or an unused screen).
std::string notes_of(int index)
{
    if(index < 0 || (size_t)index >= TheMaps.size() || !(TheMaps[index].valid & mVALID))
        return "";

    std::map<int, std::map<std::string, TapeField> >::const_iterator e = zq255.screen_fields.find(index);

    if(e != zq255.screen_fields.end())
    {
        std::map<std::string, TapeField>::const_iterator f = e->second.find("notes");

        if(f != e->second.end())
            return std::string(f->second.bytes.begin(), f->second.bytes.end());
    }

    std::vector<byte> rec;
    int v = 0;

    if(!zq255_screen_record(index, rec, &v) || rec.empty() || v < 30)
        return "";

    Tape t;
    TapeParser p(&rec[0], rec.size(), 0, &t);
    zq_tape_screen(p, v);
    const TapeField *f = t.find("notes");
    return f ? std::string(f->bytes.begin(), f->bytes.end()) : std::string();
}

void notes_layer(void *)
{
    NotesEd &e = g_ed;

    if(!e.open || e.busy)
        return;

    const float sc = zcui::scale();
    zq_fit_next_window(680 * sc, 460 * sc);

    if(e.focus)
    {
        ImGui::SetNextWindowFocus();
        e.focus = false;
    }

    bool open = true;

    if(ImGui::Begin("Browse Notes###zqnotes", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        zq_keep_window_inside(680 * sc, 460 * sc);
        const float bottom = ImGui::GetFrameHeightWithSpacing() * 2 + ImGui::GetStyle().ItemSpacing.y;
        const std::string find = lower(e.filter);
        bool seen = false;

        if(ImGui::BeginChild("list", ImVec2(320 * sc, -bottom), ImGuiChildFlags_Borders))
        {
            for(std::map<int, std::string>::const_iterator it = e.notes.begin(); it != e.notes.end(); ++it)
            {
                if(!find.empty() && lower(it->second).find(find) == std::string::npos)
                    continue;

                std::string line = it->second.substr(0, 80);

                for(size_t i = 0; i < line.size(); ++i)
                    if((unsigned char)line[i] < 32)
                        line[i] = ' ';

                char l[128];
                snprintf(l, sizeof(l), "(%d,0x%02X): %s", it->first / MAPSCRS + 1, it->first % MAPSCRS, line.c_str());
                ImGui::PushID(it->first);
                seen = seen || it->first == e.sel;

                if(ImGui::Selectable(l, it->first == e.sel, ImGuiSelectableFlags_AllowDoubleClick))
                {
                    e.sel = it->first;
                    seen = true;

                    if(ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                        e.want_edit = it->first;
                }

                ImGui::PopID();
            }

            if(e.notes.empty() && e.read >= e.all)
                ImGui::TextDisabled("No Notes Found!");
        }

        ImGui::EndChild();
        ImGui::SameLine();

        if(ImGui::BeginChild("notes", ImVec2(0, -bottom), ImGuiChildFlags_Borders) && seen)
        {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(e.notes[e.sel].c_str());
            ImGui::PopTextWrapPos();
        }

        ImGui::EndChild();

        if(ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();

        ImGui::SetNextItemWidth(260 * sc);
        ImGui::InputTextWithHint("##filter", "Filter", e.filter, sizeof(e.filter));
        ImGui::SameLine();

        if(ImGui::Button("Clear"))
            e.filter[0] = 0;

        if(e.read < e.all)
        {
            ImGui::SameLine();
            ImGui::TextDisabled("Reading the screens: %d%%", e.all ? (int)(100.0 * e.read / e.all) : 100);
        }

        if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
            e.close = true;

        ImGui::SameLine();
        ImGui::BeginDisabled(!seen);

        if(ImGui::Button("Edit", ImVec2(90 * sc, 0)))
            e.want_edit = e.sel;

        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!seen || e.sel == e.here);

        if(ImGui::Button("Goto", ImVec2(90 * sc, 0)))
            e.want_goto = e.sel;

        ImGui::EndDisabled();

        if(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            e.close = true;
    }

    ImGui::End();

    if(!open)
        e.close = true;
}

} // namespace

// Screen > Browse Notes. *shown: false when the open quest's screens can't have notes.
void zq_browse_screen_notes(bool *shown)
{
    *shown = zq255_map_version() >= 30;

    if(!*shown || !zcui::available())
        return;

    {
        zcui::Lock lock;

        if(g_ed.open)
            return;

        g_ed = NotesEd();
        g_ed.open = g_ed.focus = true;
        g_ed.all = (int)TheMaps.size();
        g_ed.here = Map.getCurrMap()*MAPSCRS + Map.getCurrScr();
    }

    const int layer = zcui::add_layer(notes_layer, NULL, 590);
    zcui::begin_session();
    int at = 0;
    const int all = (int)TheMaps.size();

    for(;;)
    {
        // a slice of the screens still to read, then a frame
        const std::chrono::steady_clock::time_point until = std::chrono::steady_clock::now() + std::chrono::milliseconds(30);
        std::map<int, std::string> found;

        while(at < all && std::chrono::steady_clock::now() < until)
        {
            const std::string n = notes_of(at);

            if(!n.empty())
                found[at] = n;

            ++at;
        }

        {
            zcui::Lock lock;
            g_ed.notes.insert(found.begin(), found.end());
            g_ed.read = at;
        }

        zcui::wait_frame(100);
        bool done;
        int edit, go;
        {
            zcui::Lock lock;
            done = g_ed.close;
            edit = g_ed.want_edit;
            go = g_ed.want_goto;
            g_ed.want_edit = g_ed.want_goto = -1;
            g_ed.busy = edit >= 0 && !done;
        }

        if(edit >= 0 && !done)
        {
            zq_edit_screen_notes(edit);
            const std::string n = notes_of(edit);
            zcui::Lock lock;

            if(n.empty())
                g_ed.notes.erase(edit);
            else
                g_ed.notes[edit] = n;

            g_ed.busy = false;
            g_ed.focus = true;
            continue;
        }

        if(go >= 0)
        {
            Map.setCurrMap(go/MAPSCRS);
            Map.setCurrScr(go%MAPSCRS);
            refresh(rALL);
            zcui::Lock lock;
            g_ed.here = go;
        }

        if(done || !zcui::available())
            break;
    }

    zcui::end_session();
    zcui::remove_layer(layer);
    zcui::Lock lock;
    g_ed.open = false;
}
