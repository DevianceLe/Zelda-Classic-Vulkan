// The editor's help, as upstream has it since 3.0.0-prerelease.205: general topics on a few pages and a
// list of terms that can be searched. Shown by the 3.0 interfaces; 2.53's help text stays beside it as
// "Old Help".
//
// Written for the port (topics from upstream ZQuest Classic's editor_help.cpp, GPL; the texts are the
// port's own and describe this editor).

#include "precompiled.h" //always first

#include <allegro.h>

#include <algorithm>
#include <ctype.h>
#include <string>
#include <vector>

#include <SDL3/SDL_misc.h>

#include "zdefs.h"
#include "zsys.h"
#include "zq_misc.h"
#include "zquest.h"
#include "zcport/ui.h"
#include "zq_editor_help.h"
#include "zq_imgui_fit.h"
#include "zq_trigger_text.h"
#include "zq_ui_profile.h"

#include <imgui.h>

void restore_mouse();

namespace
{

#ifdef __APPLE__
#define CTRL_KEY "Cmd"
#else
#define CTRL_KEY "Ctrl"
#endif

struct Term
{
    const char *names;          // the first one is what it's sorted by
    const char *text;           // %1..%3: the names of level items (see fill_in)
};

const Term terms[] =
{
    { "Active Subscreen", "The subscreen that Start opens. The game waits while it is open. It usually shows everything the player "
        "carries and lets them pick what the buttons use. See 'Subscreen'." },
    { "Auto Combo, Combo (Auto)", "A brush that picks the right combo by what is around it: mountains with their edges, water, pits or "
        "tall grass with their borders, fences and more. Each type wants its combos in a certain order.\n"
        "Set up in Quest > Graphics > Auto Combos, painted with in the drawing mode 'Auto Combo'." },
    { "Bottle", "An item that holds something, such as a potion. What a bottle can hold is set in Quest > Misc Data > Bottle Types; what "
        "a 'Bottle Shop' room sells, in Bottle Shop Types." },
    { "Cheat", "A quest has up to 4 levels of cheats, each with its own code. A higher level allows more: refilling life, walking "
        "through walls, being given items and so on. The codes are set in Quest > Options, 'Cheats'." },
    { "Combo", "What a screen is made of: a tile with its animation, which of its four corners are solid, a type that decides what it "
        "does, flags, and triggers. A screen has 16x11 of them on every layer.\n"
        "Pick them from the columns at the right of the main window, edit them in Quest > Graphics > Combos." },
    { "Combo Alias, Alias", "A group of combos, on several layers if you like, that is placed with one click: a tree with its trunk on "
        "layer 0 and its leaves on layer 4, for example.\n"
        "Set up in Quest > Graphics > Combo Aliases, placed in the drawing mode 'Combo Alias'." },
    { "Combo Flag, Placed Flag, Inherent Flag", "A mark that gives one place of the screen an effect: it can be pushed, burned, bombed, "
        "it changes with the screen's secrets, and so on. A 'placed' flag belongs to the place (Tools > Combo Flags, or the waving flag "
        "among the squares), an 'inherent' one to the combo itself (in the combo editor), wherever it stands." },
    { "Combo Pool, Pool", "A group of combos of which one is picked at random for every place you paint, some more often than others "
        "if you set it so. Good for grass, cracks and moss.\n"
        "Set up in Quest > Graphics > Combo Pools, painted with in the drawing mode 'Pool'." },
    { "Combo Trigger", "A combo's 'when this happens, do that': when a weapon hits it, the player steps on it or the last enemy falls, it "
        "can change, show a string, warp, give an item, set a state, play a sound and much more. A combo may have several.\n"
        "Set up on the combo editor's Triggers tab; a screen can have triggers of its own in Screen > Combo Triggers." },
    { "CSet", "16 colors of the palette's 256. A tile with 16 colors can be shown in any CSet, which gives the same picture other colors. "
        "Tiles with 256 colors use the whole palette and have no CSet. Some CSets change during the game: see 'Palette (Level)' and "
        "'Palette (Sprite)'." },
    { "DMap, Dungeon Map", "An area of the game: an overworld, a cave, one floor of a dungeon. It shows a 16x8 or 8x8 part of one map and "
        "sets the area's level, colors, music, subscreens and more. Several DMaps may show the same map. Edited in Quest > DMaps." },
    { "Door Combo Set", "The combos that a screen's doors are made of: walls, open, locked, bombable and shutter doors for each side. "
        "Set up in Quest > Graphics > Door Combo Sets, used by Screen > Doors on screens in the old dungeons' style." },
    { "Enemy, Enemies, NPC", "What the player fights, bosses too. Each kind is set up in Quest > Enemies; Screen > Enemies puts up to 10 "
        "on a screen. Combo triggers and scripts can add more during the game." },
    { "Enhanced Music", "Music from a file beside the quest (.ogg, .mp3, .it, .nsf and others). It is NOT saved in the quest: give the "
        "files to the players together with it. They are looked for beside the player program and beside the quest, and in each of the "
        "two places in the folders 'music' and '(the quest's file name)_music'." },
    { "Freeform Combo, FFC", "A combo that can stand anywhere, not only on the 16x11 places. It can move, be larger than one combo and run "
        "a script. Edited in Screen > Freeform Combos or by right-clicking the map." },
    { "Global State", "256 states that combos and triggers can turn on and look at, wherever the player is. Unlike level states they can "
        "also run out after a time." },
    { "Guy", "Who stands in a room: the old man, a shopkeeper, a fairy. Works together with the screen's room type and string "
        "(Screen > Room Data)." },
    { "Header", "What the quest says about itself: title, author, its version and the oldest version whose saved games still work, and a "
        "password for editing (which only stops the curious). See Quest > Options, 'Header'." },
    { "Hotkey", "A key for something in the editor. Etc > List Hotkeys shows them all, Etc > Hotkeys changes them." },
    { "Init Data", "What a new saved game starts with: items, life, counters, and values such as gravity. Quest > Init Data." },
    { "Item", "Something to collect: equipment to keep, or life, money and ammunition that do their work at once. One item can lie on a "
        "screen (Screen > Item); room types, chests, triggers, strings and enemies give others. Edited in Quest > Items." },
    { "Item Drop Set", "Which items an enemy or a bush may leave behind, and how likely each is. Quest > Misc Data > Item Drop Sets." },
    { "Layer", "Screens on top of each other: a screen can show up to six others over itself, for example for treetops that hide the "
        "player. Set in Screen > Layers. The buttons under the map pick the layer you edit, their check boxes hide it in the editor." },
    { "Level", "A number that DMaps have. All DMaps with the same number share their keys, level items and level states, so a dungeon's "
        "floors get the same one." },
    { "Level Item", "What a level can have or not: %1, %2, %3 and others. Most are turned on by collecting an item; '%4' is "
        "by defeating the enemies of a screen marked as the boss's. Free ones can be named in Quest > ZInfo." },
    { "Level State", "32 switches that every level has. Combo types and triggers turn them and look at them, so that one screen can "
        "change another." },
    { "Map", "16x8 screens, and 8 more for special uses. The one you see is named beside the small map at the lower left; "
        "Quest > Options, 'Map Count', sets how many there are." },
    { "Map Subscreen", "The subscreen that the Map button opens. Without one the button shows the player's own map or nothing. "
        "See 'Subscreen'." },
    { "MIDI", "Simple music that is saved in the quest. Loaded in Quest > Audio > MIDIs." },
    { "Music", "An entry of Quest > Audio > Music: a file of enhanced music with its settings, and a MIDI that is played when the file "
        "isn't there. Only one is heard at a time." },
    { "Overlay Subscreen", "A subscreen shown over the whole screen while the game goes on. See 'Subscreen'." },
    { "Palette (Main), Main Palette", "The quest's 256 colors, in 16 CSets of 16. Parts of it are replaced during the game by the level's "
        "and by sprites' colors. Quest > Graphics > Palettes > Main." },
    { "Palette (Level), Level Palette", "The colors of an area: by default they replace CSets 2, 3, 4 and 9 (quest rules add others) while "
        "the player is on a DMap that asks for them. Quest > Graphics > Palettes > Levels." },
    { "Palette (Sprite), Sprite Palette", "Colors for one purpose: CSet 6 for the player's ring, CSet 14 for a boss. "
        "Quest > Graphics > Palettes > Sprites." },
    { "Passive Subscreen", "The strip at the top of the screen with life, counters and what the buttons use. See 'Subscreen'." },
    { "Quest Rule, QR", "A switch for how the game works. Quest > Options, 'Rules', lists them by subject and can search "
        "their names and explanations. Those named 'Compat' bring back old mistakes that old quests rely on: leave them off in a new quest." },
    { "Region", "Several screens, side by side, that the player walks through without the screen changing; the picture follows them. "
        "Without regions every screen is one of its own. Set for each map in Quest > Map Settings." },
    { "Room Type", "What the guy of a screen does: talk, give or sell something, gamble, take money, and so on. Screen > Room Data." },
    { "Screen", "One picture's worth of a map: 16x11 combos, 256x176 dots. Screens from 0x80 on are special: 0x80 is the inside of caves "
        "and item cellars, 0x81 that of passageways and rooms with three stairs. Don't use those as places of the game." },
    { "Script", "Code in the language ZScript, for whatever the editor has no setting for. Compiled in the ZScript menu, then given to a "
        "slot and picked where it is to run (items, enemies, freeform combos, DMaps, screens ...)." },
    { "Secrets, Screen Secrets", "Changes that a screen makes at once when something sets them off: every combo with a secret's flag turns "
        "into the combo set in Screen > Secret Combos." },
    { "SFX, Sound Effect", "A short sound (.wav, or .ogg, which is much smaller). Several can be heard at once, but each only once: "
        "starting it again begins anew. Quest > Audio > SFX Data." },
    { "Sprite Data", "The picture and animation of weapons and other small things. Quest > Graphics > Sprites > Sprite Data." },
    { "String, Message String", "Text for the player, with its background, font, size, margins and portrait. Said by guys, read from signs, "
        "shown by triggers. Quest > Strings." },
    { "String Control Code, SCC", "A code inside a string that does something: changes the color, waits, asks a question, goes to another "
        "string, gives an item. Etc > Help > Strings Help lists them all." },
    { "Subscreen", "The parts of the picture around the game: the passive one at the top, the active one that Start opens, the map one, and "
        "the overlay over everything. Quest > Misc Data > Subscreens; each DMap says which it uses." },
    { "Tile", "A picture of 16x16 dots with 16 colors (its CSet decides which) or with 256. Combos, items, enemies and everything else "
        "you see are made of them. Quest > Graphics > Tiles." },
    { "Warp", "A way to another place. Tile warps start on a combo, side warps at the edge of the screen; four of each, 'A' to 'D'. "
        "Screen > Tile Warp and Side Warp. The blue squares A to D say where the player arrives." },
    { "Weapon, LWeapon, EWeapon", "What hits: an LWeapon is the player's and hurts enemies (bombs and fire hurt the player too), an "
        "EWeapon is an enemy's and hurts the player. Combos of the type 'Shooter' can fire both." },
    { "ZInfo", "Your own names and explanations for item types, weapons, level items, counters and so on. They are shown in the editor's "
        "lists and don't change the game. Quest > ZInfo." }
};

struct Topic
{
    const char *title, *text;
};

const Topic main_view[] =
{
    { "What is where", "The large picture is the screen you edit. At its right are the combos to paint with, below it are tools.\n"
        "The button '< Expand' / '> Compact' at the top changes between two layouts, '+' and '-' beside it show fewer or more screens at "
        "once, and '<|>' / '>|<' above the combos changes between more columns and larger combos.\n"
        "In the compact layout 'SWP' at the lower left shows the squares and the enemies larger, one group at a time; the arrows or the "
        "mouse wheel go to the next." },
    { "Painting", "Click a combo in the columns, then click or drag on the screen.\n"
        "Shift paints only the CSet. " CTRL_KEY " fills an area; how it spreads is set in the right-click menu. Alt picks up the combo "
        "under the mouse, with Shift its CSet too, with " CTRL_KEY " the columns also go to it.\n"
        "Right-click the screen for more: replacing combos, freeform combos, tile warps and others." },
    { "Drawing modes", "The button at the top right names the drawing mode: 'Normal' paints single combos, 'Combo Alias' places groups, "
        "'Pool' picks at random, 'Auto Combo' chooses by what is around. A click goes to the next one, a right click lists "
        "them; the columns show what the mode paints with." },
    { "Layers", "The buttons 0 to 6 under the screen pick the layer you edit; those of layers that the screen hasn't got are off "
        "(add them in Screen > Layers). A check box taken off hides the layer in the editor, not in the game." },
    { "The small map and the bookmarks", "At the lower left are the screens of this map. Click one to go there; a right click makes the "
        "small map large, and another one, a click beside it or Escape makes it small again. The mouse wheel over it changes the map.\n"
        "The buttons with pairs such as '1:00' are bookmarks: each remembers a map and a screen. Click one to go there; a right click "
        "sets it back to '1:00'." },
    { "Squares", "The pictures at the bottom place something on the screen: click one, then the screen.\n"
        "The gem is the screen's item, the stairs are where the stairs secret appears, the green square is where the player arrives (only "
        "in quests that use it), the flag places combo flags (Shift+click takes them away, " CTRL_KEY "+click fills, the wheel changes the "
        "flag), and the blue squares A to D are where warps arrive. The last field shows the screen's enemies; click it to change them." },
    { "Favorites", "Below the combo columns are favorite combos: keep combos, aliases, pools and auto combos there that you often need. "
        "Beside them are favorite commands: an empty button asks which command it shall run. The '?' of each explains its keys." }
};

const Topic pickers[] =
{
    { "Tile and combo boxes", "Many windows have a box with a tile or a combo in it. Click it and the pages open where the one in the box "
        "is.\n"
        CTRL_KEY "+click opens them where you last picked something instead, also in another window. That saves time when several boxes "
        "in a row get tiles that lie together.\n"
        "Alt+click on a combo box takes the combo that you are painting with, without opening the pages; Shift+Alt+click takes only its "
        "CSet." },
    { "On the pages", "The '?' at the top of the tile and combo pages lists their keys. The arrow keys, Page Up and Page Down move, '+' and "
        "'-' change the CSet, 'P' goes to a page by its number, and H, V and R turn a tile." },
    { "Lists", "In the long lists of 3.0's windows, type a part of the name: only what matches stays. In older drop-down lists typing goes "
        "to the next entry that has what you type." }
};

enum { PAGE_HOME, PAGE_MAIN, PAGE_PICKERS, PAGE_TERMS, PAGE_COUNT };
const char *const page_names[PAGE_COUNT] = { "Welcome", "Main window", "Boxes and lists", "Terms" };

struct Shown
{
    std::string names, text, low_names, low_text;
};

struct Help
{
    bool open, close, focus, focus_find;
    int page;
    bool texts;                             // search the explanations too
    char find[64];
    std::vector<Shown> terms;

    Help() : open(false), close(false), focus(false), focus_find(false), page(PAGE_HOME), texts(false) { find[0] = 0; }
};

Help g_h;

std::string lower(std::string s)
{
    for(size_t i = 0; i < s.size(); ++i)
        s[i] = (char)tolower((unsigned char)s[i]);

    return s;
}

// The names that the quest has given its level items (ZInfo).
std::string fill_in(std::string s)
{
    static const int item[4] = { 1, 2, 4, 3 };       // map, compass, boss key, boss (bits of the level's items)

    for(int i = 0; i < 4; ++i)
    {
        const char what[3] = { '%', (char)('1' + i), 0 };
        const size_t at = s.find(what);

        if(at != std::string::npos)
            s.replace(at, 2, zq_trigger_level_item(item[i]));
    }

    return s;
}

void heading(const char *text)
{
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.45f, 0.8f, 1.0f, 1.0f), "%s", text);
}

void topics(const Topic *t, size_t n)
{
    for(size_t i = 0; i < n; ++i)
    {
        heading(t[i].title);
        ImGui::TextWrapped("%s", t[i].text);
    }
}

void link(const char *label, const char *address)
{
    if(ImGui::Button(label))
        SDL_OpenURL(address);

    ImGui::SetItemTooltip("Opens %s in your browser.", address);
}

void home_page()
{
    heading("Welcome to ZQuest!");
    ImGui::TextWrapped("The pages at the left explain what the main window has and how the boxes for tiles and combos work. 'Terms' "
                       "says what the words mean that the editor uses, and can be searched.");
    ImGui::Spacing();
    ImGui::TextWrapped("Many windows have a '?' that explains the field, the page or the window beside it. Etc > List Hotkeys shows the "
                       "keys, Etc > Help > Strings Help the codes for strings. 2.53's long help text is still there as Old Help.");
    heading("On the web");
    ImGui::TextWrapped("ZQuest Classic's tutorials go deeper, from the first screen to scripts. They are written for its own editor; "
                       "most of it is the same here.");
    ImGui::Spacing();
    link("Tutorials", "https://docs.zquestclassic.com/tutorials/");
    ImGui::SameLine();
    link("ZQuest Classic", "https://zquestclassic.com");
    ImGui::SameLine();
    link("ZC Vulkan", "https://github.com/DevianceLe/Zelda-Classic-Vulkan");
}

void terms_page(Help &h, float sc)
{
    if(h.focus_find)
    {
        ImGui::SetKeyboardFocusHere();
        h.focus_find = false;
    }

    ImGui::SetNextItemWidth(220 * sc);
    ImGui::InputTextWithHint("##find", "Search", h.find, sizeof(h.find));
    ImGui::SameLine();
    ImGui::Checkbox("In the explanations too", &h.texts);
    const std::string want = lower(h.find);
    int shown = 0;

    if(ImGui::BeginChild("##terms"))
    {
        for(size_t i = 0; i < h.terms.size(); ++i)
        {
            const Shown &t = h.terms[i];

            if(!want.empty() && t.low_names.find(want) == std::string::npos && (!h.texts || t.low_text.find(want) == std::string::npos))
                continue;

            ++shown;
            heading(t.names.c_str());
            ImGui::Indent(14 * sc);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(t.text.c_str());
            ImGui::PopTextWrapPos();
            ImGui::Unindent(14 * sc);
        }

        if(!shown)
            ImGui::TextDisabled("Nothing found.");
    }

    ImGui::EndChild();
}

void help_layer(void *)
{
    Help &h = g_h;

    if(!h.open)
        return;

    const float sc = zcui::scale(), w = 660 * sc, ht = 470 * sc;
    zq_fit_next_window(w, ht);

    if(h.focus)
    {
        ImGui::SetNextWindowFocus();
        h.focus = false;
    }

    bool open = true;

    if(ImGui::Begin("Editor Help###zqeditorhelp", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        zq_keep_window_inside(w, ht);
        const float below = ImGui::GetFrameHeightWithSpacing();

        if(ImGui::BeginChild("##pages", ImVec2(125 * sc, -below), ImGuiChildFlags_Borders))
        {
            for(int i = 0; i < PAGE_COUNT; ++i)
                if(ImGui::Selectable(page_names[i], h.page == i))
                {
                    h.page = i;
                    h.focus_find = i == PAGE_TERMS;
                }
        }

        ImGui::EndChild();
        ImGui::SameLine();

        // (each page keeps its own place)
        ImGui::PushID(h.page);

        if(ImGui::BeginChild("##text", ImVec2(0, -below), ImGuiChildFlags_Borders))
        {
            switch(h.page)
            {
            case PAGE_MAIN:
                topics(main_view, sizeof(main_view) / sizeof(*main_view));
                break;

            case PAGE_PICKERS:
                topics(pickers, sizeof(pickers) / sizeof(*pickers));
                break;

            case PAGE_TERMS:
                terms_page(h, sc);
                break;

            default:
                home_page();
            }
        }

        ImGui::EndChild();
        ImGui::PopID();

        if(ImGui::Button("Close", ImVec2(90 * sc, 0)))
            h.close = true;

        if(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            h.close = true;
    }

    ImGui::End();

    if(!open)
        h.close = true;
}

int editor_help()
{
    restore_mouse();
    zq_editor_help();
    return D_O_K;
}

void add_help_action()
{
    zq_ui_add_action("@editor_help", editor_help, 0);
}

zq_ui_registrar help_registrar(add_help_action);

} // namespace

void zq_editor_help()
{
    if(!zcui::available())
        return;

    {
        zcui::Lock lock;

        if(g_h.open)
            return;

        g_h.open = g_h.focus = true;
        g_h.close = false;
        g_h.focus_find = g_h.page == PAGE_TERMS;
        g_h.terms.clear();          // (the quest's names may have changed)

        for(size_t i = 0; i < sizeof(terms) / sizeof(*terms); ++i)
        {
            Shown t;
            t.names = terms[i].names;
            t.text = fill_in(terms[i].text);
            t.low_names = lower(t.names);
            t.low_text = lower(t.text);
            g_h.terms.push_back(t);
        }

        std::sort(g_h.terms.begin(), g_h.terms.end(), [](const Shown &a, const Shown &b) { return a.low_names < b.low_names; });
    }

    const int layer = zcui::add_layer(help_layer, NULL, 590);
    zcui::begin_session();
    bool done = false;

    while(!done && zcui::available())
    {
        zcui::wait_frame(100);
        zcui::Lock lock;
        done = g_h.close;
    }

    zcui::end_session();
    zcui::remove_layer(layer);
    zcui::Lock lock;
    g_h.open = false;
}
