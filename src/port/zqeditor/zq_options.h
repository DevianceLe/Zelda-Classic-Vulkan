// ZQuest's options that 2.55's and 3.0's ZQuest have and 2.53's hasn't, and the options window (Etc >
// Options) of their interfaces. What each does is where ZQuest does it (zquest.cpp, zq_class.cpp,
// zq_tiles.cpp, ...), only while a 2.55 or 3.0 interface is shown (zq_opt_on()): 2.53's stays as it is.
//
// Written for the port (behavior and labels from upstream ZQuest Classic 2.55/3.0, GPL; no jwin or
// Allegro code).

#ifndef ZQ_OPTIONS_H
#define ZQ_OPTIONS_H

struct BITMAP;
int zq_ui_profile_gen();                    // zq_ui_profile.cpp

struct ZqOptions
{
    int lpal_keys_off;                      // the level palette shortcuts only say that they are off
    int dark_corner;                        // dark screens have a dithered corner
    int no_layer_warning;                   // flags placed on another layer than they work on: no note
    int flags_by_number;                    // the flag list by number, not by name
    int info_bg;                            // black behind the text at the map's top left
    int hide_mouse;                         // no pointer where the combo brush shows
    int list_search;                        // typing in a list looks for the whole text
    int compile_on_save;
    int auto_brush;                         // dragging over the combo columns sizes the brush
    int favorite_modes;                     // marks on favorites that are aliases, pools or autocombos
    int drag_from_center;                   // 3.0
    int smart_ffcs;                         // 3.0
    int tip_frame;                          // a frame around what a tooltip is about
    int no_edges;                           // no neighbors around the map's screen
    int combo_protection;                   // moving or writing over combos that are used asks first
    int save_window_size, save_window_pos;

    int minimap_cursor;                     // 0 white, 1 black and white, 2 red and blue
    int combo_cursor, tile_page_cursor, combo_page_cursor, tip_color;       // colors 0-15
    int checker1, checker2;
    int dither_bg;                          // -1: color 0
    int cursor_scale;                       // percent, 100-500
    int sfx_ok, sfx_failed, sfx_slots;      // compiling's sounds (0: none)
    int sfx_volume;                         // 0-255
    int tip_timer;                          // frames until a tooltip shows
    int bottom8;                            // the map's last 8 lines: 0 shown, 1 coarsely and 2 finely dithered
    int snapshot_scale;                     // 1-5
    int undo_steps;                         // 2.53's interface: undo in steps (the newer ones always have it)
};

extern ZqOptions zq_opt;

inline bool zq_opt_on() { return zq_ui_profile_gen() >= 0x255; }

void zq_options_load();
void zq_options_save();
// The pointer's size, the tooltips' time and the dark corner of the interface shown: after the options
// or the interface have changed.
void zq_options_apply();
// Etc > Options. false: no window could open (2.53's dialog is shown then).
bool zq_options_window();

// "Nothing here" as a checkerboard (Invalid Data BG): cells half a square wide, the top left one in the
// second color. false: another picture is picked, and nothing was drawn.
bool zq_checkers(BITMAP *dest, int x, int y, int w, int h, int square);
// The sound of a compile that worked, failed, or whose scripts are in their slots.
void zq_compile_sound(int sample);

#endif
