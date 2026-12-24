// player_options.h - the player's Settings > More Options... (3.0's launcher has these for its player).
//
// Kept in zc.cfg [zeldadx] under upstream's names. Everything is off or as 2.53 has it until it is set.

#ifndef ZC_PLAYER_OPTIONS_H
#define ZC_PLAYER_OPTIONS_H

#include <string>

struct ZcPlayerOptions
{
    int pause_in_background;    // the game waits while another window has the keyboard
    int maxfps;                 // frames a second with the speed limit off (0: as many as there can be)
    int showtime;               // the time played, in the corner: 1 h:mm:ss, 2 with hundredths
    int snapshot_scale;         // 1 to 10
    int bottom_8_px;            // 2.55/3.0 quests: 0 as the quest says, 1 shown, 2 hidden
    int quickload_slot;         // this saved game starts at once (0: none)
    int quickload_last;         // else the one played last
    int skip_title;             // straight to the file select screen
    int nosound;
    int title_look;             // the ZQuest Classic title's backdrop: TITLE_LOOK_*
    char save_folder[1024];     // where the saved games are ("": beside the player)
};

enum { TITLE_LOOK_SEASONAL, TITLE_LOOK_STANDARD, TITLE_LOOK_HALLOWEEN, TITLE_LOOK_COUNT };

extern ZcPlayerOptions zc_player_opt;

void zc_player_options_load();
void zc_player_options_save();

// The window; returns when it is closed. The caller saves the config.
void zc_player_options_window();

// The saves' folder for this run, made if it isn't there; "" when none is chosen or it can't be used.
std::string zc_save_folder_ready();
void zc_save_folder_tell();             // says so in the second case (once the screen is up)

// The game's frame, before anything else: waits as long as the window is in the background.
void zc_wait_in_background();

// The frame limit with "Cap FPS" off.
void zc_limit_fast_forward();

// -load or the config: the saved game (from 1) to start with, 0 for the title screen.
int zc_quickload(int argc, char **argv, int last_played);

#endif
