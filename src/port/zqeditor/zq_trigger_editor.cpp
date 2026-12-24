// The Triggers tab of the combo editor for 2.55 and 3.0 quests (Dear ImGui): the combo's triggers, and all
// that one of them holds, in the groups of 3.0's trigger editor (its combo_trigger_editor.cpp).
//
// What the quest's combo format has no room for is greyed out: 'nv' below is the version of the format in
// groups (33 and newer) a field came with, 'fv' that of the flat one before it (0: never).
//
// Written for the port (no jwin or Allegro code).

#include "precompiled.h" //always first

#include <allegro.h>

#include <ctype.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_misc.h"
#include "zcport/ui.h"
#include "q30_audio.h"
#include "q30_triggers.h"
#include "zq_combo_names.h"
#include "zq_item_names.h"
#include "zq_q255.h"
#include "zq_q255_store.h"
#include "zq_trigger_editor.h"
#include "zq_trigger_text.h"

#include <imgui.h>

bool zq255_has_music_objects();             // zq_music_editor.cpp
std::string zq_music_label(int n);

namespace
{

const int MOST_TRIGGERS = 255;

enum { PICK_NONE, PICK_PROMPT, PICK_FAIL_PROMPT, PICK_ICE };

struct Tab
{
    int combo, v, sel, pick, ice_cs;
    bool is30;
    char filter[64], find[64];
    double looked;                      // when the warnings were last worked out
    std::vector<std::vector<std::string> > warnings;    // each trigger's
    std::string note;                   // what went wrong with the clipboard
    std::vector<int> found;             // the open list's entries that match 'find'

    Tab() : combo(0), v(0), sel(0), pick(PICK_NONE), ice_cs(0), is30(false), looked(-1)
    {
        filter[0] = find[0] = 0;
    }
};

Tab g_t;

// ---- what the format holds ----------------------------------------------------------------------

bool flat() { return g_t.v <= 32; }

bool has(int nv, int fv)
{
    return flat() ? fv && g_t.v >= fv : g_t.v >= nv;
}

// Trigger flags: 32 to a word at first, any number of them since.
int flag_room()
{
    return flat() || g_t.v < 36 ? 96 : g_t.v < 57 ? 192 : 1000;
}

struct Off
{
    bool off;
    explicit Off(bool on) : off(on)
    {
        if(off)
            ImGui::BeginDisabled();
    }
    ~Off()
    {
        if(off)
            ImGui::EndDisabled();
    }
};

void tip(const std::string &text, const std::string &why_off = std::string())
{
    if((text.empty() && why_off.empty()) || !ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayShort))
        return;

    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
    ImGui::TextUnformatted((text.empty() || why_off.empty() ? text + why_off : text + "\n\n" + why_off).c_str());
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
}

std::string no_room(int nv, int fv)
{
    if(has(nv, fv))
        return "";

    char b[160];
    snprintf(b, sizeof(b), "This quest's combo format (version %d) has no room for it; version %d is the first that has.", g_t.v, flat() && fv ? fv : nv);
    return b;
}

// ---- the kinds of field -------------------------------------------------------------------------

float num_w() { return 90.0f * zcui::scale(); }
float list_w() { return 230.0f * zcui::scale(); }

// Fields side by side, as many as fit when each is 'w' wide.
struct Cells
{
    bool on;
    Cells(const char *id, float w, int most)
    {
        const int n = (std::max)(1, (std::min)(most, (int)(ImGui::GetContentRegionAvail().x / (w * zcui::scale()))));
        on = ImGui::BeginTable(id, n, ImGuiTableFlags_SizingStretchSame);
    }
    ~Cells()
    {
        if(on)
            ImGui::EndTable();
    }
};

void group(const char *title)
{
    ImGui::Spacing();
    ImGui::SeparatorText(title);
}

template<typename T>
void number(const char *label, T &v, int lo, int hi, int nv, int fv, const char *help, bool hex = false)
{
    ImGui::TableNextColumn();
    ImGui::PushID(&v);
    {
        Off off(!has(nv, fv));
        int n = (int)v;
        ImGui::SetNextItemWidth(num_w());

        if(ImGui::InputScalar(label, ImGuiDataType_S32, &n, NULL, NULL, hex ? "%X" : "%d", hex ? ImGuiInputTextFlags_CharsHexadecimal : 0))
            v = (T)(n < lo ? lo : n > hi ? hi : n);
    }
    tip(help, no_room(nv, fv));
    ImGui::PopID();
}

// A script number (10000 = 1).
void decimal(const char *label, long &v, int nv, int fv, const char *help)
{
    ImGui::TableNextColumn();
    ImGui::PushID(&v);
    {
        Off off(!has(nv, fv));
        double d = v / 10000.0;
        ImGui::SetNextItemWidth(num_w());

        if(ImGui::InputDouble(label, &d, 0, 0, "%.4f"))
        {
            d = floor(d * 10000.0 + 0.5);
            v = (int)(d > 2147483647.0 ? 2147483647.0 : d < -2147483648.0 ? -2147483648.0 : d);
        }
    }
    tip(help, no_room(nv, fv));
    ImGui::PopID();
}

typedef std::string (*NameOf)(int);

std::string lower(std::string s)
{
    for(size_t i = 0; i < s.size(); ++i)
        s[i] = (char)tolower((unsigned char)s[i]);

    return s;
}

std::string listed(int n, NameOf name)
{
    char b[24];
    snprintf(b, sizeof(b), " (%d)", n);
    const std::string s = name(n);
    return (s.empty() ? std::string("?") : s) + b;
}

// One of a list by name, with a search field. Names that are "" aren't offered.
template<typename T>
void pick(const char *label, T &v, int lo, int hi, NameOf name, int nv, int fv, const char *help, int unit = 1)
{
    ImGui::TableNextColumn();
    ImGui::PushID(&v);
    {
        Off off(!has(nv, fv));
        const bool whole = (int)v % unit == 0;
        const int now = (int)v / unit;
        char odd[40];
        snprintf(odd, sizeof(odd), "%.4f", (double)(int)v / unit);
        ImGui::SetNextItemWidth((std::min)(list_w(), (std::max)(num_w(), ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(label).x - 8)));

        if(ImGui::BeginCombo(label, whole ? listed(now, name).c_str() : odd, ImGuiComboFlags_HeightLarge))
        {
            bool look = false;

            if(ImGui::IsWindowAppearing())
            {
                g_t.find[0] = 0;
                look = true;
                ImGui::SetKeyboardFocusHere();
            }

            ImGui::SetNextItemWidth(-FLT_MIN);
            look |= ImGui::InputTextWithHint("##find", "Search", g_t.find, sizeof(g_t.find));

            if(look)
            {
                const std::string what = lower(g_t.find);
                g_t.found.clear();

                for(int n = lo; n <= hi; ++n)
                {
                    const std::string s = name(n);

                    if(!s.empty() && (what.empty() || lower(listed(n, name)).find(what) != std::string::npos))
                        g_t.found.push_back(n);
                }
            }

            if(ImGui::BeginChild("rows", ImVec2(0, 14 * ImGui::GetTextLineHeightWithSpacing())))
            {
                ImGuiListClipper clip;
                clip.Begin((int)g_t.found.size());

                if(ImGui::IsWindowAppearing())
                    for(size_t i = 0; i < g_t.found.size(); ++i)
                        if(g_t.found[i] == now)
                            clip.IncludeItemByIndex((int)i);

                while(clip.Step())
                    for(int i = clip.DisplayStart; i < clip.DisplayEnd; ++i)
                    {
                        const int n = g_t.found[i];
                        ImGui::PushID(n);

                        if(ImGui::Selectable(listed(n, name).c_str(), whole && n == now))
                        {
                            v = (T)(n * unit);
                            ImGui::CloseCurrentPopup();
                        }

                        if(whole && n == now && ImGui::IsWindowAppearing())
                            ImGui::SetScrollHereY();

                        ImGui::PopID();
                    }
            }

            ImGui::EndChild();
            ImGui::EndCombo();
        }
    }
    tip(help, no_room(nv, fv));
    ImGui::PopID();
}

void put(Q30Bits &b, int bit, bool on)
{
    if(on)
        b.set(bit);
    else if((size_t)bit / 8 < b.v.size())
        b.v[bit / 8] &= (byte)~(1 << (bit % 8));
}

std::string number_name(int n)
{
    char b[16];
    snprintf(b, sizeof(b), "%d", n);
    return b;
}

// Any of n things, from a list of check boxes; the button says which are on.
bool several(const char *label, Q30Bits &b, int n, NameOf name, int cols, int nv, int fv, const char *help)
{
    ImGui::TableNextColumn();
    ImGui::PushID(label);
    bool changed = false;
    {
        Off off(!has(nv, fv));
        std::string s;

        for(size_t i = 0; i < b.v.size() * 8; ++i)
            if(b.get(i))
                s += (s.empty() ? "" : ", ") + ((int)i < n ? name((int)i) : number_name((int)i));

        const float w = (std::min)(list_w(), (std::max)(num_w(), ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(label).x - 8));

        if(s.empty())
            s = "(none)";

        while(s.size() > 4 && ImGui::CalcTextSize(s.c_str()).x > w - 12)
            s = s.substr(0, s.size() - (s.size() > 3 && s.compare(s.size() - 3, 3, "...") == 0 ? 4 : 1)) + "...";

        if(ImGui::Button((s + "###open").c_str(), ImVec2(w, 0)))
            ImGui::OpenPopup("choose");

        tip(help, no_room(nv, fv));
        ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
        ImGui::TextUnformatted(label);

        if(ImGui::BeginPopup("choose"))
        {
            ImGui::TextUnformatted(label);
            ImGui::Separator();

            if(ImGui::BeginTable("t", cols))
            {
                for(int i = 0; i < n; ++i)
                {
                    ImGui::TableNextColumn();
                    bool on = b.get(i);
                    ImGui::PushID(i);

                    if(ImGui::Checkbox(name(i).c_str(), &on))
                    {
                        put(b, i, on);
                        changed = true;
                    }

                    ImGui::PopID();
                }

                ImGui::EndTable();
            }

            ImGui::EndPopup();
        }
    }
    tip(help, no_room(nv, fv));
    ImGui::PopID();
    return changed;
}

// The same for the bits of a number.
template<typename T>
void several_of(const char *label, T &v, int n, NameOf name, int cols, int nv, int fv, const char *help)
{
    Q30Bits b;

    for(int i = 0; i < 32; ++i)
        if((unsigned)v >> i & 1)
            b.set(i);

    if(!several(label, b, n, name, cols, nv, fv, help))
        return;

    unsigned o = 0;

    for(int i = 0; i < 32; ++i)
        o |= b.get(i) ? 1u << i : 0;

    v = (T)o;
}

// ---- flags --------------------------------------------------------------------------------------

struct Help
{
    int flag;
    const char *text;
};

const Help g_help[] =
{
    { Q30TF_INVERTMINMAX, "The weapon level is the highest that counts, not the lowest." },
    { Q30TF_ANYFIRE, "A weapon burning with normal fire. Many of the engine's own fires always count as this kind." },
    { Q30TF_STRONGFIRE, "A weapon burning with strong fire." },
    { Q30TF_MAGICFIRE, "A weapon burning with magic fire." },
    { Q30TF_DIVINEFIRE, "A weapon burning with divine fire." },
    { Q30TF_ONLY_GROUND_WPN, "Weapons in the air (Z above 0) don't count. No difference in sideview." },
    { Q30TF_KILLWPN, "The weapon that fired this is gone. Swords and hammers stay." },
    { Q30TF_IGNITE_ANYFIRE, "The weapon that fired this burns with normal fire from then on." },
    { Q30TF_IGNITE_STRONGFIRE, "The weapon that fired this burns with strong fire from then on." },
    { Q30TF_IGNITE_MAGICFIRE, "The weapon that fired this burns with magic fire from then on." },
    { Q30TF_IGNITE_DIVINEFIRE, "The weapon that fired this burns with divine fire from then on." },
    { Q30TF_UNIGNITE_WEAPONS, "The kinds of fire chosen above are put out instead." },
    { Q30TF_SEPARATEWEAPON, "When a weapon fires this, only the weapon effects come. All other effects are for its other causes." },
    { Q30TF_BTN_TOP, "The buttons count while the player stands against the combo's top." },
    { Q30TF_BTN_BOTTOM, "The buttons count while the player stands against the combo's bottom." },
    { Q30TF_BTN_LEFT, "The buttons count while the player stands against the combo's left side." },
    { Q30TF_BTN_RIGHT, "The buttons count while the player stands against the combo's right side." },
    { Q30TF_STEP, "The player steps on the combo." },
    { Q30TF_STEPSENS, "Any part of the player, even one pixel, is on the combo." },
    { Q30TF_LIGHTON, "A light beam is on the combo ('Light beam' says which beams count)." },
    { Q30TF_LIGHTOFF, "No light beam is on the combo ('Light beam' says which beams count)." },
    { Q30TF_LENSON, "A lens with 'Triggers Lens Trigflag' is in use." },
    { Q30TF_LENSOFF, "No lens with 'Triggers Lens Trigflag' is in use." },
    { Q30TF_PUSH, "The player pushes against the combo for as long as 'Push time' says." },
    { Q30TF_PUSHEDTRIG, "The combo was pushed as a push block and has settled in its new place." },
    { Q30TF_DIVETRIG, "The player dives on the combo." },
    { Q30TF_DIVESENSTRIG, "The player dives with any part of them on the combo." },
    { Q30TF_SWIMTRIG, "The player swims over the combo." },
    { Q30TF_SWIMSENSTRIG, "The player swims with any part of them on the combo." },
    { Q30TF_SCREENLOAD, "The screen or region has loaded, with its LevelStates and ExStates already in effect." },
    { Q30TF_AUTOMATIC, "Every frame." },
    { Q30TF_SCREENUNLOAD, "The screen or region is left: after a warp's effect, before a scroll." },
    { Q30TF_SHUTTER, "The room's shutters would open." },
    { Q30TF_SECRETSTR, "The screen's secrets are triggered." },
    { Q30TF_CMBTYPECAUSES, "What the combo's type is for has happened: the player fell into this pit, drowned in this liquid..."
                           " Only some types have such a cause." },
    { Q30TF_PLAYERLANDHERE, "The player lands on the combo (after the General tab's landing sound)." },
    { Q30TF_PLAYERLANDANYWHERE, "The player lands, wherever on the screen." },
    { Q30TF_BLOCK_TRIGGER_SAME_LAYER, "A push block is about to settle here and take this combo's place." },
    { Q30TF_BLOCK_TRIGGER_ANY_LAYER, "A push block is about to settle here, on any layer." },
    { Q30TF_ENEMIESKILLED, "All of the screen's enemies are defeated." },
    { Q30TF_CMB_CHANGE_ABSOLUTE, "The number is the combo it changes to, not how far to go from this one." },
    { Q30TF_CSET_CHANGE_ABSOLUTE, "The number is the CSet it changes to, not how far to go from this one." },
    { Q30TF_SECRETS, "The screen's secrets are triggered, for good unless the screen has 'Temporary Secrets'." },
    { Q30TF_TOGGLEDARK, "A dark screen turns light and a light one dark, until the player leaves." },
    { Q30TF_RESETANIM, "The combo's animation starts over; if the trigger changed the combo, the new one's does." },
    { Q30TF_CANCEL_TRIGGER, "The triggers further down this combo's list don't answer to what fired this one." },
    { Q30TF_CMBTYPEFX, "The combo does what its type is for: a sign shows its string, a chest opens... Only some types have such an effect." },
    { Q30TF_KILLENEMIES, "Kills every enemy on the screen, as the item that does so." },
    { Q30TF_CLEARENEMIES, "Takes every enemy off the screen." },
    { Q30TF_CLEARLWEAPONS, "Takes every weapon of the player's off the screen." },
    { Q30TF_CLEAREWEAPONS, "Takes every enemy weapon off the screen." },
    { Q30TF_SET_GRAVITY, "The screen's gravity becomes the two numbers below." },
    { Q30TF_REVERT_GRAVITY, "The screen's gravity is as set in the editor again. 'Set Gravity' does nothing then." },
    { Q30TF_SETPLAYER_X_ABS, "The player is put at 'Dest X', through anything in the way." },
    { Q30TF_SETPLAYER_X_REL_CMB, "The player is put 'Dest X' to the right of this combo (of a freeform combo's middle), through anything in the way." },
    { Q30TF_SETPLAYER_Y_ABS, "The player is put at 'Dest Y', through anything in the way." },
    { Q30TF_SETPLAYER_Y_REL_CMB, "The player is put 'Dest Y' below this combo (a freeform combo's middle), through anything in the way." },
    { Q30TF_SETPLAYER_Z_ABS, "The player's height becomes 'Dest Z'." },
    { Q30TF_FORCE_ICE_VX, "The player's sideways speed on the ice becomes this." },
    { Q30TF_FORCE_ICE_VY, "The player's up and down speed on the ice becomes this." },
    { Q30TF_RESPAWN_HERE, "After a pit or drowning the player comes back at this combo, and no longer at the last safe ground." },
    { Q30TF_RESET_RESPAWN, "After a pit or drowning the player comes back at the last safe ground again." },
    { Q30TF_SFX_LOOP, "The sound repeats until something stops it." },
    { Q30TF_SFX_NO_RESTART, "A sound that is playing already goes on, only its pan, volume and frequency change." },
    { Q30TF_SFX_KILL, "The sound is stopped, not played." },
    { Q30TF_VIEWPORT_REQ_ONSCREEN, "Some of the combo is in view, or no further away than the viewport range." },
    { Q30TF_VIEWPORT_REQ_OFFSCREEN, "None of the combo is in view, nor within the viewport range." },
    { Q30TF_COND_DARK, "The room is dark." },
    { Q30TF_COND_NODARK, "The room isn't dark." },
    { Q30TF_PLAYER_STANDING, "The player is on the ground (or a platform, in sideview)." },
    { Q30TF_PLAYER_NOTSTANDING, "The player isn't on the ground (nor a platform, in sideview)." },
    { Q30TF_MAPVIEW_ONLY, "Only while the big map (space bar) is shown." },
    { Q30TF_MAPVIEW_NEVER, "Not while the big map (space bar) is shown." },
    { Q30TF_REQ_X_GE, "The player's X is 'Player X' or more." },
    { Q30TF_REQ_X_LE, "The player's X is 'Player X' or less." },
    { Q30TF_REQ_X_REL, "'Player X' counts from where the player's X is when they stand centered on this combo." },
    { Q30TF_REQ_Y_GE, "The player's Y is 'Player Y' or more." },
    { Q30TF_REQ_Y_LE, "The player's Y is 'Player Y' or less." },
    { Q30TF_REQ_Y_REL, "'Player Y' counts from where the player's Y is when they stand centered on this combo." },
    { Q30TF_INVERT_PLAYER_Z, "The player's height must be below 'Player Z', not at or above it." },
    { Q30TF_REQ_JUMP_GE, "The player's jump is 'Player jump' or more." },
    { Q30TF_REQ_JUMP_LE, "The player's jump is 'Player jump' or less." },
    { Q30TF_INVERTPROX, "The player must be farther away than 'Proximity', not closer." },
    { Q30TF_PROX_USE_SOL_HITBOX, "The distance is measured from the part of the player that walls stop, nearer the feet unless the quest uses the large hitbox." },
    { Q30TF_PROX_USE_SQUARE, "Across and down are measured apart: the area is a square, not a circle." },
    { Q30TF_COUNTERGE, "A condition: the counter has at least the amount." },
    { Q30TF_COUNTERLT, "A condition: the counter has less than the amount." },
    { Q30TF_COUNTER_PERCENT, "The amount is a percentage of the counter's maximum." },
    { Q30TF_COUNTERDISCOUNT, "The amount goes down as the player's wealth medal says." },
    { Q30TF_COUNTEREAT, "The amount is taken from the counter if it has that much. An amount below 0 is added." },
    { Q30TF_COUNTER_GRADUAL, "It is taken or added bit by bit, not at once." },
    { Q30TF_CTRNONLYTRIG, "It is taken even when the trigger's conditions on the counter fail." },
    { Q30TF_COUNTER_PARTIAL_CONSUME, "It is taken even when the counter hasn't that much." },
    { Q30TF_EXSTENEMY, "The ExState is set once the enemy that came is defeated, not when the trigger fires." },
    { Q30TF_INVERTITEM, "The player must not have the item." },
    { Q30TF_CONSUMEITEM, "The player loses the item when the trigger fires." },
    { Q30TF_SPCITEM, "The item that comes is the room's special item: it doesn't come once that was taken." },
    { Q30TF_AUTOGRABITEM, "The player gets the item that comes right away." },
    { Q30TF_EXSTITEM, "The ExState is set once the item that came is taken, not when the trigger fires." },
    { Q30TF_UNSETEXSTATE, "The ExState is cleared, not set. Combos it had changed don't all change back by that." },
    { Q30TF_UNSETEXDOOR, "The ExDoor is cleared, not set. Combos it had changed don't all change back by that." },
    { Q30TF_TRIGLEVELSTATE, "The LevelState above has changed." },
    { Q30TF_LEVELSTATE, "The LevelState above changes: from off to on or from on to off." },
    { Q30TF_TRIGGLOBALSTATE, "The GlobalState above has changed." },
    { Q30TF_GLOBALSTATE, "The GlobalState above changes: from off to on or from on to off. With a GlobalState timer it is on for that long." },
    { Q30TF_TGROUP_CONTRIB, "This combo is one of its trigger group." },
    { Q30TF_TGROUP_LESS, "The trigger group has fewer combos than 'Trigger group value'." },
    { Q30TF_TGROUP_GREATER, "The trigger group has more combos than 'Trigger group value'." },
    { Q30TF_NO_COPYCAT_CAUSE, "Other combos with this copycat number don't fire this one; this one still fires them." },
    { Q30TF_TRIGGER_LARGE_COMBO_COPYCAT, "Fires every trigger with 'Large Copycat->' and the same number on the combos of the same large combo (General tab)." },
    { Q30TF_TRIGGERED_BY_LARGE_COMBO_COPYCAT, "A trigger with '->Large Copycat' and the same number has fired on a combo of the same large combo (General tab)."
                                              " This one's conditions still count. For a large combo that goes off as a whole when the player comes near any part of it,"
                                              " take two triggers: one with the proximity and '->Large Copycat', the other with 'Large Copycat->' and no conditions." },
    { Q30TF_TINT_CLEAR, "All tint is taken off the palette, before the tint above goes on." },
    { Q30TF_LITEM_COND, "A condition: the player has all of the level items chosen." },
    { Q30TF_LITEM_REVCOND, "A condition: the player hasn't all of the level items chosen (some may be there)." },
    { Q30TF_LITEM_SET, "The player gets the level items chosen. With '->Unset' too, those they have go and the others come." },
    { Q30TF_LITEM_UNSET, "The player loses the level items chosen. With '->Set' too, those they have go and the others come." },
    { Q30TF_COMBOPOSSTATE_REQ, "A condition: the state is set at this combo's place." },
    { Q30TF_COMBOPOSSTATE_UNREQ, "A condition: the state isn't set at this combo's place." },
    { Q30TF_COMBOPOSSTATE_CAUSE, "The state is set at this combo's place. Then only the combo and CSet change, the animation starts over and copycats fire." },
    { Q30TF_COMBOPOSSTATE_SET, "The state is set at this combo's place. With '->Unset' too, it changes to the other way." },
    { Q30TF_COMBOPOSSTATE_UNSET, "The state is cleared at this combo's place. With '->Set' too, it changes to the other way." }
};

std::string flag_help(int q)
{
    if(q == Q30TF_ONCE_PER_WEAPON)
        return std::string(g_t.is30
            ? "Once a weapon has fired this trigger, that weapon won't fire it again. The combo's other triggers aren't affected.\n"
              "Without this, a weapon fires the trigger every frame it touches the combo, unless one of the combo's triggers triggers secrets,"
              " changes the combo or its CSet, changes a LevelState or GlobalState, has a copycat or '->Large Copycat', or uses"
              " '->ComboType Effects' on a Generic combo or a combo type with an effect of its own."
            : "Once a weapon has triggered this, that weapon won't trigger this combo again.\n"
              "Without this, a weapon triggers the combo again every frame it touches it, unless the trigger triggers secrets, changes the"
              " combo or its CSet, changes a LevelState or GlobalState, or uses '->ComboType Effects' on a Generic combo or a combo type"
              " with an effect of its own.") +
            "\n\nNew in 2.55.18 and the 3.0 Nightlies since: older players ignore it.";

    for(size_t i = 0; i < sizeof(g_help) / sizeof(g_help[0]); ++i)
        if(g_help[i].flag == q)
            return g_help[i].text;

    return "";
}

void flag(const Q30Combo &x, Q30Trigger &t, int q, const char *name = NULL)
{
    std::string why;
    char b[160];

    if(q >= flag_room())
    {
        snprintf(b, sizeof(b), "This quest's combo format (version %d) holds the trigger flags 0 to %d only.", g_t.v, flag_room() - 1);
        why = b;
    }
    else if((q == Q30TF_CMBTYPEFX && !zq_trigger_type_effects(x)) || (q == Q30TF_CMBTYPECAUSES && !zq_trigger_type_causes(x)))
        why = std::string("The combo's type (") + q30_ctype_name(x.type) + ") has none.";

    bool on = t.flags.get(q);
    ImGui::PushID(q);
    {
        // (one that is set can always be taken off)
        Off off(!why.empty() && !on);

        if(ImGui::Checkbox(name ? name : q30_trigflag_name(q), &on))
            put(t.flags, q, on);
    }

    std::string help = flag_help(q);

    if(q == Q30TF_CMBTYPEFX && zq_trigger_type_effect(x))
        help += std::string("\n\nFor this one: ") + zq_trigger_type_effect(x) + ".";

    tip(help, why);
    ImGui::PopID();
}

// Some of the flags side by side, as far as their names fit.
void flags(const Q30Combo &x, Q30Trigger &t, const std::vector<int> &list)
{
    float w = 0;

    for(size_t i = 0; i < list.size(); ++i)
        w = (std::max)(w, ImGui::CalcTextSize(q30_trigflag_name(list[i])).x);

    w += ImGui::GetFrameHeight() + 4 * ImGui::GetStyle().ItemSpacing.x;
    const int cols = (std::max)(1, (std::min)((int)list.size(), (int)(ImGui::GetContentRegionAvail().x / w)));
    ImGui::PushID(list[0]);

    if(ImGui::BeginTable("flags", cols, ImGuiTableFlags_SizingStretchSame))
    {
        for(size_t i = 0; i < list.size(); ++i)
        {
            ImGui::TableNextColumn();
            flag(x, t, list[i]);
        }

        ImGui::EndTable();
    }

    ImGui::PopID();
}

std::vector<int> run_of(int first, int last)
{
    std::vector<int> v;

    for(int q = first; q <= last; ++q)
        v.push_back(q);

    return v;
}

// ---- the names ----------------------------------------------------------------------------------

std::string item_name(int n) { return n == 0 ? "(None)" : zq_trigger_item(n) == "?" ? "" : zq_trigger_item(n); }

std::string spawn_name(int n)
{
    if(n >= 0)
        return item_name(n);

    return -n < MAXITEMDROPSETS && item_drop_sets[-n].name[0] ? "Drop set " + std::string(item_drop_sets[-n].name) : "";
}

std::string enemy_name(int n) { return n == 0 ? "(None)" : n < 20 || zq_trigger_enemy(n) == "?" ? "" : zq_trigger_enemy(n); }
std::string counter_name(int n) { return n == -1 || zq_trigger_counter(n) == "?" || zq_trigger_counter(n)[0] == '-' ? "" : zq_trigger_counter(n); }

std::string sound_name(int n)
{
    if(n == 0)
        return "(None)";

    if(n >= WAV_COUNT)
        return n < Q30_MAX_SFX && zq255.high_sfx[n - WAV_COUNT].data ? "Sound" : "";

    return zq_trigger_sound(n) == "?" ? "" : zq_trigger_sound(n);
}

std::string script_name(int n) { return n == 0 ? "(None)" : zq_trigger_script(n) == "?" ? "" : zq_trigger_script(n); }

std::string string_name(int n)
{
    if(n < 0)
        return n <= -10 && n >= -17 ? "Screen->D[" + number_name(-10 - n) + "]" : n == -1 ? "The screen's string" : n == -2 ? "The screen's catchall" : "";

    if(n == 0)
        return "(None)";

    if(n >= msg_count)
        return "";

    std::string s;

    for(const char *c = MsgStrings[n].s; *c && s.size() < 60; ++c)
        s += *c >= 32 && *c < 127 ? *c : ' ';

    while(!s.empty() && s[s.size() - 1] == ' ')
        s.resize(s.size() - 1);

    return s.empty() ? "(empty)" : s;
}

std::string music_name(int n)
{
    return n == -2 ? "(None)" : n == -1 ? "(The screen's or DMap's music)" : n == 0 ? "(Stop the music)" : zq_music_label(n);
}

std::string refresh_name(int n)
{
    static const char *const names[6] = { "(None)", "Screen", "DMap", "Level", "Never", "Region" };
    return n >= -1 && n < 5 ? names[n + 1] : "";
}

std::string dir_name(int n)
{
    static const char *const names[5] = { "(None)", "Up", "Down", "Left", "Right" };
    return n >= -1 && n < 4 ? names[n + 1] : "";
}

std::string state_name(int n) { return zq_trigger_screen_state(n) ? zq_trigger_screen_state(n) : number_name(n); }
std::string button_name(int n) { return zq_trigger_button(n) ? zq_trigger_button(n) : number_name(n); }
std::string level_item_name(int n) { return zq_trigger_level_item(n); }

// The flags a picked-up item has that make sense here.
std::string pickup_name(int n)
{
    switch(n)
    {
    case 1: return "Hold up";
    case 8: return "Disappears in time";
    case 12: return "Triggers the screen's secrets";
    case 13: return "Can always be grabbed";
    }

    return "Flag " + number_name(n) + " (the engine's own)";
}

int highest_item()
{
    return (std::max)(ITEMCNT - 1, zq255.high_items.empty() ? 0 : zq255.high_items.rbegin()->first);
}

// ---- the tabs -----------------------------------------------------------------------------------

void weapons(const Q30Combo &x, Q30Trigger &t)
{
    group("The player's weapons");
    {
        Cells c("lw", 250, 2);
        number("Weapon level", t.triggerlevel, 0, 214748, 33, 9, "Weapons of a lower level don't count. For all of the player's weapons below.");
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_INVERTMINMAX, "The highest level that counts");
    }
    static const int lw[] =
    {
        Q30TF_SWORD, Q30TF_SWORDBEAM, Q30TF_BRANG, Q30TF_BOMB, Q30TF_SBOMB, Q30TF_LITBOMB, Q30TF_LITSBOMB, Q30TF_ARROW, Q30TF_FIRE,
        Q30TF_WHISTLE, Q30TF_BAIT, Q30TF_WAND, Q30TF_MAGIC, Q30TF_WIND, Q30TF_REFMAGIC, Q30TF_REFFIREBALL, Q30TF_REFROCK, Q30TF_LWREFARROW,
        Q30TF_LWREFFIRE, Q30TF_LWREFFIRE2, Q30TF_HAMMER, Q30TF_HOOKSHOT, Q30TF_SPARKLE, Q30TF_BYRNA, Q30TF_REFBEAM, Q30TF_STOMP, Q30TF_THROWN,
        Q30TF_QUAKESTUN, Q30TF_SQUAKESTUN
    };
    std::vector<int> v(lw, lw + sizeof(lw) / sizeof(lw[0])), s = run_of(Q30TF_SCRIPT01, Q30TF_SCRIPT10);
    v.insert(v.end(), s.begin(), s.end());
    flags(x, t, v);

    group("Enemies' weapons");
    static const int ew[] =
    {
        Q30TF_EWFIREBALL, Q30TF_EWARROW, Q30TF_EWBRANG, Q30TF_EWSWORD, Q30TF_EWROCK, Q30TF_EWMAGIC, Q30TF_EWBBLAST, Q30TF_EWSBBLAST,
        Q30TF_EWLITBOMB, Q30TF_EWLITSBOMB, Q30TF_EWFIRETRAIL, Q30TF_EWFLAME, Q30TF_EWWIND, Q30TF_EWFLAME2
    };
    v.assign(ew, ew + sizeof(ew) / sizeof(ew[0]));
    s = run_of(Q30TF_EWSCRIPT01, Q30TF_EWSCRIPT10);
    v.insert(v.end(), s.begin(), s.end());
    flags(x, t, v);

    group("Weapons on fire, whoever's");
    flags(x, t, run_of(Q30TF_ANYFIRE, Q30TF_DIVINEFIRE));
    flags(x, t, std::vector<int>(1, Q30TF_ONLY_GROUND_WPN));

    group("What it does to the weapon");
    static const int fx[] =
    {
        Q30TF_KILLWPN, Q30TF_ONCE_PER_WEAPON, Q30TF_IGNITE_ANYFIRE, Q30TF_IGNITE_STRONGFIRE, Q30TF_IGNITE_MAGICFIRE, Q30TF_IGNITE_DIVINEFIRE,
        Q30TF_UNIGNITE_WEAPONS, Q30TF_SEPARATEWEAPON
    };
    flags(x, t, std::vector<int>(fx, fx + sizeof(fx) / sizeof(fx[0])));
}

// A combo and its CSet, with a button to pick them.
template<typename T, typename C>
void combo_field(const char *label, T &combo, C *cset, int what, int nv, const char *help)
{
    ImGui::TableNextColumn();
    ImGui::PushID(&combo);
    {
        Off off(!has(nv, 0));
        int n = (int)combo;
        ImGui::SetNextItemWidth(num_w() * 0.7f);

        if(ImGui::InputInt("##combo", &n, 0, 0))
            combo = (T)(n < 0 ? 0 : n >= MAXCOMBOS ? MAXCOMBOS - 1 : n);

        tip(help, no_room(nv, 0));

        if(cset)
        {
            int c = (int)*cset;
            ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
            ImGui::SetNextItemWidth(num_w() * 0.35f);

            if(ImGui::InputInt("##cset", &c, 0, 0))
                *cset = (C)(c < 0 ? 0 : c > 15 ? 15 : c);

            tip("Its CSet.", no_room(nv, 0));
        }

        ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);

        if(ImGui::Button("Pick..."))
            g_t.pick = what;

        ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
        const Q30Combo *q = n >= 0 && n < MAXCOMBOS ? zq255.combos[n] : NULL;
        ImGui::TextUnformatted((label + (n && q && !q->label.empty() ? ": " + q->label : std::string())).c_str());
    }
    tip(help, no_room(nv, 0));
    ImGui::PopID();
}

void other_causes(const Q30Combo &x, Q30Trigger &t)
{
    static const int often[] =
    {
        Q30TF_STEP, Q30TF_STEPSENS, Q30TF_LIGHTON, Q30TF_LIGHTOFF, Q30TF_LENSON, Q30TF_LENSOFF, Q30TF_PUSH, Q30TF_PUSHEDTRIG, Q30TF_DIVETRIG,
        Q30TF_DIVESENSTRIG, Q30TF_SWIMTRIG, Q30TF_SWIMSENSTRIG, Q30TF_SCREENLOAD, Q30TF_SCREENUNLOAD, Q30TF_AUTOMATIC, Q30TF_ENEMIESKILLED,
        Q30TF_SHUTTER, Q30TF_SECRETSTR, Q30TF_PLAYERLANDHERE, Q30TF_PLAYERLANDANYWHERE, Q30TF_BLOCK_TRIGGER_SAME_LAYER,
        Q30TF_BLOCK_TRIGGER_ANY_LAYER, Q30TF_CMBTYPECAUSES
    };
    group("What fires it");
    flags(x, t, std::vector<int>(often, often + sizeof(often) / sizeof(often[0])));
    {
        Cells c("n", 250, 3);
        number("Timer", t.trigtimer, 0, 65535, 33, 24, "Above 0, the trigger fires by itself each time this many frames have gone by.");
        number("Light beam", t.triglbeam, 0, 32, 33, 30, "Which light beams count for 'Light On->' and 'Light Off->': 0 for any, 1 to 32 for those with that number.");
        number("Push time", t.trig_pushtime, 0, 255, 46, 0, "How many frames the player must push against the combo for 'Push->'.");
    }

    group("Buttons");
    {
        Cells c("b", 330, 2);
        several_of("Buttons", t.triggerbtn, 8, button_name, 4, 33, 22,
                   "The buttons that fire it while the player stands against one of the combo's sides chosen below.");
    }
    flags(x, t, run_of(Q30TF_BTN_TOP, Q30TF_BTN_RIGHT));
    {
        Cells c("p", 330, 2);
        combo_field("Prompt", t.prompt_cid, &t.prompt_cs, PICK_PROMPT, 35, "The combo shown by the player while the button would fire the trigger.");
        combo_field("Fail prompt", t.fail_prompt_cid, &t.fail_prompt_cs, PICK_FAIL_PROMPT, 53,
                    "The combo shown while the player is in the right place, but the trigger's conditions fail.");
        number("Prompt X", t.prompt_x, -32768, 32767, 35, 0, "How far to the right of the player the prompt is shown.");
        number("Prompt Y", t.prompt_y, -32768, 32767, 35, 0, "How far below the player the prompt is shown.");
    }
}

void effects(const Q30Combo &x, Q30Trigger &t)
{
    group("The combo");
    {
        Cells c("c", 250, 2);
        number("Combo change", t.trigchange, -65535, 65535, 33, 27, "The combo changes to the one this many further on: 1 is the next, -1 the one before, 0 no change.");
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_CMB_CHANGE_ABSOLUTE, "To that very combo");
        number("CSet change", t.trigcschange, -15, 15, 33, 31, "The combo's CSet goes up by this many, or down if it's below 0.");
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_CSET_CHANGE_ABSOLUTE, "To that very CSet");
    }
    static const int own[] = { Q30TF_RESETANIM, Q30TF_CMBTYPEFX, Q30TF_CANCEL_TRIGGER };
    flags(x, t, std::vector<int>(own, own + 3));

    group("The screen");
    static const int screen[] = { Q30TF_SECRETS, Q30TF_TOGGLEDARK, Q30TF_KILLENEMIES, Q30TF_CLEARENEMIES, Q30TF_CLEARLWEAPONS, Q30TF_CLEAREWEAPONS };
    flags(x, t, std::vector<int>(screen, screen + 6));
    static const int gravity[] = { Q30TF_SET_GRAVITY, Q30TF_REVERT_GRAVITY };
    flags(x, t, std::vector<int>(gravity, gravity + 2));
    {
        Cells c("g", 250, 2);
        decimal("Gravity", t.trig_gravity, 58, 0, "How much faster what is in the air falls with each frame, for 'Set Gravity'.");
        decimal("Terminal velocity", t.trig_terminal_v, 58, 0, "How fast it falls at most, for 'Set Gravity'.");
    }

    group("Strings and scripts");
    {
        Cells c("s", 330, 2);
        pick("String", t.trig_msgstr, -17, msg_count - 1, string_name, 53, 0,
             "The string shown when the trigger fires. The first ones in the list take their number from the screen.", 10000);
        pick("Fail string", t.fail_msgstr, -17, msg_count - 1, string_name, 53, 0,
             "The string shown when something would fire the trigger, but its conditions fail.", 10000);
        pick("Generic script", t.trig_genscr, 0, 512, script_name, 37, 0, "This script runs while the game is held still (genericdata's RunFrozen()).");
    }

    group("Sound");
    {
        Cells c("x", 330, 2);
        pick("Sound", t.trigsfx, 0, Q30_MAX_SFX - 1, sound_name, 33, 25, "The sound played when the trigger fires.");
        number("Pan", t.sfx_pan, -1, 255, 68, 0, "Where it's heard: 0 left, 128 in the middle, 255 right. -1: where the combo is on the screen.");
        number("Volume", t.sfx_volume, 0, 255, 68, 0, "A percentage of the sound's own volume.");
        number("Frequency", t.sfx_frequency, -1, 214748, 68, 0, "How fast it's played, in Hz. -1: as the sound is.");
    }
    static const int sfx[] = { Q30TF_SFX_LOOP, Q30TF_SFX_NO_RESTART, Q30TF_SFX_KILL };
    flags(x, t, std::vector<int>(sfx, sfx + 3));

    group("Music");
    {
        Cells c("m", 330, 2);

        if(zq255_has_music_objects() && t.play_music >= -2 && t.play_music <= (int)zq255.music.size())
            pick("Music", t.play_music, -2, (int)zq255.music.size(), music_name, 62, 0, "The music played when the trigger fires.");
        else
            number("Music", t.play_music, -2, 65535, 62, 0, "The music played when the trigger fires: -2 for none, -1 for the screen's or DMap's, 0 to stop the music.");

        pick("Music refresh", t.set_music_refresh, -1, 4, refresh_name, 62, 0,
             "When the game next looks for the screen's own music again. It goes back to 'Screen' once it has.");
    }
}

void player(const Q30Combo &x, Q30Trigger &t)
{
    group("Move the player");
    {
        Cells c("m", 210, 3);
        decimal("Dest X", t.dest_player_x, 54, 0, "How far the player moves to the right, or with a mark beside it where they are put.");
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_SETPLAYER_X_ABS);
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_SETPLAYER_X_REL_CMB);
        decimal("Dest Y", t.dest_player_y, 54, 0, "How far the player moves down, or with a mark beside it where they are put.");
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_SETPLAYER_Y_ABS);
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_SETPLAYER_Y_REL_CMB);
        decimal("Dest Z", t.dest_player_z, 54, 0, "How much higher the player gets, or with the mark beside it how high.");
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_SETPLAYER_Z_ABS);
        ImGui::TableNextColumn();
        decimal("Bounce", t.player_bounce, 53, 0, "The player jumps with this strength; below 0 they are thrown down.");
        pick("Direction", t.dest_player_dir, -1, 3, dir_name, 56, 0, "The way the player is turned.");
    }
    static const int respawn[] = { Q30TF_RESPAWN_HERE, Q30TF_RESET_RESPAWN };
    flags(x, t, std::vector<int>(respawn, respawn + 2));

    group("Curses");
    ImGui::TextDisabled("-2: nothing changes. -1: until it's cured. 0: cured. Above 0: for that many frames.");
    {
        Cells c("j", 210, 3);
        number("Sword jinx", t.trig_swjinxtime, -2, 32767, 46, 0, "The player can't use swords.");
        number("Item jinx", t.trig_itmjinxtime, -2, 32767, 46, 0, "The player can't use items.");
        number("Shield jinx", t.trig_shieldjinxtime, -2, 32767, 47, 0, "The player can't use the shield.");
        number("Stun", t.trig_stuntime, -2, 32767, 46, 0, "The player can't move.");
        number("Bunny", t.trig_bunnytime, -2, 32767, 46, 0, "The player is a bunny.");
    }

    group("Ice");
    bool ice = t.force_ice_combo >= 0;
    {
        Off off(!has(56, 0));

        if(ImGui::Checkbox("Walk as on ice", &ice))
            t.force_ice_combo = ice ? 0 : -1;
    }
    tip("The player slides as on the Icy Floor combo chosen, wherever they walk. Combo 0 ends that.", no_room(56, 0));

    if(ice)
    {
        Cells c("i", 330, 1);
        combo_field("Icy floor combo", t.force_ice_combo, (int *)NULL, PICK_ICE, 56, "The combo whose settings the ice has. 0: no ice anywhere.");
    }
    {
        Cells c("v", 210, 2);
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_FORCE_ICE_VX);
        decimal("X speed", t.force_ice_vx, 56, 0, "For 'Force Vx'.");
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_FORCE_ICE_VY);
        decimal("Y speed", t.force_ice_vy, 56, 0, "For 'Force Vy'.");
    }
}

void conditions(const Q30Combo &x, Q30Trigger &t)
{
    ImGui::TextDisabled("These fire nothing. When something else would, they must hold too.");
    group("In general");
    static const int often[] =
    {
        Q30TF_VIEWPORT_REQ_ONSCREEN, Q30TF_VIEWPORT_REQ_OFFSCREEN, Q30TF_COND_DARK, Q30TF_COND_NODARK, Q30TF_PLAYER_STANDING,
        Q30TF_PLAYER_NOTSTANDING, Q30TF_MAPVIEW_ONLY, Q30TF_MAPVIEW_NEVER
    };
    flags(x, t, std::vector<int>(often, often + 8));
    {
        Cells c("g", 210, 2);
        number("Viewport range", t.viewport_cond_range, -5000, 5000, 68, 0, "How many pixels around the view still count as in view, for the two flags on that.");
        number("Cooldown", t.trigcooldown, 0, 255, 33, 32, "Once it has fired, nothing fires the trigger again for this many frames.");
        number("Chance:", t.chance_numerator, 0, 214748, 68, 0, "It only fires this many times...");
        number("in", t.chance_denominator, 1, 214748, 68, 0, "... in this many, by chance.");
    }

    group("Where the player is");
    {
        Cells c("x", 150, 4);
        decimal("Player X", t.req_player_x, 54, 0, "For the flags beside it.");
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_REQ_X_GE);
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_REQ_X_LE);
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_REQ_X_REL);
        decimal("Player Y", t.req_player_y, 54, 0, "For the flags beside it.");
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_REQ_Y_GE);
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_REQ_Y_LE);
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_REQ_Y_REL);
        decimal("Player jump", t.req_player_jump, 54, 0, "For the flags beside it. Above 0 the player rises, below they fall.");
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_REQ_JUMP_GE);
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_REQ_JUMP_LE);
        ImGui::TableNextColumn();
        decimal("Player Z", t.req_player_z, 53, 0, "The player must be at least this high. 0: it doesn't matter.");
        ImGui::TableNextColumn();
        flag(x, t, Q30TF_INVERT_PLAYER_Z);
    }
    {
        Cells c("p", 330, 2);
        number("Proximity", t.trigprox, 0, 5000, 33, 29,
               "The player must be no more than this many pixels from the combo. 0: it doesn't matter.\n"
               "It counts for copycats too: to set off combos far away when the player is near this one, put it on the trigger that fires the copycat,"
               " not on those the copycat fires.");
        several_of("Facing", t.req_player_dir, 4, [](int n) { return dir_name(n); }, 1, 54, 0, "The player must face one of these ways. None: it doesn't matter.");
    }
    static const int prox[] = { Q30TF_INVERTPROX, Q30TF_PROX_USE_SOL_HITBOX, Q30TF_PROX_USE_SQUARE };
    flags(x, t, std::vector<int>(prox, prox + 3));
}

void counters(const Q30Combo &x, Q30Trigger &t)
{
    group("A counter");
    {
        Cells c("c", 330, 2);
        pick("Counter", t.trigctr, ZQ_TRIGGER_FIRST_COUNTER, 255, counter_name, 33, 29, "The counter that the flags below are about.");
        number("Amount", t.trigctramnt, -65535, 65535, 33, 29, "How much of it.");
    }
    static const int ctr[] =
    {
        Q30TF_COUNTERGE, Q30TF_COUNTERLT, Q30TF_COUNTER_PERCENT, Q30TF_COUNTERDISCOUNT, Q30TF_COUNTEREAT, Q30TF_COUNTER_GRADUAL,
        Q30TF_CTRNONLYTRIG, Q30TF_COUNTER_PARTIAL_CONSUME
    };
    flags(x, t, std::vector<int>(ctr, ctr + 8));

    group("An item the player needs");
    {
        Cells c("i", 330, 1);
        pick("Needed item", t.triggeritem, 0, highest_item(), item_name, 33, 24, "A condition: the player has this item.");
    }
    static const int needs[] = { Q30TF_INVERTITEM, Q30TF_CONSUMEITEM };
    flags(x, t, std::vector<int>(needs, needs + 2));

    group("An item that comes");
    {
        Cells c("s", 330, 2);
        pick("Spawn item", t.spawnitem, -(MAXITEMDROPSETS - 1), highest_item(), spawn_name, 33, 31,
             "The item that comes at the combo when the trigger fires, or one from a drop set.");
        several_of("Pickup", t.spawnip, 16, pickup_name, 1, 33, 31, "How the item that comes behaves.");
    }
    static const int comes[] = { Q30TF_SPCITEM, Q30TF_AUTOGRABITEM, Q30TF_EXSTITEM };
    flags(x, t, std::vector<int>(comes, comes + 3));

    group("An enemy that comes");
    {
        Cells c("e", 330, 1);
        pick("Spawn enemy", t.spawnenemy, 0, eMAXGUYS - 1, enemy_name, 33, 31, "The enemy that comes at the combo when the trigger fires.");
    }
    flags(x, t, std::vector<int>(1, Q30TF_EXSTENEMY));
}

void states(const Q30Combo &x, Q30Trigger &t)
{
    group("Copycats and groups");
    {
        Cells c("c", 210, 3);
        number("Copycat", t.trigcopycat, 0, 255, 33, 31,
               "All triggers on the screen with the same number (above 0) fire together: whichever fires, the others do too, if their own conditions hold.");
        number("Trigger group", t.trig_group, 0, 255, 38, 0, "The group that the three flags on trigger groups are about.");
        number("Trigger group value", t.trig_group_val, 0, 65535, 38, 0, "The number of combos 'TrigGroup Less->' and 'TrigGroup Greater->' compare with.");
    }
    static const int own[] = { Q30TF_NO_COPYCAT_CAUSE, Q30TF_TGROUP_CONTRIB, Q30TF_TGROUP_LESS, Q30TF_TGROUP_GREATER };
    flags(x, t, std::vector<int>(own, own + 4));

    group("Inside a large combo");
    {
        Cells c("l", 210, 3);
        number("Large copycat", t.large_combo_copycat, 0, 255, 71, 0, "A copycat number for the combos of one large combo (General tab), for the two flags below.");
    }
    static const int large[] = { Q30TF_TRIGGER_LARGE_COMBO_COPYCAT, Q30TF_TRIGGERED_BY_LARGE_COMBO_COPYCAT };
    flags(x, t, std::vector<int>(large, large + 2));

    group("What the screen remembers");
    {
        Cells c("e", 210, 3);
        number("ExState", t.exstate, -1, 31, 33, 31,
               "From 0 on, this one of the screen's ExStates is set when the trigger fires. Whenever it is set already, the combo changes at once,"
               " without the trigger's other effects.");
        pick("ExDoor side", t.exdoor_dir, -1, 3, dir_name, 45, 0,
             "The extra door state of that side is set when the trigger fires. Whenever it is set already, the combo changes at once, without the"
             " trigger's other effects.");
        number("ExDoor number", t.exdoor_ind, 0, 7, 45, 0, "Which of that side's extra doors.");
    }
    static const int ex[] = { Q30TF_UNSETEXSTATE, Q30TF_UNSETEXDOOR };
    flags(x, t, std::vector<int>(ex, ex + 2));

    group("The level's and the game's switches");
    {
        Cells c("s", 210, 3);
        number("LevelState", t.trig_lstate, 0, 31, 36, 0, "The switch of the level that 'LevelState->' and '->LevelState' are about.");
        number("GlobalState", t.trig_gstate, 0, 255, 36, 0, "The switch of the whole game that 'GlobalState->' and '->GlobalState' are about.");
        number("GlobalState timer", t.trig_statetime, 0, 214748, 36, 0, "Above 0, '->GlobalState' sets the switch for this many frames.");
    }
    flags(x, t, run_of(Q30TF_TRIGLEVELSTATE, Q30TF_GLOBALSTATE));
    {
        Cells c("r", 330, 2);
        several("GlobalStates on", t.req_global_state, 256, number_name, 16, 53, 0, "A condition: these switches of the game are on.");
        several("GlobalStates off", t.unreq_global_state, 256, number_name, 16, 53, 0, "A condition: these switches of the game are off.");
    }
}

void graphics(const Q30Combo &x, Q30Trigger &t)
{
    group("Tint");
    {
        Cells c("t", 190, 3);
        number("Red", t.trigtint[0], -255, 255, 46, 0, "How much is added to every colour's red (below 0: taken away), until the tint is cleared.");
        number("Green", t.trigtint[1], -255, 255, 46, 0, "How much is added to every colour's green (below 0: taken away), until the tint is cleared.");
        number("Blue", t.trigtint[2], -255, 255, 46, 0, "How much is added to every colour's blue (below 0: taken away), until the tint is cleared.");
    }
    flags(x, t, std::vector<int>(1, Q30TF_TINT_CLEAR));

    group("Palettes");
    {
        Cells c("p", 330, 2);
        number("Level palette (hex)", t.triglvlpalette, -2, 512, 46, 0, "This level palette is loaded over the screen's. -1: none. -2: the screen's own again.", true);
        number("Boss palette", t.trigbosspalette, -1, 29, 46, 0, "This extra sprite palette (0 to 29) is loaded into CSet 14. -1: none.");
    }

    group("Shaking");
    {
        Cells c("v", 330, 2);
        number("Quake", t.trigquaketime, -1, 32767, 46, 0, "The screen shakes for this many frames. -1: nothing changes.");
        number("Waves", t.trigwavytime, -1, 32767, 46, 0, "The screen is wavy for this many frames. -1: nothing changes.");
    }
}

void level_and_screen(const Q30Combo &x, Q30Trigger &t)
{
    group("The level");
    {
        Cells c("l", 330, 2);
        number("DMap level", t.trigdmlevel, -1, MAXLEVELS - 1, 46, 0, "The level the settings below are about. -1: the one the player is in.");
        several_of("Level items", t.trig_levelitems, 16, level_item_name, 2, 46, 0, "The level items that the four flags below are about.");
        several_of("LevelStates on", t.req_level_state, 32, number_name, 8, 53, 0, "A condition: these switches of the level are on.");
        several_of("LevelStates off", t.unreq_level_state, 32, number_name, 8, 53, 0, "A condition: these switches of the level are off.");
    }
    flags(x, t, run_of(Q30TF_LITEM_COND, Q30TF_LITEM_UNSET));

    group("A screen's states");
    {
        Cells c("s", 330, 2);
        number("Map", t.trigstatemap, 0, 255, 61, 0, "The map of the screen the settings below are about. 0: the combo's own screen.");
        number("Screen (hex)", t.trigstatescreen, 0, 127, 61, 0, "The screen the settings below are about, if there's a map.", true);
        several("States on", t.req_screen_state, 32, state_name, 2, 61, 0, "A condition: these states of the screen are set.");
        several("States off", t.unreq_screen_state, 32, state_name, 2, 61, 0, "A condition: these states of the screen aren't set.");
        several("ExStates on", t.req_screen_ex_state, 32, number_name, 8, 61, 0, "A condition: these ExStates of the screen are set.");
        several("ExStates off", t.unreq_screen_ex_state, 32, number_name, 8, 61, 0, "A condition: these ExStates of the screen aren't set.");

        for(int d = 0; d < 4; ++d)
        {
            static const char *const on[4] = { "ExDoors up on", "ExDoors down on", "ExDoors left on", "ExDoors right on" };
            static const char *const off[4] = { "ExDoors up off", "ExDoors down off", "ExDoors left off", "ExDoors right off" };
            several(on[d], t.req_screen_ex_door[d], 8, number_name, 4, 69, 0, "A condition: these extra doors of that side are open.");
            several(off[d], t.unreq_screen_ex_door[d], 8, number_name, 4, 69, 0, "A condition: these extra doors of that side aren't open.");
        }
    }

    group("This combo's place");
    {
        Cells c("p", 330, 1);
        number("State number", t.combopos_state, 0, 7, 70, 0,
               "Each place on a screen has eight states, the same for all layers; each freeform combo has its own. The flags below are about this one.");
    }
    flags(x, t, run_of(Q30TF_COMBOPOSSTATE_CAUSE, Q30TF_COMBOPOSSTATE_UNSET));
}

void all_flags(const Q30Combo &x, Q30Trigger &t)
{
    ImGui::SetNextItemWidth(list_w());
    ImGui::InputTextWithHint("##filter", "Search", g_t.filter, sizeof(g_t.filter));
    const std::string what = lower(g_t.filter);

    if(ImGui::BeginTable("all", 3, ImGuiTableFlags_SizingStretchSame))
    {
        for(int q = 0; q < q30_trigflag_count(); ++q)
            if(what.empty() || lower(q30_trigflag_name(q)).find(what) != std::string::npos || lower(flag_help(q)).find(what) != std::string::npos)
            {
                ImGui::TableNextColumn();
                flag(x, t, q);
            }

        ImGui::EndTable();
    }
}

// ---- the list and what's around it --------------------------------------------------------------

void clamp_selected(const Q30Combo &x)
{
    g_t.sel = (std::max)(0, (std::min)(g_t.sel, (int)x.triggers.size() - 1));
}

void paste(Q30Combo &x, bool as_new)
{
    Q30Trigger t;
    const char *s = ImGui::GetClipboardText();
    std::string why;
    g_t.note.clear();

    if(!zq_trigger_paste(s ? s : "", t, why))
    {
        g_t.note = why;
        return;
    }

    if(!as_new && !x.triggers.empty())
        x.triggers[g_t.sel] = t;
    else
    {
        g_t.sel = x.triggers.empty() ? 0 : g_t.sel + 1;
        x.triggers.insert(x.triggers.begin() + g_t.sel, t);
    }
}

void summary_popup(const char *id, const Q30Combo &x, int from, int to)
{
    ImGui::SetNextWindowSizeConstraints(ImVec2(320 * zcui::scale(), 0), ImVec2(620 * zcui::scale(), 460 * zcui::scale()));

    if(!ImGui::BeginPopup(id))
        return;

    ImGui::PushTextWrapPos(580 * zcui::scale());

    for(int q = from; q < to && q < (int)x.triggers.size(); ++q)
    {
        const Q30Trigger &t = x.triggers[q];
        char b[24];
        snprintf(b, sizeof(b), "Trigger %d", q);
        ImGui::SeparatorText((b + (t.label.empty() ? std::string() : ": " + t.label)).c_str());
        ImGui::TextUnformatted(zq_trigger_summary(x, t, g_t.combo).c_str());
    }

    ImGui::PopTextWrapPos();
    ImGui::EndPopup();
}

void trigger_list(Q30Combo &x, bool many)
{
    const bool some = !x.triggers.empty(), room = !some || (many && (int)x.triggers.size() < MOST_TRIGGERS);
    const float w = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2, line = ImGui::GetFrameHeightWithSpacing();
    const float below = 5 * line + (g_t.note.empty() ? 0 : 3 * ImGui::GetTextLineHeightWithSpacing());

    if(ImGui::BeginListBox("##triggers", ImVec2(-FLT_MIN, (std::max)(4 * line, ImGui::GetContentRegionAvail().y - below))))
    {
        for(int q = 0; q < (int)x.triggers.size(); ++q)
        {
            const std::string &l = x.triggers[q].label;
            char b[24];
            snprintf(b, sizeof(b), "%d: ", q);
            const bool warn = q < (int)g_t.warnings.size() && !g_t.warnings[q].empty();
            ImGui::PushID(q);

            if(warn)
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.90f, 0.62f, 0.10f, 1));

            if(ImGui::Selectable((b + (l.empty() ? std::string("(no label)") : l) + (warn ? " (!)" : "")).c_str(), q == g_t.sel))
                g_t.sel = q;

            if(warn)
                ImGui::PopStyleColor();

            ImGui::PopID();
        }

        ImGui::EndListBox();
    }

    {
        Off off(!room);

        if(ImGui::Button("Add", ImVec2(w, 0)))
        {
            Q30Trigger t;

            // As 3.0's combo editor, not 2.55's: a weapon should mostly fire a trigger once, not every
            // frame it touches the combo.
            if(g_t.is30 && Q30TF_ONCE_PER_WEAPON < flag_room())
                t.flags.set(Q30TF_ONCE_PER_WEAPON);

            g_t.sel = some ? g_t.sel + 1 : 0;
            x.triggers.insert(x.triggers.begin() + g_t.sel, t);
        }
    }
    tip("A new trigger after the one chosen.", many || !some ? "" : "This quest's combo format holds one trigger a combo.");
    ImGui::SameLine();
    {
        Off off(!some || !room);

        if(ImGui::Button("Duplicate", ImVec2(w, 0)))
        {
            const Q30Trigger t = x.triggers[g_t.sel];
            ++g_t.sel;
            x.triggers.insert(x.triggers.begin() + g_t.sel, t);
        }
    }
    {
        Off off(!some);

        if(ImGui::Button("Remove", ImVec2(w, 0)) && !x.triggers.empty())
        {
            x.triggers.erase(x.triggers.begin() + g_t.sel);
            clamp_selected(x);
        }
    }
    ImGui::SameLine();
    {
        Off off(g_t.sel < 1);

        if(ImGui::ArrowButton("up", ImGuiDir_Up))
        {
            std::swap(x.triggers[g_t.sel], x.triggers[g_t.sel - 1]);
            --g_t.sel;
        }
    }
    tip("Earlier in the list: triggers fire in this order.");
    ImGui::SameLine();
    {
        Off off(g_t.sel + 1 >= (int)x.triggers.size());

        if(ImGui::ArrowButton("down", ImGuiDir_Down))
        {
            std::swap(x.triggers[g_t.sel], x.triggers[g_t.sel + 1]);
            ++g_t.sel;
        }
    }
    tip("Later in the list: triggers fire in this order.");
    {
        Off off(x.triggers.empty());

        if(ImGui::Button("Copy", ImVec2(w, 0)))
        {
            ImGui::SetClipboardText(zq_trigger_copy(x.triggers[g_t.sel]).c_str());
            g_t.note.clear();
        }
    }
    tip("Puts the trigger on the clipboard, as text that ZQuest Classic 3.0 reads too.");
    ImGui::SameLine();
    {
        Off off(x.triggers.empty());

        if(ImGui::Button("Paste", ImVec2(w, 0)))
            paste(x, false);
    }
    tip("The chosen trigger becomes the one on the clipboard.");
    {
        Off off(!x.triggers.empty() && (!many || (int)x.triggers.size() >= MOST_TRIGGERS));

        if(ImGui::Button("Paste as new", ImVec2(w, 0)))
            paste(x, true);
    }
    ImGui::SameLine();
    {
        Off off(x.triggers.empty());

        if(ImGui::Button("Summary", ImVec2(w, 0)))
            ImGui::OpenPopup("all summary");
    }
    tip("What all of the combo's triggers do, in words.");
    summary_popup("all summary", x, 0, (int)x.triggers.size());

    if(!g_t.note.empty())
        ImGui::TextWrapped("%s", g_t.note.c_str());

    {
        Off off(!has(52, 0));
        bool only = x.only_gentrig != 0;

        if(ImGui::Checkbox("Only these", &only))
            x.only_gentrig = only ? 1 : 0;
    }
    tip("What the combo's type does by itself is only set off by these triggers. A Slash combo, for one, isn't cut by a sword then, unless a trigger"
        " with 'Sword' and '->ComboType Effects' says so.", no_room(52, 0));
}

} // namespace

void zq_trigger_tab_open(int combo, bool is30, int version, int trigger)
{
    g_t = Tab();
    g_t.combo = combo;
    g_t.is30 = is30;
    g_t.v = version;
    g_t.sel = trigger < 0 ? 0 : trigger;
}

bool zq_trigger_tab_picks(const Q30Combo &x, int &combo, int &cset)
{
    if(g_t.pick == PICK_NONE || g_t.sel < 0 || g_t.sel >= (int)x.triggers.size())
        return false;

    const Q30Trigger &t = x.triggers[g_t.sel];
    combo = g_t.pick == PICK_PROMPT ? t.prompt_cid : g_t.pick == PICK_FAIL_PROMPT ? t.fail_prompt_cid : (int)t.force_ice_combo;
    cset = g_t.pick == PICK_PROMPT ? t.prompt_cs : g_t.pick == PICK_FAIL_PROMPT ? t.fail_prompt_cs : g_t.ice_cs;
    return true;
}

void zq_trigger_tab_picked(Q30Combo &x, bool ok, int combo, int cset)
{
    const int what = g_t.pick;
    g_t.pick = PICK_NONE;

    if(!ok || g_t.sel < 0 || g_t.sel >= (int)x.triggers.size())
        return;

    Q30Trigger &t = x.triggers[g_t.sel];

    if(what == PICK_PROMPT)
    {
        t.prompt_cid = (word)combo;
        t.prompt_cs = (byte)cset;
    }
    else if(what == PICK_FAIL_PROMPT)
    {
        t.fail_prompt_cid = (word)combo;
        t.fail_prompt_cs = (byte)cset;
    }
    else if(what == PICK_ICE)
    {
        t.force_ice_combo = combo;
        g_t.ice_cs = cset;
    }
}

void zq_trigger_tab(Q30Combo &x)
{
    if(flat() && g_t.v < 9)
    {
        ImGui::TextWrapped("This quest's combo format has no triggers.");
        return;
    }

    clamp_selected(x);
    const ImGuiIO &io = ImGui::GetIO();

    // Shift with - and +: the trigger before and after
    if(io.KeyShift && !io.WantTextInput && !ImGui::IsAnyItemActive() && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
    {
        if((ImGui::IsKeyPressed(ImGuiKey_Equal) || ImGui::IsKeyPressed(ImGuiKey_KeypadAdd)) && g_t.sel + 1 < (int)x.triggers.size())
            ++g_t.sel;

        if((ImGui::IsKeyPressed(ImGuiKey_Minus) || ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract)) && g_t.sel > 0)
            --g_t.sel;
    }

    if(ImGui::GetTime() - g_t.looked > 0.3 || g_t.warnings.size() != x.triggers.size())
    {
        g_t.warnings.assign(x.triggers.size(), std::vector<std::string>());

        for(size_t q = 0; q < x.triggers.size(); ++q)
            zq_trigger_warnings(x, x.triggers[q], g_t.warnings[q]);

        g_t.looked = ImGui::GetTime();
    }

    if(ImGui::BeginChild("left", ImVec2(210 * zcui::scale(), 0)))
        trigger_list(x, has(52, 0));

    ImGui::EndChild();
    ImGui::SameLine();

    if(!ImGui::BeginChild("right", ImVec2(0, 0)) || x.triggers.empty())
    {
        if(x.triggers.empty())
            ImGui::TextWrapped("The combo has no triggers. A trigger lets something, such as a weapon, a step or a switch, have effects of your choice here.");

        ImGui::EndChild();
        return;
    }

    clamp_selected(x);
    Q30Trigger &t = x.triggers[g_t.sel];
    ImGui::PushID(g_t.sel);
    {
        Off off(!has(52, 0));
        char label[256];
        snprintf(label, sizeof(label), "%s", t.label.c_str());
        ImGui::SetNextItemWidth(list_w());

        if(ImGui::InputTextWithHint("##label", "Label", label, sizeof(label)))
            t.label = label;
    }
    tip("A name for the trigger, for the lists of triggers.", no_room(52, 0));
    ImGui::SameLine();

    if(ImGui::Button("Summary"))
        ImGui::OpenPopup("summary");

    tip("What this trigger does, in words.");
    summary_popup("summary", x, g_t.sel, g_t.sel + 1);
    ImGui::SameLine();

    if(ImGui::Button("Clear..."))
        ImGui::OpenPopup("clear");

    if(ImGui::BeginPopup("clear"))
    {
        ImGui::TextUnformatted("Everything set for this trigger goes.");

        if(ImGui::Button("Clear it"))
        {
            t = Q30Trigger();
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();

        if(ImGui::Button("Keep it"))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
    }

    if(g_t.sel < (int)g_t.warnings.size() && !g_t.warnings[g_t.sel].empty())
    {
        const std::vector<std::string> &v = g_t.warnings[g_t.sel];
        char b[40];
        snprintf(b, sizeof(b), "%d warning%s###warnings", (int)v.size(), v.size() == 1 ? "" : "s");
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.90f, 0.62f, 0.10f, 1));
        const bool open = ImGui::CollapsingHeader(b);
        ImGui::PopStyleColor();

        for(size_t i = 0; open && i < v.size(); ++i)
        {
            ImGui::Bullet();
            ImGui::TextWrapped("%s", v[i].c_str());
        }
    }

    static const struct { const char *name; void (*draw)(const Q30Combo &, Q30Trigger &); } tabs[] =
    {
        { "Weapons", weapons }, { "Other causes", other_causes }, { "Conditions", conditions }, { "Effects", effects }, { "Player", player },
        { "Counter, item, enemy", counters }, { "States", states }, { "Graphics", graphics }, { "Level, screen", level_and_screen },
        { "All flags", all_flags }
    };

    if(ImGui::BeginTabBar("groups", ImGuiTabBarFlags_FittingPolicyScroll))
    {
        for(size_t i = 0; i < sizeof(tabs) / sizeof(tabs[0]); ++i)
            if(ImGui::BeginTabItem(tabs[i].name))
            {
                if(ImGui::BeginChild("body"))
                    tabs[i].draw(x, t);

                ImGui::EndChild();
                ImGui::EndTabItem();
            }

        ImGui::EndTabBar();
    }

    ImGui::PopID();
    ImGui::EndChild();
}
