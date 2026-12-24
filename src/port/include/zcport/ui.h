/*
 * zplayer's user interface layer: Dear ImGui, drawn by the Vulkan presenter
 * over the game picture at the window's own resolution (menus, dialogs,
 * settings). It replaces jwin in zplayer.
 *
 * Threads. ImGui runs on the platform thread, which owns the window and the
 * presenter: it feeds SDL events to ImGui and builds one UI frame for every
 * frame it shows. Game-side UI code registers "layers": functions the
 * platform thread calls between ImGui::NewFrame() and ImGui::Render(), with
 * the UI lock held. Game-thread code that shares state with a layer takes the
 * same lock (zcui::Lock) while it reads or changes that state.
 *
 * Sessions. While at least one session is open (a menu or dialog is up), the
 * platform redraws continuously and keyboard, mouse and gamepad input go to
 * the UI only; the game sees no key or button changes. Sessions nest.
 *
 * Typical modal use on the game thread:
 *
 *     zcui::begin_session();
 *     while(!done)
 *         zcui::wait_frame(100);      // the layer sets 'done' (under the lock)
 *     zcui::end_session();
 *
 * C++ only. Include after <allegro.h> if both are needed; it includes
 * neither SDL nor Vulkan, only <imgui.h> is needed by layer code.
 */

#ifndef ZCPORT_UI_H
#define ZCPORT_UI_H

#include <string>
#include <vector>

namespace zcui
{

typedef void (*LayerFn)(void *user);

/* Register a layer; layers run in ascending 'order' every UI frame.
 * Returns an id for remove_layer(). Thread-safe. */
int  add_layer(LayerFn fn, void *user, int order);
void remove_layer(int id);

/* The UI lock: layers run with it held. Recursive. */
void lock();
void unlock();

struct Lock
{
    Lock() { lock(); }
    ~Lock() { unlock(); }
private:
    Lock(const Lock &);
    Lock &operator=(const Lock &);
};

/* Modal sessions (see above). Thread-safe. */
void begin_session();
void end_session();
bool session_active();

/* Game thread: wait until the platform has built the next UI frame (or
 * 'timeout_ms' passed). Returns true if a frame was built. Must not be called
 * with the UI lock held. */
bool wait_frame(int timeout_ms);

/* Ask the platform to show a new frame soon (state changed). */
void request_redraw();

/* True when UI frames can be shown (the Vulkan presenter is running). When
 * false, layers are never called; modal code must not wait for them. */
bool available();

/* UI scale (1.0 = 96 dpi); fonts and sizes are already scaled by it. It is
 * the display's scale times the user's factor below. */
float scale();

/* The user's UI scale factor (Video Settings, 1.0 = 100 %), multiplied
 * with the display's own scale. Takes effect with the next UI frame.
 * Thread-safe. */
void set_user_scale(float factor);
float user_scale();

/* The letters of menus and windows: a font file in the folder "customfonts" beside the program
 * (.ttf, .otf or .ttc; its name), or "" for the system's. A file that can't be read: the system's.
 * Takes effect with the next UI frame. Thread-safe. */
void set_font(const char *file);
std::vector<std::string> font_files();

/* The windows' look (an editor's interface profile): 0 the port's own flat dark look; 1 classic,
 * square and framed, in the 13 jwin colours given (0xRRGGBB: box, light, medlt, meddark, dark,
 * boxfg, titlel, titler, titlefg, textbg, textfg, selbg, selfg). Takes effect with the next UI
 * frame. Thread-safe. */
void set_look(int kind, const unsigned *colors13);

/* While no session is open: stop this kind of input at the UI, so that the
 * game does not see it (an overlay such as a menu bar over a running editor).
 * Called from layers, every frame. */
void set_capture(bool mouse, bool keys);

/* The Shift, Ctrl (or Cmd) and Alt keys held at the last click or key press: what a window opened
 * was opened with. During a session the game's own key table doesn't have them. Thread-safe. */
enum { HELD_SHIFT = 1, HELD_CTRL = 2, HELD_ALT = 4 };
int pressed_mods();

/* A second window of the program's own beside the game's, for what is watched while the game goes
 * on (the script debugger). `fn` draws it like a layer, with the UI lock held, but in an ImGui
 * context of its own; it has a frame of the window's whole size to fill, and the context's second
 * font has one width for every letter. `rect`: x, y, width and height to open it at (NULL: beside
 * the game's). Input to it never reaches the game, and nothing waits for it. One at a time.
 * False where there can't be one (phones, consoles) or it didn't open. Game thread. */
bool side_open(const char *title, const int *rect, LayerFn fn, void *user);
void side_close();
bool side_is_open();
bool side_close_asked();        /* its close button was pressed */
bool side_rect(int *rect);
void side_takes_f_keys(bool on);    /* F5, F6, F10 and F11 are its keys while the game's window is in front, too */

} // namespace zcui

#endif /* ZCPORT_UI_H */
