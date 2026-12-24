// See zq_ask.h. Written for the port (no jwin or Allegro code).

#include "precompiled.h" //always first

#include <stdint.h>
#include <string>
#include <vector>

#include "zcport/ui.h"
#include "zq_ask.h"

#include <imgui.h>

namespace
{

ZqAsk g_ask;
int g_frames = 0;           // since the question came up

// The keys, line by line: the second half beside the first when there are many.
void show_keys(const std::vector<ZqAskKey> &keys)
{
    const size_t n = keys.size(), rows = n > 20 ? (n + 1) / 2 : n;
    const int cols = n > 20 ? 4 : 2;

    if(!n || !ImGui::BeginTable("keys", cols, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_BordersInnerV))
        return;

    for(size_t r = 0; r < rows; ++r)
    {
        ImGui::TableNextRow();

        for(size_t i = r; i < n; i += rows)
        {
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(keys[i].key);
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", keys[i].what);
        }
    }

    ImGui::EndTable();
}

// true: the keyboard is on one of them, which Enter switches then
bool show_checks(std::vector<ZqAskCheck> &checks)
{
    bool on_one = false;
    const size_t n = checks.size(), rows = n > 10 ? (n + 1) / 2 : n;

    if(!n || !ImGui::BeginTable("checks", n > 10 ? 2 : 1, ImGuiTableFlags_SizingFixedFit))
        return false;

    for(size_t r = 0; r < rows; ++r)
    {
        ImGui::TableNextRow();

        for(size_t i = r; i < n; i += rows)
        {
            ImGui::TableNextColumn();
            ImGui::Checkbox(checks[i].label, &checks[i].on);
            on_one = on_one || ImGui::IsItemFocused();

            if(checks[i].tip && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                ImGui::SetTooltip("%s", checks[i].tip);
        }
    }

    ImGui::EndTable();
    return on_one;
}

void ask_layer(void *)
{
    ZqAsk &a = g_ask;

    if(!a.open)
        return;

    const float sc = zcui::scale();
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    // (the window keeps the size of the question before for its first frame: centered once it has its own)
    ImGui::SetNextWindowPos(vp->GetCenter(), g_frames < 3 ? ImGuiCond_Always : ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ++g_frames;

    if(a.focus)
    {
        ImGui::SetNextWindowFocus();
        a.focus = false;
    }

    bool open = true;
    const std::string name = a.title + "###zqask";

    if(ImGui::Begin(name.c_str(), &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                    ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 440 * sc);

        if(!a.text.empty())
            ImGui::TextUnformatted(a.text.c_str());

        if(!a.help.empty())
        {
            ImGui::Spacing();
            ImGui::TextDisabled("%s", a.help.c_str());
        }

        ImGui::PopTextWrapPos();
        ImGui::Spacing();

        show_keys(a.keys);
        bool elsewhere = show_checks(a.checks);

        if(a.checks.size() > 10)
        {
            const bool all = ImGui::SmallButton("All");
            elsewhere = elsewhere || ImGui::IsItemFocused();
            ImGui::SameLine();
            const bool none = ImGui::SmallButton("None");
            elsewhere = elsewhere || ImGui::IsItemFocused();

            for(size_t i = 0; (all || none) && i < a.checks.size(); ++i)
                a.checks[i].on = all;
        }

        for(size_t i = 0; i < a.nums.size(); ++i)
        {
            ZqAskNum &n = a.nums[i];
            ImGui::SetNextItemWidth(130 * sc);
            const int one = 1, row = 16;    // (InputInt shows a hex number with eight digits)
            ImGui::InputScalar(n.label, ImGuiDataType_S32, &n.value, &one, &row, n.hex ? "%02X" : "%d",
                               n.hex ? ImGuiInputTextFlags_CharsHexadecimal : 0);
            n.value = n.value < n.lo ? n.lo : n.value > n.hi ? n.hi : n.value;

            if(n.hex)
            {
                ImGui::SameLine();
                ImGui::TextDisabled("(%d)", n.value);
            }
        }

        for(size_t i = 0; i < a.reals.size(); ++i)
        {
            ZqAskReal &n = a.reals[i];
            ImGui::SetNextItemWidth(130 * sc);
            ImGui::InputDouble(n.label, &n.value, 1, 15, "%.4g");
            n.value = n.value < n.lo ? n.lo : n.value > n.hi ? n.hi : n.value;
        }

        ImGui::Spacing();

        for(size_t i = 0; i < a.buttons.size(); ++i)
        {
            if(i && a.buttons.size() <= 3)
                ImGui::SameLine();

            if(ImGui::Button(a.buttons[i].c_str(), ImVec2(a.buttons.size() <= 3 ? 0 : 280 * sc, 0)))
                a.answer = (int)i;

            elsewhere = elsewhere || (i && ImGui::IsItemFocused());
        }

        if(!a.copy_name.empty())
        {
            ImGui::SameLine();

            if(ImGui::Button(a.copy_name.c_str()))
            {
                ImGui::SetClipboardText(a.copy_text.c_str());
                a.copied = true;
            }

            elsewhere = elsewhere || ImGui::IsItemFocused();

            if(a.copied)
            {
                ImGui::SameLine();
                ImGui::AlignTextToFramePadding();
                ImGui::TextDisabled("It is in the clipboard.");
            }
        }

        if(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            open = false;

        // Enter is the first button, also from a number just typed, unless the keyboard is on something it works itself
        // (a list of choices has no such button)
        if(a.answer < 0 && g_frames > 2 && a.buttons.size() <= 3 && !(elsewhere && ImGui::GetIO().NavVisible) &&
           ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
           (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)))
            a.answer = 0;
    }

    ImGui::End();

    if(!open)
        a.answer = (int)a.buttons.size() - 1;
}

} // namespace

int zq_ask(ZqAsk &a)
{
    const int none = (int)a.buttons.size() - 1;

    if(!zcui::available())
        return none;

    {
        zcui::Lock lock;

        if(g_ask.open)
            return none;

        g_ask = a;
        g_ask.open = g_ask.focus = true;
        g_ask.answer = -1;
        g_frames = 0;
    }

    const int layer = zcui::add_layer(ask_layer, NULL, 595);
    zcui::begin_session();
    int answer = -1;

    while(answer < 0 && zcui::available())
    {
        zcui::wait_frame(100);
        zcui::Lock lock;
        answer = g_ask.answer;
    }

    zcui::end_session();
    zcui::remove_layer(layer);
    zcui::Lock lock;
    a = g_ask;
    g_ask.open = false;
    return answer < 0 ? none : answer;
}

void zq_tell(const std::string &title, const std::string &text)
{
    ZqAsk a;
    a.title = title;
    a.text = text;
    a.buttons.push_back("OK");
    zq_ask(a);
}

void zq_tell_keys(const std::string &title, const std::string &text, const ZqAskKey *keys, int count)
{
    ZqAsk a;
    a.title = title;
    a.text = text;
    a.keys.assign(keys, keys + count);
    a.buttons.push_back("OK");
    zq_ask(a);
}
