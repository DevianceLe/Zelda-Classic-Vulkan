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
        ImGui::TextUnformatted(a.text.c_str());

        if(!a.help.empty())
        {
            ImGui::Spacing();
            ImGui::TextDisabled("%s", a.help.c_str());
        }

        ImGui::PopTextWrapPos();
        ImGui::Spacing();

        for(size_t i = 0; i < a.checks.size(); ++i)
            ImGui::Checkbox(a.checks[i].label, &a.checks[i].on);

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

        ImGui::Spacing();

        for(size_t i = 0; i < a.buttons.size(); ++i)
        {
            if(i && a.buttons.size() <= 3)
                ImGui::SameLine();

            if(ImGui::Button(a.buttons[i].c_str(), ImVec2(a.buttons.size() <= 3 ? 0 : 280 * sc, 0)))
                a.answer = (int)i;
        }

        if(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            open = false;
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
