// ZQuest's Etc > Debug Console (2.55 and 3.0, a Dear ImGui window): the lines of its log, allegro.log, as
// they are written. It stays open while one edits, and opens again with ZQuest until it is closed
// (upstream's setting, [zquest] open_debug_console). Upstream shows them in a console window of their own.
//
// Written for the port (no jwin or Allegro code).

#include "precompiled.h" //always first

#include <string.h>
#include <deque>
#include <mutex>
#include <string>

#include "zdefs.h"
#include "zquest.h"
#include "zsys.h"
#include "zcport/ui.h"
#include "zq_imgui_fit.h"
#include "zq_ui_profile.h"

#include <imgui.h>

namespace
{

enum { MOST_LINES = 5000 };

// (never destroyed: the log is written to until the program is gone)
struct Log
{
    std::mutex lock;
    std::deque<std::string> lines;
    std::string part;           // a line still without its end
    bool cut;                   // the oldest lines are gone
    unsigned changes;
    Log() : cut(false), changes(0) {}
};

Log &g_log = *new Log;
int g_layer = 0;                // the window's, 0: closed
volatile bool g_close = false;  // its X was pressed

void add_line(const std::string &line)
{
    g_log.lines.push_back(line);

    if(g_log.lines.size() > MOST_LINES)
    {
        g_log.lines.pop_front();
        g_log.cut = true;
    }
}

int log_handler(const char *msg)
{
    if(msg)
    {
        std::lock_guard<std::mutex> hold(g_log.lock);

        for(const char *c = msg; *c; ++c)
            if(*c == '\n')
            {
                add_line(g_log.part);
                g_log.part.clear();
            }
            else if(*c != '\r')
                g_log.part += *c;

        ++g_log.changes;
    }

    if(g_layer)
        zcui::request_redraw();

    return zc_trace_handler(msg);
}

void log_layer(void *)
{
    const float sc = zcui::scale();
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + 8 * sc, vp->WorkPos.y + vp->WorkSize.y - 8 * sc), ImGuiCond_FirstUseEver, ImVec2(0, 1));
    ImGui::SetNextWindowSize(zq_fit_size(620 * sc, 220 * sc), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(240 * sc, 110 * sc), vp->WorkSize);
    bool open = true, hovered = false;

    if(ImGui::Begin("Debug Console###zqlogwindow", &open, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing))
    {
        static unsigned shown = 0;
        static bool follow = true;
        zq_keep_window_inside(240 * sc, 110 * sc);
        const bool clear = ImGui::Button("Clear");
        ImGui::SameLine();
        const bool copy = ImGui::Button("Copy All");
        ImGui::SameLine();
        ImGui::Checkbox("Follow the newest line", &follow);
        std::lock_guard<std::mutex> hold(g_log.lock);

        if(clear)
        {
            g_log.lines.clear();
            g_log.part.clear();
            g_log.cut = false;
        }

        if(copy)
        {
            std::string all;

            for(size_t i = 0; i < g_log.lines.size(); ++i)
                all += g_log.lines[i] + "\n";

            ImGui::SetClipboardText((all + g_log.part).c_str());
        }

        if(ImGui::BeginChild("lines", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar))
        {
            const int count = (int)g_log.lines.size() + (g_log.part.empty() ? 0 : 1);
            ImGuiListClipper clip;
            clip.Begin(count);

            while(clip.Step())
                for(int i = clip.DisplayStart; i < clip.DisplayEnd; ++i)
                {
                    const std::string &l = i < (int)g_log.lines.size() ? g_log.lines[i] : g_log.part;
                    ImGui::TextUnformatted(l.c_str(), l.c_str() + l.size());
                }

            if(follow && shown != g_log.changes)
            {
                shown = g_log.changes;
                ImGui::SetScrollY(ImGui::GetScrollMaxY() + count * ImGui::GetTextLineHeightWithSpacing());
            }
        }

        ImGui::EndChild();
        hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) ||
                  (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsAnyItemActive());
    }

    ImGui::End();

    // the mouse on this window isn't on what is under it; the keyboard stays the editor's
    if(hovered && !zcui::session_active())
        zcui::set_capture(true, ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup));

    if(!open)
        g_close = true;
}

bool is_open()
{
    return g_layer != 0;
}

void show(bool on)
{
    if(on == is_open() || (on && !zcui::available()))
        return;

    g_close = false;

    if(on)
        g_layer = zcui::add_layer(log_layer, NULL, 550);       // (over the menu bar, under the dialogs of the editor)
    else
    {
        zcui::remove_layer(g_layer);
        g_layer = 0;
    }

    zcui::request_redraw();
}

int toggle()
{
    show(!is_open());
    set_config_int("zquest", "open_debug_console", is_open() ? 1 : 0);
    return D_O_K;
}

void add_actions()
{
    zq_ui_add_action("@debug_console", toggle, 0, is_open);
}

zq_ui_registrar g_registrar(add_actions);

} // namespace

// From ZQuest's start: every line is kept for the window (the newest MOST_LINES of them).
void zq_log_start()
{
    register_trace_handler(log_handler);
}

// Every turn of the main loop.
void zq_log_poll()
{
    static bool first = true;

    if(first)
    {
        first = false;

        if(get_config_int("zquest", "open_debug_console", 0) != 0)
            show(true);
    }

    if(g_close && is_open())
        toggle();
}
