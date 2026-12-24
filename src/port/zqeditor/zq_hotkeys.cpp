// ZQuest's hotkeys under a 2.55 or 3.0 interface (zq_hotkeys.h), and their two windows (Dear ImGui):
// Etc > Hotkeys... (3.0's ZQHotkeyDialog, src/zq/dialog/zqhotkeys.cpp) and Etc > List Hotkeys...
// (src/zq/render_hotkeys.cpp).
//
// The user's own keys are in the config file's [ZQ_HOTKEY], as upstream's are, by the command's name;
// written as text ("Ctrl+Z; U", "none"), and read as upstream's numbers too.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro code).

#include "precompiled.h" //always first

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_misc.h"
#include "zcport/ui.h"
#include "zq_ask.h"
#include "zq_hotkeys.h"
#include "zq_hotkeys_data.h"
#include "zq_imgui_fit.h"
#include "zq_ui_profile.h"

#include <imgui.h>

long zq30_order_of_prerelease(int n);       // zq_builds_30.cpp

namespace
{

const int COMMANDS = sizeof(zqhk::g_commands) / sizeof(zqhk::g_commands[0]);
const int GROUPS = sizeof(zqhk::g_groups) / sizeof(zqhk::g_groups[0]);
const int MOUSE_FIRST = 3, MOUSE_LAST = 16;     // (left and right click are for editing)
const int MODS = KB_SHIFT_FLAG | KB_CTRL_FLAG | KB_ALT_FLAG | KB_COMMAND_FLAG;

// ---- key names ----------------------------------------------------------------------------------------

struct KeyName
{
    const char *name, *shown;       // (shown NULL: another spelling of a name above)
    int sc;
    ImGuiKey ig;
};

const KeyName g_names[] =
{
    { "Num0", "Num 0", KEY_0_PAD, ImGuiKey_Keypad0 },
    { "Num1", "Num 1", KEY_1_PAD, ImGuiKey_Keypad1 },
    { "Num2", "Num 2", KEY_2_PAD, ImGuiKey_Keypad2 },
    { "Num3", "Num 3", KEY_3_PAD, ImGuiKey_Keypad3 },
    { "Num4", "Num 4", KEY_4_PAD, ImGuiKey_Keypad4 },
    { "Num5", "Num 5", KEY_5_PAD, ImGuiKey_Keypad5 },
    { "Num6", "Num 6", KEY_6_PAD, ImGuiKey_Keypad6 },
    { "Num7", "Num 7", KEY_7_PAD, ImGuiKey_Keypad7 },
    { "Num8", "Num 8", KEY_8_PAD, ImGuiKey_Keypad8 },
    { "Num9", "Num 9", KEY_9_PAD, ImGuiKey_Keypad9 },
    { "Esc", "Esc", KEY_ESC, ImGuiKey_Escape },
    { "Tilde", "~", KEY_TILDE, ImGuiKey_GraveAccent },
    { "Minus", "-", KEY_MINUS, ImGuiKey_Minus },
    { "Equals", "=", KEY_EQUALS, ImGuiKey_Equal },
    { "Backspace", "Backspace", KEY_BACKSPACE, ImGuiKey_Backspace },
    { "Tab", "Tab", KEY_TAB, ImGuiKey_Tab },
    { "OpenBrace", "[", KEY_OPENBRACE, ImGuiKey_LeftBracket },
    { "CloseBrace", "]", KEY_CLOSEBRACE, ImGuiKey_RightBracket },
    { "Enter", "Enter", KEY_ENTER, ImGuiKey_Enter },
    { "Semicolon", ";", KEY_COLON, ImGuiKey_Semicolon },
    { "Quote", "'", KEY_QUOTE, ImGuiKey_Apostrophe },
    { "Backslash", "\\", KEY_BACKSLASH, ImGuiKey_Backslash },
    { "Comma", ",", KEY_COMMA, ImGuiKey_Comma },
    { "Period", ".", KEY_STOP, ImGuiKey_Period },
    { "Slash", "/", KEY_SLASH, ImGuiKey_Slash },
    { "Space", "Space", KEY_SPACE, ImGuiKey_Space },
    { "Ins", "Insert", KEY_INSERT, ImGuiKey_Insert },
    { "Del", "Delete", KEY_DEL, ImGuiKey_Delete },
    { "Home", "Home", KEY_HOME, ImGuiKey_Home },
    { "End", "End", KEY_END, ImGuiKey_End },
    { "PgUp", "Page Up", KEY_PGUP, ImGuiKey_PageUp },
    { "PgDn", "Page Down", KEY_PGDN, ImGuiKey_PageDown },
    { "Left", "Left", KEY_LEFT, ImGuiKey_LeftArrow },
    { "Right", "Right", KEY_RIGHT, ImGuiKey_RightArrow },
    { "Up", "Up", KEY_UP, ImGuiKey_UpArrow },
    { "Down", "Down", KEY_DOWN, ImGuiKey_DownArrow },
    { "SlashPad", "Num /", KEY_SLASH_PAD, ImGuiKey_KeypadDivide },
    { "Asterisk", "Num *", KEY_ASTERISK, ImGuiKey_KeypadMultiply },
    { "MinusPad", "Num -", KEY_MINUS_PAD, ImGuiKey_KeypadSubtract },
    { "PlusPad", "Num +", KEY_PLUS_PAD, ImGuiKey_KeypadAdd },
    { "DelPad", "Num delete", KEY_DEL_PAD, ImGuiKey_KeypadDecimal },
    { "EnterPad", "Num enter", KEY_ENTER_PAD, ImGuiKey_KeypadEnter },
    { "MiddleClick", "Middle Click", KEY_MAX + 3, ImGuiKey_None },
    { "MouseBack", "Mouse Back", KEY_MAX + 4, ImGuiKey_None },
    { "MouseForward", "Mouse Forward", KEY_MAX + 5, ImGuiKey_None },
    { "Delete", NULL, KEY_DEL, ImGuiKey_None },
    { "Insert", NULL, KEY_INSERT, ImGuiKey_None },
    { "PageUp", NULL, KEY_PGUP, ImGuiKey_None },
    { "PageDown", NULL, KEY_PGDN, ImGuiKey_None },
    { "Escape", NULL, KEY_ESC, ImGuiKey_None },
};
const int NAMES = sizeof(g_names) / sizeof(g_names[0]);

std::string lower(const std::string &s)
{
    std::string o = s;

    for(size_t i = 0; i < o.size(); ++i)
        o[i] = (char)tolower((unsigned char)o[i]);

    return o;
}

std::string trimmed(const std::string &s)
{
    const size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

std::string key_name(int sc, bool shown)
{
    char b[24];

    if(sc >= KEY_A && sc <= KEY_Z)
        return std::string(1, (char)('A' + sc - KEY_A));

    if(sc >= KEY_0 && sc <= KEY_9)
        return std::string(1, (char)('0' + sc - KEY_0));

    if(sc >= KEY_F1 && sc <= KEY_F12)
    {
        snprintf(b, sizeof(b), "F%d", sc - KEY_F1 + 1);
        return b;
    }

    for(int i = 0; i < NAMES; ++i)
        if(g_names[i].sc == sc)
            return shown ? g_names[i].shown : g_names[i].name;

    // (a mouse's further buttons, and the rare keys that only a config file of 3.0's can name)
    if(sc > KEY_MAX)
        snprintf(b, sizeof(b), shown ? "Mouse %d" : "Mouse%d", sc - KEY_MAX);
    else
        snprintf(b, sizeof(b), shown ? "Key %d" : "Key%d", sc);

    return b;
}

std::string with_mods(int mods, const std::string &k)
{
    return std::string(mods & KB_CTRL_FLAG ? "Ctrl+" : "") + (mods & KB_COMMAND_FLAG ? "Cmd+" : "") +
           (mods & KB_ALT_FLAG ? "Alt+" : "") + (mods & KB_SHIFT_FLAG ? "Shift+" : "") + k;
}

// ---- the commands' keys ----------------------------------------------------------------------------------

struct Bind
{
    int key[2], mods[2];        // key 0: none

    Bind() { key[0] = key[1] = mods[0] = mods[1] = 0; }
    bool operator==(const Bind &o) const
    {
        return key[0] == o.key[0] && key[1] == o.key[1] && mods[0] == o.mods[0] && mods[1] == o.mods[1];
    }
    bool operator!=(const Bind &o) const { return !(*this == o); }
    bool none() const { return !key[0] && !key[1]; }
};

int g_gen = 0;                      // the interface shown; 0: 2.53's or older
std::vector<Bind> g_default, g_now; // by command
std::vector<bool> g_has;            // whether the build has the command
int g_fav[MAXFAVORITECOMMANDS];     // a command, or favNONE, favUNSET
enum { favNONE = -1, favUNSET = -2 };

const char *action_of(int cmd)
{
    return g_gen >= 0x300 ? zqhk::g_commands[cmd].action300 : zqhk::g_commands[cmd].action255;
}

int needs_of(int cmd)
{
    return g_gen >= 0x300 ? zqhk::g_commands[cmd].needs300 : zqhk::g_commands[cmd].needs255;
}

// whether the windows list it: the build has it and something here does it
bool listed(int cmd)
{
    return g_has[cmd] && action_of(cmd)[0];
}

int command_named(const std::string &id)
{
    for(int i = 0; i < COMMANDS; ++i)
        if(id == zqhk::g_commands[i].id)
            return i;

    return -1;
}

std::string bind_text(const Bind &b)
{
    if(b.none())
        return "none";

    std::string s = b.key[0] ? zq_key_text(b.key[0], b.mods[0]) : std::string("none");

    if(b.key[1])
        s += "; " + zq_key_text(b.key[1], b.mods[1]);
    else if(s.size() == 1 && isdigit((unsigned char)s[0]))
        s += "; none";      // (a number alone is upstream's way of writing it)

    return s;
}

// false: not understood
bool bind_parse(const std::string &text, Bind &b)
{
    const std::string t = trimmed(text);
    b = Bind();

    // upstream's own number: key | modifiers << 8 | key << 16 | modifiers << 24
    if(!t.empty() && t.find_first_not_of("-0123456789") == std::string::npos)
    {
        const uint32_t v = (uint32_t)strtoll(t.c_str(), NULL, 10);

        for(int k = 0; k < 2; ++k)
        {
            b.key[k] = (v >> (16 * k)) & 0xFF;
            b.mods[k] = b.key[k] ? (v >> (16 * k + 8)) & MODS : 0;
        }

        return true;
    }

    const size_t semi = t.find(';');

    for(int k = 0; k < 2; ++k)
    {
        const std::string one = trimmed(k == 0 ? t.substr(0, semi) : semi == std::string::npos ? std::string() : t.substr(semi + 1));

        if(one.empty() || lower(one) == "none")
            continue;

        if(!zq_key_parse(one.c_str(), b.key[k], b.mods[k]))
            return false;
    }

    return true;
}

const zqhk::build *table_for(int gen, const char *build, long order)
{
    const int all = sizeof(zqhk::g_builds) / sizeof(zqhk::g_builds[0]);
    const zqhk::build *last = NULL;
    int patch = -1;

    if(gen < 0x300 && build)
        sscanf(build, "2.55.%d", &patch);

    for(int i = 0; i < all; ++i)
    {
        const zqhk::build &b = zqhk::g_builds[i];

        if(b.gen != (gen >= 0x300 ? 0x300 : 0x255))
            continue;

        if(!last || (gen >= 0x300 ? order == -1 || zq30_order_of_prerelease(b.first) <= order : patch < 0 || b.first <= patch))
            last = &b;
    }

    return last;
}

// the build's own keys
void load_defaults(const zqhk::build *b)
{
    g_default.assign(COMMANDS, Bind());
    g_has.assign(COMMANDS, false);

    for(int i = 0; b && i < b->count; ++i)
    {
        const zqhk::keys &k = b->rows[i];
        const char *names[2] = { k.a, k.b };
        g_has[k.command] = true;

        for(int n = 0; n < 2; ++n)
            if(names[n] && !zq_key_parse(names[n], g_default[k.command].key[n], g_default[k.command].mods[n]))
                al_trace("zq_hotkeys: %s: no key %s\n", zqhk::g_commands[k.command].id, names[n]);
    }

    g_now = g_default;
}

void load_user()
{
    for(int i = 0; i < COMMANDS; ++i)
    {
        const char *s = get_config_string("ZQ_HOTKEY", zqhk::g_commands[i].id, "");

        if(!s || !s[0])
            continue;

        Bind b;

        if(bind_parse(s, b))
            g_now[i] = b;
        else
            al_trace("zq_hotkeys: %s: not a key: %s\n", zqhk::g_commands[i].id, s);
    }

    for(int i = 0; i < MAXFAVORITECOMMANDS; ++i)
    {
        char name[16];
        sprintf(name, "command%02d", i + 1);
        const std::string s = get_config_string("ZQ_HOTKEY", name, "");
        g_fav[i] = s.empty() ? (int)favUNSET : command_named(s);     // ("None": -1)
    }
}

// upstream's find_hotkey: the exact modifiers win over a key whose extra ones don't matter
int find_command(const std::vector<Bind> &binds, int key, int mods)
{
    for(int pass = 0; pass < 2; ++pass)
        for(int i = 0; i < COMMANDS; ++i)
            for(int k = 0; k < 2 && g_has[i]; ++k)
                if(binds[i].key[k] == key && key && binds[i].mods[k] == (pass ? mods & binds[i].mods[k] : mods))
                    return i;

    return -1;
}

int run_command(int cmd)
{
    if(cmd < 0 || cmd >= COMMANDS)
        return D_O_K;

    int flags = 0;
    int (*proc)() = zq_ui_action(action_of(cmd), needs_of(cmd), &flags);
    return !proc || (flags & D_DISABLED) ? D_O_K : proc();
}

bool reserved(int key, int mods)
{
    return key == KEY_ESC || key == KEY_F1 || (key == KEY_F4 && (mods & KB_ALT_FLAG));
}

// ---- the windows --------------------------------------------------------------------------------------------

enum { winKEYS, winCHOOSE, winLIST };

struct HotkeyWin
{
    int kind;
    bool open, focus, close, ok;
    char filter[64];
    std::vector<Bind> binds;
    bool palettes;              // the level palettes' keys are on
    bool all;                   // the list: the commands without a key too
    int ask_cmd, ask_slot;      // the key being asked for (-1: none)
    bool ask_new;
    std::string note;
    int chosen;                 // a command, favNONE, or favUNSET: nothing yet

    HotkeyWin() : kind(winKEYS), open(false), focus(false), close(false), ok(false), palettes(false), all(false),
        ask_cmd(-1), ask_slot(0), ask_new(false), chosen(favUNSET)
    {
        filter[0] = 0;
    }
};

HotkeyWin g_win;

std::string shown_or_none(int key, int mods)
{
    return key ? zq_key_shown(key, mods) : std::string("(None)");
}

// the other commands with this key ("": none)
std::string also(int cmd, int key, int mods)
{
    std::string s;

    for(int i = 0; i < COMMANDS && key; ++i)
        for(int k = 0; k < 2; ++k)
            if(i != cmd && listed(i) && g_win.binds[i].key[k] == key && g_win.binds[i].mods[k] == mods)
                s += (s.empty() ? "" : ", ") + std::string(zqhk::g_commands[i].name);

    return s;
}

int modifiers_held()
{
    const ImGuiIO &io = ImGui::GetIO();
    return (io.KeyCtrl ? KB_CTRL_FLAG : 0) | (io.KeyShift ? KB_SHIFT_FLAG : 0) | (io.KeyAlt ? KB_ALT_FLAG : 0) |
           (io.KeySuper ? KB_COMMAND_FLAG : 0);
}

// the key or mouse button pressed this frame (0: none)
int key_pressed()
{
    for(int i = 0; i < 26; ++i)
        if(ImGui::IsKeyPressed((ImGuiKey)(ImGuiKey_A + i), false))
            return KEY_A + i;

    for(int i = 0; i < 10; ++i)
        if(ImGui::IsKeyPressed((ImGuiKey)(ImGuiKey_0 + i), false))
            return KEY_0 + i;

    for(int i = 0; i < 12; ++i)
        if(ImGui::IsKeyPressed((ImGuiKey)(ImGuiKey_F1 + i), false))
            return KEY_F1 + i;

    for(int i = 0; i < NAMES; ++i)
        if(g_names[i].ig != ImGuiKey_None && ImGui::IsKeyPressed(g_names[i].ig, false))
            return g_names[i].sc;

    for(int b = 2; b < 5; ++b)
        if(ImGui::IsMouseClicked(b))
            return KEY_MAX + b + 1;

    return 0;
}

// "Press a key" over the hotkeys window
void ask_key_popup(float sc)
{
    HotkeyWin &w = g_win;

    if(w.ask_cmd < 0)
        return;

    if(w.ask_new)
        ImGui::OpenPopup("Set Hotkey###zqhkask");

    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if(!ImGui::BeginPopupModal("Set Hotkey###zqhkask", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav))
        return;

    ImGui::Text("Press a key or a mouse button, with Ctrl, Shift or Alt if wanted, for");
    ImGui::Text("\"%s\" (its %s key).", zqhk::g_commands[w.ask_cmd].name, w.ask_slot ? "alternate" : "main");
    ImGui::Dummy(ImVec2(440 * sc, 4 * sc));
    ImGui::TextUnformatted(w.note.empty() ? "Esc: leave it as it is." : w.note.c_str());

    if(!w.ask_new)
    {
        const int key = key_pressed(), mods = modifiers_held();

        if(key == KEY_ESC)
        {
            w.ask_cmd = -1;
            ImGui::CloseCurrentPopup();
        }
        else if(key && reserved(key, mods))
            w.note = zq_key_shown(key, mods) + " can't be changed. Another key, or Esc.";
        else if(key)
        {
            Bind &b = w.binds[w.ask_cmd];
            b.key[w.ask_slot] = key;
            b.mods[w.ask_slot] = mods;
            w.ask_cmd = -1;
            ImGui::CloseCurrentPopup();
        }
    }

    w.ask_new = false;
    ImGui::EndPopup();
}

void key_cells(int cmd, int slot)
{
    HotkeyWin &w = g_win;
    Bind &b = w.binds[cmd];
    ImGui::PushID(slot);
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    const std::string others = also(cmd, b.key[slot], b.mods[slot]);

    if(!b.key[slot])
        ImGui::TextDisabled("(None)");
    else if(others.empty())
        ImGui::TextUnformatted(zq_key_shown(b.key[slot], b.mods[slot]).c_str());
    else
    {
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s", zq_key_shown(b.key[slot], b.mods[slot]).c_str());

        if(ImGui::IsItemHovered())
            ImGui::SetTooltip("Also the key of %s", others.c_str());
    }

    ImGui::TableNextColumn();

    if(ImGui::SmallButton("Bind"))
    {
        w.ask_cmd = cmd;
        w.ask_slot = slot;
        w.ask_new = true;
        w.note.clear();
    }

    ImGui::SameLine();
    ImGui::BeginDisabled(!b.key[slot]);

    if(ImGui::SmallButton("Clear"))
        b.key[slot] = b.mods[slot] = 0;

    ImGui::EndDisabled();
    ImGui::PopID();
}

// Etc > Hotkeys..., and the same list to choose a favourite command from
void hotkeys_window(float sc)
{
    HotkeyWin &w = g_win;
    const bool choose = w.kind == winCHOOSE;
    const std::string find = lower(w.filter);
    const float bottom = ImGui::GetFrameHeightWithSpacing() * (choose ? 1 : 2) + ImGui::GetStyle().ItemSpacing.y;

    if(ImGui::BeginTable("keys", choose ? 3 : 5, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV,
                         ImVec2(0, -bottom)))
    {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 1.4f);

        if(choose)
        {
            ImGui::TableSetupColumn("Hotkey", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("##choose", ImGuiTableColumnFlags_WidthFixed, 70 * sc);
        }
        else
        {
            ImGui::TableSetupColumn("Main Key", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("##main", ImGuiTableColumnFlags_WidthFixed, 100 * sc);
            ImGui::TableSetupColumn("Alternate Key", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("##alternate", ImGuiTableColumnFlags_WidthFixed, 100 * sc);
        }

        ImGui::TableHeadersRow();
        int group = -1;

        for(int i = 0; i < COMMANDS; ++i)
        {
            const zqhk::command &c = zqhk::g_commands[i];

            if(!listed(i) || (!find.empty() && lower(c.name).find(find) == std::string::npos))
                continue;

            ImGui::PushID(i);

            if(c.group != group)
            {
                group = c.group;
                ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(zqhk::g_groups[group]);
            }

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::Text("  %s", c.name);

            if(c.help[0] && ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", c.help);

            if(choose)
            {
                const Bind &b = w.binds[i];
                ImGui::TableNextColumn();
                ImGui::TextDisabled("%s", b.none() ? "" : shown_or_none(b.key[0] ? b.key[0] : b.key[1], b.key[0] ? b.mods[0] : b.mods[1]).c_str());
                ImGui::TableNextColumn();

                if(ImGui::SmallButton("Choose"))
                {
                    w.chosen = i;
                    w.close = w.ok = true;
                }
            }
            else
            {
                key_cells(i, 0);
                key_cells(i, 1);
            }

            ImGui::PopID();
        }

        ImGui::EndTable();
    }

    if(!choose)
        ImGui::Checkbox("The keys that change the screen's level palette are on", &w.palettes);

    if(ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();

    ImGui::SetNextItemWidth(200 * sc);
    ImGui::InputTextWithHint("##filter", "Search", w.filter, sizeof(w.filter));
    ImGui::SameLine();

    if(ImGui::Button("X"))
        w.filter[0] = 0;

    ImGui::SameLine();

    if(choose)
    {
        if(ImGui::Button("Clear", ImVec2(90 * sc, 0)))
        {
            w.chosen = favNONE;
            w.close = w.ok = true;
        }
    }
    else
    {
        if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
            w.close = w.ok = true;

        ImGui::SameLine();

        if(ImGui::Button("Defaults", ImVec2(90 * sc, 0)))
            w.binds = g_default;

        if(ImGui::IsItemHovered())
            ImGui::SetTooltip("Every key as this build of ZQuest has it");
    }

    ImGui::SameLine();

    if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)))
        w.close = true;
}

// ---- the list of keys ---------------------------------------------------------------------------------------

struct Row
{
    std::string name, keys[2];
};

// "Edit Layer 0" .. "Edit Layer 6" with the keys 0 .. 6: one row for a run of commands whose keys follow
// each other too
int run_length(int first)
{
    static const char *const runs[] = { "ZQKEY_LYR_", "ZQKEY_SCR_LPAL_" };

    for(int r = 0; r < 2; ++r)
    {
        const size_t n = strlen(runs[r]);

        if(strncmp(zqhk::g_commands[first].id, runs[r], n))
            continue;

        int len = 1;
        const Bind &a = g_now[first];

        for(int i = first + 1; i < COMMANDS && !strncmp(zqhk::g_commands[i].id, runs[r], n); ++i, ++len)
            for(int k = 0; k < 2; ++k)
                if(g_now[i].mods[k] != a.mods[k] || g_now[i].key[k] != (a.key[k] ? a.key[k] + len : 0) ||
                   (a.key[k] && key_name(g_now[i].key[k], true).size() != key_name(a.key[k], true).size()))
                    return len;

        return len;
    }

    return 1;
}

std::vector<std::vector<Row> > list_rows(bool all)
{
    std::vector<std::vector<Row> > groups(GROUPS);

    for(int i = 0; i < COMMANDS; ++i)
    {
        const zqhk::command &c = zqhk::g_commands[i];

        if(!listed(i) || (!all && g_now[i].none()))
            continue;

        const int n = run_length(i);
        Row r;
        r.name = c.name;
        const std::string last = zqhk::g_commands[i + n - 1].name;

        if(n > 1)
            r.name += "-" + last.substr(last.find_last_of(' ') + 1);

        for(int k = 0; k < 2; ++k)
            if(g_now[i].key[k])
            {
                r.keys[k] = zq_key_shown(g_now[i].key[k], g_now[i].mods[k]);

                if(n > 1)
                    r.keys[k] += "-" + key_name(g_now[i].key[k] + n - 1, true).substr(key_name(g_now[i].key[k], true).find_last_of(' ') + 1);
            }

        if(r.keys[0].empty())
            std::swap(r.keys[0], r.keys[1]);

        groups[c.group].push_back(r);
        i += n - 1;
    }

    return groups;
}

// Etc > List Hotkeys...
void list_window(float sc)
{
    HotkeyWin &w = g_win;
    const float bottom = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
    const std::vector<std::vector<Row> > groups = list_rows(w.all);
    size_t lines = 0;

    for(size_t g = 0; g < groups.size(); ++g)
        for(size_t i = 0; i < groups[g].size(); ++i)
            lines += (i == 0 ? 3 : 1) + !groups[g][i].keys[1].empty();

    if(ImGui::BeginChild("list", ImVec2(0, -bottom)))
    {
        const int columns = (std::max)(1, (std::min)(3, (int)(ImGui::GetContentRegionAvail().x / (290 * sc))));

        if(ImGui::BeginTable("columns", columns, ImGuiTableFlags_BordersInnerV))
        {
            size_t done = 0;
            int column = 0;
            ImGui::TableNextRow();
            ImGui::TableNextColumn();

            for(size_t g = 0; g < groups.size(); ++g)
            {
                if(groups[g].empty())
                    continue;

                if(column + 1 < columns && done >= lines * (column + 1) / columns)
                {
                    ++column;
                    ImGui::TableNextColumn();
                }

                ImGui::SeparatorText(zqhk::g_groups[g]);
                const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
                done += 2;

                for(size_t i = 0; i < groups[g].size(); ++i)
                    for(int k = 0; k < 2; ++k)
                    {
                        const Row &r = groups[g][i];

                        if(k && r.keys[1].empty())
                            continue;

                        ImGui::TextUnformatted(k ? "" : r.name.c_str());
                        const char *key = r.keys[k].empty() ? "(None)" : r.keys[k].c_str();
                        ImGui::SameLine(right - ImGui::CalcTextSize(key).x);
                        ImGui::TextDisabled("%s", key);
                        ++done;
                    }
            }

            ImGui::EndTable();
        }
    }

    ImGui::EndChild();

    if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
        w.close = true;

    ImGui::SameLine();
    ImGui::Checkbox("Also those without a key", &w.all);
    ImGui::SameLine();
    ImGui::TextDisabled("   Always: F1 help, Esc exit, ' the combos used");
}

void layer(void *)
{
    HotkeyWin &w = g_win;

    if(!w.open)
        return;

    const float sc = zcui::scale();
    const float width = (w.kind == winLIST ? 940 : w.kind == winCHOOSE ? 560 : 780) * sc, height = 600 * sc;
    zq_fit_next_window(width, height);

    if(w.focus)
    {
        ImGui::SetNextWindowFocus();
        w.focus = false;
    }

    bool open = true;
    const char *title = w.kind == winLIST ? "Hotkeys###zqhklist" : w.kind == winCHOOSE ? "Choose a Favorite Command###zqhkfav" : "ZQ Hotkeys###zqhk";

    if(ImGui::Begin(title, &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        zq_keep_window_inside(width, height);

        if(w.ask_cmd < 0 && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            w.close = true;

        if(w.kind == winLIST)
            list_window(sc);
        else
        {
            hotkeys_window(sc);
            ask_key_popup(sc);
        }
    }

    ImGui::End();

    if(!open)
        w.close = true;
}

// true: OK, a command chosen or cleared
bool show_window(int kind)
{
    if(!zcui::available() || !zq_hotkeys_on())
        return false;

    {
        zcui::Lock lock;

        if(g_win.open)
            return false;

        g_win = HotkeyWin();
        g_win.kind = kind;
        g_win.binds = g_now;
        g_win.palettes = !get_config_int("zquest", "dis_lpal_shortcut", 1);
        g_win.open = g_win.focus = true;
    }

    const int id = zcui::add_layer(layer, NULL, 590);
    zcui::begin_session();
    bool done = false;

    while(!done && zcui::available())
    {
        zcui::wait_frame(100);
        zcui::Lock lock;
        done = g_win.close;
    }

    zcui::end_session();
    zcui::remove_layer(id);
    zcui::Lock lock;
    g_win.open = false;
    return g_win.ok;
}

int on_hotkeys()
{
    if(!show_window(winKEYS))
        return D_O_K;

    std::vector<Bind> binds;
    bool palettes;
    {
        zcui::Lock lock;
        binds = g_win.binds;
        palettes = g_win.palettes;
    }

    for(int i = 0; i < COMMANDS; ++i)
        if(binds[i] != g_now[i])
            set_config_string("ZQ_HOTKEY", zqhk::g_commands[i].id, binds[i] == g_default[i] ? NULL : bind_text(binds[i]).c_str());

    if(palettes == (get_config_int("zquest", "dis_lpal_shortcut", 1) != 0))
        set_config_int("zquest", "dis_lpal_shortcut", palettes ? 0 : 1);

    flush_config_file();
    g_now = binds;
    return D_O_K;
}

int on_list_hotkeys()
{
    show_window(winLIST);
    return D_O_K;
}

void add_actions()
{
    zq_ui_add_action("@hotkeys", on_hotkeys, 0, NULL, zq_hotkeys_on);
    zq_ui_add_action("@list_hotkeys", on_list_hotkeys, 0, NULL, zq_hotkeys_on);
}

zq_ui_registrar g_registrar(add_actions);

} // namespace

// ---- names --------------------------------------------------------------------------------------------------

bool zq_key_parse(const char *name, int &scancode, int &mods)
{
    std::string n(name ? name : "");
    scancode = mods = 0;
    size_t plus;

    while((plus = n.find('+')) != std::string::npos && plus + 1 < n.size())
    {
        const std::string m = lower(n.substr(0, plus));

        if(m == "ctrl" || m == "control")
            mods |= KB_CTRL_FLAG;
        else if(m == "shift")
            mods |= KB_SHIFT_FLAG;
        else if(m == "alt")
            mods |= KB_ALT_FLAG;
        else if(m == "cmd")
            mods |= KB_COMMAND_FLAG;
        else
            return false;

        n = n.substr(plus + 1);
    }

    if(n.size() == 1 && isalpha((unsigned char)n[0]))
        scancode = KEY_A + (toupper((unsigned char)n[0]) - 'A');
    else if(n.size() == 1 && isdigit((unsigned char)n[0]))
        scancode = KEY_0 + (n[0] - '0');

    if(scancode)
        return true;

    const std::string low = lower(n);
    int v = 0;
    char end = 0;

    if(sscanf(low.c_str(), "f%d%c", &v, &end) == 1 && v >= 1 && v <= 12)
        scancode = KEY_F1 + v - 1;
    else if(sscanf(low.c_str(), "mouse%d%c", &v, &end) == 1 && v >= MOUSE_FIRST && v <= MOUSE_LAST)
        scancode = KEY_MAX + v;
    else if(sscanf(low.c_str(), "key%d%c", &v, &end) == 1 && v >= 1 && v < KEY_MAX)
        scancode = v;

    for(int i = 0; i < NAMES && !scancode; ++i)
        if(low == lower(g_names[i].name))
            scancode = g_names[i].sc;

    return scancode != 0;
}

std::string zq_key_text(int scancode, int mods)
{
    return with_mods(mods, key_name(scancode, false));
}

std::string zq_key_shown(int scancode, int mods)
{
    return with_mods(mods, key_name(scancode, true));
}

// ---- the main screen's keys -------------------------------------------------------------------------------------

void zq_hotkeys_show_build(int gen, const char *build, long order)
{
    g_gen = gen >= 0x255 ? gen : 0;

    if(!g_gen)
        return;

    load_defaults(table_for(gen, build, order));
    load_user();
}

bool zq_hotkeys_on()
{
    return g_gen != 0;
}

int zq_hotkeys_key(int scancode, int mods)
{
    if(!g_gen || (scancode == KEY_F4 && (mods & KB_ALT_FLAG)))      // (Alt+F4: the window's own close)
        return D_O_K;

    return run_command(find_command(g_now, scancode, mods & MODS));
}

void zq_hotkeys_poll()
{
    static int held = 0;
    const int now = gui_mouse_b(), hit = now & ~held;
    held = now;

    for(int b = MOUSE_FIRST; g_gen && b <= MOUSE_LAST; ++b)
        if(hit & (1 << (b - 1)))
        {
            const int cmd = find_command(g_now, KEY_MAX + b, key_shifts & MODS);

            if(cmd < 0)
                continue;

            run_command(cmd);
            held = gui_mouse_b();       // (a window it opened used up the presses since)
            return;
        }
}

// ---- the favourite commands ----------------------------------------------------------------------------------------

bool zq_favorite_look(int slot, const char **name, int *flags)
{
    if(!g_gen || slot < 0 || slot >= MAXFAVORITECOMMANDS || g_fav[slot] == favUNSET)
        return false;

    *name = "";
    *flags = 0;

    if(g_fav[slot] >= 0)
    {
        *name = zqhk::g_commands[g_fav[slot]].name;
        zq_ui_action(action_of(g_fav[slot]), needs_of(g_fav[slot]), flags);
    }

    return true;
}

static std::string favorite_about(int cmd, bool with_name)
{
    const zqhk::command &c = zqhk::g_commands[cmd];
    const Bind &b = g_now[cmd];
    return (with_name ? std::string(c.name) + (c.help[0] ? std::string("\n") + c.help : std::string()) : std::string(c.help[0] ? c.help : c.name)) +
           (with_name ? "\n" : "\n\n") + "Hotkey: " +
           (b.none() ? std::string("none") : std::string(shown_or_none(b.key[0] ? b.key[0] : b.key[1], b.key[0] ? b.mods[0] : b.mods[1])));
}

bool zq_favorite_tip(int slot, std::string &text)
{
    if(!g_gen || slot < 0 || slot >= MAXFAVORITECOMMANDS || g_fav[slot] < 0)
        return false;

    text = favorite_about(g_fav[slot], true);
    return true;
}

static void keep_favorite(int slot, int to)
{
    g_fav[slot] = to;
    char name[16];
    sprintf(name, "command%02d", slot + 1);
    set_config_string("ZQ_HOTKEY", name, to >= 0 ? zqhk::g_commands[to].id : "None");
}

void zq_favorites_clear()
{
    for(int i = 0; i < MAXFAVORITECOMMANDS; ++i)
        if(g_fav[i] != favUNSET)
            keep_favorite(i, favNONE);

    flush_config_file();
}

void zq_favorite_click(int slot, int what)
{
    if(!g_gen || slot < 0 || slot >= MAXFAVORITECOMMANDS)
        return;

    const int cmd = g_fav[slot];
    int to = favUNSET;

    if(what == zqfavINFO)
    {
        if(cmd >= 0)
            zq_tell(zqhk::g_commands[cmd].name, favorite_about(cmd, false));

        return;
    }

    if(what == zqfavRUN && cmd >= 0)
    {
        run_command(cmd);
        return;
    }

    if(what == zqfavCLEAR)
        to = favNONE;
    else if(show_window(winCHOOSE))
    {
        zcui::Lock lock;
        to = g_win.chosen;
    }

    if(to == favUNSET)
        return;

    keep_favorite(slot, to);
    flush_config_file();
}

// ---- the test --------------------------------------------------------------------------------------------------------

// Every build's table: its keys have names that are read back the same, its commands do something here,
// and no key has two of them.
int zq_hotkeys_test(FILE *out)
{
    const int all = sizeof(zqhk::g_builds) / sizeof(zqhk::g_builds[0]);
    int bad = 0;

    for(int i = 0; i < all; ++i)
    {
        const zqhk::build &b = zqhk::g_builds[i];
        char name[32];
        sprintf(name, b.gen == 0x255 ? "2.55.%d" : "3.0 prerelease %d", b.first);
        g_gen = b.gen;
        const zqhk::build *found = table_for(b.gen, name, b.gen >= 0x300 ? zq30_order_of_prerelease(b.last) : 0);

        if(found != &b)
        {
            fprintf(out, "%s: ANOTHER TABLE (%d) is taken for it\n", name, found ? found->first : -1);
            ++bad;
        }

        load_defaults(&b);
        int keys = 0, nothing = 0;

        for(int c = 0; c < COMMANDS; ++c)
        {
            if(!g_has[c])
                continue;

            Bind again;

            if(!bind_parse(bind_text(g_now[c]), again) || again != g_now[c])
            {
                fprintf(out, "%s: %s: %s is NOT READ BACK\n", name, zqhk::g_commands[c].id, bind_text(g_now[c]).c_str());
                ++bad;
            }

            for(int k = 0; k < 2; ++k)
                if(g_now[c].key[k])
                {
                    ++keys;
                    const int who = find_command(g_now, g_now[c].key[k], g_now[c].mods[k]);

                    if(who != c)
                        fprintf(out, "%s: %s is %s and %s\n", name, zq_key_text(g_now[c].key[k], g_now[c].mods[k]).c_str(),
                                zqhk::g_commands[who].id, zqhk::g_commands[c].id);
                }

            int flags = 0;

            if(!action_of(c)[0])
                ++nothing;
            else if(!zq_ui_action(action_of(c), needs_of(c), &flags))
            {
                fprintf(out, "%s: %s: NO ACTION %s\n", name, zqhk::g_commands[c].id, action_of(c));
                ++bad;
            }
        }

        fprintf(out, "%s: %d keys, %d commands without anything here\n", name, keys, nothing);
    }

    // upstream's numbers: Ctrl+Z and U (Undo's)
    Bind n;

    if(!bind_parse("1376794", n) || bind_text(n) != "Ctrl+Z; U")
    {
        fprintf(out, "1376794 is %s, NOT Ctrl+Z; U\n", bind_text(n).c_str());
        ++bad;
    }

    const std::vector<std::vector<Row> > rows = list_rows(false);

    for(size_t g = 0; g < rows.size(); ++g)
        for(size_t i = 0; i < rows[g].size(); ++i)
            fprintf(out, "%s | %s | %s | %s\n", zqhk::g_groups[g], rows[g][i].name.c_str(), rows[g][i].keys[0].c_str(), rows[g][i].keys[1].c_str());

    g_gen = 0;
    return bad ? 2 : 0;
}
