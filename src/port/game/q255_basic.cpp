// The 2.55 readers for the header, rules, strings and misc sections. See q255.h.
//
// Read and dropped (2.53 has nowhere to keep them):
//   header v4+: the version numbers, kept only as text for the window title
//   header v4+: build date year, month, day, hour, minute
//   header v4+: new_version_devsig, new_version_compilername, new_version_compilerversion
//   header v4+: product_name
//   header v4+: compilerid, compilerversionnumber first..fourth, developerid
//   header v4+: made_in_module_name, build_datestamp, build_timestamp
//   header v5+: build_timezone
//   header v6+: external_zinfo
//   rules v15+: quest_rules bytes 20..99, the rules added after 2.53, except the
//     two with a home in extra_rules and the frame rule the strings reader needs
//   rules v18+: compile_setting_version and the compiler settings map
//   strings v9+: text past MSGSIZE characters
//   strings v7+: margins[4]
//   strings v7+: portrait tile, cset, x, y, tw, th
//   strings v8+: shadow_type, shadow_color
//   strings v10+: drawlayer
//   strings v11+: text control codes this engine can't run (see Converted)
//   strings v13+: icon_more, icon_scroll_up, icon_scroll_down (sprite, anchor, x, y)
//   strings v13+: active_scroll_speed, passive_scroll_speed
//   strings v13+: adv_sfx, menu_move_sfx, menu_close_sfx
//   misc all: shops, infos and warp rings past this engine's 256, 256 and 9
//   misc v8+: shop str[3], the item info strings
//   misc v9+: 4096 bytes of retired string labels (questmisc[32] is kept: q30_questmisc)
//   misc v11+: zscript_last_compiled_version
//   misc v12+: sprites[256], the misc sprites (16 bits each from v21): kept for
//     q30_triggers.cpp (falling push blocks, the switch hook's poof)
//   misc v13+: bottle_types[64]
//   misc v13+: bottle_shop_types[256]
//   misc v14+: miscsfx[256] (16 bits each from v19)
//   misc v17+: save_menus[32] with their options, savemenu_game_over, savemenu_f6
//   misc v22+: each save menu option's script run args and instance values
//   misc v23+: save menu selected option offsets, option shadows, misc texts
//
// Narrowed:
//   strings v6+: tile is 32 bits in the file and a word here. A tile the message
//     frame can't draw in this engine is stored as 0 (no frame).
//   strings v12+: sfx is 16 bits in the file and a byte here. A sound past 255 is
//     stored as 0 (no sound).
//   misc v20+: shop items are 16 bits in the file and bytes here. An item past 255
//     can't exist in this engine, so that shop slot is left empty.
//
// Converted to what this engine expects:
//   rules v17+: the bit qr_NOGANONINTRO sits on was inverted upstream (compat rule
//     version 12), so it is flipped back. That version number is read by the
//     section loop and not handed over, so every v17+ file counts as past it.
//   rules: qr_BITMAPOFFSETFIX is cleared for builds before 42, as readrules does.
//   rules v15+: qr_SHORTDGNWALK and qr_BROKENCHARINTDRAWING go to extra_rules.
//   strings: from build 50, w and h are the frame's size unless the quest has
//     qr_STRING_FRAME_OLD_WIDTH_HEIGHT; here they are always 16 less than the frame.
//   strings v11+: the text is plain ASCII with commands such as \Speed\2\ and is
//     rewritten in the binary control code form guys.cpp reads. Commands guys.cpp
//     has no code for are removed from the text in every version.
//   strings v5..12: stringflags 0x04 and 0x08 are cleared, as readstrings does.

#include "precompiled.h" //always first

#include "q255.h"
#include "q255_text.h"
#include "q30.h"
#include "q30_triggers.h"
#include "q30_savemenu.h"
#include "q30_inst_over.h"
#include "sfx.h"
#include "zsys.h"

#include <ctype.h>
#include <string.h>

extern MsgStr *MsgStrings;
extern int msg_strings_size;
extern byte quest_rules[QUESTRULES_SIZE];
extern byte extra_rules[EXTRARULES_SIZE];

// bytes of quest rules from rules version 15 on
static const size_t Q255_RULES_SIZE = 100;
long q30_zscript_last_compiled = 0;     // misc v11+ (Game->ZScriptVersion, q30_scripts_live.h)
long q30_questmisc[32];                 // misc v9+ (Game->Misc[], q30_scripts_regs.h)

// Rule bits past the 2.53 ones, numbered as engine/src/core/qrs.h numbers them.
static const int Q255_QR_SHORTDGNWALK = 193;
static const int Q255_QR_STRING_FRAME_OLD_WIDTH_HEIGHT = 205;
static const int Q255_QR_BROKENCHARINTDRAWING = 667;

// The last tile a message frame can start on: frame2x2 reads up to tile+21 and
// nothing downstream checks the range.
static const long Q255_LAST_FRAME_TILE = NEWMAXTILES - 22;

static const int Q255_MAX_SHOPS = 256;
static const int Q255_MAX_INFOS = 256;
static const int Q255_MAX_WARP_RINGS = 9;
static const int Q255_MAX_SAVE_MENUS = 32;
static const int Q255_MAX_ITEM_ID = 255;
static const int Q255_MAX_SFX_ID = 255;

// Set by the rules section, which comes before the strings section in every file.
// Starts true, which leaves a string's w and h as the file has them.
static bool g_old_string_frame = true;
static bool g_old_subscr = true;
static const int Q255_QR_OLD_SUBSCR = 422;
// qr_OLD_GAUGE_TILE_LAYOUT (set by upstream for compat rule versions before 53): gauge widgets
// use 2.53's tile order (full, then empty at +4) instead of empty, partial..., full.
static bool g_old_gauge_layout = true;
static const int Q255_QR_OLD_GAUGE_TILE_LAYOUT = 425;

bool q255_old_gauge_layout()
{
    return g_old_gauge_layout;
}
// qr_OLD_STRING_EDITOR_MARGINS: every string uses upstream's old_margins {8, 0, 8, -8}.
static bool g_old_string_margins = true;

// ZQuest (zqw_basic.cpp): the two rules above as they are now, before it reads a file's strings.
void q255_set_string_rules(bool old_frame, bool old_margins)
{
    g_old_string_frame = old_frame;
    g_old_string_margins = old_margins;
}
static const int Q255_QR_OLD_STRING_EDITOR_MARGINS = 202;

bool q30_passive_on_top()
{
    extern word quest_header_zelda_version;
    return quest_header_zelda_version >= 0x255 && !g_old_subscr;
}

// A 2.55/3.0 quest under upstream's qr_OLD_SUBSCR (one page, the buttons' slots as 2.53 keeps them)
bool q30_old_subscreens()
{
    extern word quest_header_zelda_version;
    return quest_header_zelda_version >= 0x255 && g_old_subscr;
}

// ---- message text ---------------------------------------------------------------

struct SccCommand
{
    const char *name;
    int code;
    int min_args, max_args;
};

// engine/src/components/scc/scc.cpp's scc_commands
static const SccCommand g_scc_commands[] =
{
    { "TextColor", 1, 2, 2 },
    { "Speed", 2, 1, 1 },
    { "GoIfScreenD", 3, 3, 3 },
    { "GoIfRand", 4, 2, 2 },
    { "GoIfItem", 5, 2, 2 },
    { "GoIfCounter", 6, 3, 3 },
    { "GoIfCounter%", 7, 3, 3 },
    { "GoIfMcGuffin", 8, 2, 2 },
    { "GoIfMcGuffinCount", 9, 2, 2 },
    { "CounterAdd", 10, 2, 2 },
    { "CounterSubtract", 11, 2, 2 },
    { "CounterSet", 12, 2, 2 },
    { "CounterAdd%", 13, 2, 2 },
    { "CounterSubtract%", 14, 2, 2 },
    { "CounterSet%", 15, 2, 2 },
    { "GiveItem", 16, 1, 1 },
    { "TakeItem", 17, 1, 1 },
    { "Warp", 18, 6, 6 },
    { "SetScreenD", 19, 4, 4 },
    { "SFX", 20, 1, 1 },
    { "MIDI", 21, 1, 1 },
    { "Name", 22, 0, 0 },
    { "GoIfAnyScreenD", 23, 5, 5 },
    { "Portrait", 24, 6, 6 },
    { "Newline", 25, 0, 0 },
    { "ShadowColor", 26, 2, 2 },
    { "ShadowType", 27, 1, 1 },
    { "Tile", 28, 5, 5 },
    { "EndString", 29, 0, 0 },
    { "WaitAdvance", 30, 0, 0 },
    { "SetupMenu", 128, 5, 5 },
    { "MenuChoice", 129, 5, 5 },
    { "RunMenu", 130, 0, 0 },
    { "GoIfMenuChoice", 131, 2, 2 },
    { "TriggerSecrets", 132, 1, 1 },
    { "SetScreenState", 133, 2, 2 },
    { "SetAnyScreenState", 134, 4, 4 },
    { "Font", 135, 1, 1 },
    { "RunFrozenGenericScript", 136, 2, 10 },
    { "TriggerComboCopycat", 137, 1, 1 },
    { "GoIfGlobalState", 138, 3, 3 },
    { "GoIfScreenState", 139, 3, 3 },
    { "GoIfAnyScreenState", 140, 5, 5 },
    { "GoIfScreenExState", 141, 3, 3 },
    { "GoIfAnyScreenExState", 142, 5, 5 },
    { "GoIfLevelState", 143, 4, 4 },
    { "GoIfLevelItem", 144, 4, 4 },
    { "GoIfSecrets", 145, 1, 1 },
    { "SetScreenExState", 146, 2, 2 },
    { "SetAnyScreenExState", 147, 4, 4 },
    { "SetGlobalState", 148, 2, 2 },
    { "SetLevelState", 149, 3, 3 },
    { "SetLevelItem", 150, 3, 3 },
    { "Counter", 151, 1, 1 },
    { "MaxCounter", 152, 1, 1 },
    { "KillHero", 153, 1, 1 },
    { "CollectItem", 154, 1, 1 },
    { "Delay", 155, 1, 1 },
    { "ForceDelay", 156, 1, 1 },
    { "GoIfBottle", 157, 3, 3 },
    { "ChangeBottle", 158, 3, 3 },
    { "Music", 159, 1, 1 },
    { "MusicRefresh", 160, 1, 1 },
    { "SetCurrentScreenD", 161, 2, 2 },
};

static const int Q255_SCC_COUNT = sizeof(g_scc_commands) / sizeof(g_scc_commands[0]);
static const int Q255_SCC_MAX_ARGS = 10;

// the largest argument the binary form can hold, and what a negative one becomes
static const int Q255_SCC_LARGEST_ARG = 65023;

static const SccCommand *find_scc_command(int code)
{
    for(int i = 0; i < Q255_SCC_COUNT; ++i)
    {
        if(g_scc_commands[i].code == code)
            return &g_scc_commands[i];
    }

    return NULL;
}

static const SccCommand *find_scc_command_named(const std::string &name)
{
    for(int i = 0; i < Q255_SCC_COUNT; ++i)
    {
        const char *known = g_scc_commands[i].name;

        if(strlen(known) != name.size())
            continue;

        size_t j = 0;

        while(j < name.size() && tolower((unsigned char)known[j]) == tolower((unsigned char)name[j]))
            ++j;

        if(j == name.size())
            return &g_scc_commands[i];
    }

    return NULL;
}

// Whether parsemsgcode in guys.cpp has a case for this code.
static bool scc_runs_here(int code)
{
    return (code >= 1 && code <= 17) || code == 20 || code == 21 || code == 25;
}

// ZQuest only (q255_keep_for_editor): how much of a text the conversion below left out, so
// its string writer knows when a changed text would lose what ZQuest never got.
static int g_editor_text_dropped = 0;

// Collects a string's text in the binary form, up to what MsgStr::s holds.
struct MsgWriter
{
    std::string text;
    bool full;
    size_t cap;     // MSGSIZE, or Q30_MSG_TEXT_MAX for a 3.0 string's whole text

    MsgWriter(size_t c = MSGSIZE) : full(false), cap(c) {}

    void literal(char c)
    {
        if(text.size() >= cap)
        {
            full = true;
            return;
        }

        text += c;
    }

    // A command goes in whole or not at all, and not where parsemsgcode won't read it.
    void command(const std::string &bytes)
    {
        if(text.size() >= cap - 2 || text.size() + bytes.size() > cap)
        {
            full = true;
            return;
        }

        text += bytes;
    }
};

// Steps over one argument of a binary command; see grab_next_argument in guys.cpp.
static bool skip_binary_argument(const std::string &str, size_t &i)
{
    if(i + 1 >= str.size())
        return false;

    ++i;

    if(i + 2 < str.size() && (byte)str[i + 1] == 255)
        i += 2;

    return true;
}

// Copies binary text, leaving out the commands this engine can't run along with
// their arguments (parse_legacy_binary_msg_str decides what is a command).
static void copy_binary_text(const std::string &str, MsgWriter &out)
{
    size_t last = 0;        // just past the last character that isn't a space

    for(size_t i = str.size(); i > 0; --i)
    {
        if(str[i - 1] != ' ')
        {
            last = i;
            break;
        }
    }

    size_t cur = 0;

    while(cur < last && !out.full)
    {
        byte c = (byte)str[cur];
        const SccCommand *defn = (c >= 32 && c <= 126) ? NULL : find_scc_command((int)c - 1);

        if(!defn)
        {
            out.literal(str[cur]);
            ++cur;
            continue;
        }

        size_t start = cur;

        for(int i = 0; i < defn->min_args; ++i)
        {
            if(!skip_binary_argument(str, cur))
                break;
        }

        ++cur;

        if(scc_runs_here(defn->code))
            out.command(str.substr(start, cur - start));
        else if(q255_keep_for_editor)
            ++g_editor_text_dropped;
    }

    // the spaces at the end
    while(cur < str.size() && !out.full)
    {
        out.literal(str[cur]);
        ++cur;
    }
}

enum
{
    Q255_NUM_OVERFLOW = 1,
    Q255_NUM_UNDERFLOW = 2,
    Q255_NUM_TOO_MANY_DEC = 4,
    Q255_NUM_TOO_FEW_DEC = 8
};

struct SccNumber
{
    int whole;              // the value without its decimals
    size_t next;            // just past the last digit
    bool has_decimal;
    int errs;
};

// parse_ascii_number in scc.cpp. False if there is no number at start.
static bool parse_scc_number(const std::string &str, size_t start, SccNumber &out)
{
    const int max_int = 214748;
    const int min_int = -214748;

    size_t i = start;

    if(i >= str.size())
        return false;

    bool negative = false;

    if(str[i] == '-')
    {
        negative = true;
        ++i;
    }

    if(i >= str.size() || !isdigit((unsigned char)str[i]))
        return false;

    int ipart = 0;
    int dpart = 0;
    int errs = 0;
    bool has_decimal = false;

    while(i < str.size() && isdigit((unsigned char)str[i]))
    {
        int digit = str[i] - '0';

        if(!errs)
        {
            if(negative)
            {
                if(ipart < min_int / 10 || (ipart == min_int / 10 && -digit < min_int % 10))
                {
                    errs |= Q255_NUM_UNDERFLOW;
                    ipart = min_int;
                }
                else
                    ipart = ipart * 10 - digit;
            }
            else
            {
                if(ipart > max_int / 10 || (ipart == max_int / 10 && digit > max_int % 10))
                {
                    errs |= Q255_NUM_OVERFLOW;
                    ipart = max_int;
                }
                else
                    ipart = ipart * 10 + digit;
            }
        }

        ++i;
    }

    if(i < str.size() && str[i] == '.')
    {
        has_decimal = true;
        ++i;

        int place = 1000;
        int max_dpart = 9999;

        if(ipart == max_int)
            max_dpart = 3647;
        else if(ipart == min_int)
            max_dpart = 3648;

        if(errs & (Q255_NUM_OVERFLOW | Q255_NUM_UNDERFLOW))
            dpart = max_dpart;

        if(i >= str.size() || !isdigit((unsigned char)str[i]))
            errs |= Q255_NUM_TOO_FEW_DEC;
        else
        {
            while(i < str.size() && place && isdigit((unsigned char)str[i]))
            {
                int digit = str[i] - '0';

                if(!errs)
                {
                    dpart += place * digit;

                    if(dpart > max_dpart)
                    {
                        errs |= negative ? Q255_NUM_UNDERFLOW : Q255_NUM_OVERFLOW;
                        dpart = max_dpart;
                    }
                }

                ++i;
                place /= 10;
            }

            if(i < str.size() && !place && isdigit((unsigned char)str[i]))
            {
                errs |= Q255_NUM_TOO_MANY_DEC;

                while(i < str.size() && isdigit((unsigned char)str[i]))
                    ++i;
            }
        }
    }

    out.whole = ipart;
    out.next = i;
    out.has_decimal = has_decimal;
    out.errs = errs;
    return true;
}

static void skip_to_slash(const std::string &str, size_t &cur)
{
    while(cur < str.size() && str[cur] != '\\')
        ++cur;
}

// The few arguments upstream lets carry decimals; the rest make a command invalid.
static bool scc_arg_allows_decimal(int code, int arg)
{
    switch(code)
    {
    case 3:     // GoIfScreenD
    case 161:   // SetCurrentScreenD
        return arg == 1;

    case 19:    // SetScreenD
    case 23:    // GoIfAnyScreenD
        return arg == 3;

    case 136:   // RunFrozenGenericScript
        return arg >= 2 && arg < Q255_SCC_MAX_ARGS;
    }

    return false;
}

// parse_ascii_scc_command in scc.cpp, with str[cur] on the opening backslash and
// another character after it. Leaves cur past the command, valid or not; why (ZQuest's string editor
// asks for it): what is wrong with one that isn't.
static bool parse_scc_command(const std::string &str, size_t &cur, int &code, int *args, int &num_args, std::string *why = NULL)
{
    const size_t last = str.size();
    const size_t first = cur;

    ++cur;

    bool has_code = false;
    bool decimal_code = false;
    int written_code = 0;

    if(isalpha((unsigned char)str[cur]))
    {
        size_t start = cur;
        skip_to_slash(str, cur);
        const SccCommand *named = find_scc_command_named(str.substr(start, cur - start));

        if(named)
        {
            written_code = named->code;
            has_code = true;
        }
    }
    else
    {
        SccNumber number;

        if(parse_scc_number(str, cur, number))
        {
            decimal_code = number.has_decimal;
            cur = number.next;
            written_code = number.whole;
            has_code = true;
        }
    }

    if(!has_code)
        skip_to_slash(str, cur);

    // The whole number is looked up, so one too big for a byte can't wrap round to a real
    // command (upstream 4dd4ee0, "out-of-range string command numbers ran a different command").
    const SccCommand *defn = find_scc_command(written_code);
    code = defn ? written_code : 0;
    int min_args = defn ? defn->min_args : 0;
    int max_args = defn ? defn->max_args : 0;

    int found = 0;
    int arg_errors = 0;
    bool non_numeric = false;
    bool double_slash = false;
    bool bad_decimal = false;

    while(cur < last)
    {
        if(str[cur] != '\\')
            break;

        if(cur + 1 == last || str[cur + 1] == ' ')
            break;

        ++cur;

        if(str[cur] == '\\')
        {
            double_slash = true;
            --cur;
            break;
        }

        int value = 0;
        SccNumber number;

        if(!parse_scc_number(str, cur, number))
        {
            non_numeric = true;
            skip_to_slash(str, cur);
        }
        else if(number.next < last && str[number.next] == '.')
        {
            non_numeric = true;
            cur = number.next;
            skip_to_slash(str, cur);
        }
        else
        {
            if(number.has_decimal && !scc_arg_allows_decimal(code, found))
            {
                bad_decimal = true;
                number.errs &= ~(Q255_NUM_TOO_FEW_DEC | Q255_NUM_TOO_MANY_DEC);
            }

            arg_errors |= number.errs;
            value = number.whole;
            cur = number.next;
        }

        if(found < Q255_SCC_MAX_ARGS)
            args[found] = value;

        ++found;
    }

    num_args = found < Q255_SCC_MAX_ARGS ? found : Q255_SCC_MAX_ARGS;

    bool missing_slash = cur == last || str[cur] != '\\';

    if(!missing_slash)
        ++cur;

    bool valid = code != 0 && !missing_slash && defn != NULL && found >= min_args && found <= max_args
                 && !arg_errors && !non_numeric && !double_slash && !bad_decimal && !decimal_code;

    if(why && !valid)
    {
        char l[100];

        if(decimal_code)
            *why = "A code's number is whole.";
        else if(!defn)
            *why = "There is no code of this name or number.";
        else if(missing_slash || double_slash)
            *why = "A code ends with a backslash, then a space or the end of the text.";
        else if(found < min_args || found > max_args)
        {
            if(min_args == max_args)
                snprintf(l, sizeof(l), "%s takes %d value%s, not %d.", defn->name, min_args, min_args == 1 ? "" : "s", found);
            else
                snprintf(l, sizeof(l), "%s takes %d to %d values, not %d.", defn->name, min_args, max_args, found);

            *why = l;
        }
        else if(non_numeric)
            *why = "A value isn't a number.";
        else if(bad_decimal)
            *why = "A value has decimals that must be whole.";
        else if(arg_errors & Q255_NUM_OVERFLOW)
            *why = "A value is too big (214748.3647 at most).";
        else if(arg_errors & Q255_NUM_UNDERFLOW)
            *why = "A value is too small (-214748.3648 at least).";
        else
            *why = "A value has no digit, or more than four, after its point.";
    }

    if(cur == last)
        return valid;

    if(str[cur] == ' ')
        ++cur;
    else
    {
        if(why && valid)
            *why = "A space belongs after a code's last backslash. (Code text " + str.substr(first, cur - first) + ")";

        valid = false;
    }

    return valid;
}

static void write_binary_command(int code, const int *args, int num_args, MsgWriter &out)
{
    std::string bytes;
    bytes += (char)((code % 254) + 1);

    for(int i = 0; i < num_args; ++i)
    {
        int arg = args[i];

        if(arg < 0 || arg > Q255_SCC_LARGEST_ARG)
            arg = Q255_SCC_LARGEST_ARG;

        bytes += (char)((arg % 254) + 1);

        if(arg >= 254)
        {
            bytes += (char)0xff;
            bytes += (char)(arg / 254);
        }
    }

    out.command(bytes);
}

// Writes str[start..end) as plain text. A byte under 32 would be a command in the
// binary form, so it can't be kept.
static void write_ascii_literal(const std::string &str, size_t &start, size_t end, MsgWriter &out)
{
    if(start != std::string::npos && end > start)
    {
        for(size_t i = start; i < end && !out.full; ++i)
        {
            if((byte)str[i] >= 32)
                out.literal(str[i]);
            else if(q255_keep_for_editor)
                ++g_editor_text_dropped;
        }
    }

    start = std::string::npos;
}

// parse_ascii_msg_str and serialize_legacy in scc.cpp: text from string version 11
// on. A command that doesn't parse stays in the text as written, as it does upstream.
static void copy_ascii_text(const std::string &str, MsgWriter &out)
{
    const size_t none = std::string::npos;
    const size_t last = str.size();
    size_t cur = 0;
    size_t literal_start = 0;

    while(cur < last && !out.full)
    {
        if(literal_start == none)
            literal_start = cur;

        char c = str[cur];

        if(c == '\n')
        {
            write_ascii_literal(str, literal_start, cur, out);
            ++cur;
            write_binary_command(MSGC_NEWLINE, NULL, 0, out);
            continue;
        }

        if(c == '{')
        {
            // A braced segment stays in the text as written. Escaped characters inside it are
            // skipped, so neither \} nor the second slash of \\ can end (or fail to end) it,
            // and the character after the } is kept (upstream 0d5240e and 80059dd).
            write_ascii_literal(str, literal_start, cur, out);
            literal_start = cur;
            ++cur;

            while(cur < last)
            {
                if(str[cur] == '\\' && cur + 1 < last)
                {
                    cur += 2;
                    continue;
                }

                if(str[cur++] == '}')
                    break;
            }

            if(cur > last)
                cur = last;

            write_ascii_literal(str, literal_start, cur, out);
            continue;
        }

        if(c != '\\')
        {
            ++cur;
            continue;
        }

        if(cur + 1 < last)
        {
            char next = str[cur + 1];

            if(next == '{' || next == '}')
            {
                write_ascii_literal(str, literal_start, cur, out);
                literal_start = cur + 1;
                cur += 2;
                continue;
            }

            if(next == '\\')
            {
                write_ascii_literal(str, literal_start, cur + 1, out);
                cur += 2;
                continue;
            }
        }

        if(cur + 1 == last)
        {
            write_ascii_literal(str, literal_start, cur, out);
            literal_start = cur;
            ++cur;
            write_ascii_literal(str, literal_start, cur, out);
            break;
        }

        size_t command_start = cur;
        int code = 0;
        int args[Q255_SCC_MAX_ARGS];
        int num_args = 0;

        if(parse_scc_command(str, cur, code, args, num_args))
        {
            write_ascii_literal(str, literal_start, command_start, out);

            if(scc_runs_here(code))
                write_binary_command(code, args, num_args, out);
            else if(q255_keep_for_editor)
                ++g_editor_text_dropped;
        }
        else
            write_ascii_literal(str, literal_start, cur, out);
    }

    write_ascii_literal(str, literal_start, last, out);
}

// Fills t.s from a string's bytes as the file holds them. When the text doesn't fit and whole
// is given, whole gets all of it (up to Q30_MSG_TEXT_MAX), for q30_set_msg_long_text.
static void store_message_text(MsgStr &t, const std::string &raw, bool ascii, std::string *whole = NULL)
{
    MsgWriter out;
    const std::string text = raw.substr(0, raw.find('\0'));

    if(ascii)
        copy_ascii_text(text, out);
    else
        copy_binary_text(text, out);

    if(out.full && q255_keep_for_editor)
        ++g_editor_text_dropped;

    memcpy(t.s, out.text.data(), out.text.size());
    t.s[out.text.size()] = 0;

    if(whole)
    {
        whole->clear();

        if(out.full)
        {
            MsgWriter all(Q30_MSG_TEXT_MAX);

            if(ascii)
                copy_ascii_text(text, all);
            else
                copy_binary_text(text, all);

            *whole = all.text;
        }
    }
}

// For ZQuest's string writer only (src/port/zqeditor/zqw_basic.cpp), which checks with these
// that the text it writes reads back as the text ZQuest holds. Without q255_keep_for_editor
// (the player) they do nothing.

// What this reader makes of a string's text as the file holds it, into out[MSGSIZE+1];
// dropped: whether it left anything out (commands this engine doesn't run, text past MSGSIZE).
bool q255_editor_message_text(char *out, const char *raw, size_t n, bool ascii, bool *dropped)
{
    if(!q255_keep_for_editor)
        return false;

    MsgStr t;
    memset(&t, 0, sizeof(t));
    g_editor_text_dropped = 0;
    store_message_text(t, std::string(raw, n), ascii);
    memcpy(out, t.s, MSGSIZE + 1);

    if(dropped)
        *dropped = g_editor_text_dropped != 0;

    return true;
}

// How many arguments a text command takes in the binary form, -1 for no such command, and
// whether this engine runs it (otherwise the reader leaves it out).
int q255_editor_command_args(int code, bool *runs_here)
{
    const SccCommand *c = q255_keep_for_editor ? find_scc_command(code) : NULL;

    if(runs_here)
        *runs_here = c && scc_runs_here(code);

    return c ? c->min_args : -1;
}

// ---- for ZQuest's string editor (q255_text.h) ----

#ifdef ZC_ZQEDITOR

void q255_text_codes(const std::string &str, std::vector<Q255TextCode> &out)
{
    const size_t last = str.size();
    size_t cur = 0;
    out.clear();

    while(cur < last)               // (as copy_ascii_text)
    {
        const char c = str[cur];

        if(c == '{')
        {
            ++cur;

            while(cur < last)
            {
                if(str[cur] == '\\' && cur + 1 < last)
                {
                    cur += 2;
                    continue;
                }

                if(str[cur++] == '}')
                    break;
            }

            continue;
        }

        if(c != '\\' || cur + 1 == last)
        {
            ++cur;
            continue;
        }

        if(str[cur + 1] == '{' || str[cur + 1] == '}' || str[cur + 1] == '\\')
        {
            cur += 2;
            continue;
        }

        Q255TextCode t;
        int args[Q255_SCC_MAX_ARGS], num_args = 0;
        t.start = cur;
        t.code = 0;
        t.valid = parse_scc_command(str, cur, t.code, args, num_args, &t.why);
        t.length = cur - t.start;

        // the arguments as they are written: what stands between the slashes after the code
        size_t at = str.find('\\', t.start + 1);

        for(int i = 0; t.valid && i < num_args && at != std::string::npos; ++i)
        {
            const size_t next = str.find('\\', at + 1);
            t.args.push_back(str.substr(at + 1, next == std::string::npos ? next : next - at - 1));
            at = next;
        }

        out.push_back(t);
    }
}

static std::string scc_as_text(int code, const std::vector<std::string> &args)
{
    const SccCommand *c = find_scc_command(code);
    std::string s = "\\" + (c ? std::string(c->name) : std::to_string(code));

    for(size_t i = 0; i < args.size(); ++i)
        s += "\\" + args[i];

    return s + "\\ ";
}

std::string q255_text_named(const std::string &text)
{
    std::vector<Q255TextCode> codes;
    q255_text_codes(text, codes);
    std::string out;
    size_t at = 0;

    for(size_t i = 0; i < codes.size(); ++i)
    {
        if(!codes[i].valid)
            continue;

        out.append(text, at, codes[i].start - at);
        out += scc_as_text(codes[i].code, codes[i].args);
        at = codes[i].start + codes[i].length;
    }

    return out + text.substr(at);
}

bool q255_text_to_binary(const std::string &text, size_t max, std::string &out)
{
    MsgWriter w(max);
    copy_ascii_text(text, w);
    out = w.text;
    return !w.full;
}

bool q255_binary_to_text(const std::string &str, std::string &out)
{
    size_t last = str.find_last_not_of(' ');        // (as copy_binary_text: the spaces at the end are no codes)
    last = last == std::string::npos ? 0 : last + 1;
    out.clear();

    for(size_t cur = 0; cur < str.size(); ++cur)
    {
        const byte c = (byte)str[cur];
        const SccCommand *defn = (c >= 32 && c <= 126) || cur >= last ? NULL : find_scc_command((int)c - 1);

        if(!defn)
        {
            if(c < 32)
                return false;

            if(c == '\\' || c == '{')
                out += '\\';

            out += (char)c;
            continue;
        }

        std::vector<std::string> args;

        for(int i = 0; i < defn->min_args; ++i)
        {
            size_t at = cur;

            if(!skip_binary_argument(str, cur))
                return false;

            args.push_back(std::to_string((byte)str[at + 1] - 1 + (cur - at > 1 ? 254 * (byte)str[cur] : 0)));
        }

        if(defn->code == MSGC_NEWLINE)
            out += '\n';
        else
            out += scc_as_text(defn->code, args);
    }

    return true;
}

#endif

// ---- save menus -----------------------------------------------------------------

// p_getvar(script_config *): the script, the run args (p_getarr reads at most the
// 8 the array has, whatever count the file gives) and the instance values.
static void read_script_config(Q255Section &s, Q30SaveMenuOption &o)
{
    o.script = s.igetw();

    word args = s.igetw();
    for(word q = 0; q < args && !s.failed; ++q)
    {
        long v = s.igetl_s();
        if(q < 8)
            o.initd[q] = v;
    }

    o.inst = q30_read_inst(s);
}

// The menus (upstream's readmisc): kept for the player (q30_savemenu.h); ZQuest keeps the
// section's own bytes.
static int read_save_menus(Q255Section &s)
{
    byte count = s.getc();

    if(count > Q255_MAX_SAVE_MENUS)
        return qe_invalid;

#ifdef ZC_PLAYER_BUILD
    if(s.keep)
        q30_savemenus_clear();
#endif

    for(int i = 0; i < count && !s.failed; ++i)
    {
        if(s.getc() != 0)           // this menu is empty
            continue;

        Q30SaveMenu m;
        m.name = s.getcstr();
        m.flags = s.igetw();
        m.cursor_tile = s.igetl_s();
        m.cursor_cset = s.getc();

        if(s.version < 19)
        {
            m.cursor_sfx = s.getc();
            m.choose_sfx = s.getc();
        }
        else
        {
            m.cursor_sfx = s.igetw();
            m.choose_sfx = s.igetw();
        }

        m.bg_color = s.getc();
        m.hspace = s.getc();
        m.vspace = s.getc();
        m.opt_x = s.getc();
        m.opt_y = s.getc();
        m.text_align = s.getc();
        m.textbox_align = s.getc();
        m.close_frames = s.igetw();
        m.close_flash_rate = s.getc();
        word music = s.igetw();     // a midi number before v18 (upstream makes a music for it; not here)
        m.music = s.version < 18 ? 0 : music;
        m.bg_tile = s.igetl_s();
        m.bg_cset = s.getc();
        m.bg_tw = s.getc();
        m.bg_th = s.getc();

        if(s.version >= 23)
        {
            m.opt_sel_x_offset = (short)s.igetw();
            m.opt_sel_y_offset = (short)s.igetw();
        }

        byte options = s.getc();

        for(int j = 0; j < options && !s.failed; ++j)
        {
            Q30SaveMenuOption o;
            o.text = s.getcstr();
            o.flags = s.igetw();
            o.color = s.getc();
            o.picked_color = s.getc();
            o.font = s.igetl_s();

            if(s.version >= 22)
                read_script_config(s, o);
            else
                o.script = s.igetw();

            if(s.version >= 23)
            {
                o.shadow_type = s.getc();
                o.shadow_color = s.getc();
                o.picked_shadow_color = s.getc();
            }

            m.options.push_back(o);
        }

        if(s.version >= 23)
        {
            byte texts = s.getc();

            for(int j = 0; j < texts && !s.failed; ++j)
            {
                Q30SaveMenuMiscText mt;
                mt.text = s.getcstr();
                mt.color = s.getc();
                mt.shadow_type = s.getc();
                mt.shadow_color = s.getc();
                mt.font = s.igetl_s();
                mt.x = s.getc();
                mt.y = s.getc();
                mt.text_align = s.getc();
                m.misc_texts.push_back(mt);
            }
        }

#ifdef ZC_PLAYER_BUILD
        if(s.keep && !s.failed)
            if(Q30SaveMenu *slot = q30_savemenu_slot(i))
                *slot = m;
#endif
    }

    byte game_over = s.getc(), f6 = s.getc();     // savemenu_game_over, savemenu_f6
#ifdef ZC_PLAYER_BUILD
    if(s.keep && !s.failed)
        q30_savemenu_set_special(game_over, f6);

    if(s.keep && getenv("ZC_Q30_TRACE"))    // diagnostics only
    {
        int menus = 0;
        for(int i = 0; i < count; ++i)
            if(Q30SaveMenu *m = q30_savemenu_slot(i))
                menus += !m->options.empty();
        al_trace("q30 save menus: %d with options of %d, game over %d, F6 %d\n", menus, (int)count, (int)game_over, (int)f6);
    }
#else
    (void)game_over;
    (void)f6;
#endif

    return s.failed ? qe_invalid : 0;
}

// Moves items with hasitem clear to the end of each shop, as readmisc does. ids holds each
// shop's whole item numbers (shoptype keeps a byte), moved along with them.
static void sort_shop_items(miscQdata &m, word (*ids)[3])
{
    for(int i = 0; i < Q255_MAX_SHOPS; ++i)
    {
        shoptype &shop = m.shop[i];

        for(int j = 0; j < 2; ++j)
        {
            for(int k = 0; k < 2 - j; ++k)
            {
                if(shop.hasitem[k] == 0)
                {
                    byte item = shop.item[k];
                    shop.item[k] = shop.item[k + 1];
                    shop.item[k + 1] = item;

                    word id = ids[i][k];
                    ids[i][k] = ids[i][k + 1];
                    ids[i][k + 1] = id;

                    word price = shop.price[k];
                    shop.price[k] = shop.price[k + 1];
                    shop.price[k + 1] = price;

                    byte has = shop.hasitem[k];
                    shop.hasitem[k] = shop.hasitem[k + 1];
                    shop.hasitem[k + 1] = has;
                }
            }
        }
    }
}

// Moves empty strings to the end of each info shop, as readmisc does.
static void sort_info_strings(miscQdata &m)
{
    for(int i = 0; i < Q255_MAX_INFOS; ++i)
    {
        infotype &info = m.info[i];

        for(int j = 0; j < 2; ++j)
        {
            for(int k = 0; k < 2 - j; ++k)
            {
                if(info.str[k] == 0)
                {
                    word str = info.str[k];
                    info.str[k] = info.str[k + 1];
                    info.str[k + 1] = str;

                    word price = info.price[k];
                    info.price[k] = info.price[k + 1];
                    info.price[k + 1] = price;
                }
            }
        }
    }
}

// The ZC version this quest was built with, as text, for the window title.
char q255_quest_built_with[48];

// id: major, minor, patch, fourth, alpha, beta, gamma, release
static void note_built_with(const int *id, bool nightly, const std::string &text)
{
    char buf[80] = "";

    if(id[0] >= 3 && !text.empty())
    {
        snprintf(buf, sizeof(buf), "%s", text.c_str());
    }
    else if(id[0] > 0)
    {
        // 2.55 alpha 86 wrote 56 as its second number
        int minor = (id[0] == 2 && id[1] == 56 && id[4] == 86) ? 55 : id[1];
        size_t n = snprintf(buf, sizeof(buf), "%d.%d.%d", id[0], minor, id[2]);

        if(id[3] > 0)
            n += snprintf(buf + n, sizeof(buf) - n, ".%d", id[3]);

        const char *stage = id[7] ? NULL : id[6] ? "Gamma" : id[5] ? "Beta" : id[4] ? "Alpha" : NULL;
        int stage_number = id[6] ? id[6] : id[5] ? id[5] : id[4];

        if(stage && stage_number > 0)
            n += snprintf(buf + n, sizeof(buf) - n, " %s %d", stage, stage_number);
        else if(stage)
            n += snprintf(buf + n, sizeof(buf) - n, " %s", stage);

        if(nightly)
            snprintf(buf + n, sizeof(buf) - n, " Nightly");
    }

    // It comes from the quest file: printable characters only
    size_t out = 0;

    for(const char *p = buf; *p && out < sizeof(q255_quest_built_with) - 1; ++p)
        if(*p >= 0x20 && *p < 0x7F)
            q255_quest_built_with[out++] = *p;

    q255_quest_built_with[out] = 0;
}

// The header's build and version numbers (major, minor, patch; 0 before header v4), for
// load fixes that depend on them.
int q255_header_build = 0;
int q255_header_version[3] = {0, 0, 0};
// All of the header's version numbers (major, minor, patch, fourth, alpha, beta, gamma, release),
// whether it says Nightly, and its version text (header v9), as upstream names its timed saves
// by them; ZQuest only.
int q255_header_version_ids[8] = {0, 0, 0, 0, 0, 0, 0, 0};
bool q255_header_nightly = false;
std::string q255_header_version_text;

int q255_read_header(Q255Section &s, byte *map_count, byte *midi_flags)
{
    if(s.keep)
        q255_quest_built_with[0] = 0;

    if(s.version < 3 || s.version > 9)
        return Q255_NOT_HANDLED;

    int version_id[8] = {0};
    bool nightly = false;
    std::string version_text;

    zquestheader h;
    memset(&h, 0, sizeof(h));

    if(s.keep && s.header)
        memcpy(&h, s.header, sizeof(h));

    h.build = s.getc();
    s.read(h.pwd_hash, sizeof(h.pwd_hash));
    h.internal = s.igetw();
    h.quest_number = s.getc();
    // these grew from 9 to 16 bytes in header v8; 2.53 keeps the first 8 characters
    s.read(h.version, sizeof(h.version));
    if(s.version >= 8)
        s.skip(16 - sizeof(h.version));
    h.version[sizeof(h.version) - 1] = 0;
    s.read(h.minver, sizeof(h.minver));
    if(s.version >= 8)
        s.skip(16 - sizeof(h.minver));
    h.minver[sizeof(h.minver) - 1] = 0;
    s.read(h.title, sizeof(h.title));
    h.title[sizeof(h.title) - 1] = 0;
    s.read(h.author, sizeof(h.author));
    h.author[sizeof(h.author) - 1] = 0;
    h.use_keyfile = s.getc();
    h.data_flags[ZQ_TILES] = s.getc();
    s.skip(4);
    h.data_flags[ZQ_CHEATS2] = s.getc();
    s.skip(14);
    s.read(h.templatepath, sizeof(h.templatepath));
    h.templatepath[sizeof(h.templatepath) - 1] = 0;     // used as text; cut off at its size, as upstream (960a22cc3)
    byte maps = s.getc();

    if(s.version >= 4)
    {
        for(int i = 0; i < 8; ++i)
            version_id[i] = (int)s.igetl();


        s.skip(2 + 4);          // build date
        s.skip(3 * 256);        // devsig, compiler name, compiler version
        s.skip(1024);           // product name
        s.skip(1 + 4 * 4 + 2);  // compiler id, compiler version numbers, developer id
        s.skip(1024);           // module name
        s.skip(2 * 256);        // build date and time stamps
    }

    if(s.version >= 5)
        s.skip(6);              // build time zone

    if(s.version >= 6)
        s.skip(1);              // external zinfo

    if(s.version >= 7)
        nightly = s.getc() != 0;

    if(s.version >= 9)
        version_text = s.getcstr();

    if(s.failed)
        return qe_invalid;

    if(s.keep)
    {
        if(s.header)
            memcpy(s.header, &h, sizeof(h));

        note_built_with(version_id, nightly, version_text);

        q255_header_build = h.build;
        q255_header_version[0] = version_id[0];
        // 2.55 alpha 86 wrote 56 as its second number
        q255_header_version[1] = (version_id[0] == 2 && version_id[1] == 56 && version_id[4] == 86) ? 55 : version_id[1];
        q255_header_version[2] = version_id[2];

        for(int i = 0; i < 8; ++i)
            q255_header_version_ids[i] = version_id[i];

        q255_header_version_ids[1] = q255_header_version[1];
        q255_header_nightly = nightly;
        q255_header_version_text = version_text;

        if(map_count)
            *map_count = maps;

        // this format has no midi flags here: the tunes section sets them
        if(midi_flags)
            memset(midi_flags, 0, MIDIFLAGS_SIZE);
    }

    return 0;
}

int q255_read_rules(Q255Section &s)
{
    if(s.version < 13 || s.version > 18)
        return Q255_NOT_HANDLED;

    size_t total = s.version < 15 ? (size_t)QUESTRULES_SIZE : Q255_RULES_SIZE;

    if(!s.has(total))
    {
        s.failed = true;
        return qe_invalid;
    }

    byte rules[Q255_RULES_SIZE];
    memset(rules, 0, sizeof(rules));
    s.read(rules, total);

    if(s.keep)
    {
        void q30_set_quest_rules(const byte *rules, size_t bytes);
        q30_set_quest_rules(rules, total);
    }

    if(s.version > 17)
    {
        dword compile_setting_version = s.igetl();

        if(compile_setting_version > 0)
        {
            word settings = s.igetw();
            s.skip((size_t)settings * (2 + 4));     // id, value
        }
    }

    if(s.failed)
        return qe_invalid;

    // what readrules does by build, for the one version that reaches this loader
    const int build = s.header ? (int)s.header->build : 0;

    // not stored in the engine, so it applies whichever sections are being kept
    g_old_string_frame = !s.header || build < 50 || get_bit(rules, Q255_QR_STRING_FRAME_OLD_WIDTH_HEIGHT) != 0;
    g_old_string_margins = get_bit(rules, Q255_QR_OLD_STRING_EDITOR_MARGINS) != 0;

    if(s.keep)
    {
        extern dword q255_compat_rule_version;
        const dword compat = s.version > 16 ? q255_compat_rule_version : 0;
        g_old_subscr = compat < 53 || get_bit(rules, Q255_QR_OLD_SUBSCR) != 0;
        g_old_gauge_layout = compat < 53 || get_bit(rules, Q255_QR_OLD_GAUGE_TILE_LAYOUT) != 0;
        al_trace("2.55 rules: compat version %d, old subscreen order %d\n", (int)compat, g_old_subscr ? 1 : 0);

        if(getenv("ZC_Q255_DUMP_USE"))
        {
            for(int n = 0; n < (int)total * 8; ++n)
                if(get_bit(rules, n))
                    al_trace("use rule %d\n", n);
        }
    }

    if(s.keep)
    {
        memcpy(quest_rules, rules, QUESTRULES_SIZE);

        // From compat rule version 12 the bit means "show the intro" (upstream's qr_GANONINTRO);
        // quests saved before that (Alpha 96-99 builds included) still store 2.53's meaning.
        extern dword q255_compat_rule_version;

        if(s.version > 16 && q255_compat_rule_version >= 12)
            set_bit(quest_rules, qr_NOGANONINTRO, get_bit(quest_rules, qr_NOGANONINTRO) ? 0 : 1);

        if(build < 42)
            set_bit(quest_rules, qr_BITMAPOFFSETFIX, 0);

        // readrules resets these for every quest
        memset(extra_rules, 0, EXTRARULES_SIZE);
        set_bit(extra_rules, er_SHORTDGNWALK, get_bit(rules, Q255_QR_SHORTDGNWALK) ? 1 : 0);
        set_bit(extra_rules, er_BROKENCHARINTDRAWING, get_bit(rules, Q255_QR_BROKENCHARINTDRAWING) ? 1 : 0);
    }

    return 0;
}

int q30_msg_limit = 8192;   // Game->CreateMessage: how many strings the quest can hold (q30.h)

int q255_read_strings(Q255Section &s)
{
    if(s.version < 5 || s.version > 13)
        return Q255_NOT_HANDLED;

    word count = s.igetw();

    if(s.failed)
        return qe_invalid;

    if(s.keep)
    {
        if(count >= msg_strings_size)
        {
            MsgStr *grown = (MsgStr *)_al_sane_realloc(MsgStrings, sizeof(MsgStr) * MAXMSGS);

            if(grown == NULL)
                return qe_nomem;

            MsgStrings = grown;
            memset(MsgStrings, 0, sizeof(MsgStr) * MAXMSGS);
            msg_strings_size = MAXMSGS;
        }

        init_msgstrings(0, msg_strings_size);
        q30_clear_msg_layouts();
        // the player's message engine (q30_msg.cpp) keeps every string as upstream does;
        // upstream's reader turns qr_OLD_STRING_EDITOR_MARGINS on for sections before v7
        q30_msg_clear_strings();
        q30_msg_set_rules(g_old_string_frame, g_old_string_margins || s.version < 7);
    }

    for(int i = 0; i < count && !s.failed; ++i)
    {
        MsgStr t;
        memset(&t, 0, sizeof(t));
        Q30MsgStr q;    // upstream's MsgStr, for the player's message engine

        long length = MSGSIZE + 1;

        if(s.version >= 9)
        {
            length = s.igetl_s();

            if(length < 0 || length > 8193)
                return qe_invalid;
        }

        // the player keeps a longer text whole beside MsgStrings (q30_msg_long_text)
        std::string whole;
        const std::string raw = s.getstr((size_t)length);
        store_message_text(t, raw, s.version >= 11, q255_keep_for_editor ? NULL : &whole);

        if(s.keep && !s.failed && !whole.empty())
            q30_set_msg_long_text(i, whole.c_str());

        // upstream ends the text at its first zero and at 8192 characters
        q.text = raw.substr(0, raw.find('\0')).substr(0, 8192);
        q.ascii = s.version >= 11;

        t.nextstring = s.igetw();

        long tile = s.version >= 6 ? s.igetl_s() : (long)s.igetw();
        q255_note_tile("message", (unsigned long)tile);
        t.tile = (tile < 0 || tile > Q255_LAST_FRAME_TILE) ? 0 : (tile_id)tile;

        t.cset = s.getc();
        t.trans = s.getc() != 0;
        t.font = s.getc();          // 3.0 font numbers: setmsgfont's q30_font, else the default font
        t.x = s.igetw_s();
        t.y = s.igetw_s();
        t.w = s.igetw();
        t.h = s.igetw();
        const int box_w = t.w, box_h = t.h;     // as upstream draws the box (new frames)

        // this engine draws a frame 16 wider and taller than w and h
        if(!g_old_string_frame)
        {
            t.w = t.w > 16 ? t.w - 16 : 0;
            t.h = t.h > 16 ? t.h - 16 : 0;
        }

        t.hspace = s.getc();
        t.vspace = s.getc();
        t.stringflags = s.getc();

        if(s.version < 13)
            t.stringflags &= ~(0x04 | 0x08);    // defined once, never valid

        q.tile = t.tile;
        q.cset = t.cset;
        q.trans = t.trans;
        q.font = t.font;
        q.x = t.x;
        q.y = t.y;
        q.w = (word)box_w;
        q.h = (word)box_h;
        q.hspace = t.hspace;
        q.vspace = t.vspace;
        q.stringflags = t.stringflags;
        q.nextstring = t.nextstring;

        byte margins[4] = { 8, 0, 8, 0 };     // up, down, left, right
        bool has_margins = false;

        if(s.version >= 7)
        {
            s.read(margins, 4);
            has_margins = true;

            // upstream's wrap limit is (box w) - margins[right], counted from the left margin
            // here; with old frames w is the box's inside, so it is 16 less
            const int ml = g_old_string_margins ? 8 : margins[2];
            const int mr = g_old_string_margins ? -8 : margins[3];

            if(s.keep)
                q30_set_msg_wrap_extra(i, (g_old_string_frame ? 0 : 16) - (ml + mr));

            for(int k = 0; k < 4; ++k)
                q.margins[k] = margins[k];

            // the portrait: tile, cset, x, y, width and height in tiles
            q.portrait_tile = s.igetl_s();
            q.portrait_cset = s.getc();
            q.portrait_x = s.getc();
            q.portrait_y = s.getc();
            q.portrait_tw = s.getc();
            q.portrait_th = s.getc();
        }

        if(s.version >= 8)
        {
            q.shadow_type = s.getc();
            q.shadow_color = s.getc();
        }

        if(s.version >= 10)
            q.drawlayer = s.getc();

        if(s.version >= 12)
        {
            word sfx = s.igetw();
            t.sfx = sfx > Q255_MAX_SFX_ID ? 0 : (byte)sfx;
            q.sfx = sfx;
        }
        else
        {
            t.sfx = s.getc();
            q.sfx = t.sfx;
        }

        t.listpos = s.igetw();

        // the "more" icon: sprite, anchor, x, y (upstream's message_icon)
        bool has_icon = false;
        int icon_sprite = -1, icon_anchor = 0, icon_x = 0, icon_y = 0;

        if(s.version >= 13)
        {
            has_icon = true;
            icon_sprite = s.igetw_s();
            icon_anchor = s.getc();
            icon_x = s.igetw_s();
            icon_y = s.igetw_s();

            // the scroll up and scroll down icons, the scroll speeds and the advance, menu
            // move and menu close sounds
            q.icons[0].sprite = (short)icon_sprite;
            q.icons[0].anchor = (byte)icon_anchor;
            q.icons[0].x = (short)icon_x;
            q.icons[0].y = (short)icon_y;

            for(int k = 1; k < 3; ++k)
            {
                q.icons[k].sprite = (short)s.igetw_s();
                q.icons[k].anchor = s.getc();
                q.icons[k].x = (short)s.igetw_s();
                q.icons[k].y = (short)s.igetw_s();
            }

            q.active_scroll_speed = s.getc();
            q.passive_scroll_speed = s.getc();
            q.adv_sfx = s.igetw();
            q.menu_move_sfx = s.igetw();
            q.menu_close_sfx = s.igetw();
        }
        else
        {
            q.adv_sfx = 0;
            q.menu_move_sfx = q.sfx;
            q.menu_close_sfx = 0;
        }

        if(s.keep && !s.failed)
            q30_msg_set_string(i, q);

        // Upstream draws text from the margins and stops at the bottom one; old frames keep
        // the box 16 bigger than w and h. Strings under qr_OLD_STRING_EDITOR_MARGINS lay out
        // as 2.53 did, but still take their own "more" icon.
        if(s.keep && !s.failed && (has_margins || has_icon))
        {
            int m[4];

            if(has_margins && !g_old_string_margins)
                for(int k = 0; k < 4; ++k)
                    m[k] = margins[k];
            else
            {
                m[0] = 8; m[1] = 8; m[2] = 8; m[3] = 8;   // 2.53's 8 in, h - 16 deep
            }

            // (upstream's draw_icon anchors to w and h as given, whichever frame style)
            q30_set_msg_layout(i, box_w, box_h, m, has_icon, icon_sprite, icon_anchor, icon_x, icon_y);
        }

        if(s.keep && !s.failed)
            memcpy(&MsgStrings[i], &t, sizeof(t));
    }

    if(s.failed)
        return qe_invalid;

    if(s.keep)
    {
        msg_count = count;
        q30_msg_limit = count >= 8192 ? MAXMSGS : 8192;
    }

    return 0;
}

int q255_read_misc(Q255Section &s)
{
    if(s.version < 7 || s.version > 23)
        return Q255_NOT_HANDLED;

    const bool keep = s.keep && s.misc != NULL;

    miscQdata temp;
    memset(&temp, 0, sizeof(temp));

    if(keep)
        memcpy(&temp, s.misc, sizeof(temp));

    memset(temp.shop, 0, sizeof(temp.shop));
    memset(temp.info, 0, sizeof(temp.info));

    // each shop's item numbers in full (the player sells items 256 and up too)
    static word shop_ids[Q255_MAX_SHOPS][3];
    memset(shop_ids, 0, sizeof(shop_ids));

    // shops
    word shops = s.igetw();

    for(int i = 0; i < shops && !s.failed; ++i)
    {
        shoptype shop;
        memset(&shop, 0, sizeof(shop));
        s.read(shop.name, sizeof(shop.name));

        word items[3];

        for(int j = 0; j < 3; ++j)
            items[j] = s.version >= 20 ? s.igetw() : (word)s.getc();

        for(int j = 0; j < 3; ++j)
            shop.price[j] = s.igetw();

        for(int j = 0; j < 3; ++j)
            shop.hasitem[j] = s.getc();

        for(int j = 0; j < 3; ++j)
        {
#ifdef ZC_PLAYER_BUILD
            // the player keeps items 256 and up in shop_ids (q30_set_shop_item); the byte gets 0
            if(items[j] > Q255_MAX_ITEM_ID && items[j] < Q30_MAXITEMS)
            {
                if(i < Q255_MAX_SHOPS)
                    shop_ids[i][j] = items[j];

                shop.item[j] = 0;
                continue;
            }
#endif
            if(items[j] > Q255_MAX_ITEM_ID)
            {
                items[j] = 0;
                shop.hasitem[j] = 0;
            }

            shop.item[j] = (byte)items[j];

            if(i < Q255_MAX_SHOPS)
                shop_ids[i][j] = items[j];
        }

        if(i < Q255_MAX_SHOPS)
            temp.shop[i] = shop;
    }

    sort_shop_items(temp, shop_ids);

#ifdef ZC_PLAYER_BUILD
    if(keep)
    {
        q30_set_shop_item(-1, 0, 0);

        for(int i = 0; i < Q255_MAX_SHOPS; ++i)
            for(int j = 0; j < 3; ++j)
                if(shop_ids[i][j] > Q255_MAX_ITEM_ID)
                    q30_set_shop_item(i, j, shop_ids[i][j]);
    }
#endif

    // infos
    word infos = s.igetw();

    for(int i = 0; i < infos && !s.failed; ++i)
    {
        infotype info;
        memset(&info, 0, sizeof(info));
        s.read(info.name, sizeof(info.name));

        for(int j = 0; j < 3; ++j)
            info.str[j] = s.igetw();

        for(int j = 0; j < 3; ++j)
            info.price[j] = s.igetw();

        if(i < Q255_MAX_INFOS)
            temp.info[i] = info;
    }

    sort_info_strings(temp);

    // warp rings: some quests store more than the engine has
    word warprings = s.igetw();

    for(int i = 0; i < warprings && !s.failed; ++i)
    {
        const bool store = i < Q255_MAX_WARP_RINGS;

        if(keep)
            q255_note_offset("warpring", i, s.pos);

        for(int j = 0; j < 9; ++j)
        {
            word dmap = s.igetw();

            // as upstream (aa30a0f29): only a damaged quest has a DMap past the last one
            if(store)
                temp.warp[i].dmap[j] = dmap < MAXDMAPS ? dmap : (word)0;
        }

        for(int j = 0; j < 9; ++j)
        {
            byte scr = s.getc();

            if(store)
                temp.warp[i].scr[j] = scr;
        }

        byte size = s.getc();

        // a ring holds at most nine warps; only a damaged quest says otherwise (aa30a0f29)
        if(store)
            temp.warp[i].size = size < 9 ? size : (byte)9;
    }

    s.read(temp.triforce, sizeof(temp.triforce));
    temp.endstring = s.igetw();

    // shops' strings, one per item for sale: kept for the player (q30_set_shop_string)
    if(keep)
        q30_set_shop_string(-1, 0, 0);

    if(s.version >= 8)
        for(int i = 0; i < (int)shops; ++i)
            for(int j = 0; j < 3; ++j)
            {
                const int str = s.igetw();

                if(keep && !s.failed)
                    q30_set_shop_string(i, j, str);
            }

    if(s.keep)
        memset(q30_questmisc, 0, sizeof(q30_questmisc));

    if(s.version >= 9)
    {
        for(int i = 0; i < 32; ++i)         // quest misc (Game->Misc[])
        {
            const long v = s.igetl_s();

            if(s.keep && !s.failed)
                q30_questmisc[i] = v;
        }

        s.skip(32 * 128);                   // retired string labels
    }

    q30_zscript_last_compiled = s.version >= 11 ? s.igetl_s() : 0;    // last compiled zscript version (Game->ZScriptVersion)

    // misc sprites (falling, drowning, switch poof...), kept for 2.55+ game code
    for(int i = 0; i < 256; ++i)
    {
        int spr = s.version >= 21 ? (int)s.igetw() : s.version >= 12 ? (int)s.getc() : 0;

        // as upstream (4accb7ebc): only a damaged quest has a sprite past its last one (8192)
        if(spr >= 8192)
            spr = 0;

        if(keep && !s.failed)
            q30_set_misc_sprite(i, spr);
    }

    // bottle types and bottle shops, and the misc sounds bottles play: kept beside QMisc
    // for 2.55+ quests (q30_triggers.cpp)
    if(keep)
        q30_bottles_clear();

    if(s.version >= 13)
    {
        for(int i = 0; i < 64; ++i)
        {
            Q30BottleType bt;
            memset(&bt, 0, sizeof(bt));
            s.read(bt.name, 32);

            for(int j = 0; j < 3; ++j)
            {
                bt.counter[j] = (signed char)s.getc();
                bt.amount[j] = s.igetw();
            }

            bt.flags = s.getc();
            bt.next_type = s.getc();

            if(keep && !s.failed)
                q30_set_bottle_type(i, bt);
        }

        for(int i = 0; i < 256; ++i)
        {
            Q30BottleShop bs;
            memset(&bs, 0, sizeof(bs));
            s.read(bs.name, 32);

            for(int j = 0; j < 3; ++j)
            {
                bs.fill[j] = s.getc();
                bs.comb[j] = s.igetw();
                bs.cset[j] = s.getc();
                bs.price[j] = s.igetw();
                bs.str[j] = s.igetw();
            }

            if(keep && !s.failed)
                q30_set_bottle_shop(i, bs);
        }
    }

    if(s.version >= 14)
    {
        for(int i = 0; i < 256; ++i)
        {
            int msfx = s.version >= 19 ? (int)s.igetw() : (int)s.getc();

            if(keep && !s.failed)
                q30_set_misc_sfx(i, msfx);
        }

        if(keep && s.version < 15)
        {
            q30_set_misc_sfx(5, WAV_ZN1HAMMERPOST);  // sfxHAMMERPOUND's and sfxREFILL's defaults before
            q30_set_misc_sfx(8, WAV_MSG);            // they were in the list
        }
    }

    if(s.version >= 17)
    {
        int ret = read_save_menus(s);

        if(ret)
            return ret;
    }
#ifdef ZC_PLAYER_BUILD
    else if(keep)
    {
        q30_savemenus_clear();
        q30_savemenu_set_special(0, 0);
    }
#endif

    if(s.failed)
        return qe_invalid;

    if(keep)
        memcpy(s.misc, &temp, sizeof(temp));

    return 0;
}
