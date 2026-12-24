// The parts of the 2.55/3.0 editors that set up a placed script (zq_inst_vars.h).
//
// In 3.0 a script can export variables ("@Export"), which the quest maker then sets where the
// script is placed: on an FFC, a screen, an item, an enemy, a combo or its weapons, a DMap, a
// subscreen or widget. What can be typed for each follows upstream ZQuest's ScriptDataDialog
// (src/zq/dialog/script_data_editor.cpp): a number, yes or no, one of a list, flags, or the
// number of an item, a sound, a combo... A value that isn't one of the choices is kept as it is.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro
// code).

#include "precompiled.h" //always first

#include <allegro.h>

#include <ctype.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "zdefs.h"
#include "zsys.h"
#include "zquest.h"
#include "zq_misc.h"
#include "zq_strings.h"
#include "zcport/ui.h"
#include "zq_combo_names.h"
#include "zq_item_names.h"
#include "zq_q255.h"
#include "zq_q255_store.h"
#include "zq_inst_vars.h"
#include "zq_sprites.h"
#include "zq_lists.h"
#include "zq_sounds.h"

#include <imgui.h>

extern int q255_header_version[3];         // q255_basic.cpp
bool zq255_has_music_objects();             // zq_music_editor.cpp
std::string zq_music_label(int n);
std::vector<std::string> zq_save_menu_names();      // zq_save_menus.cpp

namespace
{

typedef std::map<word, int32_t> Values;

struct SlotKept
{
    bool script;
    ZqSlotInfo info;
};

std::map<std::pair<int, int>, SlotKept> g_slots;
std::map<std::string, int> g_slot_of;                                       // per placed script, the slot shown last
std::map<std::string, std::map<int, std::vector<byte> > > g_put_away;       // and the values of its other slots
std::string g_filter;
std::vector<std::string> g_menus;                                           // the save menus' names

float field_w() { return 160.0f * zcui::scale(); }

void help(const std::string &text)
{
    if(text.empty())
        return;

    ImGui::SameLine();
    ImGui::TextDisabled("(?)");

    if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
    {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
        ImGui::TextUnformatted(text.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

Values values_of(const std::vector<byte> &p)
{
    Values m;

    for(size_t q = 0; q + 6 <= p.size(); q += 6)
        m[(word)(p[q] | (p[q + 1] << 8))] =
            (int32_t)((dword)p[q + 2] | ((dword)p[q + 3] << 8) | ((dword)p[q + 4] << 16) | ((dword)p[q + 5] << 24));

    return m;
}

std::vector<byte> pairs_of(const Values &m)
{
    std::vector<byte> p;

    for(Values::const_iterator it = m.begin(); it != m.end(); ++it)
    {
        const dword v = (dword)it->second;
        const byte b[6] = { (byte)it->first, (byte)(it->first >> 8), (byte)v, (byte)(v >> 8), (byte)(v >> 16), (byte)(v >> 24) };
        p.insert(p.end(), b, b + 6);
    }

    return p;
}

std::string number_text(int32_t v, bool is_long)
{
    char t[32];

    if(is_long)
        snprintf(t, sizeof(t), "%d", (int)v);
    else
    {
        snprintf(t, sizeof(t), "%.4f", v / 10000.0);
        char *e = t + strlen(t);

        while(e[-1] == '0')
            *--e = 0;

        if(e[-1] == '.')
            *--e = 0;
    }

    return t;
}

// ---- what a variable numbers --------------------------------------------------------------

// upstream's special_engine_export
enum
{
    EX_NONE, EX_TILE, EX_TILE_CSET, EX_COMBO, EX_COMBO_CSET, EX_COLOR, EX_ITEM, EX_ENEMY, EX_COUNTER, EX_SPRITE, EX_SFX,
    EX_MIDI, EX_MUSIC, EX_SAVE_MENU, EX_STRING, EX_WEAPON, EX_LWEAPON, EX_EWEAPON, EX_DROPSET, EX_FONT, EX_BOTTLE,
    EX_COMBO_TYPE, EX_COMBO_FLAG, EX_LEVEL_ITEM, EX_ITEM_CLASS, EX_ENEMY_CLASS
};

const char *engine_word(int e)
{
    static const char *const w[] =
    {
        "", "tile", "CSet", "combo", "CSet", "color", "item", "enemy", "counter", "sprite", "sound", "MIDI", "music",
        "save menu", "string", "weapon type", "player weapon type", "enemy weapon type", "dropset", "font", "bottle type",
        "combo type", "combo flag", "level items"
    };
    return e >= 0 && e <= EX_LEVEL_ITEM ? w[e] : "";
}

// (the store has every item past 2.53's; this is asked for each field shown, every frame)
int last_item() { return zq255.high_items.empty() ? int(ITEMCNT) - 1 : (std::max)(zq255.high_items.rbegin()->first, int(ITEMCNT) - 1); }

// The first and last number of its list.
void engine_range(int e, int &lo, int &hi)
{
    lo = 0;

    switch(e)
    {
    case EX_TILE: hi = NEWMAXTILES - 1; return;
    case EX_COMBO: hi = MAXCOMBOS - 1; return;
    case EX_TILE_CSET: case EX_COMBO_CSET: hi = 15; return;
    case EX_ITEM: lo = -1; hi = last_item(); return;
    case EX_ENEMY: hi = eMAXGUYS - 1; return;
    case EX_COUNTER: lo = -1; hi = 255; return;
    case EX_SPRITE: lo = -1; hi = zq_sprite_count() - 1; return;
    case EX_SFX: hi = Q30_MAX_SFX - 1; return;
    case EX_MIDI: hi = zq_tune_limit(); return;
    case EX_MUSIC: hi = zq255_has_music_objects() ? (int)zq255.music.size() : 0; return;
    case EX_SAVE_MENU: hi = 32; return;
    case EX_STRING: lo = -17; hi = msg_count - 1; return;
    case EX_DROPSET: lo = -1; hi = MAXITEMDROPSETS - 1; return;
    case EX_BOTTLE: hi = 64; return;
    case EX_ITEM_CLASS: hi = q30_itemclass_count(q255_header_version[0] >= 3) - 1; return;
    case EX_ENEMY_CLASS: hi = q30_enemyclass_count(q255_header_version[0] >= 3) - 1; return;
    }

    hi = 255;
}

// Entry n's name; "" where the list has none.
std::string engine_name(int e, int n)
{
    const char *s = NULL;
    std::string whole;

    switch(e)
    {
    case EX_ITEM: return n < 0 ? std::string("(None)") : zq_item_name(n);
    case EX_ENEMY: s = n == 0 ? "(None)" : n >= 20 && n < eMAXGUYS ? guy_string[n] : NULL; break;
    case EX_COUNTER: s = q30_counter_name(n); break;
    case EX_SPRITE: return n < 0 ? std::string("(None)") : zq_sprite_name(n);
    case EX_SFX:
        whole = n == 0 ? std::string("(None)") : zq_sound_name(n);

        if(whole.empty() && !zq_sound_empty(n))
            whole = "Sound " + std::to_string(n);

        s = whole.c_str();
        break;
    case EX_MIDI: whole = n == 0 ? std::string("(None)") : zq_tune_title(n); s = whole.c_str(); break;
    case EX_MUSIC: return n == 0 ? std::string("(None)") : zq_music_label(n);
    case EX_FONT: s = n < font_max ? msgfontlist(n, NULL) : NULL; break;
    case EX_COMBO_TYPE: s = n < q30_ctype_count(true) ? q30_ctype_name(n) : NULL; break;
    case EX_COMBO_FLAG: s = n < q30_mflag_count(true) ? q30_mflag_name(n) : NULL; break;
    case EX_ITEM_CLASS: s = q30_itemclass_name(n); break;
    case EX_ENEMY_CLASS: s = q30_enemyclass_name(n); break;
    case EX_DROPSET: s = n < 0 ? "(None)" : item_drop_sets[n].name; break;

    case EX_WEAPON: case EX_LWEAPON: case EX_EWEAPON:
        if(n == 0)
            return "(None)";

        if(!(n >= 31 && n <= 40) && ((e == EX_LWEAPON && n >= 128) || (e == EX_EWEAPON && n <= 128)))
            return "";      // (the script weapons are both)

        s = q30_weapon_type_name(n);
        break;

    case EX_BOTTLE:
    {
        if(n == 0)
            return "(None)";

        std::map<int, Q30BottleType>::const_iterator it = zq255.bottle_types.find(n - 1);
        return it == zq255.bottle_types.end() || !it->second.name[0] ? "Bottle type " + std::to_string(n) : std::string(it->second.name);
    }

    case EX_STRING:
        if(n <= -10)
            return "Screen->D[" + std::to_string(-10 - n) + "]";

        if(n < 0)
            return n == -1 ? "Screen message string" : n == -2 ? "Screen catchall" : "";

        if(n < msg_count)
        {
            std::string t;

            for(const char *c = MsgStrings[n].s; *c && t.size() < 60; ++c)
                t += *c >= 32 && *c < 127 ? *c : ' ';

            while(!t.empty() && t[t.size() - 1] == ' ')
                t.resize(t.size() - 1);

            return n == 0 ? "(None)" : t.empty() ? "(empty)" : t;
        }

        return "";
    }

    if(e == EX_SAVE_MENU)
    {
        // upstream's savemenus list
        if(n == 0)
            return "[Default]";

        char l[8];
        snprintf(l, sizeof(l), "zz%02d", n);
        return (size_t)n <= g_menus.size() && !g_menus[n - 1].empty() ? g_menus[n - 1] : std::string(l);
    }

    if(!s || !s[0] || s[0] == '-')
        return "";

    std::string t = s;

    while(!t.empty() && t[t.size() - 1] == ' ')
        t.resize(t.size() - 1);

    return t;
}

bool contains(const std::string &in, const std::string &what)
{
    if(what.empty())
        return true;

    return std::search(in.begin(), in.end(), what.begin(), what.end(),
                       [](char a, char b) { return tolower((unsigned char)a) == tolower((unsigned char)b); }) != in.end();
}

bool filter_field()
{
    if(ImGui::IsWindowAppearing())
    {
        g_filter.clear();
        ImGui::SetKeyboardFocusHere();
    }

    char b[64];
    snprintf(b, sizeof(b), "%s", g_filter.c_str());
    ImGui::SetNextItemWidth(-FLT_MIN);

    if(!ImGui::InputTextWithHint("##filter", "Find", b, sizeof(b)))
        return false;

    g_filter = b;
    return true;
}

// One of a list: an item, a sound, a string...
bool engine_field(const ZqExport &x, int32_t &v)
{
    const bool whole = v % 10000 == 0;
    const int n = v / 10000;
    int lo, hi;
    engine_range(x.engine, lo, hi);
    char l[200];

    if(x.engine <= EX_COLOR)
    {
        // a tile, a combo, a CSet, a color: its number
        int t = n;
        ImGui::SetNextItemWidth(field_w());

        if(!ImGui::InputInt("##n", &t, 0, 0))
            return false;

        t = t < lo ? lo : t > hi ? hi : t;
        v = t * 10000;
        return true;
    }

    const std::string name = whole && n >= lo && n <= hi ? engine_name(x.engine, n) : std::string();

    if(name.empty())
        snprintf(l, sizeof(l), "%s", number_text(v, false).c_str());
    else
        snprintf(l, sizeof(l), "%s (%03d)", name.c_str(), n);

    bool changed = false;
    ImGui::SetNextItemWidth(field_w() * 2);

    if(ImGui::BeginCombo("##list", l, ImGuiComboFlags_HeightLarge))
    {
        filter_field();

        for(int k = lo; k <= hi; ++k)
        {
            const std::string s = engine_name(x.engine, k);

            if(s.empty() || !contains(s, g_filter))
                continue;

            snprintf(l, sizeof(l), "%s (%03d)##%d", s.c_str(), k, k);

            if(ImGui::Selectable(l, whole && k == n))
            {
                v = k * 10000;
                changed = true;
            }

            if(whole && k == n && ImGui::IsWindowAppearing())
                ImGui::SetScrollHereY();
        }

        ImGui::EndCombo();
    }

    return changed;
}

// Flags by name; bits without one stay as they are.
bool flags_named(const std::vector<std::pair<unsigned, std::string> > &names, unsigned &bits)
{
    bool changed = false;

    for(size_t i = 0; i < names.size(); ++i)
    {
        bool on = names[i].first && (bits & names[i].first) == names[i].first;
        ImGui::PushID((int)i);

        if(ImGui::Checkbox(names[i].second.c_str(), &on))
        {
            bits = on ? (bits | names[i].first) : (bits & ~names[i].first);
            changed = true;
        }

        ImGui::PopID();
    }

    if(names.empty())
        ImGui::TextDisabled("(no flags)");

    return changed;
}

bool one_value(const ZqExport &x, int32_t &v, std::string &problem)
{
    const bool is_long = x.btn == 2 || x.btn == 3;

    if(x.engine == EX_LEVEL_ITEM)
    {
        static const char *const names[5] = { "McGuffin", "Map", "Compass", "Boss killed", "Boss key" };
        std::vector<std::pair<unsigned, std::string> > f;

        for(int q = 0; q < 5; ++q)
        {
            const char *custom = zq_zinfo_name(ZQZ_LEVELITEM, q);
            f.push_back(std::make_pair(1u << q, std::string(custom ? custom : names[q])));
        }

        unsigned bits = (unsigned)(v / 10000);

        if(!flags_named(f, bits))
            return false;

        v = (int32_t)bits * 10000;
        return true;
    }

    if(x.engine != EX_NONE)
    {
        const bool ch = engine_field(x, v);
        int lo, hi;
        engine_range(x.engine, lo, hi);
        const int n = v / 10000;

        if(v % 10000 || n < lo || n > hi || (x.engine > EX_COLOR && engine_name(x.engine, n).empty()))
            problem = number_text(v, false) + " isn't one of the options. It's kept as it is unless you choose one.";

        return ch;
    }

    if(x.custom == 1)
    {
        std::string cur;

        for(size_t i = 0; i < x.names.size() && cur.empty(); ++i)
            if(x.names[i].first == v)
                cur = x.names[i].second + " (" + number_text(v, is_long) + ")";

        if(cur.empty())
        {
            cur = number_text(v, is_long);
            problem = cur + " isn't one of the options. It's kept as it is unless you choose one.";
        }

        bool changed = false;
        ImGui::SetNextItemWidth(field_w() * 2);

        if(ImGui::BeginCombo("##names", cur.c_str(), ImGuiComboFlags_HeightLarge))
        {
            for(size_t i = 0; i < x.names.size(); ++i)
            {
                const std::string l = x.names[i].second + " (" + number_text(x.names[i].first, is_long) + ")##" + std::to_string(i);

                if(ImGui::Selectable(l.c_str(), x.names[i].first == v))
                {
                    v = x.names[i].first;
                    changed = true;
                }
            }

            ImGui::EndCombo();
        }

        return changed;
    }

    if(x.custom == 2 || x.custom == 3)
    {
        const bool raw = x.custom == 3;
        std::vector<std::pair<unsigned, std::string> > f;
        unsigned known = 0;

        for(size_t i = 0; i < x.names.size(); ++i)
        {
            const unsigned bit = (unsigned)(raw ? x.names[i].first : x.names[i].first / 10000);
            f.push_back(std::make_pair(bit, x.names[i].second));
            known |= bit;
        }

        unsigned bits = (unsigned)(raw ? v : v / 10000);

        if(!raw && v % 10000)
            problem = number_text(v, false) + " isn't a set of flags. It's kept as it is unless you change the flags.";
        else if(bits & ~known)
            problem = "Flags without a name are set too. They stay as they are.";

        if(!flags_named(f, bits))
            return false;

        v = raw ? (int32_t)bits : (int32_t)bits * 10000;
        return true;
    }

    if(x.btn == 4 && x.lo == 0 && x.hi == 1)
    {
        bool on = v != 0;

        if(!ImGui::Checkbox("##on", &on))
            return false;

        v = on ? 10000 : 0;
        return true;
    }

    const bool ranged = x.lo < x.hi && !(x.lo == INT32_MIN && x.hi == INT32_MAX);
    const bool ch = zq_script_number("##v", v, x.btn);

    if(ranged && ch)
        v = v < x.lo ? x.lo : v > x.hi ? x.hi : v;

    if(ranged && (v < x.lo || v > x.hi))
        problem = number_text(v, is_long) + " is outside of " + number_text(x.lo, is_long) + " to " + number_text(x.hi, is_long) +
                  ". It's kept as it is unless you change it.";

    return ch;
}

} // namespace

void zq_inst_vars_begin()
{
    g_slots.clear();
    g_slot_of.clear();
    g_put_away.clear();
    g_menus = zq_save_menu_names();
}

const ZqSlotInfo *zq_slot_info_kept(int type, int slot)
{
    if(type < 0 || slot < 0 || (slot == 0 && type != ZQS_GLOBAL && type != ZQS_HERO))
        return NULL;

    const std::pair<int, int> k(type, slot);
    std::map<std::pair<int, int>, SlotKept>::iterator it = g_slots.find(k);

    if(it == g_slots.end())
    {
        SlotKept s;
        s.script = zq_slot_info(type, slot, s.info);
        it = g_slots.insert(std::make_pair(k, s)).first;
    }

    return it->second.script ? &it->second.info : NULL;
}

bool zq_script_number(const char *label, int32_t &v, int btn)
{
    ImGui::SetNextItemWidth(field_w());

    if(btn == 4 && (v == 0 || v == 10000))
    {
        bool on = v != 0;

        if(!ImGui::Checkbox(label, &on))
            return false;

        v = on ? 10000 : 0;
        return true;
    }

    if(btn == 2 || btn == 3)
    {
        int t = v;

        if(!ImGui::InputScalar(label, ImGuiDataType_S32, &t, NULL, NULL, btn == 3 ? "%08X" : "%d",
                               btn == 3 ? ImGuiInputTextFlags_CharsHexadecimal : 0))
            return false;

        v = t;
        return true;
    }

    if(btn == 1 && v % 10000 == 0 && v >= 0)
    {
        int t = v / 10000;

        if(!ImGui::InputScalar(label, ImGuiDataType_S32, &t, NULL, NULL, "%X", ImGuiInputTextFlags_CharsHexadecimal))
            return false;

        t = t < 0 ? 0 : t > 214748 ? 214748 : t;
        v = t * 10000;
        return true;
    }

    double d = v / 10000.0;

    if(!ImGui::InputDouble(label, &d, 0, 0, "%.4f"))
        return false;

    double r = floor(d * 10000.0 + 0.5);
    r = r > 2147483647.0 ? 2147483647.0 : r < -2147483648.0 ? -2147483648.0 : r;
    v = (int32_t)r;
    return true;
}

void zq_script_labels(int type, int slot, std::string *attr, std::string *attr_help, int attrs, std::string *flag, std::string *flag_help)
{
    const ZqSlotInfo *s = zq_slot_info_kept(type, slot);

    if(!s)
        return;

    for(int q = 0; q < attrs; ++q)
    {
        if(!s->attr[q].empty())
            attr[q] = s->attr[q];

        if(!s->attr_help[q].empty())
            attr_help[q] = s->attr_help[q];
    }

    for(int q = 0; q < 16; ++q)
    {
        if(!s->flag[q].empty())
            flag[q] = s->flag[q];

        if(!s->flag_help[q].empty())
            flag_help[q] = s->flag_help[q];
    }
}

bool zq_script_field(const char *label, int type, int &slot)
{
    const std::map<int, std::string> &names = zq_slot_names(type);
    const int first = zq_slot_type(type).offset, was = slot;
    const std::map<int, std::string>::const_iterator now = names.find(slot - first);
    std::string shown = "(None)";

    if(slot || first == 0)
        shown = (now != names.end() && !now->second.empty() ? now->second : std::string("<no script>")) + " (" + std::to_string(slot) + ")";

    ImGui::SetNextItemWidth(field_w() * 2);

    if(!ImGui::BeginCombo(label, shown.c_str(), ImGuiComboFlags_HeightLarge))
        return false;

    filter_field();

    if(first && contains("(None)", g_filter) && ImGui::Selectable("(None)", slot == 0))
        slot = 0;

    // by name, as upstream lists them
    std::map<std::string, int> sorted;

    for(std::map<int, std::string>::const_iterator it = names.begin(); it != names.end(); ++it)
        if(!it->second.empty() && contains(it->second, g_filter))
            sorted[it->second + " (" + std::to_string(it->first + first) + ")"] = it->first + first;

    for(std::map<std::string, int>::const_iterator it = sorted.begin(); it != sorted.end(); ++it)
    {
        if(ImGui::Selectable(it->first.c_str(), it->second == was))
            slot = it->second;

        if(it->second == was && ImGui::IsWindowAppearing())
            ImGui::SetScrollHereY();
    }

    ImGui::EndCombo();
    return slot != was;
}

bool zq_named_field(const char *label, int list, int &n, int lo, int hi, float width)
{
    static const int kinds[] = { EX_SPRITE, EX_SFX, EX_ITEM, EX_ENEMY, EX_ITEM, EX_DROPSET, EX_COUNTER, EX_STRING, EX_WEAPON, EX_SAVE_MENU,
                                 EX_COMBO_TYPE, EX_COMBO_FLAG, EX_ITEM_CLASS, EX_ENEMY_CLASS, EX_MIDI, EX_MUSIC, EX_BOTTLE };
    const int kind = kinds[list], was = n;
    const bool none_is_0 = list == ZQN_ITEM_OR_0;
    int first, last;
    char l[200];
    engine_range(kind, first, last);
    first = (std::max)(first, lo);
    last = (std::min)(last, hi);
    const std::string now = none_is_0 && !n ? std::string("(None)") : n >= first && n <= last ? engine_name(kind, n) : std::string();

    if(now.empty())
        snprintf(l, sizeof(l), "%d", n);
    else
        snprintf(l, sizeof(l), "%s (%03d)", now.c_str(), n);

    ImGui::SetNextItemWidth(width > 0 ? width : field_w() * 2);

    if(!ImGui::BeginCombo(label, l, ImGuiComboFlags_HeightLarge))
        return false;

    filter_field();

    for(int k = first; k <= last; ++k)
    {
        const std::string s = none_is_0 && !k ? std::string("(None)") : engine_name(kind, k);

        if(s.empty())
            continue;

        snprintf(l, sizeof(l), "%s (%03d)", s.c_str(), k);

        if(!contains(l, g_filter))
            continue;

        ImGui::PushID(k);

        if(ImGui::Selectable(l, k == was))
            n = k;

        if(k == was && ImGui::IsWindowAppearing())
            ImGui::SetScrollHereY();

        ImGui::PopID();
    }

    ImGui::EndCombo();
    return n != was;
}

bool zq_initd_field(const char *id, int type, int slot, int q, int32_t &v, const char *what)
{
    const ZqSlotInfo *s = q >= 0 && q < 8 ? zq_slot_info_kept(type, slot) : NULL;
    char own[16], l[400];
    snprintf(own, sizeof(own), "InitD[%d]", q);

    if(s && !s->initd[q].empty())
        snprintf(l, sizeof(l), "%.60s: %.200s##%s%d", what ? what : own, s->initd[q].c_str(), id, q);
    else
        snprintf(l, sizeof(l), "%.60s##%s%d", what ? what : own, id, q);

    const bool ch = zq_script_number(l, v, s ? s->initd_type[q] : -1);

    if(s)
        help(s->initd_help[q]);

    return ch;
}

bool zq_inst_vars_shown(int type, int slot, const std::vector<byte> &pairs)
{
    if(q255_header_version[0] < 3 || type < 0)
        return false;

    const ZqSlotInfo *s = zq_slot_info_kept(type, slot);
    return pairs.size() >= 6 || (s && (!s->exports.empty() || !s->info.empty() || !s->setup.empty()));
}

bool zq_inst_vars_field(const char *id, int type, int slot, std::vector<byte> &pairs)
{
    bool changed = false;
    std::map<std::string, int>::iterator was = g_slot_of.find(id);

    if(was == g_slot_of.end())
        g_slot_of[id] = slot;
    else if(was->second != slot)
    {
        // another script: its own values, or none yet
        std::map<int, std::vector<byte> > &away = g_put_away[id];
        away[was->second] = pairs;
        const std::vector<byte> now = away.count(slot) ? away[slot] : std::vector<byte>();
        changed = now != pairs;
        pairs = now;
        was->second = slot;
    }

    if(!zq_inst_vars_shown(type, slot, pairs))
        return changed;

    ImGui::PushID(id);
    const ZqSlotInfo *s = zq_slot_info_kept(type, slot);
    Values m = values_of(pairs);
    bool edited = false;

    if(s && (!s->info.empty() || !s->setup.empty()))
    {
        ImGui::TextDisabled("About this script");
        help(s->info + (!s->info.empty() && !s->setup.empty() ? "\n\n" : "") + s->setup);
    }

    std::set<word> ids;

    if(s && !s->exports.empty())
    {
        ImGui::SeparatorText("Exported variables");

        if(ImGui::BeginTable("vars", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_BordersInnerH))
        {
            for(size_t i = 0; i < s->exports.size(); ++i)
            {
                const ZqExport &x = s->exports[i];
                ids.insert(x.id);
                const bool set = m.count(x.id) != 0;
                int32_t v = set ? m[x.id] : x.def;
                std::string problem;
                ImGui::PushID((int)x.id);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(x.name.c_str());
                help(x.help);
                ImGui::TableNextColumn();
                ImGui::BeginGroup();

                if(one_value(x, v, problem))
                {
                    m[x.id] = v;
                    edited = true;
                }

                if(x.engine != EX_NONE && x.engine <= EX_COLOR)
                {
                    ImGui::SameLine();
                    ImGui::TextDisabled("%s", engine_word(x.engine));
                }

                if(!problem.empty())
                    ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.4f, 1.0f), "%s", problem.c_str());

                ImGui::EndGroup();
                ImGui::TableNextColumn();

                if(set)
                {
                    if(ImGui::SmallButton("Reset"))
                    {
                        m.erase(x.id);
                        edited = true;
                    }

                    if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                        ImGui::SetTooltip("Back to the script's own value, %s",
                                          number_text(x.def, x.btn == 2 || x.btn == 3).c_str());
                }
                else
                    ImGui::TextDisabled("(the script's)");

                ImGui::PopID();
            }

            ImGui::EndTable();
        }
    }

    std::vector<word> left;

    for(Values::const_iterator it = m.begin(); it != m.end(); ++it)
        if(!ids.count(it->first))
            left.push_back(it->first);

    if(!left.empty())
    {
        ImGui::TextWrapped("%d value%s set here belong%s to no exported variable of this script, most likely left from another script.",
                           (int)left.size(), left.size() == 1 ? "" : "s", left.size() == 1 ? "s" : "");

        if(ImGui::Button("Clear leftover values"))
        {
            for(size_t i = 0; i < left.size(); ++i)
                m.erase(left[i]);

            edited = true;
        }
    }

    ImGui::PopID();

    if(edited)
    {
        pairs = pairs_of(m);
        changed = true;
    }

    return changed;
}
