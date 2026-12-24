// control_schemes.cpp - see control_schemes.h.
//
// The window is a Dear ImGui layer (platform thread, UI lock held) during a modal session that
// zc_schemes_window() holds open on the game thread. It works on a copy; OK puts it in place.
// "Press a key" ends the session for as long as it takes, since the game's key table is still
// during one, and the game thread waits for the key or button as the older key windows do.
//
// Written for the port.

#include "precompiled.h" //always first

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>

#include "zc_alleg.h"
#include "zdefs.h"
#include "zelda.h"
#include "zc_sys.h"
#include "replay.h"
#include "zcport/platform.h"
#include "zcport/ui.h"
#include "q30.h"
#include "ui_dialogs.h"
#include "control_schemes.h"

#include <imgui.h>

extern int cheat_modifier_keys[4];
extern bool analog_movement;
extern int DUbtn, DDbtn, DLbtn, DRbtn;
extern int js_stick_1_x_stick, js_stick_1_x_axis, js_stick_1_x_offset, js_stick_1_y_stick, js_stick_1_y_axis, js_stick_1_y_offset;
extern int js_stick_2_x_stick, js_stick_2_x_axis, js_stick_2_x_offset, js_stick_2_y_stick, js_stick_2_y_axis, js_stick_2_y_offset;
extern bool close_button_quit;
extern const char *key_str[];
extern "C" bool zcport_replace_file(const char *from, const char *to);
int next_press_key();
int next_press_btn();
bool rF11();
bool rI();
bool rQ();
int onHeartC();
int onMagicC();
int onMaxBombs();
int onCheatConsole();
int onSecretsCheat();
int onSecretsCheatPerm();
int onShowLayerE();
int onShowTriggerProx();
int onShowTriggerLog();
int onShowViewportFollow();
int onShowInfoOpacity();
void zc_cheat_dialog(int (*proc)());        // zc_sys.cpp

int zc_cheat_keys[CK_COUNT][2];

namespace
{

// ---------------------------------------------------------------------------
// what a scheme holds
// ---------------------------------------------------------------------------

struct Var
{
    const char *cfg;
    int *p;
};

const Var VARS[] =
{
    { "key_up", &DUkey }, { "key_down", &DDkey }, { "key_left", &DLkey }, { "key_right", &DRkey },
    { "key_a", &Akey }, { "key_b", &Bkey }, { "key_s", &Skey }, { "key_l", &Lkey }, { "key_r", &Rkey }, { "key_p", &Pkey },
    { "key_ex1", &Exkey1 }, { "key_ex2", &Exkey2 }, { "key_ex3", &Exkey3 }, { "key_ex4", &Exkey4 },
    { "btn_up", &DUbtn }, { "btn_down", &DDbtn }, { "btn_left", &DLbtn }, { "btn_right", &DRbtn },
    { "btn_a", &Abtn }, { "btn_b", &Bbtn }, { "btn_s", &Sbtn }, { "btn_l", &Lbtn }, { "btn_r", &Rbtn }, { "btn_p", &Pbtn },
    { "btn_ex1", &Exbtn1 }, { "btn_ex2", &Exbtn2 }, { "btn_ex3", &Exbtn3 }, { "btn_ex4", &Exbtn4 },
    { "btn_m", &Mbtn },
    { "key_cheatmod_a1", &cheat_modifier_keys[0] }, { "key_cheatmod_a2", &cheat_modifier_keys[1] },
    { "key_cheatmod_b1", &cheat_modifier_keys[2] }, { "key_cheatmod_b2", &cheat_modifier_keys[3] },
    { "joystick_index", &joystick_index },
    { "js_stick_1_x_stick", &js_stick_1_x_stick }, { "js_stick_1_x_axis", &js_stick_1_x_axis }, { "js_stick_1_x_offset", &js_stick_1_x_offset },
    { "js_stick_1_y_stick", &js_stick_1_y_stick }, { "js_stick_1_y_axis", &js_stick_1_y_axis }, { "js_stick_1_y_offset", &js_stick_1_y_offset },
    { "js_stick_2_x_stick", &js_stick_2_x_stick }, { "js_stick_2_x_axis", &js_stick_2_x_axis }, { "js_stick_2_x_offset", &js_stick_2_x_offset },
    { "js_stick_2_y_stick", &js_stick_2_y_stick }, { "js_stick_2_y_axis", &js_stick_2_y_axis }, { "js_stick_2_y_offset", &js_stick_2_y_offset }
};
const int VAR_COUNT = (int)(sizeof(VARS) / sizeof(VARS[0]));
enum { AT_KEYS = 0, AT_BTNS = 14, AT_MENU = 28, AT_MODS = 29, AT_JOY = 33 };     // places in VARS
const int AT_ANALOG = VAR_COUNT, AT_CHEATS = VAR_COUNT + 1, SET_SIZE = AT_CHEATS + CK_COUNT * 2;

struct CheatDef
{
    const char *cfg;            // upstream's names
    const char *label;
    int level;
    int key1, key2;
    bool newer;                 // for 2.55/3.0 quests only
    int (*run)();               // the cheats 2.53 has no key for
    bool dialog;
};

const CheatDef CHEATS[CK_COUNT] =
{
    { "life",            "Refill life",                 1, KEY_ASTERISK,  KEY_H, false, NULL, false },
    { "magic",           "Refill magic",                1, KEY_SLASH_PAD, KEY_M, false, NULL, false },
    { "rupies",          "Refill rupees",               1, KEY_R,   0, false, NULL, false },
    { "bombs",           "Refill bombs",                1, KEY_B,   0, false, NULL, false },
    { "arrows",          "Refill arrows",               1, KEY_A,   0, false, NULL, false },
    { "clock",           "Invincible (clock)",          2, KEY_I,   0, false, NULL, false },
    { "maxlife",         "Heart Containers...",         2, 0,       0, false, onHeartC, true },
    { "maxmagic",        "Magic Containers...",         2, 0,       0, false, onMagicC, true },
    { "maxbombs",        "Max Bombs...",                2, 0,       0, false, onMaxBombs, true },
    { "playerdata",      "Link Data...",                3, 0,       0, false, onCheatConsole, true },
    { "walls",           "Walk through walls",          4, KEY_F11, 0, false, NULL, false },
    { "fast",            "Quick movement",              4, KEY_Q,   0, false, NULL, false },
    { "freeze",          "Freeze Link",                 4, KEY_F,   0, false, NULL, false },
    { "goto",            "Go to a location...",         4, KEY_G,   0, false, NULL, false },
    { "light",           "Toggle the light",            4, KEY_L,   0, false, NULL, false },
    { "ignoresideview",  "Ignore sideview",             4, KEY_V,   0, false, NULL, false },
    { "kill",            "Kill all enemies",            4, KEY_K,   0, false, NULL, false },
    { "showl0",          "Show layer 0 (combos)",       4, KEY_0,   0, false, NULL, false },
    { "showl1",          "Show layer 1",                4, KEY_1,   0, false, NULL, false },
    { "showl2",          "Show layer 2",                4, KEY_2,   0, false, NULL, false },
    { "showl3",          "Show layer 3",                4, KEY_3,   0, false, NULL, false },
    { "showl4",          "Show layer 4",                4, KEY_4,   0, false, NULL, false },
    { "showl5",          "Show layer 5",                4, KEY_5,   0, false, NULL, false },
    { "showl6",          "Show layer 6",                4, KEY_6,   0, false, NULL, false },
    { "showoverhead",    "Show overhead combos",        4, KEY_O,   0, false, NULL, false },
    { "showpushblock",   "Show push blocks",            4, KEY_P,   0, false, NULL, false },
    { "showffc",         "Show freeform combos",        4, KEY_7,   0, false, NULL, false },
    { "showsprites",     "Show sprites",                4, KEY_8,   0, false, NULL, false },
    { "showwalkability", "Show walkability",            4, KEY_W,   0, false, NULL, false },
    { "showhitbox",      "Show hitboxes",               4, KEY_C,   0, false, NULL, false },
    { "showffcscripts",  "Show current FFC scripts",    4, KEY_F,   0, false, NULL, false },
    { "trigsecrets",     "Trigger secrets",             4, KEY_S,   0, true, onSecretsCheat, false },
    { "trigsecretsperm", "Trigger secrets for good",    4, 0,       0, true, onSecretsCheatPerm, false },
    { "showeffects",     "Show effects",                4, KEY_E,   0, true, onShowLayerE, false },
    { "showproximity",   "Show trigger proximity",      4, 0,       0, true, onShowTriggerProx, false },
    { "showtriggerlog",  "Trigger log",                 4, 0,       0, true, onShowTriggerLog, false },
    { "showviewport",    "Viewport follow",             4, 0,       0, true, onShowViewportFollow, false },
    { "showinfoopacity", "Info opacity...",             4, 0,       0, true, onShowInfoOpacity, true }
};

typedef std::vector<int> Set;

struct Schemes
{
    std::map<std::string, Set> sets;            // "" the standard one
    std::string every;
    std::map<std::string, std::string> quests;  // quest -> scheme
    std::map<std::string, std::string> pads;    // gamepad -> scheme
};

Schemes g_s;
std::string g_active;       // the scheme in the game's variables
std::string g_quest;        // the quest running, as the file names it; "" none
std::string g_pad;          // the gamepad used last
bool g_loaded = false;

const char *const FILE_NAME = "control_schemes.cfg";
const char *const STANDARD = "Standard";

std::string cheat_cfg(int i)
{
    return std::string("cheat_") + CHEATS[i / 2].cfg + (i % 2 ? "_2" : "");
}

int cheat_default(int i)
{
    return i % 2 ? CHEATS[i / 2].key2 : CHEATS[i / 2].key1;
}

Set capture()
{
    Set s(SET_SIZE);

    for(int i = 0; i < VAR_COUNT; ++i)
        s[i] = *VARS[i].p;

    s[AT_ANALOG] = analog_movement;

    for(int i = 0; i < CK_COUNT * 2; ++i)
        s[AT_CHEATS + i] = zc_cheat_keys[i / 2][i % 2];

    return s;
}

void apply(const Set &s)
{
    if((int)s.size() != SET_SIZE)
        return;

    for(int i = 0; i < VAR_COUNT; ++i)
        *VARS[i].p = s[i];

    analog_movement = s[AT_ANALOG] != 0;

    for(int i = 0; i < CK_COUNT * 2; ++i)
        zc_cheat_keys[i / 2][i % 2] = s[AT_CHEATS + i];
}

// A value from a file, whatever it says, as one the game can use.
int checked(int place, int v)
{
    if(place >= AT_CHEATS || (place >= AT_KEYS && place < AT_BTNS) || (place >= AT_MODS && place < AT_JOY))
        return v < 0 || v >= KEY_MAX ? 0 : v;

    if(place >= AT_BTNS && place <= AT_MENU)
        return v < 0 || v > MAX_JOYSTICK_BUTTONS ? 0 : v;

    if(place == AT_JOY)
        return v < 0 || v >= MAX_JOYSTICKS ? 0 : v;

    if(place == AT_ANALOG)
        return v != 0;

    const char *n = VARS[place].cfg;
    const size_t len = strlen(n);

    if(len > 7 && !strcmp(n + len - 7, "_offset"))
        return v ? 128 : 0;

    if(strstr(n, "_axis"))
        return v < 0 || v >= MAX_JOYSTICK_AXIS ? 0 : v;

    return v < 0 || v >= MAX_JOYSTICK_STICKS ? 0 : v;
}

std::string trimmed(const std::string &s)
{
    size_t a = 0, b = s.size();

    while(a < b && isspace((unsigned char)s[a])) ++a;
    while(b > a && isspace((unsigned char)s[b - 1])) --b;

    return s.substr(a, b - a);
}

// A name as the file can hold it: a scheme's, a quest's, a gamepad's.
std::string plain(const std::string &s)
{
    std::string r;

    for(size_t i = 0; i < s.size() && r.size() < 60; ++i)
        r += (unsigned char)s[i] < 32 || strchr("[]=#;", s[i]) ? '_' : s[i];

    return trimmed(r);
}

bool known(const Schemes &s, const std::string &name)
{
    return s.sets.count(name) != 0;
}

void read_file()
{
    FILE *f = fopen(FILE_NAME, "rb");

    if(!f)
        return;

    std::string text;
    char buf[4096];
    size_t n;

    while((n = fread(buf, 1, sizeof(buf), f)) > 0 && text.size() < 4 * 1024 * 1024)
        text.append(buf, n);

    fclose(f);
    std::map<std::string, int> places;

    for(int i = 0; i < VAR_COUNT; ++i)
        places[VARS[i].cfg] = i;

    places["analog_movement"] = AT_ANALOG;

    for(int i = 0; i < CK_COUNT * 2; ++i)
        places[cheat_cfg(i)] = AT_CHEATS + i;

    enum { NOWHERE, SCHEME, USE, QUESTS, PADS } where = NOWHERE;
    Set *set = NULL;

    for(size_t at = 0; at < text.size();)
    {
        size_t end = text.find('\n', at);

        if(end == std::string::npos)
            end = text.size();

        const std::string line = trimmed(text.substr(at, end - at));
        at = end + 1;

        if(line.empty() || line[0] == '#')
            continue;

        if(line[0] == '[')
        {
            const std::string h = line.substr(1, line.find(']') == std::string::npos ? std::string::npos : line.find(']') - 1);
            set = NULL;
            where = h == "Use" ? USE : h == "Quests" ? QUESTS : h == "Gamepads" ? PADS : NOWHERE;

            if(!h.compare(0, 7, "Scheme "))
            {
                const std::string name = plain(h.substr(7));

                if(!name.empty() && g_s.sets.size() < 200)
                {
                    set = &(g_s.sets[name] = g_s.sets[""]);     // (a setting the file doesn't have: as in the standard one)
                    where = SCHEME;
                }
            }

            continue;
        }

        const size_t eq = line.rfind('=');

        if(eq == std::string::npos)
            continue;

        const std::string key = trimmed(line.substr(0, eq)), value = trimmed(line.substr(eq + 1));

        if(where == SCHEME && places.count(key))
            (*set)[places[key]] = checked(places[key], atoi(value.c_str()));
        else if(where == USE && key == "every")
            g_s.every = value;
        else if(where == QUESTS)
            g_s.quests[key] = value;
        else if(where == PADS)
            g_s.pads[key] = value;
    }
}

void write_file()
{
    if(g_s.sets.size() < 2 && g_s.quests.empty() && g_s.pads.empty() && !exists(FILE_NAME))
        return;     // (never used: no file)

    std::string t = "# ZC Vulkan: Settings > Controls > Control Schemes... The scheme \"Standard\" is in zc.cfg.\n\n[Use]\n";
    t += "every = " + g_s.every + "\n\n[Quests]\n";
    std::map<std::string, std::string>::const_iterator i;

    for(i = g_s.quests.begin(); i != g_s.quests.end(); ++i)
        t += i->first + " = " + i->second + "\n";

    t += "\n[Gamepads]\n";

    for(i = g_s.pads.begin(); i != g_s.pads.end(); ++i)
        t += i->first + " = " + i->second + "\n";

    char line[128];

    for(std::map<std::string, Set>::const_iterator s = g_s.sets.begin(); s != g_s.sets.end(); ++s)
    {
        if(s->first.empty())
            continue;

        t += "\n[Scheme " + s->first + "]\n";

        for(int k = 0; k < SET_SIZE; ++k)
        {
            const std::string name = k < VAR_COUNT ? std::string(VARS[k].cfg) : k == AT_ANALOG ? std::string("analog_movement") : cheat_cfg(k - AT_CHEATS);
            snprintf(line, sizeof(line), "%s = %d\n", name.c_str(), s->second[k]);
            t += line;
        }
    }

    static std::string written;

    if(t == written)
        return;

    const std::string part = std::string(FILE_NAME) + ".new";
    FILE *f = fopen(part.c_str(), "wb");

    if(!f)
        return;

    bool ok = fwrite(t.data(), 1, t.size(), f) == t.size();
    ok = fclose(f) == 0 && ok;

    if(ok && zcport_replace_file(part.c_str(), FILE_NAME))
        written = t;
    else
        al_trace("%s could not be written.\n", FILE_NAME);
}

// The scheme that applies now. A replay always has the standard one: its recording names those keys.
std::string wanted()
{
    if(replay_active())
        return "";

    std::map<std::string, std::string>::const_iterator i;

    if(!g_quest.empty() && (i = g_s.quests.find(g_quest)) != g_s.quests.end() && known(g_s, i->second))
        return i->second;

    if(!g_pad.empty() && (i = g_s.pads.find(g_pad)) != g_s.pads.end() && known(g_s, i->second))
        return i->second;

    return known(g_s, g_s.every) ? g_s.every : std::string();
}

void refresh()
{
    if(!g_loaded)
        return;

    const std::string w = wanted();

    if(w == g_active)
        return;

    g_s.sets[g_active] = capture();
    g_active = w;
    apply(g_s.sets[g_active]);
    al_trace("Control scheme: %s\n", w.empty() ? STANDARD : w.c_str());
}

std::string pad_key(int index, std::string *name)
{
    char id[40] = "", nm[80] = "";

    if(!zcport_joy_identity(index, id, sizeof(id), nm, sizeof(nm)))
        return "";

    if(name)
        *name = nm[0] ? nm : "Gamepad";

    return plain(id[0] ? id : nm);
}

// ---------------------------------------------------------------------------
// the window
// ---------------------------------------------------------------------------

struct Pad
{
    std::string key, name;
};

struct Window
{
    bool open, focus, ok, cancel;
    Schemes s;
    std::string quest;
    std::vector<Pad> pads;
    std::string edit;                   // the scheme shown below
    int ask, ask_kind;                  // the place in its set to be filled: 1 a key, 2 a cheat's key, 3 a button
    bool waiting;
    char name[64];
    std::string problem;
    int name_for;                       // 1 a new scheme, 2 renaming
};

Window g_w;

const char *shown(const std::string &name)
{
    return name.empty() ? STANDARD : name.c_str();
}

// A list of the schemes, with another entry before them where none is a choice.
bool scheme_combo(const char *id, std::string *value, bool *set, const char *none)
{
    bool changed = false;
    const bool isset = !set || *set;

    if(ImGui::BeginCombo(id, isset ? shown(*value) : none))
    {
        if(none && ImGui::Selectable(none, !isset))
        {
            *set = false;
            changed = true;
        }

        for(std::map<std::string, Set>::const_iterator i = g_w.s.sets.begin(); i != g_w.s.sets.end(); ++i)
        {
            ImGui::PushID(i->first.c_str());

            if(ImGui::Selectable(shown(i->first), isset && i->first == *value))
            {
                *value = i->first;

                if(set)
                    *set = true;

                changed = true;
            }

            ImGui::PopID();
        }

        ImGui::EndCombo();
    }

    return changed;
}

void assigned_combo(const char *id, std::map<std::string, std::string> *m, const std::string &key, const char *none)
{
    std::map<std::string, std::string>::iterator i = m->find(key);
    bool set = i != m->end() && known(g_w.s, i->second);
    std::string v = set ? i->second : std::string();

    if(scheme_combo(id, &v, &set, none))
    {
        if(set)
            (*m)[key] = v;
        else
            m->erase(key);
    }
}

const char *const STD_BUTTONS[18] =     // the standard layout, as Gamepad Setup names it
{
    "Bottom face", "Right face", "Left face", "Top face", "L / LB", "R / RB", "L2 / LT", "R2 / RT", "Back", "Start",
    "R3 (right stick)", "L3 (left stick)", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "Guide", "Extra"
};

// One key or button: a click asks for another, a right click takes it away. kind: as Window::ask_kind.
void bind_button(Set &s, int place, int kind)
{
    char text[48];
    const int v = s[place];
    int clash = -1;

    if(kind == 3)
        snprintf(text, sizeof(text), "%s", v <= 0 ? "-" : "");
    else
        snprintf(text, sizeof(text), "%s", v > 0 && v < KEY_MAX ? key_str[v] : "-");

    if(kind == 3 && v > 0)
    {
        if(v <= 18)
            snprintf(text, sizeof(text), "%s", STD_BUTTONS[v - 1]);
        else
            snprintf(text, sizeof(text), "Button %d", v);
    }

    if(kind == 1 && v > 0 && place < AT_BTNS)
        for(int i = AT_KEYS; i < AT_BTNS; ++i)
            if(i != place && s[i] == v)
                clash = i;

    ImGui::PushID(place);

    if(clash >= 0)
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.45f, 0.4f, 1.0f));

    if(ImGui::Button(text, ImVec2(-FLT_MIN, 0)))
    {
        g_w.ask = place;
        g_w.ask_kind = kind;
    }

    if(clash >= 0)
        ImGui::PopStyleColor();

    if(ImGui::IsItemClicked(ImGuiMouseButton_Right))
        s[place] = 0;

    ImGui::SetItemTooltip("%sClick: press another %s. Right click: none.", clash >= 0 ? "This key has two uses here.\n" : "", kind == 3 ? "button" : "key");
    ImGui::PopID();
}

// The headings stand above the list, and the list is one with the window for the keys and the gamepad (a table that
// scrolls by itself is an area of its own, which they have to enter and leave).
const ImGuiTableFlags LIST_FLAGS = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV;

bool begin_list(const char *id, int columns, void (*setup)(), float h)
{
    const float top = ImGui::GetCursorPosY();
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);

    if(ImGui::BeginTable("##head", columns, LIST_FLAGS, ImVec2(ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ScrollbarSize, 0)))
    {
        setup();
        ImGui::TableHeadersRow();
        ImGui::EndTable();
    }

    ImGui::PopItemFlag();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y);
    ImGui::BeginChild(id, ImVec2(0, h - (ImGui::GetCursorPosY() - top)), ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_AlwaysVerticalScrollbar);

    if(!ImGui::BeginTable("##list", columns, LIST_FLAGS))
        return false;

    setup();
    return true;
}

void game_columns()
{
    ImGui::TableSetupColumn("In the game", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("Key", ImGuiTableColumnFlags_WidthStretch, 1.2f);
    ImGui::TableSetupColumn("Gamepad", ImGuiTableColumnFlags_WidthStretch, 1.2f);
}

void cheat_columns()
{
    ImGui::TableSetupColumn("Cheat", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("Level", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("Level").x);
    ImGui::TableSetupColumn("Key", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("Or", ImGuiTableColumnFlags_WidthStretch, 1.0f);
}

void game_tab(Set &s, float h)
{
    static const char *const ROWS[14] = { "Up", "Down", "Left", "Right", "A", "B", "Start", "L", "R", "Map", "Ex1", "Ex2", "Ex3", "Ex4" };

    if(begin_list("##game", 3, game_columns, h))
    {
        for(int i = 0; i <= 14; ++i)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(i < 14 ? ROWS[i] : "Menu (as Esc)");
            ImGui::TableNextColumn();

            if(i < 14)
                bind_button(s, AT_KEYS + i, 1);

            ImGui::TableNextColumn();

            if(i < 4 && s[AT_ANALOG])
                ImGui::TextDisabled("stick and D-pad");
            else
                bind_button(s, i < 14 ? AT_BTNS + i : (int)AT_MENU, 3);
        }

        ImGui::EndTable();
    }

    ImGui::EndChild();

    bool analog = s[AT_ANALOG] != 0;

    if(ImGui::Checkbox("Move with the stick and the D-pad", &analog))
        s[AT_ANALOG] = analog;

    ImGui::SetItemTooltip("Off: the four directions are buttons of the gamepad, too.");
}

void cheat_tab(Set &s, float h)
{
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Held with them:");

    for(int i = 0; i < 4; ++i)
    {
        ImGui::SameLine();

        if(i)
        {
            ImGui::TextUnformatted(i == 2 ? "and" : "or");
            ImGui::SameLine();
        }

        ImGui::BeginGroup();
        ImGui::PushID(i);
        ImGui::BeginChild("##m", ImVec2(84 * zcui::scale(), ImGui::GetFrameHeight()), ImGuiChildFlags_NavFlattened);
        bind_button(s, AT_MODS + i, 2);
        ImGui::EndChild();
        ImGui::PopID();
        ImGui::EndGroup();
    }

    if(begin_list("##cheats", 4, cheat_columns, h))
    {
        for(int i = 0; i < CK_COUNT; ++i)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(CHEATS[i].label);

            if(CHEATS[i].newer)
                ImGui::SetItemTooltip("In quests made in 2.55 or 3.0.");

            ImGui::TableNextColumn();
            ImGui::Text("%d", CHEATS[i].level);
            ImGui::TableNextColumn();
            bind_button(s, AT_CHEATS + i * 2, 2);
            ImGui::TableNextColumn();
            bind_button(s, AT_CHEATS + i * 2 + 1, 2);
        }

        ImGui::EndTable();
    }

    ImGui::EndChild();
}

void renamed(std::map<std::string, std::string> *m, const std::string &from, const std::string *to)
{
    for(std::map<std::string, std::string>::iterator i = m->begin(); i != m->end();)
    {
        if(i->second != from)
            ++i;
        else if(to)
            (i++)->second = *to;
        else
            m->erase(i++);
    }
}

void name_popup()
{
    if(!ImGui::BeginPopupModal("Name of the scheme", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
        return;

    static bool typing = false;     // the field had the keyboard in the last frame: a gamepad's B leaves that first
    const bool was_typing = typing;

    if(ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();

    ImGui::SetNextItemWidth(260 * zcui::scale());
    bool ok = ImGui::InputText("##name", g_w.name, sizeof(g_w.name), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    typing = ImGui::IsItemActive();

    if(g_w.name_for == 1)
        ImGui::TextDisabled("It starts as a copy of \"%s\".", shown(g_w.edit));

    if(!g_w.problem.empty())
        ImGui::TextUnformatted(g_w.problem.c_str());

    ok = ImGui::Button("OK", ImVec2(100 * zcui::scale(), 0)) || ok;
    ImGui::SameLine();

    if(ImGui::Button("Cancel", ImVec2(100 * zcui::scale(), 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
       (!was_typing && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)))
        ImGui::CloseCurrentPopup();

    if(ok)
    {
        const std::string n = plain(g_w.name);
        const bool same = g_w.name_for == 2 && n == g_w.edit;

        if(n.empty())
            g_w.problem = "A scheme needs a name.";
        else if(!same && (known(g_w.s, n) || n == STANDARD))
            g_w.problem = "There is a scheme with this name.";
        else
        {
            if(!same)
            {
                g_w.s.sets[n] = g_w.s.sets[g_w.edit];

                if(g_w.name_for == 2)
                {
                    g_w.s.sets.erase(g_w.edit);
                    renamed(&g_w.s.quests, g_w.edit, &n);
                    renamed(&g_w.s.pads, g_w.edit, &n);

                    if(g_w.s.every == g_w.edit)
                        g_w.s.every = n;
                }

                g_w.edit = n;
            }

            ImGui::CloseCurrentPopup();
        }
    }

    ImGui::EndPopup();
}

void layer(void *)
{
    if(!g_w.open)
        return;

    const float sc = zcui::scale();
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::GetBackgroundDrawList()->AddRectFilled(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y), IM_COL32(0, 0, 0, 120));
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    const float w = (std::min)(600 * sc, vp->Size.x - 12 * sc), h = (std::min)(620 * sc, vp->Size.y - 12 * sc);
    ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_Always);

    if(g_w.focus)
    {
        ImGui::SetNextWindowFocus();
        g_w.focus = false;
    }

    // Nothing here acts on the key or button that is being asked for, nor while it is still down.
    static bool held = false;

    if(g_w.waiting)
        held = true;
    else if(held)
    {
        held = false;

        for(int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END && !held; ++k)
            held = ImGui::IsKeyDown((ImGuiKey)k);
    }

    bool open = true;

    if(ImGui::Begin("Control Schemes###zplayer_schemes", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
                    ImGuiWindowFlags_NoMove | (held ? ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav : 0)))
    {
        const float label = 200 * sc, foot = ImGui::GetFrameHeightWithSpacing() + 10 * sc;
        ImGui::SeparatorText("Which scheme is used");
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("For every quest");
        ImGui::SameLine(label);
        ImGui::SetNextItemWidth(-FLT_MIN);
        scheme_combo("##every", &g_w.s.every, NULL, NULL);

        for(size_t i = 0; i < g_w.pads.size() && i < 4; ++i)
        {
            ImGui::PushID((int)i);
            ImGui::AlignTextToFramePadding();
            ImGui::PushClipRect(ImGui::GetCursorScreenPos(), ImVec2(ImGui::GetWindowPos().x + label - 8 * sc, ImGui::GetCursorScreenPos().y + ImGui::GetFrameHeight()), true);
            ImGui::TextUnformatted(("With " + g_w.pads[i].name).c_str());
            ImGui::PopClipRect();
            ImGui::SetItemTooltip("%s", g_w.pads[i].name.c_str());
            ImGui::SameLine(label);
            ImGui::SetNextItemWidth(-FLT_MIN);
            assigned_combo("##pad", &g_w.s.pads, g_w.pads[i].key, "(as above)");
            ImGui::PopID();
        }

        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("For the quest running");
        ImGui::SameLine(label);
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::BeginDisabled(g_w.quest.empty());
        assigned_combo("##quest", &g_w.s.quests, g_w.quest, g_w.quest.empty() ? "(no quest is running)" : "(as above)");
        ImGui::EndDisabled();

        if(!g_w.quest.empty())
            ImGui::SetItemTooltip("%s", g_w.quest.c_str());

        ImGui::SeparatorText("Change a scheme");
        ImGui::SetNextItemWidth(label);
        scheme_combo("##edit", &g_w.edit, NULL, NULL);
        ImGui::SameLine();

        if(ImGui::Button("New..."))
        {
            g_w.name_for = 1;

            // (a name is there already: a gamepad can't type one)
            for(int n = (int)g_w.s.sets.size(); ; ++n)
            {
                snprintf(g_w.name, sizeof(g_w.name), "Scheme %d", n);

                if(!known(g_w.s, g_w.name))
                    break;
            }

            g_w.problem.clear();
            ImGui::OpenPopup("Name of the scheme");
        }

        const bool fixed = g_w.edit.empty();
        ImGui::SameLine();
        ImGui::BeginDisabled(fixed);

        if(ImGui::Button("Rename..."))
        {
            g_w.name_for = 2;
            snprintf(g_w.name, sizeof(g_w.name), "%s", g_w.edit.c_str());
            g_w.problem.clear();
            ImGui::OpenPopup("Name of the scheme");
        }

        ImGui::SameLine();

        if(ImGui::Button("Delete"))
            ImGui::OpenPopup("##delete");

        ImGui::EndDisabled();

        if(ImGui::BeginPopup("##delete"))
        {
            ImGui::Text("Delete the scheme \"%s\"?", shown(g_w.edit));

            if(ImGui::Button("Delete it"))
            {
                g_w.s.sets.erase(g_w.edit);
                renamed(&g_w.s.quests, g_w.edit, NULL);
                renamed(&g_w.s.pads, g_w.edit, NULL);

                if(g_w.s.every == g_w.edit)
                    g_w.s.every.clear();

                g_w.edit.clear();
                ImGui::CloseCurrentPopup();
            }

            ImGui::SameLine();

            if(ImGui::Button("Keep it"))
                ImGui::CloseCurrentPopup();

            ImGui::EndPopup();
        }

        name_popup();
        Set &s = g_w.s.sets[g_w.edit];

        if(ImGui::BeginTabBar("##tabs"))
        {
            if(ImGui::BeginTabItem("Game"))
            {
                game_tab(s, ImGui::GetContentRegionAvail().y - foot - ImGui::GetFrameHeightWithSpacing());
                ImGui::EndTabItem();
            }

            if(ImGui::BeginTabItem("Cheats"))
            {
                cheat_tab(s, ImGui::GetContentRegionAvail().y - foot - ImGui::GetFrameHeightWithSpacing());
                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        const float bw = 100 * sc;
        ImGui::SetCursorPos(ImVec2(w - 2 * bw - 24 * sc, h - ImGui::GetFrameHeight() - 12 * sc));

        if(ImGui::Button("OK", ImVec2(bw, 0)))
            g_w.ok = true;

        ImGui::SameLine();

        if(ImGui::Button("Cancel", ImVec2(bw, 0)))
            g_w.cancel = true;

        static bool popup_before = false;
        const bool popup = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup);

        if(!held && !popup && !popup_before && !ImGui::IsAnyItemActive() && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
           (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)))
            g_w.cancel = true;

        popup_before = popup;
    }

    ImGui::End();

    if(!open)
        g_w.cancel = true;
}

} // namespace

// ---------------------------------------------------------------------------
// for the game
// ---------------------------------------------------------------------------

bool zc_cheat_key(ZcCheatKey c)
{
    for(int j = 0; j < 2; ++j)
    {
        const int k = zc_cheat_keys[c][j];

        if(k <= 0 || k >= KEY_MAX)
            continue;

        // (2.53 reads these three without taking the key)
        if(c == CK_CLOCK && k == KEY_I)
        {
            if(rI()) return true;
        }
        else if(c == CK_WALLS && k == KEY_F11)
        {
            if(rF11()) return true;
        }
        else if(c == CK_FAST && k == KEY_Q)
        {
            if(rQ()) return true;
        }
        else if(ReadKey(k))
            return true;
    }

    return false;
}

void zc_more_cheat_keys(int level)
{
    for(int i = 0; i < CK_COUNT; ++i)
    {
        const CheatDef &d = CHEATS[i];

        if(!d.run || level < d.level || (d.newer && !(Playing && q30_active())) || !zc_cheat_key((ZcCheatKey)i))
            continue;

        if(d.dialog)
            zc_cheat_dialog(d.run);
        else
            d.run();
    }
}

void zc_schemes_load()
{
    for(int i = 0; i < CK_COUNT * 2; ++i)
        zc_cheat_keys[i / 2][i % 2] = checked(AT_CHEATS + i, get_config_int("zeldadx", cheat_cfg(i).c_str(), cheat_default(i)));

    g_s = Schemes();
    g_s.sets[""] = capture();
    g_active.clear();
    read_file();
    g_loaded = true;
#if !defined(__SWITCH__)
    zcui_pad_cancel = true;     // (there B is Escape already: platform_switch.cpp)
#endif
    refresh();
}

void zc_schemes_save_begin()
{
    if(!g_loaded)
        return;

    g_s.sets[g_active] = capture();
    apply(g_s.sets[""]);

    // (only what is not 2.53's, or was changed before: zc.cfg stays as short as it was)
    for(int i = 0; i < CK_COUNT * 2; ++i)
    {
        const int v = zc_cheat_keys[i / 2][i % 2];
        const std::string n = cheat_cfg(i);

        if(v != cheat_default(i) || get_config_int("zeldadx", n.c_str(), -1) != -1)
            set_config_int("zeldadx", n.c_str(), v);
    }
}

void zc_schemes_save_end()
{
    if(!g_loaded)
        return;

    apply(g_s.sets[g_active]);
    write_file();
}

void zc_schemes_quest(const char *path)
{
    std::string q;

    if(path && path[0])
    {
        const char *n = path;

        for(const char *p = path; *p; ++p)
            if(*p == '/' || *p == '\\')
                n = p + 1;

        q = plain(n);
    }

    if(q != g_quest)
    {
        g_quest = q;
        refresh();
    }
}

void zc_schemes_poll()
{
    static uint32_t last = 0;
    const uint32_t now = zcport_ticks_ms();

    if(!g_loaded || g_s.pads.empty() || replay_active() || now - last < 500)
        return;

    last = now;
    const std::string p = pad_key(g_s.sets[""][AT_JOY], NULL);

    if(p != g_pad)
    {
        g_pad = p;
        refresh();
    }
}

void zc_schemes_window()
{
    if(!zcui::available() || !g_loaded)
        return;

    g_s.sets[g_active] = capture();
    {
        zcui::Lock lock;

        if(g_w.open)
            return;

        g_w = Window();
        g_w.open = g_w.focus = true;
        g_w.ask = -1;
        g_w.s = g_s;

        if(!known(g_w.s, g_w.s.every))
            g_w.s.every.clear();

        g_w.quest = g_quest;
        g_w.edit = g_active;

        for(int i = 0; i < 8; ++i)
        {
            Pad p;
            p.key = pad_key(i, &p.name);
            bool there = p.key.empty();

            for(size_t j = 0; j < g_w.pads.size(); ++j)
                there = there || g_w.pads[j].key == p.key;      // (the pad used last is listed twice; two of a kind are one here)

            if(!there)
                g_w.pads.push_back(p);
        }
    }

    const int id = zcui::add_layer(layer, NULL, 600);
    zcui::begin_session();

    for(;;)
    {
        zcui::wait_frame(100);
        bool ok, done;
        int ask, kind;
        {
            zcui::Lock lock;
            ok = g_w.ok;
            done = ok || g_w.cancel;
            ask = g_w.ask;
            kind = g_w.ask_kind;
            g_w.waiting = ask >= 0 && !done;
        }

        if(done || close_button_quit || !zcui::available())
        {
            if(ok)
            {
                zcui::Lock lock;
                g_s = g_w.s;
                g_active = wanted();
                apply(g_s.sets[g_active]);
            }

            break;
        }

        if(ask >= 0)
        {
            // (the menu this was opened from holds a session of its own, which the prompt ends, too)
            zcui::end_session();
            zcui_dialog_prompt_begin(kind == 3 ? "Press a button" : "Press a key", kind == 3 ? "ESC, or hold a button 2 s, to cancel" : "ESC to cancel", "");
            clear_keybuf();

            while(gui_mouse_b())
                rest(1);

            int v = kind == 3 ? next_press_btn() : next_press_key();
            clear_keybuf();

            // Esc cancels; the function keys are the player's own, except for cheats
            if(kind != 3 && (v <= 0 || v >= KEY_MAX || v == KEY_ESC || (kind == 1 && ((v > 46 && v < 60) || v >= 123))))
                v = -1;

            {
                zcui::Lock lock;

                if(v >= 0)
                    g_w.s.sets[g_w.edit][ask] = v;

                g_w.ask = -1;
                g_w.waiting = false;
                g_w.focus = true;
            }

            zcui_dialog_prompt_end();
            zcui::begin_session();
        }
    }

    zcui::end_session();
    zcui::remove_layer(id);
    zcui::Lock lock;
    g_w.open = false;
}
