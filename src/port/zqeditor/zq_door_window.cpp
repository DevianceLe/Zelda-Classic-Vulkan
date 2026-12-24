// A screen's doors, after 3.0's window: see zq_door_window.h.

#include "precompiled.h" //always first

#include <allegro.h>

#include <map>
#include <stdio.h>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zsys.h"
#include "zq_class.h"
#include "zq_misc.h"
#include "zquest.h"
#include "zcport/ui.h"
#include "zq_door_window.h"
#include "zq_imgui_fit.h"
#include "zq_options.h"
#include "zq_q255.h"
#include "zq_q255_store.h"

#include <imgui.h>

extern bool saved;
extern word door_combo_set_count;
extern DoorComboSet *DoorComboSets;
void restore_mouse();

namespace
{

enum { NO_DOOR = 16 };                      // upstream's dNONE

struct DoorType { int type; const char *name; };

const DoorType door_types[] =
{
    { NO_DOOR, "(None)" }, { dWALL, "Wall" }, { dOPEN, "Open" }, { dLOCKED, "Locked" }, { dSHUTTER, "Shutter" },
    { dBOMB, "Bombable" }, { dWALK, "Walk-through" }, { d1WAYSHUTTER, "1-Way Shutter" }, { dBOSS, "Boss" }
};

struct Doors
{
    int door[4], set;

    bool operator==(const Doors &o) const
    {
        for(int i = 0; i < 4; ++i)
            if(door[i] != o.door[i])
                return false;

        return set == o.set;
    }
};

struct State
{
    bool open, busy, focus, none;           // none: "(None)" can be picked
    int answer;                             // -1 not yet, 0 Cancel, 1 OK
    Doors now;
    std::vector<std::string> sets;

    State() : open(false), busy(false), focus(false), none(false), answer(-1) {}
};

State g_d;

void door_list(const char *id, int &door, float w)
{
    char other[32];
    snprintf(other, sizeof(other), "(Door type %d)", door);
    const char *now = other;

    for(size_t i = 0; i < sizeof(door_types) / sizeof(*door_types); ++i)
        if(door_types[i].type == door)
            now = door_types[i].name;

    ImGui::SetNextItemWidth(w);

    if(!ImGui::BeginCombo(id, now))
        return;

    for(size_t i = 0; i < sizeof(door_types) / sizeof(*door_types); ++i)
    {
        const DoorType &t = door_types[i];

        if(t.type == NO_DOOR && !g_d.none)
            continue;

        if(ImGui::Selectable(t.name, t.type == door))
            door = t.type;

        if(t.type == door)
            ImGui::SetItemDefaultFocus();
    }

    ImGui::EndCombo();
}

void door_layer(void *)
{
    State &d = g_d;

    if(!d.open)
        return;

    const float sc = zcui::scale();
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    // (beside the map, which shows the doors)
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.98f, vp->WorkPos.y + vp->WorkSize.y * 0.1f),
                            ImGuiCond_Appearing, ImVec2(1, 0));

    if(d.focus)
    {
        ImGui::SetNextWindowFocus();
        d.focus = false;
    }

    bool open = true;

    if(ImGui::Begin("Select Door###zqdoors", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                    ImGuiWindowFlags_AlwaysAutoResize))
    {
        const float w = 150 * sc, gap = ImGui::GetStyle().ItemSpacing.x, x = ImGui::GetCursorPosX();
        ImGui::TextUnformatted("Note: This only applies to 'NES Dungeon style' screens!");
        ImGui::Spacing();
        ImGui::SetCursorPosX(x + (w + gap) / 2);
        door_list("##top", d.now.door[up], w);
        door_list("##left", d.now.door[left], w);
        ImGui::SameLine();
        door_list("##right", d.now.door[right], w);
        ImGui::SetCursorPosX(x + (w + gap) / 2);
        door_list("##bottom", d.now.door[down], w);
        ImGui::Spacing();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Door Combo Set");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);

        if(ImGui::BeginCombo("##set", d.now.set < (int)d.sets.size() ? d.sets[d.now.set].c_str() : ""))
        {
            for(size_t i = 0; i < d.sets.size(); ++i)
            {
                ImGui::PushID((int)i);

                if(ImGui::Selectable(d.sets[i].c_str(), (int)i == d.now.set))
                    d.now.set = (int)i;

                if((int)i == d.now.set)
                    ImGui::SetItemDefaultFocus();

                ImGui::PopID();
            }

            ImGui::EndCombo();
        }

        ImGui::Spacing();

        if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
            d.answer = 1;

        ImGui::SameLine();

        if(d.none)
        {
            if(ImGui::Button("Clear", ImVec2(90 * sc, 0)))
                for(int i = 0; i < 4; ++i)
                    d.now.door[i] = NO_DOOR;

            ImGui::SameLine();
        }

        if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)))
            d.answer = 0;

        if(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && zq_modal_escape(d.busy))
            open = false;
    }

    ImGui::End();

    if(!open)
        d.answer = 0;
}

// The screen as it was: everything the doors change.
struct Before
{
    std::vector<word> data;
    std::vector<byte> cset;
    byte door[4];
    word set;
    bool fields_on;
    std::map<std::string, TapeField> fields;
    Doors shown;

    void put(mapscr &m, int index) const
    {
        for(int q = 0; q < 176; ++q)
        {
            m.data[q] = data[q];
            m.cset[q] = cset[q];
        }

        for(int i = 0; i < 4; ++i)
            m.door[i] = door[i];

        m.door_combo_set = set;

        if(fields_on)
            zq255.screen_fields[index] = fields;
        else
            zq255.screen_fields.erase(index);
    }
};

// As 3.0: a side is drawn when its door or the set is another one, and "(None)" draws nothing.
void put_doors(mapscr &m, int index, const Before &b, const Doors &now, bool newer)
{
    b.put(m, index);
    m.door_combo_set = now.set;

    for(int i = 0; i < 4; ++i)
    {
        if(now.door[i] == b.shown.door[i] && now.set == b.shown.set)
            continue;

        if(now.door[i] == NO_DOOR)
            m.door[i] = dWALL;
        else
            Map.putdoor(i, now.door[i]);

        if(newer)
            zq255_screen_door(index, i, now.door[i]);
    }

    // (upstream leaves a square alone that the set has no combo for)
    if(newer)
        for(int q = 0; q < 176; ++q)
            if(!m.data[q] && b.data[q])
            {
                m.data[q] = b.data[q];
                m.cset[q] = b.cset[q];
            }
}

} // namespace

bool zq_door_window()
{
    const bool newer = zq255_quest_is_newer();

    if((!newer && zq_ui_profile_gen() < 0x300) || !zcui::available())
        return false;

    mapscr &m = *Map.CurrScr();
    const int index = Map.getCurrMap() * MAPSCRS + Map.getCurrScr();
    Before b;
    b.data.assign(176, 0);
    b.cset.assign(176, 0);

    for(int q = 0; q < 176; ++q)
    {
        b.data[q] = m.data[q];
        b.cset[q] = m.cset[q];
    }

    b.set = m.door_combo_set;
    b.shown.set = m.door_combo_set;
    bool none = newer;

    for(int i = 0; i < 4; ++i)
    {
        b.door[i] = m.door[i];
        const int saved_door = newer ? zq255_screen_door(index, i, -1) : -1;
        none = none && saved_door >= 0;
        b.shown.door[i] = saved_door >= 0 ? saved_door : m.door[i];
    }

    std::map<int, std::map<std::string, TapeField> >::const_iterator f = zq255.screen_fields.find(index);

    if((b.fields_on = f != zq255.screen_fields.end()))
        b.fields = f->second;

    {
        zcui::Lock lock;

        if(g_d.open)
            return true;

        g_d = State();
        g_d.now = b.shown;
        g_d.none = none;

        for(int i = 0; i < door_combo_set_count; ++i)
            g_d.sets.push_back(DoorComboSets[i].name);

        g_d.open = g_d.focus = true;
    }

    restore_mouse();
    const int layer = zcui::add_layer(door_layer, NULL, 590);
    zcui::begin_session();
    Doors drawn = b.shown;
    int answer = -1;

    while(answer < 0 && zcui::available())
    {
        zcui::wait_frame(100);
        Doors now;
        {
            zcui::Lock lock;
            answer = g_d.answer;
            now = g_d.now;
        }

        if(!(now == drawn))
        {
            put_doors(m, index, b, now, newer);
            drawn = now;
            refresh(rMAP | rNOCURSOR);
            custom_vsync();                 // (nothing else shows the screen while the window is open)
        }
    }

    zcui::end_session();
    zcui::remove_layer(layer);
    {
        zcui::Lock lock;
        g_d.open = false;
    }

    // one step for undo: from the screen as it was
    b.put(m, index);

    if(answer == 1 && !(drawn == b.shown))
    {
        Map.Ugo();
        put_doors(m, index, b, drawn, newer);
        saved = false;
    }

    refresh(rALL);
    return true;
}
