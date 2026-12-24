// session_replay.h - replays from the player's menu (Misc > Replay): a saved game's sessions, recorded while it
// is played as always and played back later, as 3.0 has them. docs/zplayer-replay.md tells how they work and
// how they differ from -record's raw recordings (replay.h), which start with the program and know no menus.
//
// A session is one stay in a game, from the file select screen until it is left. The recording holds the saved
// game it started from, and what the game read from outside while it ran: the buttons, scripts' keys and mouse,
// the clock, a sound still playing, the random seed, and what the menus and cheats changed. Everything else
// follows from that, so sound, menus, pauses and fast forward work in both.
//
// Outside a session every hook below returns at once.

#ifndef ZC_SESSION_REPLAY_H
#define ZC_SESSION_REPLAY_H

#include <time.h>
#include <string>

struct BITMAP;

// What the game reads. The value passed is the live one; in a playback the recorded one comes back.
enum ZcSessionValue
{
    SV_BUTTONS,             // load_control_state()'s 18 buttons, a bit each
    SV_MOUSE_X, SV_MOUSE_Y, SV_MOUSE_Z, SV_MOUSE_B,     // as the scripts get them
    SV_SOUND,               // the whistle's sound still plays
    SV_TUNE,                // the Triforce tune still plays
    SV_CLOCK, SV_SEED,
    SV_SHIFTS,              // key_shifts
    SV_MUSIC_AT, SV_MUSIC_LONG, SV_MUSIC_ENGINE, SV_SFX_AT,     // the music's and sounds' places, as scripts get them
    SV_PAD = 32,            // joybtn(n), n below 32
    SV_KEY = 64,            // key[n], n below 128
    SV_COUNT = SV_KEY + 128
};

extern bool zc_session_on;              // a session is recorded or played back
int zc_session_value_(int what, int live);
inline int zc_session_value(int what, int live) { return zc_session_on ? zc_session_value_(what, live) : live; }
inline time_t zc_session_time(time_t live) { return zc_session_on ? (time_t)(unsigned int)zc_session_value_(SV_CLOCK, (int)(unsigned int)live) : live; }

// title.cpp's titlescreen(): the session in progress ends; one waits to be played back; a game starts
// (before and after init_game()).
void zc_session_leave();
bool zc_session_pending();
void zc_session_begin();
void zc_session_loaded();

// syskeys(): around everything the menus and system keys do. 'paused': the game stands still meanwhile.
void zc_session_sys_enter(bool paused);
void zc_session_sys_leave();
void zc_session_stand();                // advanceframe(): what was done here while the game was paused

// Cheats that do more than change a setting call this first; true: not now (a playback runs its own).
enum ZcSessionCheat { SC_BOMBS, SC_KILL, SC_SECRETS, SC_SECRETS_PERM, SC_LINK_DATA };
bool zc_session_cheat(ZcSessionCheat c);
// The Link Data window: the init data as it was and is; true: not now.
bool zc_session_link_data(const void *before, const void *after, int size);

bool zc_session_playing();
// The game in progress came from a replay: nothing of it is saved.
bool zc_session_guest();
void zc_session_tell_unsaved();
void zc_session_saved();                // the saves were written

// Around writing the settings: a playback's own ones are not the player's.
void zc_session_config_begin();
void zc_session_config_end();

void zc_session_picture(BITMAP *frame); // updatescr(): the picture about to be shown
std::string zc_session_text();          // for the corner, "" when nothing is played back

// The menu.
int onReplayRecordNew();
int onReplayStop();
int onReplayLoad();
int onReplaySave();
int onReplayFrames();
void zc_session_menu_state(bool &record_new, bool &frames, bool &can_stop, bool &can_save);

// -replay with one of these files: played at once, and the program ends with it. False: not such a file.
bool zc_session_play_file(const char *path);
bool zc_session_from_switch();

#endif
