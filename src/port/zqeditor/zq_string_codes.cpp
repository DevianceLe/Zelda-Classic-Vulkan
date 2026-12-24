// The control codes of message strings, and Etc > Help > Strings Help of 2.55's and 3.0's menus (their
// onZstringshelp). Upstream shows a text file there; this is a table of our own that can be searched and shows
// only what the open quest's version knows.

#include "precompiled.h" //always first

#include <allegro.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <string>

#include "zdefs.h"
#include "zquest.h"
#include "zcport/ui.h"
#include "zq_imgui_fit.h"
#include "zq_q255.h"
#include "zq_string_codes.h"
#include "zq_ui_profile.h"

#include <imgui.h>

extern int q255_header_version[3];
int q255_editor_command_args(int code, bool *runs_here);     // q255_basic.cpp

const char *const zq_string_code_groups[] =
{
    "The text", "Going to another string", "Counters and items", "The game world", "Menus", "Sound and music", "Pausing and ending"
};

const ZqStringCode zq_string_codes[] =
{
    { 1, 0x253, 0, "TextColor", { scaCSET, scaCOLOR }, "cset, color",
      "The text after it is drawn in this color of this CSet." },
    { 2, 0x253, 0, "Speed", { scaSPEED }, "speed",
      "Frames between two characters from here on; 0 shows the text at once." },
    { 155, 0x300, 0, "Delay", { scaFRAMES }, "frames",
      "The text waits this many frames. The buttons that hurry the text along shorten it." },
    { 156, 0x300, 0, "ForceDelay", { scaFRAMES }, "frames",
      "The text waits this many frames, whatever buttons are held." },
    { 135, 0x255, 0, "Font", { scaFONT }, "font",
      "The text after it uses this font." },
    { 26, 0x255, 0, "ShadowColor", { scaCSET, scaCOLOR }, "cset, color",
      "The color of the shadow of the text after it." },
    { 27, 0x255, 0, "ShadowType", { scaSHADOW }, "type",
      "The kind of shadow the text after it has." },
    { 25, 0x253, 0, "Newline", { 0 }, "",
      "Starts a new line. Made for strings that wrap at their box." },
    { 22, 0x255, 0, "Name", { 0 }, "",
      "Puts in the name of the player's save file." },
    { 151, 0x300, 0, "Counter", { scaCOUNTER }, "counter",
      "Puts in how much a counter holds." },
    { 152, 0x300, 0, "MaxCounter", { scaCOUNTER }, "counter",
      "Puts in how much a counter can hold." },
    { 28, 0x255, 0, "Tile", { scaTILE, scaCSET, scaPIXELS, scaPIXELS, scaFLIP }, "tile, cset, width, height, flip",
      "Draws a tile where the next character would go, and leaves that much room for it. Wider or higher than 16 pixels it is a block of tiles." },
    { 24, 0x300, 0, "Portrait", { scaTILE, scaCSET, scaX, scaY, scaTILES, scaTILES }, "tile, cset, x, y, tiles wide, tiles high",
      "Changes the string's portrait." },
    { 3, 0x253, 1, "GoIfScreenD", { scaREGISTER, scaVALUE, scaSTRING }, "register, value, string",
      "Goes to another string when this screen's Screen->D[register] is at least the value." },
    { 23, 0x255, 1, "GoIfAnyScreenD", { scaDMAP, scaSCREEN, scaREGISTER, scaVALUE, scaSTRING }, "dmap, screen, register, value, string",
      "The same for a screen of any DMap (the screen counted from the DMap's own first one)." },
    { 4, 0x253, 1, "GoIfRand", { scaNUMBER, scaSTRING }, "n, string",
      "Goes to another string one time in n." },
    { 5, 0x253, 1, "GoIfItem", { scaITEM, scaSTRING }, "item, string",
      "Goes to another string when Link has the item." },
    { 6, 0x253, 1, "GoIfCounter", { scaCOUNTER, scaNUMBER, scaSTRING }, "counter, amount, string",
      "Goes to another string when the counter holds at least the amount." },
    { 7, 0x253, 1, "GoIfCounter%", { scaCOUNTER, scaPERCENT, scaSTRING }, "counter, percent, string",
      "Goes to another string when the counter holds at least this part of what it can hold." },
    { 8, 0x253, 1, "GoIfMcGuffin", { scaLEVEL, scaSTRING }, "level, string",
      "Goes to another string when Link has the level's Triforce piece." },
    { 9, 0x253, 1, "GoIfMcGuffinCount", { scaNUMBER, scaSTRING }, "amount, string",
      "Goes to another string when Link has at least this many Triforce pieces." },
    { 145, 0x300, 1, "GoIfSecrets", { scaSTRING }, "string",
      "Goes to another string when this screen's secrets have been triggered." },
    { 139, 0x300, 1, "GoIfScreenState", { scaSCREENSTATE, scaONOFF, scaSTRING }, "state, on, string",
      "Goes to another string when this screen's state (a door open, an item taken...) is on (1) or off (0)." },
    { 140, 0x300, 1, "GoIfAnyScreenState", { scaMAP, scaSCREEN, scaSCREENSTATE, scaONOFF, scaSTRING }, "map, screen, state, on, string",
      "The same for a screen of any map." },
    { 141, 0x300, 1, "GoIfScreenExState", { scaEXSTATE, scaONOFF, scaSTRING }, "ExState, on, string",
      "Goes to another string when one of this screen's 32 ExStates is on (1) or off (0)." },
    { 142, 0x300, 1, "GoIfAnyScreenExState", { scaMAP, scaSCREEN, scaEXSTATE, scaONOFF, scaSTRING }, "map, screen, ExState, on, string",
      "The same for a screen of any map." },
    { 143, 0x300, 1, "GoIfLevelState", { scaLEVEL, scaLEVELSTATE, scaONOFF, scaSTRING }, "level, state, on, string",
      "Goes to another string when a level's switch state is on (1) or off (0). Level -1 is the one Link is in." },
    { 144, 0x300, 1, "GoIfLevelItem", { scaLEVEL, scaLEVELITEM, scaONOFF, scaSTRING }, "level, item, on, string",
      "Goes to another string when Link has (1) or lacks (0) a level's map, compass, boss key and so on. Level -1 is the one Link is in." },
    { 138, 0x300, 1, "GoIfGlobalState", { scaGLOBALSTATE, scaONOFF, scaSTRING }, "state, on, string",
      "Goes to another string when a global switch state is on (1) or off (0)." },
    { 157, 0x300, 1, "GoIfBottle", { scaNUMBER, scaBOTTLE, scaSTRING }, "amount, bottle type, string",
      "Goes to another string when at least this many of Link's bottles hold this." },
    { 10, 0x253, 2, "CounterAdd", { scaCOUNTER, scaNUMBER }, "counter, amount",
      "Adds to a counter." },
    { 11, 0x253, 2, "CounterSubtract", { scaCOUNTER, scaNUMBER }, "counter, amount",
      "Takes from a counter." },
    { 12, 0x253, 2, "CounterSet", { scaCOUNTER, scaNUMBER }, "counter, amount",
      "Sets a counter." },
    { 13, 0x253, 2, "CounterAdd%", { scaCOUNTER, scaPERCENT }, "counter, percent",
      "Adds a part of what the counter can hold." },
    { 14, 0x253, 2, "CounterSubtract%", { scaCOUNTER, scaPERCENT }, "counter, percent",
      "Takes away a part of what the counter can hold." },
    { 15, 0x253, 2, "CounterSet%", { scaCOUNTER, scaPERCENT }, "counter, percent",
      "Sets a counter to a part of what it can hold." },
    { 16, 0x253, 2, "GiveItem", { scaITEM }, "item",
      "Gives Link an item without holding it up. Its pickup script doesn't run; its counter changes do happen." },
    { 154, 0x300, 2, "CollectItem", { scaITEM }, "item",
      "Link picks up the item, and holds it up when the message closes." },
    { 17, 0x253, 2, "TakeItem", { scaITEM }, "item",
      "Takes an item from Link, and takes its counter changes back." },
    { 158, 0x300, 2, "ChangeBottle", { scaNUMBER, scaBOTTLE, scaBOTTLE }, "amount, old type, new type",
      "Changes what up to this many bottles hold from one thing to another." },
    { 18, 0x255, 3, "Warp", { scaDMAP, scaSCREEN, scaX, scaY, scaEFFECT, scaSFX }, "dmap, screen, x, y, effect, sound",
      "Warps Link there when the message ends. With a negative x, y is the arrival: 0 to 3 for return square A to D, 5 for a pit warp. Effect: 0 none, 1 zap, 2 wave, 4 mosaic, 5 opening wipe." },
    { 19, 0x255, 3, "SetScreenD", { scaDMAP, scaSCREEN, scaREGISTER, scaVALUE }, "dmap, screen, register, value",
      "Sets Screen->D[register] of a screen of any DMap." },
    { 161, 0x300, 3, "SetCurrentScreenD", { scaREGISTER, scaVALUE }, "register, value",
      "Sets Screen->D[register] of this screen." },
    { 132, 0x255, 3, "TriggerSecrets", { scaONOFF }, "permanent",
      "Triggers this screen's secrets, for good when the argument isn't 0." },
    { 133, 0x255, 3, "SetScreenState", { scaSCREENSTATE, scaONOFF }, "state, on",
      "Turns a state of this screen on (1) or off (0). std_constants.zh numbers them (ST_...)." },
    { 134, 0x255, 3, "SetAnyScreenState", { scaMAP, scaSCREEN, scaSCREENSTATE, scaONOFF }, "map, screen, state, on",
      "The same for a screen of any map." },
    { 146, 0x300, 3, "SetScreenExState", { scaEXSTATE, scaONOFF }, "ExState, on",
      "Turns one of this screen's 32 ExStates on (1) or off (0)." },
    { 147, 0x300, 3, "SetAnyScreenExState", { scaMAP, scaSCREEN, scaEXSTATE, scaONOFF }, "map, screen, ExState, on",
      "The same for a screen of any map." },
    { 148, 0x300, 3, "SetGlobalState", { scaGLOBALSTATE, scaTIMER }, "state, value",
      "Turns a global switch state on (-1) or off (0), or on for that many frames." },
    { 149, 0x300, 3, "SetLevelState", { scaLEVEL, scaLEVELSTATE, scaONOFF }, "level, state, on",
      "Turns a level's switch state on (1) or off (0). Level -1 is the one Link is in." },
    { 150, 0x300, 3, "SetLevelItem", { scaLEVEL, scaLEVELITEM, scaONOFF }, "level, item, on",
      "Gives (1) or takes (0) a level's map, compass, boss key and so on. Level -1 is the one Link is in." },
    { 137, 0x300, 3, "TriggerComboCopycat", { scaCOPYCAT }, "copycat id",
      "Triggers the combos whose triggers have this Copycat ID." },
    { 136, 0x255, 3, "RunFrozenGenericScript", { scaSCRIPT, scaONOFF }, "script, redraw",
      "Runs a generic script while the game stands still; with 1 the screen is drawn again first. In 3.0 up to eight more arguments go to the script's InitD." },
    { 153, 0x300, 3, "KillHero", { scaONOFF }, "past revival",
      "Link dies; with 1 not even a fairy brings him back." },
    { 128, 0x255, 4, "SetupMenu", { scaTILE, scaCSET, scaPIXELS, scaPIXELS, scaFLIP }, "tile, cset, width, height, flip",
      "The cursor of the menu that follows." },
    { 129, 0x255, 4, "MenuChoice", { scaPOSITION, scaPOSITION, scaPOSITION, scaPOSITION, scaPOSITION }, "position, up, down, left, right",
      "A place the menu cursor can be, here in the text, and where each direction moves it. Its own number turns a direction off." },
    { 130, 0x255, 4, "RunMenu", { 0 }, "",
      "The player picks one of the places set up before it. With none, place 0 counts as picked." },
    { 131, 0x255, 4, "GoIfMenuChoice", { scaPOSITION, scaSTRING }, "position, string",
      "Goes to another string when this place was picked." },
    { 20, 0x253, 5, "SFX", { scaSFX }, "sound",
      "Plays a sound effect." },
    { 21, 0x253, 5, "MIDI", { scaMIDI }, "midi",
      "Plays one of the quest's MIDIs (not a built-in one)." },
    { 159, 0x300, 5, "Music", { scaMUSIC }, "music",
      "Plays one of the quest's music entries; 0 stops the music, -1 plays the screen's or DMap's own." },
    { 160, 0x300, 5, "MusicRefresh", { scaREFRESH }, "when",
      "When the game goes back to the place's own music: at the next screen, DMap, level or region, or never." },
    { 30, 0x255, 6, "WaitAdvance", { 0 }, "",
      "The message waits until A is pressed, as it does at its end." },
    { 29, 0x255, 6, "EndString", { 0 }, "",
      "The message ends here, without waiting for A. A next string starts at once." },
};

const int zq_string_code_count = sizeof(zq_string_codes) / sizeof(zq_string_codes[0]);

int zq_string_code_args(const ZqStringCode &c)
{
    int n = 0;

    while(n < ZQ_CODE_ARGS && c.arg[n])
        ++n;

    return n;
}

namespace
{

enum { GROUPS = sizeof(zq_string_code_groups) / sizeof(zq_string_code_groups[0]) };

struct HelpWindow
{
    bool open, close, focus;
    int gen;                // the open quest's: 0x253, 0x255 or 0x300
    char find[64];

    HelpWindow() : open(false), close(false), focus(false), gen(0x253) { find[0] = 0; }
};

HelpWindow g_sh;

bool holds(const char *text, const char *what)
{
    for(; *text; ++text)
    {
        size_t k = 0;

        while(what[k] && text[k] && tolower((unsigned char)text[k]) == tolower((unsigned char)what[k]))
            ++k;

        if(!what[k])
            return true;
    }

    return !*what;
}

// "\\6\\counter\\amount\\string"
std::string how_written(const ZqStringCode &c)
{
    std::string s = "\\" + std::to_string((int)c.code);

    if(*c.args)
        s += '\\';

    for(const char *a = c.args; *a; ++a)
    {
        if(*a == ',' && a[1] == ' ')
        {
            s += '\\';
            ++a;
        }
        else
            s += *a;
    }

    return s;
}

void help_layer(void *)
{
    HelpWindow &e = g_sh;

    if(!e.open)
        return;

    const float sc = zcui::scale();
    zq_fit_next_window(760 * sc, 560 * sc);

    if(e.focus)
    {
        ImGui::SetNextWindowFocus();
        e.focus = false;
    }

    bool open = true;

    if(ImGui::Begin("Strings Help###zqstringshelp", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        zq_keep_window_inside(760 * sc, 560 * sc);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted("Codes in a message's text change how it looks, branch it, or do something in the game. A code is a "
                               "backslash and its number, and each argument follows after another backslash: \\6\\1\\50\\12 goes to "
                               "string 12 when counter 1 holds at least 50. \\32 to \\126 are single characters by their ASCII "
                               "number; \\92 is a backslash.");

        if(e.gen >= 0x255)
            ImGui::TextDisabled("2.55 and 3.0 also write a code with its name in place of its number, and a space after the last "
                                "backslash: \\GoIfCounter\\1\\50\\12\\ . So it is in String Data's text and in exported strings (.tsv).");

        ImGui::PopTextWrapPos();

        if(ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();

        ImGui::SetNextItemWidth(260 * sc);
        ImGui::InputTextWithHint("##find", "Search", e.find, sizeof(e.find));
        ImGui::SameLine();

        if(ImGui::Button("Clear"))
            e.find[0] = 0;

        const float bottom = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;

        if(ImGui::BeginChild("codes", ImVec2(0, -bottom), ImGuiChildFlags_Borders))
        {
            int shown = 0;

            for(int g = 0; g < GROUPS; ++g)
            {
                bool head = false;

                for(int i = 0; i < zq_string_code_count; ++i)
                {
                    const ZqStringCode &c = zq_string_codes[i];

                    if(c.group != g || c.since > e.gen)
                        continue;

                    const std::string code = how_written(c);

                    if(!holds(c.name, e.find) && !holds(c.what, e.find) && !holds(code.c_str(), e.find))
                        continue;

                    if(!head)
                    {
                        ImGui::SeparatorText(zq_string_code_groups[g]);
                        head = true;
                    }

                    ++shown;
                    ImGui::TextColored(ImVec4(0.45f, 0.8f, 1.0f, 1.0f), "%s", code.c_str());

                    if(e.gen >= 0x255)
                    {
                        ImGui::SameLine();
                        ImGui::TextDisabled("%s", c.name);
                    }

                    ImGui::Indent(18 * sc);
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextUnformatted(c.what);
                    ImGui::PopTextWrapPos();
                    ImGui::Unindent(18 * sc);
                }
            }

            if(!shown)
                ImGui::TextDisabled("Nothing found.");
        }

        ImGui::EndChild();

        if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
            e.close = true;

        if(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            e.close = true;
    }

    ImGui::End();

    if(!open)
        e.close = true;
}

int strings_help()
{
    restore_mouse();
    zq_strings_help();
    return D_O_K;
}

void add_help_actions()
{
    zq_ui_add_action("@strings_help", strings_help, 0);
}

zq_ui_registrar help_registrar(add_help_actions);

} // namespace

void zq_strings_help()
{
    if(!zcui::available())
        return;

    {
        zcui::Lock lock;

        if(g_sh.open)
            return;

        g_sh = HelpWindow();
        g_sh.open = g_sh.focus = true;
        g_sh.gen = !zq255_quest_is_newer() ? 0x253 : q255_header_version[0] >= 3 ? 0x300 : 0x255;
    }

    const int layer = zcui::add_layer(help_layer, NULL, 590);
    zcui::begin_session();
    bool done = false;

    while(!done && zcui::available())
    {
        zcui::wait_frame(100);
        zcui::Lock lock;
        done = g_sh.close;
    }

    zcui::end_session();
    zcui::remove_layer(layer);
    zcui::Lock lock;
    g_sh.open = false;
}

// Every code the reader knows is in the table once, with as many arguments. How many differ.
int zq_string_codes_test(FILE *out)
{
    int bad = 0;

    for(int code = 1; code < 256; ++code)
    {
        const int args = code >= 32 && code <= 126 ? -1 : q255_editor_command_args(code, NULL);
        int rows = 0, row_args = -1;

        for(int i = 0; i < zq_string_code_count; ++i)
            if(zq_string_codes[i].code == code)
            {
                ++rows;
                row_args = zq_string_code_args(zq_string_codes[i]);
            }

        if(rows != (args >= 0 ? 1 : 0) || row_args != args)
        {
            fprintf(out, "string code %d: %d rows with %d arguments, the reader has %d\n", code, rows, row_args, args);
            ++bad;
        }
    }

    fprintf(out, "string codes: %d in the table, %d wrong\n", zq_string_code_count, bad);
    return bad;
}
