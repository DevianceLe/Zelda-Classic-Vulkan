// See zq_flags.h. Written for the port; the help texts are upstream ZQuest Classic 3.0's
// (src/zq/dialog/comboeditor.cpp, getMapFlagHelpText, GPL).

#include "precompiled.h" //always first

#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_misc.h"
#include "tiles.h"
#include "zsys.h"
#include "zq_ask.h"
#include "zq_combo_names.h"
#include "zq_exports.h"
#include "zq_flags.h"
#include "zq_options.h"
#include "zq_q255_store.h"
#include "zq_rule_names.h"

extern std::map<int, std::pair<std::string, std::string> > ffcmap;

namespace
{

// upstream's names: for its own quests, and in its own interfaces
bool new_names()
{
    return zq255_quest_is_newer() || zq_opt_on();
}

// one of upstream's numbers that the open quest can place
bool usable(int number)
{
    if(!zq255_quest_is_newer())
        return number >= 0 && number < mfMAX;

    if(number < 0 || number > 255)
        return false;

    // 2.55's only "Unsafe Ground" is 167; 3.0 made that one "(Sens)" and added 168
    if(number == 168 && !zqx_is_30())
        return false;

    const char *name = q30_mflag_name(number);
    return name[0] && name[0] != '-';
}

const char *name_of(int number)
{
    if(number == 167 && zq255_quest_is_newer() && !zqx_is_30() && !zq_zinfo_name(ZQZ_MAPFLAG, number))
        return "Unsafe Ground";

    return q30_mflag_name(number);
}

} // namespace

int zq_flag_number(int flag)
{
    return zq255_quest_is_newer() ? q30_loaded_flag((byte)flag) : flag;
}

int zq_flag_step(int flag, int by)
{
    const int count = zq255_quest_is_newer() ? 256 : (int)mfMAX;
    int number = zq_flag_number(flag);

    for(int i = 0; i < count; ++i)
    {
        number = (number + (by < 0 ? count - 1 : 1)) % count;

        if(usable(number))
            break;
    }

    return zq_flag_number(number);      // (its own inverse)
}

const char *zq_flag_name(int flag)
{
    if(new_names())
        return name_of(zq_flag_number(flag));

    return flag >= 0 && flag < MAXFLAGS ? flag_string[flag] : "";
}

// ---- help ---------------------------------------------------------------------------------

namespace
{

// upstream's QRHINT: the names of the rules that have to do with it
std::string rules_named(const int *rules, int n)
{
    const bool is30 = zqx_is_30() || !zq255_quest_is_newer();
    std::string s;

    for(int i = 0; i < n; ++i)
        for(int k = 0; k < zq_rule_count(is30); ++k)
            if(zq_rule_at(is30, k).rule == rules[i])
            {
                s += s.empty() ? "\n\nRelated rules:" : "";
                s += std::string("\n- ") + zq_rule_at(is30, k).name;
                break;
            }

    return s;
}

std::string weapon_hit(const char *with, const char *combo)
{
    return std::string("Triggers Screen Secrets when the Hero touches it with ") + with + ". Is replaced with the '" + combo +
           "' Secret Combo.";
}

} // namespace

std::string zq_flag_text(int n)
{
    static const char *const scripts = "These flags have no built-in effect, but can be given special significance with ZASM or ZScript.";
    static const int block_rules[] = { 225, 257, 264, 246 };       // qr_NONHEAVY_BLOCKTRIGGER_PERM ...
    static const int hole_rules[] = { 257, 246 };
    static const int ring_rules[] = { 44, 45 };                    // qr_HEARTRINGFIX, qr_NOHEARTRING
    static const int ladder_rules[] = { 180, 183, 181, 178, 182 }; // qr_DOWN_FALL_THROUGH_SIDEVIEW_PLATFORMS ...
    char buf[400];

    if(n >= mfTRAP_H && n <= mfTRAP_UD)
    {
        static const char *const name[] = { "Horz", "Vert", "4-Way", "LR", "UD" };
        snprintf(buf, sizeof(buf), "Creates the lowest-numbered enemy with the 'Spawned by '%s Trap' Combo Type/Flag' enemy data flag on "
                 "the flagged combo.", name[n - mfTRAP_H]);
        return buf;
    }

    if(n >= mfPUSHLR && n <= mfPUSHR)
    {
        static const char *const name[] = { "left or right", "up", "down", "left", "right" };
        snprintf(buf, sizeof(buf), "Allows the Hero to push the combo %s once, activating Screen Secrets (or just the 'Stairs' secret "
                 "combo) as well as Block->Shutters.", name[n - mfPUSHLR]);
        return buf;
    }

    if(n >= mfPUSHUDNS && n <= mfPUSHRINS)
    {
        static const char *const name[] = { "up/down", "left/right", "in any direction", "up", "down", "left", "right" };
        snprintf(buf, sizeof(buf), "Allows the Hero to push the combo %s %s, activating Block->Shutters but not Screen Secrets.",
                 name[(n - mfPUSHUDNS) % 7], n >= mfPUSHUDINS ? "many times" : "once");
        return buf;
    }

    if(n >= mfSECRETS01 && n <= mfSECRETS16)
    {
        snprintf(buf, sizeof(buf), "When Screen Secrets are activated, this is replaced with Secret Combo %d. (Also, flagged "
                 "Destructible Combos will use that Secret Combo instead of the Undercombo.)", n);
        return buf;
    }

    if(n >= 37 && n <= 46)
    {
        const int e = n - 36;
        snprintf(buf, sizeof(buf), "When the %d%s enemy in the Enemy List is spawned, it appears on this flag instead of using the "
                 "Enemy Pattern. The uppermost, then leftmost, instance of this flag is used.",
                 e, e == 1 ? "st" : e == 2 ? "nd" : e == 3 ? "rd" : "th");
        return buf;
    }

    switch(n)
    {
    case mfNONE:
        return "Select a Flag, then click this button to find out what it does.";
    case mfPUSHUD:
        return "Allows the Hero to push the combo up or down once, activating Screen Secrets (or just the 'Stairs' secret combo) as "
               "well as Block->Shutters.";
    case mfPUSH4:
        return "Allows the Hero to push the combo in any direction once, activating Screen Secrets (or just the 'Stairs' secret combo) "
               "as well as Block->Shutters.";
    case mfWHISTLE:
        return "Triggers Screen Secrets when the Hero plays the Whistle on it. Is replaced with the 'Whistle' Secret Combo. Doesn't "
               "interfere with Whistle related Screen Flags.";
    case mfBCANDLE:
        return weapon_hit("fire from any source", "Any Fire");
    case mfARROW:
        return weapon_hit("one of his Arrows", "Wooden Arrow");
    case mfBOMB:
        return "Triggers Screen Secrets when the middle part of a Bomb explosion touches it. Is replaced with the 'Bomb' Secret Combo.";
    case mfFAIRY:
    case mfMAGICFAIRY:
    case mfALLFAIRY:
        return std::string("Makes a heart circle appear on screen when the Hero steps on it, and refills their ") +
               (n == mfFAIRY ? "life" : n == mfMAGICFAIRY ? "magic" : "life and magic") + "." + rules_named(ring_rules, 2);
    case mfRAFT:
        return "Place in paths to define the path the Hero travels when using the Raft. Use with Dock-type combos. If a path branches, "
               "the Hero takes the clockwise-most path.";
    case mfARMOS_SECRET:
        return "When placed on an Armos-type combo, causes the 'Stairs' Secret Combo to appear when the Armos is activated, instead of "
               "the screen's Undercombo.";
    case mfARMOS_ITEM:
        return "When placed on an Armos or treasure chest, causes the room's Special Item to appear when the combo is activated. "
               "Requires the 'Special Item' Room Type.";
    case mfSBOMB:
        return "Triggers Screen Secrets when the middle part of a Super Bomb explosion touches it. Is replaced with the 'Super Bomb' "
               "Secret Combo.";
    case mfRAFT_BRANCH:
        return "Place at intersections of Raft flag paths to define points where the Hero may change directions. Change directions by "
               "holding down a directional key.";
    case mfDIVE_ITEM:
        return "When the Hero dives on a flagged water-type combo they will receive the screen's Special Item. Requires the 'Special "
               "Item' Room Type.";
    case mfLENSMARKER:
        return "Combos with this flag will flash white when viewed with the Lens of Truth item.";
    case mfZELDA:
        return "When the Hero steps on this flag, the quest will end, and the credits will roll.";
    case mfBLOCKTRIGGER:
        return "Pushing blocks onto ALL Block Triggers will activate Screen Secrets (or just the 'Stairs' secret combo) as well as "
               "Block->Shutters." + rules_named(block_rules, 4);
    case mfNOBLOCKS:
        return "Prevents push blocks from being pushed onto the flagged combo, even if it is not solid.";
    case mfBRANG:
        return weapon_hit("one of his Boomerangs", "Wooden Boomerang");
    case mfMBRANG:
        return weapon_hit("a level 2 or higher Boomerang", "Magic Boomerang");
    case mfFBRANG:
        return weapon_hit("a level 3 or higher Boomerang", "Fire Boomerang");
    case mfSARROW:
        return weapon_hit("a level 2 or higher Arrow", "Silver Arrow");
    case mfGARROW:
        return weapon_hit("a level 3 or higher Arrow", "Golden Arrow");
    case mfRCANDLE:
        return weapon_hit("fire from a 'Strong Fire' source", "Strong Fire");
    case mfWANDFIRE:
        return weapon_hit("fire from a 'Magic Fire' source", "Magic Fire");
    case mfDINSFIRE:
        return weapon_hit("fire from a 'Divine Fire' source", "Divine Fire");
    case mfWANDMAGIC:
        return weapon_hit("Wand magic, be it fire or not", "Wand Magic");
    case mfREFMAGIC:
        return weapon_hit("reflected Wand magic", "Reflected Magic");
    case mfREFFIREBALL:
        return weapon_hit("a Shield-reflected fireball", "Reflected Fireball");
    case mfSWORD:
        return weapon_hit("one of his Swords", "Wooden Sword");
    case mfWSWORD:
        return weapon_hit("a level 2 or higher Sword", "White Sword");
    case mfMSWORD:
        return weapon_hit("a level 3 or higher Sword", "Magic Sword");
    case mfXSWORD:
        return weapon_hit("a level 4 or higher Sword", "Master Sword");
    case mfSWORDBEAM:
        return weapon_hit("one of his Sword beams", "Sword Beam");
    case mfWSWORDBEAM:
        return weapon_hit("a level 2 or higher Sword's beam", "White Sword Beam");
    case mfMSWORDBEAM:
        return weapon_hit("a level 3 or higher Sword's beam", "Magic Sword Beam");
    case mfXSWORDBEAM:
        return weapon_hit("a level 4 or higher Sword's beam", "Master Sword Beam");
    case mfHOOKSHOT:
        return weapon_hit("one of his Hookshot hooks", "Hookshot");
    case mfWAND:
        return weapon_hit("one of his Wands", "Wand");
    case mfHAMMER:
        return "Triggers Screen Secrets when the Hero pounds it with one of his Hammers. Is replaced with the 'Hammer' Secret Combo.";
    case mfSTRIKE:
        return weapon_hit("any weapon or projectile", "Any Weapon");
    case mfBLOCKHOLE:
        return "A push block pushed onto this flag will cycle to the next combo in the list, and lose the Push flag that was presumably "
               "on it." + rules_named(hole_rules, 2);
    case mfSINGLE:
        return "When stacked with a Trigger Combo Flag, it prevents the activated Secrets process from changing all other flagged combos "
               "on-screen.";
    case mfSINGLE16:
        return "Similar to 'Trigger->Self Only', but the Secret Tile (16-31) flagged combos will still change. (The 'Hit All "
               "Triggers->16-31' Screen Flag overrides this.)";
    case mfNOENEMY:
        return "Enemies cannot enter or appear on the flagged combo.";
    case mfNOGROUNDENEMY:
        return "Enemies that don't fly or jump cannot enter or appear on the flagged combo.";
    case mfRAFT_BOUNCE:
        return "When the Hero is rafting, and hits this flag, they will be turned around.";
    case 104:
        return "This flag is placed on Push blocks with the 'Once' property after they have been pushed.";
    case 161:
        return "On a sideview screen, allows climbing. The topmost ladder in a column doubles as a Sideview Platform." +
               rules_named(ladder_rules, 5);
    case 162:
        return "On a sideview screen, can be stood on top of, even when nonsolid. Can be jumped through from below, and depending on "
               "QRs, can also be dropped through." + rules_named(ladder_rules, 3);
    case 163:
        return "No enemies will spawn on this flag.";
    case 164:
        return "All enemies will spawn on this flag instead of using the spawn pattern.";
    case 165:
        return "When secrets are activated, the combo in this position becomes the next combo in the list.";
    case 166:
        return "While touching this flag, attempting to use a Mirror item will fail.";
    case 167:
        if(zq255_quest_is_newer() && !zqx_is_30())
            break;                  // (2.55's: the text of 3.0's 168)

        return "While touching this flag at any corner of your solidity hitbox, the 'last safe position' will not be updated.";
    case 168:
        break;
    default:
        return n > 0 && n < 256 && q30_mflag_name(n)[0] && q30_mflag_name(n)[0] != '-' ? scripts : "";
    }

    return "While touching this flag near the center of your solidity hitbox, the 'last safe position' will not be updated.";
}

void zq_flag_help(int flag)
{
    const int number = zq_flag_number(flag);
    const char *own = zq_zinfo_help(ZQZ_MAPFLAG, number);
    const std::string text = own && own[0] ? std::string(own) : zq_flag_text(number);
    zq_tell(flag ? zq_flag_name(flag) : "Help", text.empty() ? std::string("No help for this flag.") : text);
}

// ---- the picker's list ----------------------------------------------------------------------

namespace
{

std::vector<std::pair<std::string, int> > g_list;       // the text and the flag as ZQuest holds it

bool by_name(const std::pair<std::string, int> &a, const std::pair<std::string, int> &b)
{
    return a.first < b.first;
}

} // namespace

bool zq_flags_listed()
{
    return new_names();
}

void zq_flags_make_list()
{
    g_list.clear();
    char buf[300];

    for(int n = 0; n < 256; ++n)
        if(usable(n))
        {
            if(zq_opt_on())
                snprintf(buf, sizeof(buf), "%s (%03d)", name_of(n), n);
            else
                snprintf(buf, sizeof(buf), "%3d %s", n, name_of(n));    // (as 2.53's list has them)

            g_list.push_back(std::make_pair(std::string(buf), zq_flag_number(n)));
        }

    if(zq_opt_on() && !zq_opt.flags_by_number && g_list.size() > 2)     // "(None)" stays first
        std::sort(g_list.begin() + 1, g_list.end(), by_name);
}

const char *zq_flags_list(int index, int *list_size)
{
    if(index < 0)
    {
        *list_size = (int)g_list.size();
        return NULL;
    }

    return index < (int)g_list.size() ? g_list[index].first.c_str() : "";
}

int zq_flags_index(int flag)
{
    for(size_t i = 0; i < g_list.size(); ++i)
        if(g_list[i].second == flag)
            return (int)i;

    return 0;
}

int zq_flags_at(int index)
{
    return index >= 0 && index < (int)g_list.size() ? g_list[index].second : 0;
}

// ---- combo types and tooltips -----------------------------------------------------------------

int zq_combo_type(int combo)
{
    if(combo < 0 || combo >= MAXCOMBOS)
        return 0;

    if(zq255_quest_is_newer() && zq255.combos[combo])
        return zq255.combos[combo]->type;

    return combobuf[combo].type;
}

const char *zq_combo_type_name(int combo)
{
    const int type = zq_combo_type(combo);

    if(new_names())
        return q30_ctype_name(type);

    return type < cMAX ? combo_class_buf[type].name : "";
}

const char *zq_combo_label(int combo)
{
    if(combo < 0 || combo >= MAXCOMBOS || !zq255_quest_is_newer() || !zq255.combos[combo])
        return "";

    return zq255.combos[combo]->label.c_str();
}

namespace
{

void add_label(std::string &s, int combo)
{
    if(zq_combo_label(combo)[0])
        s += std::string("\nLabel: ") + zq_combo_label(combo);
}

} // namespace

std::string zq_tip_square(const mapscr &m, int pos)
{
    if(pos < 0 || pos >= (int)m.data.size())
        return "";

    const int combo = m.data[pos], flag = m.sflag[pos], inherent = combobuf[combo].flag;
    char buf[120];
    snprintf(buf, sizeof(buf), "Pos: %d\nCombo: %d\nCSet: %d", pos, combo, m.cset[pos]);
    std::string s = buf;

    if(flag || inherent)
    {
        snprintf(buf, sizeof(buf), "\nFlags: %d, %d", zq_flag_number(flag), zq_flag_number(inherent));
        s += buf;
    }

    if(zq_combo_type(combo))
        s += std::string("\nCombo type: ") + zq_combo_type_name(combo);

    add_label(s, combo);
    return s;
}

std::string zq_tip_ffc(const mapscr &m, int slot)
{
    const int combo = m.ffdata[slot], script = m.ffscript[slot];
    char buf[120];
    snprintf(buf, sizeof(buf), "FFC: %d\nCombo: %d\nCSet: %d", slot + 1, combo, m.ffcset[slot]);
    std::string s = buf;

    if(zq_combo_type(combo))
        s += std::string("\nType: ") + zq_combo_type_name(combo);

    if(script > 0)
    {
        std::string name = ffcmap[script - 1].second;

        if(name.empty())
        {
            snprintf(buf, sizeof(buf), "%d", script);
            name = buf;
        }

        s += "\nScript: " + name.substr(0, 400);
    }

    add_label(s, combo);
    return s;
}

std::string zq_tip_combo(int combo)
{
    if(combo < 0 || combo >= MAXCOMBOS)
        return "";

    char buf[40];
    snprintf(buf, sizeof(buf), "Combo %d: ", combo);
    std::string s = std::string(buf) + zq_combo_type_name(combo);

    if(combobuf[combo].flag)
        s += std::string("\nInherent flag: ") + zq_flag_name(combobuf[combo].flag);

    add_label(s, combo);
    return s;
}
