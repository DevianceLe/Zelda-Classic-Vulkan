// zplayer UI layer: a second window of the program's own, beside the game's (zcport/ui.h,
// side_open): the script debugger. It has an ImGui context and an SDL renderer to itself, so
// nothing it does touches the game's window, its presenter or its menus.
//
// Everything here runs on the platform thread but the zcui:: functions, which hand their work to it.
//
// Written from scratch for zcport.

#include "zcport/ui.h"
#include "ui_platform.h"

#if defined(__ANDROID__)

namespace zcui
{
bool side_open(const char *, const int *, LayerFn, void *) { return false; }
void side_close() {}
bool side_is_open() { return false; }
bool side_close_asked() { return false; }
bool side_rect(int *) { return false; }
void side_takes_f_keys(bool) {}
}

namespace zcui_platform
{
bool side_event(const SDL_Event &) { return false; }
void side_frame() {}
void side_shutdown() {}
bool side_in_front() { return false; }
bool side_has_mouse() { return false; }
}

#else

#include <imgui.h>
#include <imgui_impl_sdl3.h>

#include <atomic>
#include <cstdint>
#include <string>

#include "../platform/platform_sdl_internal.h"
#include "../platform/sdl_present.h"

namespace
{

struct Side
{
    SDL_Window *window;
    zcport::SdlPresenter *presenter;
    ImGuiContext *context;
    zcui::LayerFn fn;
    void *user;
    float scale;
    Uint64 last;
};

Side s;                             // (platform thread)
std::atomic<bool> g_open(false), g_asked(false), g_front(false), g_f_keys(false);

struct InContext
{
    ImGuiContext *old;
    InContext() : old(ImGui::GetCurrentContext()) { ImGui::SetCurrentContext(s.context); }
    ~InContext() { ImGui::SetCurrentContext(old); }
};

float side_scale()
{
    const float d = s.window ? SDL_GetWindowDisplayScale(s.window) : 1.0f;
    return (d > 0.25f && d < 8.0f ? d : 1.0f) * zcui::user_scale();
}

void destroy()
{
    g_open = false;
    g_front = false;

    if(s.context)
    {
        InContext in;

        if(s.presenter)
            s.presenter->shutdown();
        if(ImGui::GetIO().BackendPlatformUserData)
            ImGui_ImplSDL3_Shutdown();
    }

    delete s.presenter;

    if(s.context)
        ImGui::DestroyContext(s.context);
    if(s.window)
        SDL_DestroyWindow(s.window);

    s = Side();
}

// The place a new window takes: right of the game's if there is room, else SDL's choice.
void place(SDL_Window *main, int w, int *x, int *y)
{
    int mx = 0, my = 0, mw = 0, mh = 0;
    SDL_Rect r;

    if(!main || !SDL_GetWindowPosition(main, &mx, &my) || !SDL_GetWindowSize(main, &mw, &mh) ||
       !SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(main), &r))
        return;

    if(mx + mw + 8 + w <= r.x + r.w)
    {
        *x = mx + mw + 8;
        *y = my;
    }
}

bool create(const char *title, const int *rect, zcui::LayerFn fn, void *user)
{
    destroy();
    int w = 1180, h = 780, x = SDL_WINDOWPOS_CENTERED, y = SDL_WINDOWPOS_CENTERED;
    SDL_Window *main = zcport_sdl::window();

    if(rect && rect[2] >= 200 && rect[3] >= 150)
    {
        // (as it was left, unless that place is on no display any more)
        w = rect[2];
        h = rect[3];
        const SDL_Rect at = { rect[0] + w / 4, rect[1], w / 2, 32 };

        if(SDL_GetDisplayForRect(&at))
        {
            SDL_Rect r;

            if(SDL_GetDisplayBounds(SDL_GetDisplayForRect(&at), &r) && SDL_HasRectIntersection(&at, &r))
            {
                x = rect[0];
                y = rect[1];
            }
        }
    }
    else
    {
        SDL_Rect r;

        if(main && SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(main), &r))
        {
            w = SDL_min(w, r.w * 9 / 10);
            h = SDL_min(h, r.h * 9 / 10);
        }

        place(main, w, &x, &y);
    }

    s.window = SDL_CreateWindow(title, w, h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);

    if(!s.window)
    {
        SDL_Log("zcport: the second window failed (%s)", SDL_GetError());
        return false;
    }

    SDL_SetWindowPosition(s.window, x, y);
    s.presenter = new zcport::SdlPresenter();
    std::string error;

    if(!s.presenter->init(s.window, SDL_getenv("ZC_SIDE_RENDERER"), false, &error))
    {
        SDL_Log("zcport: the second window has no renderer (%s)", error.c_str());
        destroy();
        return false;
    }

    {
        ImGuiContext *old = ImGui::GetCurrentContext();
        s.context = ImGui::CreateContext();
        ImGui::SetCurrentContext(s.context);
        s.scale = side_scale();
        zcui_platform::prepare_context(s.scale);
        const bool ok = ImGui_ImplSDL3_InitForOther(s.window) && s.presenter->init_ui();

        if(ok)
            ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual, NULL, 0);     // (the pads are the game's)

        ImGui::SetCurrentContext(old);

        if(!ok)
        {
            destroy();
            return false;
        }
    }

    s.fn = fn;
    s.user = user;
    g_asked = false;
    g_open = true;
    SDL_ShowWindow(s.window);
    return true;
}

} // namespace

namespace zcui
{

bool side_open(const char *title, const int *rect, LayerFn fn, void *user)
{
    bool ok = false;
    zcport_sdl::run([&] { ok = create(title, rect, fn, user); });
    return ok;
}

void side_close()
{
    if(g_open)
        zcport_sdl::run([] { destroy(); });
}

bool side_is_open()
{
    return g_open;
}

bool side_close_asked()
{
    return g_asked;
}

bool side_rect(int *rect)
{
    bool ok = false;
    zcport_sdl::run([&] {
        ok = s.window && SDL_GetWindowPosition(s.window, &rect[0], &rect[1]) && SDL_GetWindowSize(s.window, &rect[2], &rect[3]);
    });
    return ok;
}

void side_takes_f_keys(bool on)
{
    g_f_keys = on;
}

} // namespace zcui

namespace zcui_platform
{

// A key of the second window's pressed in the game's. Its release goes to both.
static bool f_key(const SDL_Event &ev)
{
    if(!g_f_keys || (ev.type != SDL_EVENT_KEY_DOWN && ev.type != SDL_EVENT_KEY_UP) ||
       (ev.key.key != SDLK_F5 && ev.key.key != SDLK_F6 && ev.key.key != SDLK_F10 && ev.key.key != SDLK_F11) ||
       (ev.type == SDL_EVENT_KEY_DOWN && ((ev.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) ||
                                          (SDL_GetWindowFlags(s.window) & SDL_WINDOW_MINIMIZED))))
        return false;

    SDL_Event its = ev;
    its.key.windowID = SDL_GetWindowID(s.window);
    InContext in;
    ImGui_ImplSDL3_ProcessEvent(&its);
    return ev.type == SDL_EVENT_KEY_DOWN;
}

bool side_event(const SDL_Event &ev)
{
    if(!s.window)
        return false;
    if(SDL_GetWindowFromEvent(&ev) != s.window)
        return f_key(ev);

    if(ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
        g_asked = true;
    else if(ev.type == SDL_EVENT_WINDOW_FOCUS_GAINED)
        g_front = true;
    else if(ev.type == SDL_EVENT_WINDOW_FOCUS_LOST)
        g_front = false;

    InContext in;
    ImGui_ImplSDL3_ProcessEvent(&ev);
    return true;
}

bool side_in_front()
{
    return g_front;
}

bool side_has_mouse()
{
    return s.window && SDL_GetMouseFocus() == s.window;
}

void side_frame()
{
    if(!s.window)
        return;

    const Uint64 now = SDL_GetTicks();

    if(now - s.last < 15 || (SDL_GetWindowFlags(s.window) & SDL_WINDOW_MINIMIZED))
        return;

    s.last = now;
    InContext in;
    const float scale = side_scale();

    if(scale != s.scale)
    {
        s.scale = scale;
        prepare_context(scale);
    }

    // (the pointer's look is one for the whole program: this window's only while it is over it)
    if(side_has_mouse())
        ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
    else
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;

    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    {
        zcui::Lock lock;
        s.fn(s.user);
    }
    ImGui::Render();
    static const uint32_t dark = 0xFF16161B;
    s.presenter->present(&dark, 1, 1, 1, zcport::SCALE_ASPECT, ImGui::GetDrawData());
}

void side_shutdown()
{
    destroy();
}

} // namespace zcui_platform

#endif // !__ANDROID__
