// 3.0's combo wizard for ZQuest (Dear ImGui): see zq_combo_wizard.h.
//
// Every choice shown is read from the combo's attributes and flags and written back there at once, so what the
// window shows is what the combo holds. finish() clears what the choices made leave without a meaning, as 3.0 does.
//
// Written for the port (behavior from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro code).

#include "precompiled.h" //always first

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>

#include "zdefs.h"
#include "sfx.h"
#include "zcport/ui.h"
#include "zq_q255_store.h"
#include "q30_triggers.h"
#include "zq_combo_names.h"
#include "zq_combo_wizard.h"
#include "zq_inst_vars.h"
#include "zq_imgui_fit.h"
#include "zq_item_names.h"

#include <imgui.h>

namespace
{

struct Wizard
{
    bool shown, lock_prompt, busy;
    int pick;                       // the prompt to pick a combo for: 1, or 2 while locked
    bool old_shallow;
    void (*weapon)(bool);
    Q30Combo x, was;
    newcombo c;
};

Wizard g_wz;

typedef const char *const *Names;

// ---- the combo's numbers ----------------------------------------------------------------------------------------

int attr(int i) { return (int)(g_wz.x.attributes[i] / 10000); }
void set_attr(int i, int v) { g_wz.x.attributes[i] = (long)(v * 10000); }
bool flag(int n) { return (g_wz.x.usrflags & (1u << (n - 1))) != 0; }          // 1 to 16, as upstream counts them

void set_flag(int n, bool on)
{
    if(on)
        g_wz.x.usrflags |= 1u << (n - 1);
    else
        g_wz.x.usrflags &= ~(1u << (n - 1));
}

bool one_of(int t, const byte *types, int count) { return std::find(types, types + count, (byte)t) != types + count; }

const byte kWarps[] =
{
    cSTAIR, cSTAIRB, cSTAIRC, cSTAIRD, cSTAIRR, cSWIMWARP, cSWIMWARPB, cSWIMWARPC, cSWIMWARPD, cDIVEWARP, cDIVEWARPB,
    cDIVEWARPC, cDIVEWARPD, cPIT, cPITB, cPITC, cPITD, cPITR, cAWARPA, cAWARPB, cAWARPC, cAWARPD, cAWARPR, cSWARPA,
    cSWARPB, cSWARPC, cSWARPD, cSWARPR
};
const byte kSecrets[] = { cTRIGNOFLAG, cSTRIGNOFLAG, cTRIGFLAG, cSTRIGFLAG };
const byte kSteps[] = { cSTEP, cSTEPSAME, cSTEPALL, cSTEPCOPY };
const byte kDamage[] = { cDAMAGE1, cDAMAGE2, cDAMAGE3, cDAMAGE4, cDAMAGE5, cDAMAGE6, cDAMAGE7 };
const byte kConveyors[] = { cCVUP, cCVDOWN, cCVLEFT, cCVRIGHT };
const byte kStatues[] = { cARMOS, cGRAVE, cBSGRAVE };
const byte kGrass[] = { cTALLGRASS, cTALLGRASSTOUCHY, cTALLGRASSNEXT };
const byte kBushes[] =
{
    cBUSH, cBUSHTOUCHY, cFLOWERS, cSLASHNEXTTOUCHY, cSLASHITEM, cSLASHNEXTITEMTOUCHY, cSLASHNEXTITEM, cBUSHNEXT,
    cSLASHITEMTOUCHY, cFLOWERSTOUCHY, cBUSHNEXTTOUCHY
};
const byte kChests[] = { cCHEST, cLOCKEDCHEST, cBOSSCHEST, cCHEST2, cLOCKEDCHEST2, cBOSSCHEST2 };
const byte kBlocks[] = { cLOCKBLOCK, cBOSSLOCKBLOCK, cLOCKBLOCK2, cBOSSLOCKBLOCK2 };
const byte kMirrors[] = { cMIRROR, cMIRRORSLASH, cMIRRORBACKSLASH, cMAGICPRISM, cMAGICPRISM4 };
const byte kWater[] = { cWATER, cSHALLOWWATER };
const byte kSaves[] = { cSAVE, cSAVE2 };

#define IS(t, list) one_of(t, list, (int)sizeof(list))

const char *family(int t)
{
    return IS(t, kWarps) ? "Warp" : IS(t, kSecrets) ? "Step->Secrets" : IS(t, kSteps) ? "Step->Next" : IS(t, kDamage) ? "Damage"
         : IS(t, kConveyors) ? "Conveyor" : t == cGRAVE || t == cBSGRAVE ? "Grave" : q30_ctype_name(t);
}

// ---- fields -----------------------------------------------------------------------------------------------------

float width() { return 110.0f * zcui::scale(); }

struct Off                          // greyed out while 'off'
{
    const bool off;
    explicit Off(bool o) : off(o) { ImGui::BeginDisabled(off); }
    ~Off() { ImGui::EndDisabled(); }
};

struct Id
{
    explicit Id(int n) { ImGui::PushID(n); }
    ~Id() { ImGui::PopID(); }
};

void help(const char *text)
{
    if(!text || !text[0])
        return;

    ImGui::SameLine();
    ImGui::TextDisabled("(?)");

    if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled))
    {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

bool number(const char *label, int i, int lo, int hi, const char *h = NULL)
{
    int v = attr(i);
    ImGui::SetNextItemWidth(width());
    const bool ch = ImGui::InputInt(label, &v, 0, 0);

    if(ch)
        set_attr(i, v < lo ? lo : v > hi ? hi : v);

    help(h);
    return ch;
}

// With its four decimals.
bool real(const char *label, int i, double lo, double hi, const char *h = NULL)
{
    double d = g_wz.x.attributes[i] / 10000.0;
    ImGui::SetNextItemWidth(width());
    const bool ch = ImGui::InputDouble(label, &d, 0, 0, "%.4f");

    if(ch)
        g_wz.x.attributes[i] = (long)floor((d < lo ? lo : d > hi ? hi : d) * 10000.0 + 0.5);

    help(h);
    return ch;
}

const double MOST = 214748.3647;

void check(const char *label, int n, const char *h = NULL)
{
    bool on = flag(n);

    if(ImGui::Checkbox(label, &on))
        set_flag(n, on);

    help(h);
}

void bit(const char *label, long &v, int b)
{
    bool on = (v >> b & 1) != 0;

    if(ImGui::Checkbox(label, &on))
        v = on ? v | (long)(1u << b) : v & ~(long)(1u << b);
}

void named(const char *label, int list, int i, const char *h = NULL, int lo = -32768, int hi = 65535)
{
    int v = attr(i);

    if(zq_named_field(label, list, v, lo, hi))
        set_attr(i, v);

    help(h);
}

bool choice(const char *label, int &v, Names names, int count, const char *h = NULL)
{
    const int was = v;
    ImGui::SetNextItemWidth(width() * 2);

    if(ImGui::BeginCombo(label, v >= 0 && v < count ? names[v] : "?", ImGuiComboFlags_HeightLarge))
    {
        for(int k = 0; k < count; ++k)
            if(ImGui::Selectable(names[k], k == v))
                v = k;

        ImGui::EndCombo();
    }

    help(h);
    return v != was;
}

void choice_attr(const char *label, int i, Names names, int count, const char *h = NULL)
{
    int v = attr(i);

    if(choice(label, v, names, count, h))
        set_attr(i, v);
}

// One of a family's types.
void type_of(const char *label, const byte *types, int count)
{
    ImGui::SetNextItemWidth(width() * 2);

    if(ImGui::BeginCombo(label, q30_ctype_name(g_wz.x.type), ImGuiComboFlags_HeightLarge))
    {
        for(int k = 0; k < count; ++k)
            if(ImGui::Selectable(q30_ctype_name(types[k]), types[k] == g_wz.x.type))
                g_wz.x.type = types[k];

        ImGui::EndCombo();
    }

    help(q30_ctype_help(g_wz.x.type));
}

bool radio(const char *label, bool on, const char *h = NULL)
{
    const bool pressed = ImGui::RadioButton(label, on);
    help(h);
    return pressed && !on;
}

const char *const kDirs[9] =
{
    "Up", "Down", "Left", "Right", "Up-left", "Up-right", "Down-left", "Down-right", "Block"
};

// ---- parts several types have -----------------------------------------------------------------------------------

void sides()
{
    static const char *const l[4] = { "Can't use from top", "Can't use from bottom", "Can't use from left", "Can't use from right" };

    for(int q = 0; q < 4; ++q)
    {
        if(q % 2)
            ImGui::SameLine(width() * 2.4f);

        check(l[q], 9 + q);
    }
}

void buttons(const char *h)
{
    static const char *const l[8] = { "A", "B", "L", "R", "Ex1", "Ex2", "Ex3", "Ex4" };
    long v = attr(10);
    ImGui::SeparatorText("Buttons");

    for(int q = 0; q < 8; ++q)
    {
        if(q % 4)
            ImGui::SameLine(width() * 0.8f * (q % 4));

        bit(l[q], v, q);
    }

    help(h);
    set_attr(10, (int)v);
}

void prompt_combo(const char *label, int i, int which, const char *h)
{
    Id id(which);
    number(label, i, 0, MAXCOMBOS - 1);
    ImGui::SameLine();

    if(ImGui::Button("Pick..."))
        g_wz.pick = which;

    help(h);
}

// can_lock: there can be another one for while it is locked.
void prompts(bool can_lock, bool has_lock)
{
    bool on = flag(13);

    if(ImGui::Checkbox("Display Prompt", &on))
    {
        set_flag(13, on);

        if(on)
        {
            set_attr(16, 12);
            set_attr(17, -8);
        }
    }

    help("Displays a prompt combo when able to interact.");
    {
        Off off(!on);
        prompt_combo("Prompt Combo", 1, 1, "The combo to use for the prompt.");
        number("Prompt CSet", 12, 0, 13);
        number("Prompt X Offset", 16, -32768, 32767, "In pixels.");
        number("Prompt Y Offset", 17, -32768, 32767, "In pixels.");
    }

    if(!has_lock)
        return;

    ImGui::Separator();
    {
        Off off(!on || !can_lock);
        ImGui::Checkbox("Separate Locked Prompt", &g_wz.lock_prompt);
        help("Displays a separate prompt combo when unable to unlock.");
    }
    Off off(!on || !can_lock || !g_wz.lock_prompt);
    prompt_combo("Locked Prompt Combo", 2, 2, "The combo to use for the locked prompt.");
}

void state(const char *own, const char *h)
{
    if(radio(own, !flag(16), h))
        set_flag(16, false);

    if(radio("Ex State", flag(16), "Uses an ExtraState (0 to 31) instead of the standard screen state."))
        set_flag(16, true);

    ImGui::SameLine();
    Off off(!flag(16));
    number("##exstate", 13, 0, 31);
}

// level: 1 opens at once, 2 the boss key opens, 3 keys, items and counters do.
void locking(int level)
{
    {
        Off off(level < 3);
        check("Use Item", 1, "Allow an item in your inventory to unlock it.");
        {
            Off no_item(!flag(1));
            ImGui::Indent();
            check("Require Item (disables counters)", 2, "Only the required item can open this (instead of ALSO allowing a key/counter).");
            check("Consume Item", 5, "Consume the required item instead of simply requiring its presence.");
            named("Required Item", ZQN_ITEM, 8, "The item that can open it. It has to be equipment: other items aren't kept.", 0);
            ImGui::Unindent();
        }

        ImGui::SeparatorText("Counter");
        Off no_counter(flag(1) && flag(2));

        if(radio("Keys", !flag(4), "Use level or general keys."))
            set_flag(4, false);

        if(radio("Specified Counter:", flag(4), "Use a specified counter instead of keys."))
            set_flag(4, true);

        ImGui::SameLine();
        {
            Off keys(!flag(4));
            named("##counter", ZQN_COUNTER, 9, NULL, 0);
        }
        number("Amount", 0, 1, 65535, "The amount of keys/specified counter to cost.");
        Off keys(!flag(4));
        const int cost = flag(8) ? 1 : flag(6) ? 2 : 0;
        int to = cost;

        if(radio("Normal Cost", cost == 0, "Spend the specified cost to open, if you have enough."))
            to = 0;

        ImGui::SameLine();

        if(radio("No Drain", cost == 1, "Open if the specified cost is met, without spending."))
            to = 1;

        ImGui::SameLine();

        if(radio("Thief", cost == 2, "Spend the specified cost to open, if you have enough.\nIf you don't have enough, steal what you do have!"))
            to = 2;

        if(to != cost)
        {
            set_flag(8, to == 1);
            set_flag(6, to == 2);
        }
    }

    ImGui::Separator();
    named("Locked String", ZQN_STRING, 3, "The string to play when failing to open. Negative values are special, reading the string number from somewhere else.");
}

// What is left of a grass or bush, what it drops and how it sounds.
void cut(bool drops)
{
    static const char *const clips[4] = { "Bush Leaves", "Bush Leaves", "Flowers", "Grass" };
    const int deco = flag(10) ? 1 : flag(1) ? 2 : 0, drop = flag(11) ? 2 : flag(2) ? 1 : 0;
    int to = deco;
    ImGui::SeparatorText("Sprite");

    if(radio("Default Sprite", deco == 0, "Display default clippings."))
        to = 0;

    if(radio("Custom Clipping", deco == 1, "Which clipping sprite to display when broken."))
        to = 1;

    if(radio("Custom Sprite", deco == 2, "Which custom sprite to display when broken."))
        to = 2;

    if(to != deco)
    {
        set_flag(1, to != 0);
        set_flag(10, to == 1);
        set_attr(8, 0);
    }
    else if(deco == 1)
        choice_attr("Clipping", 8, clips, 4);
    else if(deco == 2)
        named("Sprite", ZQN_SPRITE, 8);

    if(drops)
    {
        ImGui::SeparatorText("Drops");
        to = drop;

        if(radio("Default Dropset", drop == 0, "Drop an item from the default dropset."))
            to = 0;

        if(radio("Custom Dropset", drop == 1, "Which dropset to drop an item from when broken."))
            to = 1;

        if(radio("Custom Item", drop == 2, "Which item to drop when broken."))
            to = 2;

        if(to != drop)
        {
            set_flag(2, to != 0);
            set_flag(11, to == 2);
            set_attr(9, 0);
        }
        else if(drop == 1)
            named("Dropset", ZQN_DROPSET, 9, NULL, 0);
        else if(drop == 2)
            named("Item", ZQN_ITEM, 9, NULL, 0);
    }

    ImGui::SeparatorText("SFX");

    if(radio("Default Cut SFX", !flag(3), "Play the default cut SFX."))
        set_flag(3, false);

    if(radio("Custom Cut SFX", flag(3), "What SFX to play when cut."))
        set_flag(3, true);

    if(flag(3))
        named("Cut Sound", ZQN_SOUND, 10);
}

void misc_weapon()
{
    check("Apply Misc Weapon Data", 10, "The 'Misc Weapon Data' will be applied to the weapon(s) after they are made.");
    ImGui::SameLine();

    if(ImGui::Button("Misc Weapon Data..."))
        g_wz.weapon(true);
}

bool players_weapon(int script_flag)
{
    const int w = attr(9);
    return w >= 31 && w <= 40 ? flag(script_flag) : w < wEnemyWeapons;
}

const char *whom(int script_flag)
{
    return !attr(9) ? NULL
         : players_weapon(script_flag) ? "This is an LWeapon (a player weapon), which means only enemies will be hit by the weapon - never the Hero."
         : "This is an EWeapon (an enemy weapon), which means only the Hero will be hit by the weapon - never enemies.";
}

const char *const kParentHelp = "The item ID to use as the 'parent item' of the weapon. Only used for LWeapons.\n"
                                "This affects various attributes of certain lweapons, such as a bomb's fuse.";

// ---- each type's own --------------------------------------------------------------------------------------------

void secrets()
{
    byte &t = g_wz.x.type;
    bool perm = t == cTRIGFLAG || t == cSTRIGFLAG, sens = t == cSTRIGNOFLAG || t == cSTRIGFLAG;
    bool ch = ImGui::Checkbox("Permanent", &perm);
    help("If checked, the combo will trigger secrets permanently.");
    ch |= ImGui::Checkbox("Sensitive", &sens);
    help("If checked, the combo will trigger even if barely touched.");

    if(ch)
        t = perm ? (sens ? cSTRIGFLAG : cTRIGFLAG) : sens ? cSTRIGNOFLAG : cTRIGNOFLAG;

    named("Trigger Sound", ZQN_SOUND, 8, "SFX to play when triggered.");
}

void steps()
{
    static const char *const l[4] = { "Standard", "Same", "All", "Copycat" };

    for(int q = 0; q < 4; ++q)
        if(radio(l[q], g_wz.x.type == kSteps[q], q30_ctype_help(kSteps[q])))
            g_wz.x.type = kSteps[q];

    ImGui::Separator();
    Off off(g_wz.x.type == cSTEPCOPY);
    named("Step Sound", ZQN_SOUND, 8, "SFX to play when stepped on.");
    named("Req. Item", ZQN_ITEM_OR_0, 9, "Item ID that must be owned in order to trigger.", 0);
    check("Heavy", 1, "Requires Heavy Boots to trigger.");
}

void statue()
{
    const bool armos = g_wz.x.type == cARMOS;
    const char *h = armos ? "The enemies to spawn. If both are set, one will be randomly chosen. If only one is set, it will be used.\n"
                            "If neither is set, uses the enemy flagged as 'Spawned by Armos'."
                          : "The enemies to spawn. If both are set, one will be randomly chosen. If only one is set, it will be used.\n"
                            "If neither is set, uses the enemy flagged as 'Spawned by Grave'.";
    named("Enemy 1", ZQN_ENEMY, 8, h, 0);
    named("Enemy 2", ZQN_ENEMY, 9, h, 0);

    if(armos)
    {
        Off off(flag(4));
        check("Large Enemy", 3, "If the specified enemy is larger than 1x1 tile, attempt to use armos combos that take up its size.");
    }
    else
    {
        bool next = g_wz.x.type == cBSGRAVE;

        if(ImGui::Checkbox("Next", &next))
            g_wz.x.type = next ? cBSGRAVE : cGRAVE;

        help("If the combo should become the next combo after spawning its enemy.");
    }

    check("Large Combo", 4, armos ? "Use the connected combos via the 'Large Combo' general feature as connected statues, spawning the enemy "
                                    "with its hitbox centered on the center of the 'Large Combo'."
                                  : "Use the connected combos via the 'Large Combo' general feature as connected graves, spawning the enemy "
                                    "with its hitbox centered on the center of the 'Large Combo'.");
}

void water_passive()
{
    check("Passive HP Mod", 2);
    Off off(!flag(2));
    number("HP Modification", 1, -214748, 214748, "How much HP should be modified by (negative for damage).");
    number("HP Delay", 9, 0, 255, "The number of frames between HP modifications.");

    // the item classes, "(None)" first
    char l[200];
    const int now = attr(10);
    snprintf(l, sizeof(l), "%s (%03d)", now ? q30_itemclass_name(now) : "(None)", now);
    ImGui::SetNextItemWidth(width() * 2);

    if(ImGui::BeginCombo("Req Itemclass", l, ImGuiComboFlags_HeightLarge))
    {
        const int n = q30_itemclass_count(true);

        for(int k = 0; k < n && k < 256; ++k)
        {
            const char *s = k ? q30_itemclass_name(k) : "(None)";

            if(!s[0] || s[0] == '-')
                continue;

            snprintf(l, sizeof(l), "%s (%03d)", s, k);

            if(ImGui::Selectable(l, k == now))
                set_attr(10, k);
        }

        ImGui::EndCombo();
    }

    help("The itemclass, if any, that will stop the HP modification if owned.");
    number("Req Item Level", 11, 1, 255, "The minimum level you must own of the 'Req Itemclass' for it to stop hp modification.");
    named("Mod SFX", ZQN_SOUND, 2, "The SFX played every 'HP Delay' frames the Hero is in the liquid.");
    check("Mod SFX Only if HP changed", 6, "Only play the HP Mod SFX when HP actually changes.");
    check("Rings affect HP Mod", 5, "Ring items' defense reduces damage from HP Mod.");
    check("Damage triggers hit anim", 7, "HP Mod Damage triggers the hit animation and invincibility frames.");
}

void water()
{
    if(ImGui::BeginTabBar("water"))
    {
        if(ImGui::BeginTabItem("Main"))
        {
            if(g_wz.x.type == cWATER)
            {
                static const char *const solid[3] = { "Solid is Solid", "Solid is Land", "Solid is Shallow" };
                static const char *const corner[4] = { "Top-left", "Bottom-left", "Top-right", "Bottom-right" };
                check("Is Lava", 1, "If a liquid is Lava, it uses a different drowning sprite, and only flippers with the 'Can Swim In Lava' flag set will apply.");
                int s = flag(4) ? 2 : flag(3) ? 1 : 0;

                if(choice("Solidity", s, solid, 3, "Whether solid areas of the combo are treated as solid, walkable land, or walkable shallow water."))
                {
                    set_flag(3, s == 1);
                    set_flag(4, s == 2);
                }

                long w = g_wz.x.walk;

                for(int q = 0; q < 4; ++q)
                {
                    static const int order[4] = { 0, 2, 1, 3 };

                    if(q % 2)
                        ImGui::SameLine(width() * 1.4f);

                    bit(corner[order[q]], w, order[q]);
                }

                help("The solid corners of the combo: solid walls, walkable land, or walkable shallow water, as chosen above.");
                g_wz.x.walk = (byte)w;
                number("Minimum Flipper Level", 8, 1, 255, "The minimum level flippers required to swim in the water. Flippers of lower level will have no effect.");
                number("Drown Damage", 0, -214748, 214748, "The amount of damage dealt when drowning, in HP points. If negative, drowning will heal the Hero.");
                named("Drown SFX", ZQN_SOUND, 12, "The SFX played when drowning.");
            }
            else
                named("Splash SFX", ZQN_SOUND, g_wz.old_shallow ? 8 : 13, "The SFX played when walking in.");

            named("Ripple Sprite", ZQN_SPRITE, 14, "The sprite used to display ripples in shallow liquid.", 0);
            ImGui::EndTabItem();
        }

        if(ImGui::BeginTabItem("Passive HP Mod"))
        {
            water_passive();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }
}

void damage()
{
    if(radio("Type-based Damage", !flag(1)))
        set_flag(1, false);

    ImGui::Indent();
    type_of("Type", kDamage, sizeof(kDamage));
    ImGui::Unindent();

    if(radio("Custom Damage", flag(1)))
        set_flag(1, true);

    ImGui::Indent();
    {
        Off off(!flag(1));
        real("Damage", 0, -MOST, MOST, "The amount of damage, in HP, to deal. Negative amounts heal.\n"
             "For healing, the lowest healing amount combo you are standing on takes effect.\n"
             "For damage, the greatest amount takes priority unless 'Quest->Options->Combos->Lesser Damage Combos Take Priority' is checked.");
    }
    ImGui::Unindent();
    check("No Knockback", 2, "Does not knock the Hero back when damaging them if checked. Otherwise, knocks the Hero in the direction opposite the one they face.");
}

void shooter()
{
    if(!ImGui::BeginTabBar("shooter"))
        return;

    if(ImGui::BeginTabItem("Weapon"))
    {
        named("Shot SFX", ZQN_SOUND, 8, "SFX to play when shooting a weapon.");
        named("Sprite", ZQN_SPRITE, 10, "The sprite of the spawned weapon.", 0);
        named("Weapon Type", ZQN_WEAPON, 9, "The LWeapon or EWeapon ID to be shot.", 0);

        if(const char *w = whom(5))
            ImGui::TextDisabled("(%s)", players_weapon(5) ? "the player's: it hits enemies" : "the enemies': it hits the Hero"), help(w);

        named("Parent Item", ZQN_ITEM_OR_0, 14, kParentHelp, 0);
        {
            Off off(flag(10));      // the misc weapon data has its own
            int slot = attr(13);
            const bool lw = players_weapon(5);

            if(zq_script_field("Script", lw ? ZQS_LWEAPON : ZQS_EWEAPON, slot))
                set_attr(13, slot);

            help("LWeapon or EWeapon script ID to attach to the fired weapons.\nNote that there is no way to supply InitD to such scripts.");
            ImGui::SeparatorText("Unblockable");
            static const char *const l[4] = { "Bypass 'Block' Defense", "Bypass 'Ignore' Defense", "Bypass enemy/Hero shield blocking", "Bypass Hero shield reflecting" };
            long u = attr(12);

            for(int q = 0; q < 4; ++q)
                bit(l[q], u, q);

            set_attr(12, (int)u);
        }
        ImGui::Separator();
        check("Insta-shot", 3, "Shoots when the timer starts, rather than ends.");
        check("Custom Weapons are LWeapons", 5, "If a 'Custom Weapon' ID is used, it will be treated as an LWeapon with this checked, and an EWeapon otherwise.");
        check("Auto-rotate sprite", 6, "Attempt to rotate the sprite to match the weapon's angle.");
        check("Boss Fireball", 8, "If a fireball weapon type is used, it will be considered a 'boss' fireball.");
        ImGui::EndTabItem();
    }

    if(ImGui::BeginTabItem("Shots"))
    {
        number("Damage", 18, -32768, 32767, "The damage of the spawned weapon.");
        real("Step Speed", 2, -MOST, MOST, "The speed of the weapon, in 100ths px/frame.");
        const char *rates = "The fire rates of the shooter. If 2 different rates are given, the rate will vary randomly between the 2 rates.\n"
                            "If both rates are '0', the shooter will not fire (unless triggered via the Triggers tab's 'ComboType Effects').";
        number("Min Rate", 16, 0, 32767, rates);
        number("Max Rate", 17, 0, 32767, rates);
        check("Stop Proximity", 4, "If enabled, the shooter will stop shooting when the Hero is within this distance (in pixels) of the combo.");
        ImGui::SameLine();
        {
            Off off(!flag(4));
            real("##prox", 1, 0, MOST);
        }
        check("Invert Prox", 9, "If checked, the shooter will only shoot when the Hero is closer, rather than farther.");
        ImGui::Separator();
        check("Multishot", 7, "Shoot more than one projectile.");
        {
            Off off(!flag(7));
            number("Shot Count", 11, 2, 255, "How many shots to shoot, if Multishot is enabled.");
            real("Shot Spread", 3, 0, 359.9999, "Angle in degrees between shots, if Multishot is enabled.");
        }
        ImGui::Separator();
        misc_weapon();
        ImGui::EndTabItem();
    }

    if(ImGui::BeginTabItem("Aim"))
    {
        static const char *const l[5] = { "Direction", "Angle", "Aimed 4-Dir", "Aimed 8-Dir", "Aimed 360" };
        static const char *const h[5] = { "The direction to shoot in.", "The angle to shoot in.", "Aim 4-directionally at the Hero.",
                                          "Aim 8-directionally at the Hero.", "Aim angularly at the Hero." };
        const int aim = !flag(1) ? 0 : attr(0) >= 0 ? 1 : attr(0) >= -3 ? 1 - attr(0) : 2;

        for(int q = 0; q < 5; ++q)
        {
            if(radio(l[q], aim == q, h[q]))
            {
                set_flag(1, q != 0);
                set_attr(0, q < 2 ? 0 : 1 - q);
            }

            if(q == 0 && aim == 0)
                choice_attr("##dir", 0, kDirs, 8);

            if(q == 1 && aim == 1)
                real("Degrees", 0, 0, 359.9999);
        }

        ImGui::EndTabItem();
    }

    ImGui::EndTabBar();
}

void step_weapon()
{
    named("SFX", ZQN_SOUND, 8, "SFX to play when activated.");
    check("Landmine (Step->Weapon)", 1, "Spawns a weapon when triggered, and by default advances to the next combo in the combo list.");
    Off off(!flag(1));
    named("Weapon Sprite", ZQN_SPRITE, 11, "The sprite of the spawned weapon.", 0);
    named("Weapon Type", ZQN_WEAPON, 9, "The LWeapon or EWeapon ID to be shot.", 0);

    if(const char *w = whom(2))
        ImGui::TextDisabled("(%s)", players_weapon(2) ? "the player's: it hits enemies" : "the enemies': it hits the Hero"), help(w);

    choice_attr("Weapon Dir", 10, kDirs, 8, "The direction for the weapon to shoot.");
    named("Parent Item", ZQN_ITEM_OR_0, 12, kParentHelp, 0);
    number("Damage", 0, 1, 214748, "The damage of the spawned weapon.");
    check("Script Weapon IDs spawn LWeapons", 2, "Script weapon IDs for 'Weapon Type' are EWeapons by default; if checked, they will be LWeapons instead.");
    check("Don't Advance", 3, "If checked, the combo will not advance to the next combo when triggered. This may cause the landmine to trigger multiple times in a row.");
    check("Direct Damage Script LW / Sparkles", 4, "If the weapon type is a Script weapon and 'Script Weapon IDs spawn LWeapons' is checked, or the weapon "
          "type is a sparkle type, it will immediately damage the Hero (knocking them back none).");
    misc_weapon();
}

void torch()
{
    static const char *const shapes[3] = { "Circle", "Lamp Cone", "Square" };
    number("Size", 8, 0, 255, "The size in pixels of the light area. Acts as a radius for most shapes.");
    choice_attr("Shape", 9, shapes, 3, "The shape to cast light in.");
    choice_attr("Direction", 10, kDirs, 8, "The direction to cast light in, if the shape is directional (like a cone). Also determines the direction of the Offset.");
    number("Offset", 11, -255, 255, "An offset for the source of the light, in pixels.\nPositive offsets are in the specified direction, negative offsets are in the opposite Direction.");
}

void mirror()
{
    if(g_wz.x.type == Q30C_MIRRORNEW)
    {
        ImGui::SeparatorText("What comes facing...");

        for(int q = 0; q < 8; ++q)
        {
            Id id(q);
            char l[60];
            snprintf(l, sizeof(l), "%s Reflect", kDirs[q]);
            choice_attr(l, 8 + q, kDirs, 9, "Weapons/light beams facing this way will move in the direction chosen.");
        }
    }

    static const char *const types[23] =
    {
        "Rock", "Arrow", "Boomerang", "Fireball", "Sword / Beam", "Magic", "Flame", "Script (all)", "Fireball 2", "Light Beam",
        "Script 1", "Script 2", "Script 3", "Script 4", "Script 5", "Script 6", "Script 7", "Script 8", "Script 9", "Script 10",
        "Flame 2", "LW Wind", "EW Wind"
    };
    ImGui::SeparatorText("Weapons to reflect");
    help("These weapons will be reflected. If none are checked, all weapons will be reflected.");

    if(ImGui::BeginTable("types", 3, ImGuiTableFlags_SizingStretchSame))
    {
        for(int q = 0; q < 23; ++q)
        {
            ImGui::TableNextColumn();
            Off off(q == 2);        // (3.0 can't yet)
            bit(types[q], g_wz.x.attributes[0], q);
        }

        ImGui::EndTable();
    }
}

void ice()
{
    check("Slides Blocks", 1, "Pushable blocks pushed onto this combo will slide past it, if nothing blocks their way.");
    check("Slides Hero", 2, "The Hero will slip and slide on the ice. Requires Newer Hero Movement.");
    Off off(!flag(2));
    number("Start Speed Percentage", 8, 0, 255, "The percentage of the Hero's movement speed to carry onto the ice when first stepping onto it.");
    number("Entry Leeway Frames", 9, 0, 255, "For this many frames after entering the ice, the Hero will have additional traction. The traction gradually decreases over time until the frames are up.");
    real("Acceleration", 0, 0, MOST, "Speed gained when holding a direction, in pixels per frame.");
    real("Deceleration", 1, 0, MOST, "Speed lost when not holding a direction, in pixels per frame.");
    real("Max Speed", 2, 0, MOST, "The highest speed that can be reached, in pixels per frame.");
}

void conveyor()
{
    if(radio("Type-based Movement", !flag(2)))
        set_flag(2, false);

    ImGui::Indent();
    type_of("Type", kConveyors, sizeof(kConveyors));
    ImGui::Unindent();

    if(radio("Custom Movement", flag(2)))
        set_flag(2, true);

    ImGui::Indent();
    {
        Off off(!flag(2));
        real("X Speed", 0, -MOST, MOST, "Pixels moved in the X direction per rate frames.");
        real("Y Speed", 1, -MOST, MOST, "Pixels moved in the Y direction per rate frames.");
        number("Rate", 8, 0, 255, "Every this many frames the conveyor moves by the set speeds.\nIf set to 0, acts as if set to 1.");
    }
    ImGui::Unindent();
    ImGui::Separator();
    check("Stunned while moving", 1, "While the conveyor is moving the Hero, they are 'stunned'.");
    check("Force Dir", 3, "Forces the Hero to face in the conveyor's direction.");
    check("Smart Corners", 4, "Uses the half-combo-grid to help avoid getting stuck on corners.");
    check("Heavy Boots Disable", 5, "If the Hero has boots with the 'heavy' flag, the conveyor will not push them.");
    check("Force Walk", 6, "The Hero will walk the speed/dir of the conveyor, unable to walk against it. Requires Newer Hero Movement.");
    check("Affects sprites in the air", 7, "Moves sprites that are in the z-axis.");
}

void grass()
{
    cut(true);
    named("Walk SFX", ZQN_SOUND, 11, "The SFX to play when the Hero walks through this combo. If 0, no sound is played.");
    named("Grass Sprite", ZQN_SPRITE, 14, "The sprite used to display when walking through tall grass.", 0);
}

int chest_level() { const int t = g_wz.x.type; return t == cCHEST ? 1 : t == cBOSSCHEST ? 2 : t == cLOCKEDCHEST ? 3 : 0; }
int block_level() { const int t = g_wz.x.type; return t == cBOSSLOCKBLOCK ? 2 : t == cLOCKBLOCK ? 3 : 0; }

void content()
{
    static const char *const l[9] =
    {
        "Screen Catchall ('Special Item')", "Screen->D[0]", "Screen->D[1]", "Screen->D[2]", "Screen->D[3]", "Screen->D[4]",
        "Screen->D[5]", "Screen->D[6]", "Screen->D[7]"
    };
    const bool own = attr(18) >= 0;

    if(radio("Variable Content", !own, "Which value to use as an item for the chest to contain."))
        set_attr(18, -1);

    if(radio("Specific Item", own, "Which item to put in the chest."))
        set_attr(18, 0);

    if(attr(18) < 0)
    {
        int k = attr(18) == -1 ? 0 : attr(18) <= -10 && attr(18) >= -17 ? -9 - attr(18) : -1;

        if(choice("Contains", k, l, 9))
            set_attr(18, k ? -9 - k : -1);
    }
    else
        named("Item", ZQN_ITEM, 18, NULL, 0);
}

void chest(bool block)
{
    const int level = block ? block_level() : chest_level();
    const char *who = block ? "Block" : "Chest";
    type_of("Type", block ? kBlocks : kChests, block ? sizeof(kBlocks) : sizeof(kChests));

    if(!ImGui::BeginTabBar("chest"))
        return;

    if(ImGui::BeginTabItem("State"))
    {
        state(block ? "Block State" : "Chest State", block ? "Block will use the standard 'Lockblock'/'Boss Block' screen state."
                                                           : "Chest will use the standard 'Chest'/'Locked Chest'/'Boss Chest' screen state.");

        if(!block)
        {
            Off off(level < 1);
            check("Use Special Item State", 7, "Link the contained item to 'Special Item' screen state.\n"
                  "This means that picking up the item will count as collecting the screen's Special Item.\n"
                  "This does NOT make the chest contain the item set in Screen Data - see the Content tab for that.");
        }

        ImGui::EndTabItem();
    }

    ImGui::BeginDisabled(level < 1);

    if(ImGui::BeginTabItem("Opening"))
    {
        sides();
        buttons(block ? "Which buttons should interact with the lockblock?\nIf no buttons are selected, walking into it will interact with it."
                      : "Which buttons should interact with the chest?\nIf no buttons are selected, walking into the chest will interact with it.");
        named(block ? "Unlock SFX" : "Open SFX", ZQN_SOUND, 11, "The sound to play when it opens.");
        ImGui::EndTabItem();
    }

    if(!block && ImGui::BeginTabItem("Content"))
    {
        content();
        ImGui::EndTabItem();
    }

    if(ImGui::BeginTabItem("Prompts"))
    {
        prompts(level > 1, true);
        ImGui::EndTabItem();
    }

    ImGui::EndDisabled();
    ImGui::BeginDisabled(level < 2);

    if(ImGui::BeginTabItem("Locking"))
    {
        locking(level);
        ImGui::EndTabItem();
    }

    ImGui::EndDisabled();
    ImGui::EndTabBar();

    if(level < 1)
        ImGui::TextDisabled("(%s types with a (Secrets) after them have a state only.)", who);
}

void sign()
{
    if(!ImGui::BeginTabBar("sign"))
        return;

    if(ImGui::BeginTabItem("String"))
    {
        named("String", ZQN_STRING, 0, "The string to play. Negative values are special, reading the string number from somewhere else.");
        ImGui::EndTabItem();
    }

    if(ImGui::BeginTabItem("Reading"))
    {
        sides();
        buttons("Which buttons should interact with the signpost?\nIf no buttons are selected, walking into it will interact with it.");
        ImGui::EndTabItem();
    }

    if(ImGui::BeginTabItem("Prompts"))
    {
        prompts(false, false);
        ImGui::EndTabItem();
    }

    ImGui::EndTabBar();
}

void crumble()
{
    static const char *const l[3] = { "Reset", "Cumulative", "Inevitable" };
    static const char *const h[3] = { "Timer resets when stepped off of, can also change combo.",
                                      "Timer does not reset, just pauses when stepped off of.", "Timer keeps going even if stepped off of." };
    const int t = attr(8);
    choice_attr("Crumble Type", 8, l, 3, t >= 0 && t < 3 ? h[t] : NULL);
    check("Continuous", 1, "If the next combo is a Crumbling combo of the 'Inevitable' type, it will continue crumbling automatically.");
    number("Crumble Sensitivity", 9, 0, 255, "This many pixels of leeway are given. 0 = fully sensitive.\nIf leeway exceeds combo/ffc size, no crumbling will occur.");
    number("Crumble Time", 16, 0, 32767, "The time, in frames, before the combo crumbles into the next combo in the combo list.");
    Off off(attr(8) != 0);
    number("Reset Change", 17, -32768, 32767, "If non-zero, the combo will change by this amount (ex. 1 = Next, -1 = Prev) when the Hero steps off of the "
           "combo before it finishes crumbling. (Might be used to reset a crumble animation)");
}

void defaults(bool all);

void cutscene_effect()
{
    static const char *const kinds[2] = { "Player Walk", "Camera" };
    int k = attr(8);

    if(choice("Effect", k, kinds, 2, k == 1
              ? "The camera pans to center on this combo's position (when triggered via '->ComboType Effects').\n"
                "Triggers 'ComboType Causes->' when the camera finishes moving.\nOnly has a visible effect inside scrolling regions large enough for the viewport to move."
              : "The player auto-walks to the destination (when triggered via '->ComboType Effects').\nTriggers 'ComboType Causes->' when the player "
                "finishes the auto-walk (at the destination, or at the edge of the screen).\nThe player will walk ignoring solidity and most combo types. Requires 'Newer Hero Movement'."))
    {
        set_attr(8, k);
        defaults(false);
    }

    ImGui::Separator();

    if(k != 1)
    {
        static const char *const from[3] = { "Absolute", "Relative to Combo", "Relative to Player" };
        int f = flag(1) ? 1 : flag(2) ? 2 : 0;
        real("Dest X", 0, -MOST, MOST, "The X position the player will walk to.");
        real("Dest Y", 1, -MOST, MOST, "The Y position the player will walk to.");

        if(choice("Dest Position", f, from, 3, "If the 'Dest X'/'Dest Y' are Absolute within the region, Relative to the Combo's position, or Relative to the Player's current position."))
        {
            set_flag(1, f == 1);
            set_flag(2, f == 2);
        }

        real("Move Speed", 2, 0, MOST, "The speed the player will move at, in pixels per frame. If '0', the player will use their normal step speed.");
        return;
    }

    static const char *const to[5] = { "Relative to Combo", "Relative to Hero", "Relative to Viewport", "Absolute", "Return To Hero" };
    static const char *const to_help[5] =
    {
        "Position is an offset from centered on this combo.",
        "Position is an offset from centered on the Hero's position when the effect triggers. Does NOT follow the Hero if they continue to move!",
        "Position is an offset from the current viewport.", "Position is an absolute coordinate in the region.",
        "Position is unused, camera returns to following the Hero."
    };
    static const char *const ease[8] = { "Linear", "EaseIn", "EaseOut", "EaseInOut", "Smoothstep", "Smootherstep", "EaseOutCubic", "EaseOutBack" };
    static const char *const when[3] = { "On Finish", "Before Return", "Before Idle" };
    const int t = attr(3);
    const bool home = t == 4;
    choice_attr("Subtype", 3, to, 5, t >= 0 && t < 5 ? to_help[t] : NULL);
    {
        Off off(home);
        real("X Position", 4, -MOST, MOST, "The X target, as determined by Subtype.");
        real("Y Position", 5, -MOST, MOST, "The Y target, as determined by Subtype.");
    }
    real("Speed (px/frame)", 0, 0, MOST, "How fast the camera moves toward the target, in pixels per frame. Must be greater than 0.");
    real("Idle time (frames)", 1, 0, MOST, "How many frames the camera waits at the target before finishing (or, if 'Return to Hero' is set, before panning back). '0' means no wait.");
    choice_attr("Interpolation", 2, ease, 8, "The easing curve for the camera's movement. 'Linear' moves at a constant speed; the 'Ease' options accelerate and/or decelerate; "
                "'EaseOutBack' overshoots the target slightly before settling.");
    choice_attr("Causes Mode", 6, when, 3, "When 'ComboType Causes->' triggers: when the entire effect ends, after the idle frames and before 'Return to Hero', or after the pan and before the idle frames.");
    check("Freeze", 1, "If checked, the game is frozen (the Hero, enemies, etc. stop) while the camera effect runs, and unfreezes once it finishes.");
    Off off(home);
    check("Return to Hero", 2, "If checked, after reaching the target (and waiting out any 'Idle time'), the camera pans back to the Hero before finishing. "
          "Otherwise it stays at the target, and you can use a second Camera combo to move it again.");
}

void cutscene()
{
    static const char *const l[18] =
    {
        "Up", "Down", "Left", "Right", "A", "B", "Start", "L", "R", "Map", "Ex1", "Ex2", "Ex3", "Ex4", "StickUp", "StickDown", "StickLeft", "StickRight"
    };
    check("End Cutscene", 1, "If checked, triggering this combo with ComboType Effects will end any active cutscene.");
    Off off(flag(1));
    check("Disable F6", 2, "The cutscene activated by this combo will not allow F6.");
    named("Error SFX", ZQN_SOUND, 8, "The SFX to play when pressing a disabled button.");
    ImGui::SeparatorText("Allowed Buttons");
    help("The following buttons will be ALLOWED during the cutscene.");

    if(ImGui::BeginTable("btns", 4, ImGuiTableFlags_SizingStretchSame))
    {
        for(int q = 0; q < 18; ++q)
        {
            ImGui::TableNextColumn();
            bit(l[q], g_wz.x.attributes[0], q);
        }

        ImGui::EndTable();
    }
}

void slope()
{
    static const char *const l[4] = { "X Offset 1", "Y Offset 1", "X Offset 2", "Y Offset 2" };

    for(int q = 0; q < 4; ++q)
        number(l[q], 16 + q, -32768, 32767, "The starting and ending X,Y points of the slope line, as offsets from the top-left of the combo.");

    real("Slipperiness", 0, -MOST, MOST, "Pixels per frame to slide down the slope in sideview.");
    int x1 = attr(16), y1 = attr(17), x2 = attr(18), y2 = attr(19);
    const int w = abs(x1 - x2), h = abs(y1 - y2);
    const bool up = (y1 < y2) != (x1 < x2);
    ImGui::SeparatorText("Preset Slopes");

    if(ImGui::Button("1x1"))
    {
        const bool lr = x1 < x2, tb = y1 < y2;
        x1 = lr ? 0 : 15;
        x2 = lr ? 15 : 0;
        y1 = tb ? 0 : 15;
        y2 = tb ? 15 : 0;
    }

    ImGui::SameLine();

    if(ImGui::Button("DownSlope") && up)
        std::swap(y1, y2);

    ImGui::SameLine();

    if(ImGui::Button("UpSlope") && !up)
        std::swap(y1, y2);

    ImGui::SeparatorText("Aligns");
    static const char *const a[4] = { "TopLeft", "TopRight", "BottomLeft", "BottomRight" };

    for(int q = 0; q < 4; ++q)
    {
        if(q)
            ImGui::SameLine();

        if(ImGui::Button(a[q]))
        {
            const int left = q & 1 ? 15 - w : 0, top = q & 2 ? 15 - h : 0;
            x1 = left;
            x2 = left + w;
            y1 = up ? top + h : top;
            y2 = up ? top : top + h;
        }
    }

    set_attr(16, x1);
    set_attr(17, y1);
    set_attr(18, x2);
    set_attr(19, y2);
}

void save_point()
{
    static const char *const l[2] = { "Heal HP to %", "Heal MP to %" };
    static const char *const h[2] = { "Heals the player to the specified percentage of their HP, if their HP was less than that amount.",
                                      "Heals the player to the specified percentage of their MP, if their MP was less than that amount." };

    for(int q = 0; q < 2; ++q)
    {
        Id id(q);
        check(l[q], 1 + q, h[q]);
        ImGui::SameLine(width() * 2);
        Off off(!flag(1 + q));
        number("##percent", 8 + q, 0, 100);
    }

    bool quit = g_wz.x.type == cSAVE2;

    if(ImGui::Checkbox("Default 'Save+Quit' Menu", &quit))
        g_wz.x.type = quit ? cSAVE2 : cSAVE;

    help("Determines which save menu to display, if 'Save Menu' is set to [Default].");
    named("Save Menu", ZQN_SAVE_MENU, 10, "Which save menu to display when activated.", 0);
}

void body()
{
    const int t = g_wz.x.type;

    if(IS(t, kWarps))
    {
        type_of("Type", kWarps, sizeof(kWarps));
        named("Warp Sound", ZQN_SOUND, 8, "SFX to play during the warp.");
    }
    else if(IS(t, kSecrets)) secrets();
    else if(IS(t, kSteps)) steps();
    else if(IS(t, kStatues)) statue();
    else if(IS(t, kWater)) water();
    else if(IS(t, kDamage)) damage();
    else if(IS(t, kConveyors)) conveyor();
    else if(IS(t, kGrass)) grass();
    else if(IS(t, kBushes)) cut(true);
    else if(t == cSLASHNEXT) cut(false);
    else if(IS(t, kChests)) chest(false);
    else if(IS(t, kBlocks)) chest(true);
    else if(IS(t, kMirrors) || t == Q30C_MIRRORNEW) mirror();
    else if(IS(t, kSaves)) save_point();
    else if(t == Q30C_SHOOTER) shooter();
    else if(t == Q30C_STEPSFX) step_weapon();
    else if(t == Q30C_TORCH) torch();
    else if(t == Q30C_ICY) ice();
    else if(t == Q30C_SIGNPOST) sign();
    else if(t == Q30C_CRUMBLE) crumble();
    else if(t == Q30C_CUTSCENEEFFECT) cutscene_effect();
    else if(t == Q30C_CUTSCENETRIG) cutscene();
    else if(t == Q30C_SLOPE) slope();
}

// ---- opening, defaults and OK -----------------------------------------------------------------------------------

// What 3.0's window sets as it opens.
void begin()
{
    const int t = g_wz.x.type;

    if(t == cWATER && attr(8) < 1)
        set_attr(8, 1);

    if(IS(t, kWater) && attr(11) < 1)
        set_attr(11, 1);

    if(IS(t, kStatues))
    {
        if(!flag(1))
            set_attr(8, 0);

        if(!flag(1) || !flag(2))
            set_attr(9, 0);
    }

    if(t == Q30C_SHOOTER)
    {
        if(!flag(2))
            set_attr(17, attr(16));

        if(attr(11) < 2)
            set_attr(11, 2);

        if(attr(1) < 0)
            set_attr(1, 0);
    }

    if(t == Q30C_STEPSFX && attr(0) < 1)
        set_attr(0, 4);

    if(t == Q30C_SLOPE)
        g_wz.x.walk &= 0xF0;

    g_wz.lock_prompt = (chest_level() > 1 || block_level() > 1) && flag(13) && attr(2);
}

// 3.0's defaults for the type: of the whole combo, or of its attributes and flags.
void defaults(bool all)
{
    Q30Combo &x = g_wz.x;
    const byte t = x.type;
    const int effect = attr(8);

    if(all)
    {
        x = Q30Combo();
        x.type = t;
        memset(&g_wz.c, 0, sizeof(g_wz.c));
    }
    else
    {
        memset(x.attributes, 0, sizeof(x.attributes));
        x.usrflags = 0;
    }

    if(t == Q30C_SLOPE)
    {
        set_attr(16, 15);
        set_attr(19, 15);
    }
    else if(t == cWATER)
        set_attr(0, 4);
    else if(t == Q30C_SHOOTER)
    {
        set_attr(9, ewArrow);
        set_attr(10, 19);
        set_attr(16, 60);
        set_attr(18, 2);
        set_attr(0, -1);
        set_attr(1, 4);
        set_attr(2, 200);
        x.usrflags = 0x9;
    }
    else if(t == Q30C_STEPSFX)
    {
        set_attr(9, ewBomb);
        set_attr(11, 76);
        set_attr(0, 4);
        x.usrflags = 0x1;
    }
    else if(t == Q30C_TORCH)
        set_attr(8, 32);
    else if(t == Q30C_MIRRORNEW)
        for(int q = 0; q < 8; ++q)
            set_attr(8 + q, q);
    else if(t == Q30C_CRUMBLE)
        set_attr(16, 45);
    else if(t == Q30C_ICY)
    {
        x.usrflags = 0x3;
        set_attr(8, 75);
        set_attr(9, 15);
        x.attributes[0] = 400;
        x.attributes[1] = 200;
        x.attributes[2] = 15000;
    }
    else if(chest_level())
    {
        set_attr(0, t == cLOCKEDCHEST ? 1 : 0);
        set_attr(10, 1);
        set_attr(18, -1);
        x.usrflags = 0xD40;         // the item's state, and from below only

        if(all)
            x.flag = 10;            // upstream's mfARMOS_ITEM
    }
    else if(block_level())
    {
        set_attr(0, t == cLOCKBLOCK ? 1 : 0);
        set_attr(11, WAV_DOOR);
    }
    else if(t == Q30C_CUTSCENEEFFECT)
    {
        set_attr(8, effect == 1 ? 1 : 0);
        x.usrflags = effect == 1 ? 0x3 : 0x1;

        if(effect == 1)
            set_attr(0, 2);
    }
    else if(IS(t, kSaves))
    {
        set_attr(8, 100);
        set_attr(9, 100);
        x.usrflags = 0x3;
    }

    begin();
}

void clear_prompts(int level)
{
    if(!flag(13) || level < 1)
    {
        set_attr(1, 0);
        set_attr(12, 0);
        set_attr(16, 12);
        set_attr(17, -8);
    }

    if(!flag(13) || level < 2 || !g_wz.lock_prompt)
        set_attr(2, 0);
}

void clear_locks(int level)
{
    if(!flag(16))
        set_attr(13, 0);

    clear_prompts(level);
    const bool item = level == 3 && flag(1), counter = level == 3 && !(item && flag(2));

    if(!item)
    {
        set_flag(2, false);
        set_flag(5, false);
        set_attr(8, 0);
    }

    if(!counter)
    {
        set_flag(4, false);
        set_attr(0, 0);
    }
    else if(attr(0) < 1)
        set_attr(0, 1);

    if(!flag(4))
    {
        set_attr(9, 0);
        set_flag(8, false);
        set_flag(6, false);
    }
}

// OK: what the choices leave without a meaning goes, or stays as it was where 3.0 leaves it.
void finish()
{
    Q30Combo &x = g_wz.x;
    const Q30Combo &was = g_wz.was;
    const int t = x.type;

    if(t == cSTEPCOPY)
    {
        const bool same = was.type == cSTEPCOPY;
        x.attributes[8] = same ? was.attributes[8] : 0;
        x.attributes[9] = same ? was.attributes[9] : 0;

        if(same)
            x.usrflags = was.usrflags;
        else
            set_flag(1, false);
    }
    else if(IS(t, kWater) && !flag(2))
    {
        static const int own[5] = { 9, 10, 11, 1, 2 };
        const bool had = (was.usrflags & 2) != 0;

        for(int q = 0; q < 5; ++q)
            x.attributes[own[q]] = had ? 0 : was.attributes[own[q]];

        if(!had)
            x.usrflags = (x.usrflags & ~0x70u) | (was.usrflags & 0x70u);
    }
    else if(IS(t, kStatues))
    {
        if(attr(8) == attr(9))
            set_attr(9, 0);

        if(!attr(8))
        {
            std::swap(x.attributes[8], x.attributes[9]);
        }

        const bool one = attr(8) != 0, two = attr(9) != 0;
        set_flag(1, one);
        set_flag(2, two);

        if(!one)
            x.attributes[8] = was.usrflags & 1 ? 0 : was.attributes[8];

        if(!two)
            x.attributes[9] = was.usrflags & 2 ? 0 : was.attributes[9];
    }
    else if(t == Q30C_SHOOTER)
    {
        const bool two = attr(16) != attr(17);
        set_flag(2, two);

        if(two && attr(17) < attr(16))
            std::swap(x.attributes[16], x.attributes[17]);
        else if(!two)
            x.attributes[17] = was.usrflags & 2 ? 0 : was.attributes[17];

        if(!flag(4))
            x.attributes[1] = was.usrflags & 8 ? 0 : was.attributes[1];

        if(!flag(7))
        {
            const bool had = (was.usrflags & 0x40) != 0;
            x.attributes[3] = had ? 0 : was.attributes[3];
            x.attributes[11] = had ? 0 : was.attributes[11];
        }

        if(flag(10))
            x.attributes[12] = x.attributes[13] = 0;
    }
    else if(IS(t, kGrass) || IS(t, kBushes) || t == cSLASHNEXT)
    {
        if(!flag(1))
            set_attr(8, 0);

        if(t != cSLASHNEXT && !flag(2))
            set_attr(9, 0);

        if(!flag(3))
            set_attr(10, 0);
    }
    else if(IS(t, kChests))
        clear_locks(chest_level());
    else if(IS(t, kBlocks))
        clear_locks(block_level());
    else if(t == Q30C_SIGNPOST)
        clear_prompts(1);
    else if(t == Q30C_CUTSCENETRIG && flag(1))
    {
        x.attributes[0] = x.attributes[8] = 0;
        set_flag(2, false);
    }
    else if(t == Q30C_CRUMBLE && attr(8) != 0 && was.attributes[8] / 10000 == 0)
        set_attr(17, 0);
    else if(t == Q30C_ICY && !flag(2) && (was.usrflags & 2))
    {
        static const int own[5] = { 8, 9, 0, 1, 2 };

        for(int q = 0; q < 5; ++q)
            x.attributes[own[q]] = 0;
    }
    else if(t == Q30C_CUTSCENEEFFECT && attr(8) == 1 && attr(3) == 4)
    {
        x.attributes[4] = x.attributes[5] = 0;
        set_flag(2, true);
    }
    else if(IS(t, kSaves))
    {
        if(!flag(1))
            set_attr(8, 0);

        if(!flag(2))
            set_attr(9, 0);
    }
}

} // namespace

bool zq_combo_wizard_has(int t)
{
    return IS(t, kWarps) || IS(t, kSecrets) || IS(t, kSteps) || IS(t, kDamage) || IS(t, kConveyors) || IS(t, kStatues)
        || IS(t, kGrass) || IS(t, kBushes) || IS(t, kChests) || IS(t, kBlocks) || IS(t, kMirrors) || IS(t, kWater) || IS(t, kSaves)
        || t == cSLASHNEXT || t == Q30C_SHOOTER || t == Q30C_STEPSFX || t == Q30C_TORCH || t == Q30C_MIRRORNEW || t == Q30C_CRUMBLE
        || t == Q30C_ICY || t == Q30C_SIGNPOST || t == Q30C_CUTSCENEEFFECT || t == Q30C_CUTSCENETRIG || t == Q30C_SLOPE;
}

void zq_combo_wizard_open(const Q30Combo &x, const newcombo &c, bool old_shallow, void (*weapon)(bool))
{
    g_wz.x = g_wz.was = x;
    g_wz.c = c;
    g_wz.old_shallow = old_shallow;
    g_wz.weapon = weapon;
    g_wz.pick = 0;
    g_wz.shown = true;
    begin();
}

bool zq_combo_wizard_shown() { return g_wz.shown; }
const Q30Combo &zq_combo_wizard_combo() { return g_wz.x; }
Q30WeaponData &zq_combo_wizard_weapon() { return g_wz.x.misc_weap; }

bool zq_combo_wizard_window(Q30Combo &x, newcombo &c)
{
    if(!g_wz.shown)
        return false;

    const char *const id = "Combo Wizard###cmbwizard";

    if(!ImGui::IsPopupOpen(id))             // (also after a combo was picked)
        ImGui::OpenPopup(id);

    const float sc = zcui::scale();
    char title[200];
    snprintf(title, sizeof(title), "Combo Wizard (%s)###cmbwizard", family(g_wz.x.type));
    ImGui::SetNextWindowSize(ImVec2(620 * sc, 560 * sc), ImGuiCond_Appearing);
    bool open = true, ok = false;

    if(!ImGui::BeginPopupModal(title, &open, ImGuiWindowFlags_NoSavedSettings))
        return false;

    const float bottom = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;

    if(ImGui::BeginChild("wzbody", ImVec2(0, -bottom)))
        body();

    ImGui::EndChild();
    g_wz.weapon(false);
    const ImVec2 size(90 * sc, 0);

    if(ImGui::Button("OK", size))
    {
        finish();
        x = g_wz.x;
        c = g_wz.c;
        ok = true;
        open = false;
    }

    ImGui::SameLine();

    if(ImGui::Button("Default...", size))
        ImGui::OpenPopup("wzdefault");

    ImGui::SameLine();

    if(ImGui::Button("Cancel", size))
        open = false;

    if(ImGui::BeginPopup("wzdefault"))
    {
        ImGui::TextUnformatted("Reset the combo to default?");

        if(ImGui::Selectable("Whole combo"))
            defaults(true);

        if(ImGui::Selectable("Only attributes/flags"))
            defaults(false);

        ImGui::EndPopup();
    }

    if(zq_modal_escape(g_wz.busy))
        open = false;

    if(!open)
    {
        g_wz.shown = false;
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
    return ok;
}

bool zq_combo_wizard_picks(int &combo, int &cset)
{
    if(!g_wz.shown || !g_wz.pick)
        return false;

    combo = attr(g_wz.pick);
    cset = attr(12);
    return true;
}

void zq_combo_wizard_picked(bool ok, int combo, int cset)
{
    if(ok && g_wz.pick)
    {
        set_attr(g_wz.pick, combo);
        set_attr(12, cset);
    }

    g_wz.pick = 0;
}
