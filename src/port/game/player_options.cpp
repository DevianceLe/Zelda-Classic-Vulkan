// player_options.cpp - see player_options.h.
//
// The window is a Dear ImGui layer (platform thread, UI lock held) shown during a modal session that
// zc_player_options_window() holds open on the game thread, as the video settings are.
//
// Written for the port.

#include "precompiled.h" //always first

#include <chrono>
#include <string.h>
#include <thread>

#include "zc_alleg.h"
#include "zdefs.h"
#include "zelda.h"
#include "zc_sys.h"
#include "replay.h"
#include "zcport/display.h"
#include "zcport/ui.h"
#include "player_options.h"
#include "save_backups.h"
#include "jwin.h"
#include "jwinfsel.h"

#include <imgui.h>

extern bool midi_paused;
extern bool close_button_quit;
void music_pause();
void music_resume();
void pause_all_sfx();
void resume_all_sfx();

extern char *SAVE_FILE;
extern FONT *lfont;
std::string zc_save_icons_name(const char *file);

ZcPlayerOptions zc_player_opt;

namespace
{

const char *const SECTION = "zeldadx";

bool g_open = false, g_close = false, g_focus = false, g_browse = false;

const char *const title_looks[TITLE_LOOK_COUNT] = { "seasonal", "standard", "halloween" };     // (in the config)

int clamped(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

void heading(const char *text)
{
    ImGui::Spacing();
    ImGui::SeparatorText(text);
}

void check(const char *label, int *v, const char *tip)
{
    bool b = *v != 0;

    if(ImGui::Checkbox(label, &b))
        *v = b ? 1 : 0;

    ImGui::SetItemTooltip("%s", tip);
}

void layer(void *)
{
    if(!g_open)
        return;

    ZcPlayerOptions &o = zc_player_opt;
    const float sc = zcui::scale();
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::GetBackgroundDrawList()->AddRectFilled(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y), IM_COL32(0, 0, 0, 120));
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(vp->Size.x - 12 * sc, vp->Size.y - 12 * sc));

    if(g_focus)
    {
        ImGui::SetNextWindowFocus();
        g_focus = false;
    }

    bool open = true;

    if(ImGui::Begin("More Options###zplayer_options", &open,
                    ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove))
    {
        ImGui::SeparatorText("Playing");
        check("Pause in background", &o.pause_in_background, "The game and its music wait while another window has the keyboard.");
        ImGui::SetNextItemWidth(150 * sc);
        ImGui::InputInt("Fast-forward limit (frames a second)", &o.maxfps, 60, 60);
        ImGui::SetItemTooltip("How fast the game runs while ~ is held or Cap FPS is off; 60 is the normal speed.\n"
                              "0: as fast as this computer can. Below 60 it is slow motion.");
        o.maxfps = clamped(o.maxfps, 0, 10000);

        ImGui::SetNextItemWidth(200 * sc);
        ImGui::Combo("Time played", &o.showtime, "Not shown\0Shown (0:00:00)\0Shown (0:00:00.00)\0");
        ImGui::SetItemTooltip("In the lower left corner of the game.");
        ImGui::SetNextItemWidth(200 * sc);
        ImGui::Combo("Bottom 8 pixels", &o.bottom_8_px, "As the quest says\0Shown\0Hidden\0");
        ImGui::SetItemTooltip("Quests made in 2.55 or 3.0 can show 8 rows more of the playing field. Older quests never do.");

        heading("Starting");
        char name[32] = "Off";

        if(o.quickload_slot > 0)
            snprintf(name, sizeof(name), "Slot %d", o.quickload_slot);

        ImGui::SetNextItemWidth(200 * sc);

        if(ImGui::BeginCombo("Start with a saved game", name))
        {
            for(int i = 0; i <= 15; ++i)
            {
                if(i)
                    snprintf(name, sizeof(name), "Slot %d", i);
                else
                    strcpy(name, "Off");

                if(ImGui::Selectable(name, o.quickload_slot == i))
                    o.quickload_slot = i;
            }

            ImGui::EndCombo();
        }

        ImGui::SetItemTooltip("This saved game starts at once when the player does.");
        ImGui::BeginDisabled(o.quickload_slot > 0);
        check("Start with the game played last", &o.quickload_last, "The saved game played last starts at once when the player does.");
        ImGui::EndDisabled();
        check("Skip the title screen", &o.skip_title, "Straight to the file select screen, also after a reset.");
        ImGui::SetNextItemWidth(200 * sc);
        ImGui::Combo("ZQuest Classic title", &o.title_look, "By the season\0Standard\0Halloween\0");
        ImGui::SetItemTooltip("The backdrop of Settings > Title Screen > ZQuest Classic.\nBy the season: Halloween's on October 31st, the plain blue on other days.");
        check("No sound", &o.nosound, "No music and no sound effects at all. From the next start on.");

#ifndef __SWITCH__
        heading("Saved games");
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Folder:");
        ImGui::SameLine();
        const float room = 230 * sc;
        std::string where = o.save_folder[0] ? o.save_folder : "Beside the player";

        // (its end says more than its start)
        if(ImGui::CalcTextSize(where.c_str()).x > room)
        {
            while(where.size() > 1 && ImGui::CalcTextSize(("..." + where).c_str()).x > room)
            {
                size_t n = 1;

                while(n < where.size() && ((unsigned char)where[n] & 0xC0) == 0x80)
                    ++n;

                where.erase(0, n);
            }

            where = "..." + where;
        }

        ImGui::TextUnformatted(where.c_str());
        ImGui::SetItemTooltip("%s", o.save_folder[0] ? o.save_folder : "The folder the player runs in, as in 2.53.");
        ImGui::SameLine(0, 12 * sc);

        if(ImGui::Button("Choose..."))
            g_browse = true;

        ImGui::SetItemTooltip("Another folder for the saved games, from the next start on.");

        if(o.save_folder[0])
        {
            ImGui::SameLine();

            if(ImGui::Button("Default"))
                o.save_folder[0] = 0;

            ImGui::SetItemTooltip("Back to the player's own folder, from the next start on.");
        }

#endif
        heading("Snapshots (F12)");
        ImGui::SetNextItemWidth(150 * sc);
        ImGui::InputInt("Size (times the game's)", &o.snapshot_scale, 1, 1);
        o.snapshot_scale = clamped(o.snapshot_scale, 1, 10);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        const float w = 110 * sc, gap = ImGui::GetContentRegionAvail().x - w;

        if(gap > 0)
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + gap);

        if(ImGui::Button("Close", ImVec2(w, 0)))
            g_close = true;

        static bool popup_before = false;
        const bool popup = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup);

        if(!popup && !popup_before && !ImGui::IsAnyItemActive() && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
           (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)))
            g_close = true;

        popup_before = popup;
    }

    ImGui::End();

    if(!open)
        g_close = true;
}

bool starts_with(const char *s, const char *what)
{
    return !strncmp(s, what, strlen(what));
}

} // namespace

void zc_player_options_load()
{
    ZcPlayerOptions &o = zc_player_opt;
    o.pause_in_background = get_config_int(SECTION, "pause_in_background", 0) != 0;
    o.maxfps = clamped(get_config_int(SECTION, "maxfps", 0), 0, 10000);
    o.showtime = clamped(get_config_int(SECTION, "showtime", 0), 0, 2);
    o.snapshot_scale = clamped(get_config_int(SECTION, "snapshot_scale", 1), 1, 10);
    o.bottom_8_px = clamped(get_config_int(SECTION, "bottom_8_px", 0), 0, 2);
    o.quickload_slot = clamped(get_config_int(SECTION, "quickload_slot", 0), 0, 15);
    o.quickload_last = get_config_int(SECTION, "quickload_last", 0) != 0;
    o.skip_title = get_config_int(SECTION, "skip_title", 0) != 0;
    o.nosound = get_config_int(SECTION, "nosound", 0) != 0;
    o.title_look = TITLE_LOOK_SEASONAL;
    const char *const look = get_config_string(SECTION, "title_screen", "seasonal");

    for(int i = 0; i < TITLE_LOOK_COUNT; ++i)
        if(!stricmp(look, title_looks[i]))
            o.title_look = i;

    const char *const folder = get_config_string(SECTION, "save_folder", "");
    o.save_folder[0] = 0;

    if(strlen(folder) < sizeof(o.save_folder))
        strcpy(o.save_folder, folder);
}

void zc_player_options_save()
{
    const ZcPlayerOptions &o = zc_player_opt;
    set_config_int(SECTION, "pause_in_background", o.pause_in_background);
    set_config_int(SECTION, "maxfps", o.maxfps);
    set_config_int(SECTION, "showtime", o.showtime);
    set_config_int(SECTION, "snapshot_scale", o.snapshot_scale);
    set_config_int(SECTION, "bottom_8_px", o.bottom_8_px);
    set_config_int(SECTION, "quickload_slot", o.quickload_slot);
    set_config_int(SECTION, "quickload_last", o.quickload_last);
    set_config_int(SECTION, "skip_title", o.skip_title);
    set_config_int(SECTION, "nosound", o.nosound);
    set_config_string(SECTION, "title_screen", title_looks[o.title_look]);
    set_config_string(SECTION, "save_folder", o.save_folder);
}

static bool g_folder_missing;

std::string zc_save_folder_ready()
{
    std::string folder = zc_player_opt.save_folder;

    while(folder.size() > 1 && (folder[folder.size() - 1] == '/' || folder[folder.size() - 1] == '\\'))
        folder.erase(folder.size() - 1);

    if(!folder.empty() && !save_make_folder(folder.c_str()))
    {
        al_trace("The folder for the saved games, %s, can't be used; they are kept beside the player\n", folder.c_str());
        g_folder_missing = true;
        folder.clear();
    }

    return folder;
}

// A drive that isn't there, say: the saves go beside the player this time, and the setting stays.
void zc_save_folder_tell()
{
    if(!g_folder_missing)
        return;

    g_folder_missing = false;
    std::string folder = zc_player_opt.save_folder;

    if(folder.size() > 60)
        folder = "..." + folder.substr(folder.size() - 57);

    system_pal();
    jwin_alert("Folder for the Saved Games", folder.c_str(), "can't be opened or written to.",
               "This time the saved games are read and kept beside the player.", "O&K", NULL, 'o', 0, lfont);
    game_pal();
}

// Another folder for the saves; the ones there are now can go along.
static void choose_save_folder()
{
    char path[2048];
    strcpy(path, zc_player_opt.save_folder);

    if(path[0])
        put_backslash(path);

    if(!jwin_dfile_select_ex("Folder for the Saved Games", path, "sav", sizeof(path), -1, -1, lfont))
        return;

    std::string folder = path;

    while(folder.size() > 1 && (folder[folder.size() - 1] == '/' || folder[folder.size() - 1] == '\\'))
        folder.erase(folder.size() - 1);

    if(folder.empty() || folder.size() >= sizeof(zc_player_opt.save_folder))
        return;

    if(!save_make_folder(folder.c_str()))
    {
        jwin_alert("Folder for the Saved Games", "This folder can't be opened or written to.", "The one before stays.", NULL,
                   "O&K", NULL, 'o', 0, lfont);
        return;
    }

    strcpy(zc_player_opt.save_folder, folder.c_str());
    const std::string to = folder + "/" + get_filename(SAVE_FILE), icons = zc_save_icons_name(SAVE_FILE);

    if(exists(to.c_str()) || !exists(SAVE_FILE))
        return;

    if(jwin_alert("Folder for the Saved Games", "It has no saved games yet.", "Copy the ones you have now there?", "It is used from the next start on.",
                  "&Copy", "&Don't copy", 'c', 'd', lfont) != 1)
        return;

    if(!save_copy_file(SAVE_FILE, to.c_str()) ||
       (exists(icons.c_str()) && !save_copy_file(icons.c_str(), (folder + "/" + get_filename(icons.c_str())).c_str())))
        jwin_alert("Folder for the Saved Games", "The saved games could not be copied there.", "They are still where they were.", NULL, "O&K", NULL, 'o', 0, lfont);
}

void zc_player_options_window()
{
    if(!zcui::available())
        return;

    {
        zcui::Lock lock;

        if(g_open)
            return;

        g_open = g_focus = true;
        g_close = g_browse = false;
    }

    const int id = zcui::add_layer(layer, NULL, 600);
    zcui::begin_session();

    for(;;)
    {
        zcui::wait_frame(100);
        bool done, browse;
        {
            zcui::Lock lock;
            done = g_close;
            browse = g_browse;
        }

        if(browse && !done)
        {
            // (the window waits, unseen, while a folder is chosen)
            {
                zcui::Lock lock;
                g_open = g_browse = false;
            }
            zcui::end_session();
            choose_save_folder();
            zcui::begin_session();
            zcui::Lock lock;
            g_open = g_focus = true;
            continue;
        }

        if(done || close_button_quit || !zcui::available())
            break;
    }

    zcui::end_session();
    zcui::remove_layer(id);
    zcui::Lock lock;
    g_open = false;
}

void zc_wait_in_background()
{
    if(!zc_player_opt.pause_in_background || replay_active() || zcdisplay::window_in_front())
        return;

    const bool music = !midi_paused;

    if(music)
        music_pause();

    pause_all_sfx();

    while(!zcdisplay::window_in_front() && !close_button_quit && !Quit)
        rest(20);

    resume_all_sfx();

    if(music)
        music_resume();
}

void zc_limit_fast_forward()
{
    typedef std::chrono::steady_clock Clock;
    static Clock::time_point next;

    if(zc_player_opt.maxfps <= 0 || replay_active())
        return;

    const Clock::duration frame = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / zc_player_opt.maxfps));
    const Clock::time_point now = Clock::now();
    next += frame;

    if(next > now + frame || next + std::chrono::milliseconds(100) < now)     // (the first one after a while)
        next = now;
    else if(next > now)
        std::this_thread::sleep_until(next);
}

int zc_quickload(int argc, char **argv, int last_played)
{
    // (a test, a replay or a quest to run decides for itself)
    static const char *const others[] = { "-test", "-replay", "-record", "-assert", "-update", "-quest", "-q255", "-q30", "-qst", "-load", "-slot",
                                          "-only", "-standalone" };

    for(int i = 1; i < argc; ++i)
        for(size_t j = 0; j < sizeof(others) / sizeof(others[0]); ++j)
            if(starts_with(argv[i], others[j]))
                return 0;

    if(getenv("ZC_TEST_START"))
        return 0;

    return zc_player_opt.quickload_slot ? zc_player_opt.quickload_slot : zc_player_opt.quickload_last ? last_played : 0;
}
