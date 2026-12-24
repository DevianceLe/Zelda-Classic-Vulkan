// zqeditor: a test driver. With the environment variable ZQ_UI_SCRIPT set to a
// file name, commands appended to that file are fed to the program as SDL
// input events, so a dialog or page can be exercised without taking the
// keyboard focus or moving the real mouse. Unset, this does nothing.
//
// Commands, one per line (coordinates are window pixels):
//   move X Y | click X Y [HOLD_MS] | rclick X Y | dclick X Y | wait MS | key NAME [MS] | type TEXT
//   wheel X Y N     (the mouse wheel over X Y: N notches, positive away from the user)
//   down NAME | up NAME     (a key held across other commands, for shortcuts)
//   drag X1 Y1 X2 Y2        (the left button held from one point to the other)
//   waitsize W H [MS]       (waits, MS at most (30000), until the window is W x H pixels, 0 for
//                            any, and has stayed so for 300 ms: test windows get resized by a tiler)
//   padraw | padstd | padbtn N V | padhat H V | padaxis A V   (a virtual pad, see pad_attach)
// The number of commands handled is written to <file>.pos after each one.
//
// Written from scratch for zcport.

#include <SDL3/SDL.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <thread>
#if !defined(_WIN32)
#include <unistd.h>
#endif

extern "C" int set_display_switch_mode(int mode);

// A program's own script commands (zqeditor's menu audit, zq_audit.cpp): non-zero when it took
// the line. NULL unless the program set it.
extern "C" { int (*zc_autotest_command)(const char *line) = NULL; }

namespace
{

SDL_WindowID window_id()
{
    int n = 0;
    SDL_Window **list = SDL_GetWindows(&n);
    SDL_WindowID id = (list && n > 0) ? SDL_GetWindowID(list[0]) : 0;
    SDL_free(list);
    return id;
}

// On the thread that owns the window: SDL's window calls are not safe elsewhere.
void SDLCALL make_unfocusable(void *)
{
    int n = 0;
    SDL_Window **list = SDL_GetWindows(&n);
    if(list && n > 0)
        SDL_SetWindowFocusable(list[0], false);
    SDL_free(list);
}

// The driver thread runs until the program ends. It reads its file through the
// C++ runtime's streams, and exit() frees their locale data after the program's
// own static objects are gone: a read at that moment called through freed
// memory and crashed the program as it closed (about 1 run in 150 under the
// test tools). ~Start stops the thread before that.
std::atomic<bool> g_stop(false);
std::atomic<bool> g_running(false);

// In short steps, so the thread notices g_stop.
void pause_ms(int ms)
{
    for(int left = ms; left > 0 && !g_stop; left -= 10)
        std::this_thread::sleep_for(std::chrono::milliseconds(left < 10 ? left : 10));
}

void motion(float x, float y)
{
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.windowID = window_id();
    e.motion.x = x;
    e.motion.y = y;
    SDL_PushEvent(&e);
    pause_ms(70);
}

void button(int which, bool down, float x, float y)
{
    SDL_Event e;
    SDL_zero(e);
    e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.windowID = window_id();
    e.button.button = (Uint8)which;
    e.button.down = down;
    e.button.clicks = 1;
    e.button.x = x;
    e.button.y = y;
    SDL_PushEvent(&e);
    pause_ms(70);
}

// A turn of the mouse wheel by n notches (positive: up / away) with the mouse at x, y.
void wheel(float x, float y, int n)
{
    motion(x, y);
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_MOUSE_WHEEL;
    e.wheel.windowID = window_id();
    e.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
    e.wheel.y = (float)n;
    e.wheel.integer_y = n;
    e.wheel.mouse_x = x;
    e.wheel.mouse_y = y;
    SDL_PushEvent(&e);
    pause_ms(70);
}

// hold: how long the button stays down. The editor polls the mouse once a frame, and while
// it is busy redrawing a 70 ms press can fall between two polls.
void click(int which, float x, float y, int hold = 0)
{
    motion(x, y);
    button(which, true, x, y);
    if(hold > 0)
        pause_ms(hold);
    button(which, false, x, y);
}

SDL_Scancode scancode_of(const std::string &name)
{
    if(name == "ESC") return SDL_SCANCODE_ESCAPE;
    if(name == "ENTER") return SDL_SCANCODE_RETURN;
    if(name == "SPACE") return SDL_SCANCODE_SPACE;
    if(name == "TAB") return SDL_SCANCODE_TAB;
    if(name == "UP") return SDL_SCANCODE_UP;
    if(name == "DOWN") return SDL_SCANCODE_DOWN;
    if(name == "LEFT") return SDL_SCANCODE_LEFT;
    if(name == "RIGHT") return SDL_SCANCODE_RIGHT;
    if(name == "PGUP") return SDL_SCANCODE_PAGEUP;
    if(name == "PGDN") return SDL_SCANCODE_PAGEDOWN;
    if(name == "BKSP") return SDL_SCANCODE_BACKSPACE;
    if(name == "DEL") return SDL_SCANCODE_DELETE;
    if(name == "HOME") return SDL_SCANCODE_HOME;
    if(name == "END") return SDL_SCANCODE_END;
    if(name == "CTRL") return SDL_SCANCODE_LCTRL;
    if(name == "SHIFT") return SDL_SCANCODE_LSHIFT;
    if(name == "ALT") return SDL_SCANCODE_LALT;
    if(name.size() == 1 && name[0] >= 'A' && name[0] <= 'Z')
        return (SDL_Scancode)(SDL_SCANCODE_A + (name[0] - 'A'));
    if(name.size() == 1 && name[0] >= '1' && name[0] <= '9')
        return (SDL_Scancode)(SDL_SCANCODE_1 + (name[0] - '1'));
    if(name == "0") return SDL_SCANCODE_0;
    if(name == "LBRACKET") return SDL_SCANCODE_LEFTBRACKET;     // [ and ], ZQuest's flag keys
    if(name == "RBRACKET") return SDL_SCANCODE_RIGHTBRACKET;
    if(name == "MINUS") return SDL_SCANCODE_MINUS;               // the zoom keys, with Ctrl
    if(name == "EQUALS") return SDL_SCANCODE_EQUALS;
    if(name.size() == 2 && name[0] == 'F' && name[1] >= '1' && name[1] <= '9')
        return (SDL_Scancode)(SDL_SCANCODE_F1 + (name[1] - '1'));
    return SDL_SCANCODE_UNKNOWN;
}

// The modifiers "down CTRL" and the like hold: key events carry them as real ones do, which
// is where the newer UI's text fields read them (Ctrl+A to select a field's text).
SDL_Keymod g_mods = SDL_KMOD_NONE;

void key_event(SDL_Scancode sc, bool down)
{
    SDL_Keymod bit = sc == SDL_SCANCODE_LCTRL ? SDL_KMOD_LCTRL : sc == SDL_SCANCODE_LSHIFT ? SDL_KMOD_LSHIFT
                   : sc == SDL_SCANCODE_LALT ? SDL_KMOD_LALT : SDL_KMOD_NONE;

    if(down)
        g_mods = (SDL_Keymod)(g_mods | bit);
    else
        g_mods = (SDL_Keymod)(g_mods & ~bit);

    SDL_Event e;
    SDL_zero(e);
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.windowID = window_id();
    e.key.scancode = sc;
    e.key.key = SDL_GetKeyFromScancode(sc, SDL_KMOD_NONE, false);
    e.key.mod = g_mods;
    e.key.down = down;
    SDL_PushEvent(&e);
}

// "down NAME" / "up NAME": a key held across other commands, for shortcuts (down CTRL,
// down SHIFT, key S, up SHIFT, up CTRL).
void key_hold(const std::string &name, bool down)
{
    SDL_Scancode sc = scancode_of(name);
    if(sc == SDL_SCANCODE_UNKNOWN)
        return;
    key_event(sc, down);
    pause_ms(60);
}

void key(const std::string &name, int ms)
{
    SDL_Scancode sc = scancode_of(name);
    if(sc == SDL_SCANCODE_UNKNOWN)
        return;
    for(int down = 1; down >= 0; --down)
    {
        key_event(sc, down != 0);
        // as the system does: a letter is also typed text, if text input is on (not a Ctrl or Alt shortcut)
        SDL_WindowID id = window_id();
        SDL_Window *win = SDL_GetWindowFromID(id);
        if(down && win && SDL_TextInputActive(win) && name.size() == 1 && name[0] >= 'A' && name[0] <= 'Z' && !(g_mods & (SDL_KMOD_CTRL | SDL_KMOD_ALT)))
        {
            char letter[2] = { (char)(name[0] - 'A' + 'a'), 0 };
            SDL_Event t;
            SDL_zero(t);
            t.type = SDL_EVENT_TEXT_INPUT;
            t.text.windowID = id;
            t.text.text = SDL_strdup(letter);
            SDL_PushEvent(&t);
        }
        pause_ms(down ? ms : 60);
    }
}

// On the thread that owns the window: its size in pixels.
void SDLCALL read_size(void *out)
{
    int *wh = (int *)out;
    int n = 0;
    SDL_Window **list = SDL_GetWindows(&n);
    wh[0] = wh[1] = 0;
    if(list && n > 0)
        SDL_GetWindowSizeInPixels(list[0], &wh[0], &wh[1]);
    SDL_free(list);
}

// waitsize W H [MS]: until the window has been W x H pixels (0: any) for 300 ms, or MS passed.
void wait_size(int w, int h, int ms)
{
    int held = 0;

    for(int left = ms > 0 ? ms : 30000; left > 0 && !g_stop && held < 300; left -= 50)
    {
        int wh[2] = { 0, 0 };
        SDL_RunOnMainThread(read_size, wh, true);
        held = ((!w || wh[0] == w) && (!h || wh[1] == h)) ? held + 50 : 0;
        pause_ms(50);
    }
}

// The left button pressed at one point, moved to another in steps (a frame or more each, as a
// hand would), and let go there.
void drag(float x1, float y1, float x2, float y2)
{
    motion(x1, y1);
    button(SDL_BUTTON_LEFT, true, x1, y1);
    pause_ms(150);

    for(int i = 1; i <= 8; ++i)
        motion(x1 + (x2 - x1) * i / 8.0f, y1 + (y2 - y1) * i / 8.0f);

    pause_ms(150);
    button(SDL_BUTTON_LEFT, false, x2, y2);
}

// Virtual pads (SDL's virtual joysticks), so pad handling can be tested without one:
//   padraw    a device SDL has no layout for, as a PlayStation USB adapter: 12 buttons,
//             2 axes, 1 hat, unknown maker
//   padstd    a pad SDL knows (the standard gamepad buttons, 2 sticks, 2 triggers)
//   padbtn N V | padhat H V | padaxis A V   set the last pad's raw button / hat / axis
SDL_Joystick *g_vpad = NULL;

void pad_attach(bool standard)
{
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    if(standard)
    {
        d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        d.naxes = SDL_GAMEPAD_AXIS_COUNT;
        d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        d.name = "Test Standard Pad";
    }
    else
    {
        d.type = SDL_JOYSTICK_TYPE_UNKNOWN;
        d.vendor_id = 0x1234;
        d.product_id = 0x5678;
        d.naxes = 2;
        d.nbuttons = 12;
        d.nhats = 1;
        d.name = "Test PS1 Adapter";
    }
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&d);
    g_vpad = id ? SDL_OpenJoystick(id) : NULL;
    fprintf(stderr, "autotest: virtual pad %s: id %u %s\n", d.name, (unsigned)id, g_vpad ? "open" : SDL_GetError());
}

void run(const std::string &path)
{
    std::streamoff at = 0;
    int handled = 0;
    bool unfocusable = false;
    while(!g_stop)
    {
        // A window under test must never take the keyboard from whoever is
        // using the computer, and the UI reads the real mouse when focused.
        if(!unfocusable)
        {
            int n = 0;
            SDL_Window **list = SDL_GetWindows(&n);
            if(list && n > 0)
            {
                SDL_RunOnMainThread(make_unfocusable, NULL, true);
                unfocusable = true;
                // Until the editor has started it pauses without the focus,
                // and a window under test never has it. (3: SWITCH_BACKGROUND)
                set_display_switch_mode(3);
            }
            SDL_free(list);
        }
        std::ifstream f(path.c_str());
        if(f)
        {
            f.seekg(at);
            std::string line;
            while(!g_stop && std::getline(f, line))
            {
                if(f.eof())
                    break;          // the line is not complete yet
                at = f.tellg();
                char word[32] = "", name[32] = "";
                int a = 0, b = 0, c = 0;
                if(zc_autotest_command && zc_autotest_command(line.c_str()))
                    ;
                else if(sscanf(line.c_str(), "%31s %d %d %d", word, &a, &b, &c) >= 1)
                {
                    float x = (float)a, y = (float)b;
                    if(!strcmp(word, "drag"))
                    {
                        // drag X1 Y1 X2 Y2: the left button held from one point to the other
                        int d = 0;
                        sscanf(line.c_str(), "%31s %d %d %d %d", word, &a, &b, &c, &d);
                        drag((float)a, (float)b, (float)c, (float)d);
                    }
                    else if(!strcmp(word, "waitsize")) wait_size(a, b, c);
                    else if(!strcmp(word, "move")) motion(x, y);
                    else if(!strcmp(word, "click")) click(SDL_BUTTON_LEFT, x, y, c);
                    else if(!strcmp(word, "rclick")) click(SDL_BUTTON_RIGHT, x, y);
                    else if(!strcmp(word, "wheel")) wheel(x, y, c);
                    else if(!strcmp(word, "dclick")) { click(SDL_BUTTON_LEFT, x, y); click(SDL_BUTTON_LEFT, x, y); }
                    else if(!strcmp(word, "wait")) pause_ms(a);
                    else if(!strcmp(word, "type"))
                    {
                        // text as the system's text input delivers it
                        SDL_Event e;
                        SDL_zero(e);
                        e.type = SDL_EVENT_TEXT_INPUT;
                        e.text.windowID = window_id();
                        e.text.text = SDL_strdup(line.c_str() + 5);
                        SDL_PushEvent(&e);
                        pause_ms(100);
                    }
                    else if(!strcmp(word, "key"))
                    {
                        int ms = 80;
                        sscanf(line.c_str(), "%31s %31s %d", word, name, &ms);
                        key(name, ms);
                    }
                    else if(!strcmp(word, "down") || !strcmp(word, "up"))
                    {
                        sscanf(line.c_str(), "%31s %31s", word, name);
                        key_hold(name, word[0] == 'd');
                    }
                    else if(!strcmp(word, "padraw") || !strcmp(word, "padstd"))
                        pad_attach(word[3] == 's');
                    else if(!strcmp(word, "padbtn") && g_vpad)
                        SDL_SetJoystickVirtualButton(g_vpad, a, b != 0);
                    else if(!strcmp(word, "padhat") && g_vpad)
                        SDL_SetJoystickVirtualHat(g_vpad, a, (Uint8)b);
                    else if(!strcmp(word, "padaxis") && g_vpad)
                        SDL_SetJoystickVirtualAxis(g_vpad, a, (Sint16)b);
                }
                ++handled;
                std::ofstream pos((path + ".pos").c_str(), std::ios::trunc);
                pos << handled << std::endl;
            }
        }
        pause_ms(40);
    }
    g_running = false;
}

struct Start
{
    Start()
    {
        const char *e = getenv("ZQ_UI_SCRIPT");
        if(e && e[0])
        {
            std::string path(e);
#if !defined(_WIN32)
            // Made absolute while the working directory is still the one the program
            // was started in: this runs before main(), which on Linux and macOS may
            // move to the program's folder to find its data (zplayer_main.cpp).
            char cwd[4096];
            if(path[0] != '/' && getcwd(cwd, sizeof(cwd)))
                path = std::string(cwd) + "/" + path;
#endif
            g_running = true;
            std::thread(run, path).detach();
        }
    }

    // Static objects are destroyed in the reverse order of their construction,
    // so this runs before the C++ runtime's own clean-up.
    ~Start()
    {
        g_stop = true;
        for(int i = 0; i < 300 && g_running; ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
} g_start;

} // namespace

// For a program's own commands: a key press, as the "key" command sends it.
extern "C" void zc_autotest_key(const char *name, int ms)
{
    key(name, ms);
}
