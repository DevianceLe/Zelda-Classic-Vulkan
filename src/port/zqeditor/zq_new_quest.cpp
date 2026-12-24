// File > New for 2.55.19 and 3.0 Nightly quests, as upstream's own ZQuest makes a new quest from a
// tileset (its TilesetWizard and load_tileset, the same in 2.55.18 and 3.0): once the tileset is
// open in the new quest's version, its rules as upstream's loader has them, then
//   - "Apply bug fixes": the Bugfix rule template (every compatibility rule off, the corrected
//     boomerang animation on, the old string margins fixed);
//   - "Apply script bug fixes": the ZScript Bugfix template;
//   - a ruleset, when one is picked (upstream's Rulesets button: applyRuleset);
//   - 3.0: the viewport deadzone of 32 x 32 that upstream gives new quests (its init_quest).
// The rule lists are upstream's own, by generation (zq_new_rulesets.h, generated from its source
// by tools/zq_gen_new_rulesets.py). The rules are stored as loaded with the generation's latest
// compat rule version, as upstream's editor saves them.
//
// Also upstream's Pick Ruleset and Pick Rule Templates for the open quest (its menu entries, and the
// buttons of the Quest Rules window, zq_rules_editor.cpp).
//
// Written for the port (no jwin or Allegro code).

#include "precompiled.h" //always first

#include <allegro.h>

#include <string.h>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_misc.h"
#include "zq_q255_store.h"
#include "zq_rule_names.h"
#include "zq_tape.h"
#include "zq_new_rulesets.h"
#include "zq_builds_255_data.h"
#include "zq_ask.h"
#include "zq_new_quest.h"
#include "zq_ui_profile.h"

extern bool saved;
extern int q255_header_version[3];
extern zquestheader header;
bool zq255_init_record(std::vector<byte> &rec, int *version);           // zqw_init.cpp
bool zq255_init_commit(const std::vector<byte> &rec, std::string &why);

namespace
{

enum { RULE_BYTES = 100 };

// One generation's lists; rs[] by upstream's ruleset number (1 Authentic NES ... 5 Modern).
struct Gen
{
    const short *compat, *zs_on, *zs_off, *keep, *always, *sub_off, *sub_on;
    const short *rs[6];
    bool rs_templates[6];
    short margins, frame, brang, max;
};

const Gen g255 =
{
    zqr255_COMPAT, zqr255_ZSONRULES, zqr255_ZSOFFRULES, zqr255_KEEP, zqr255_RALWAYS_ON, zqr255_SUBSCR_RULES_OFF,
    zqr255_SUBSCR_RULES_ON,
    { NULL, zqr255_RS_NES, zqr255_RS_FIXEDNES, zqr255_RS_BSZ, zqr255_RS_Z3, zqr255_RS_MODERN },
    { false, zqr255_RS_NES_TEMPLATES, zqr255_RS_FIXEDNES_TEMPLATES, zqr255_RS_BSZ_TEMPLATES, zqr255_RS_Z3_TEMPLATES,
      zqr255_RS_MODERN_TEMPLATES },
    zqr255_OLD_STRING_EDITOR_MARGINS, zqr255_STRING_FRAME_OLD_WIDTH_HEIGHT, zqr255_CORRECTED_EW_BRANG_ANIM, zqr255_MAX
};

const Gen g30 =
{
    zqr30_COMPAT, zqr30_ZSONRULES, zqr30_ZSOFFRULES, zqr30_KEEP, zqr30_RALWAYS_ON, zqr30_SUBSCR_RULES_OFF,
    zqr30_SUBSCR_RULES_ON,
    { NULL, zqr30_RS_NES, zqr30_RS_FIXEDNES, zqr30_RS_BSZ, zqr30_RS_Z3, zqr30_RS_MODERN },
    { false, zqr30_RS_NES_TEMPLATES, zqr30_RS_FIXEDNES_TEMPLATES, zqr30_RS_BSZ_TEMPLATES, zqr30_RS_Z3_TEMPLATES,
      zqr30_RS_MODERN_TEMPLATES },
    zqr30_OLD_STRING_EDITOR_MARGINS, zqr30_STRING_FRAME_OLD_WIDTH_HEIGHT, zqr30_CORRECTED_EW_BRANG_ANIM, zqr30_MAX
};

void put(byte *r, int n, bool on)
{
    if(n < 0 || n >= RULE_BYTES * 8)
        return;

    if(on)
        r[n >> 3] |= (byte)(1 << (n & 7));
    else
        r[n >> 3] &= (byte)~(1 << (n & 7));
}

bool listed(const short *l, int n)
{
    for(; *l >= 0; ++l)
        if(*l == n)
            return true;

    return false;
}

void put_list(byte *r, const short *l, bool on)
{
    for(; *l >= 0; ++l)
        put(r, *l, on);
}

// onStrFix without asking: the old string margins go. The old frame size stays as it is, since
// fixing it changes every string's size (the tilesets upstream ships have it off).
void str_fix(const Gen &g, byte *r)
{
    put(r, g.margins, false);
}

// ruletemplateFixCompat
void fix_compat(const Gen &g, byte *r)
{
    for(const short *l = g.compat; *l >= 0; ++l)
        if(*l != g.margins && *l != g.frame)
            put(r, *l, false);

    put(r, g.brang, true);
    str_fix(g, r);
}

// ruletemplateFixZSCompat
void fix_zs_compat(const Gen &g, byte *r)
{
    put_list(r, g.zs_on, true);
    put_list(r, g.zs_off, false);
}

// applyRuleset
void apply_ruleset(const Gen &g, byte *r, int rs)
{
    for(int i = 0; i < g.max; ++i)
        if(!listed(g.keep, i))
            put(r, i, false);

    str_fix(g, r);
    fix_compat(g, r);
    put_list(r, g.always, true);

    for(const short *l = g.rs[rs]; *l >= 0; l += 2)
        put(r, l[0], l[1] != 0);

    // Modern: the Bugfix and New Subscreen templates
    if(g.rs_templates[rs])
    {
        fix_compat(g, r);
        put_list(r, g.sub_off, false);
        put_list(r, g.sub_on, true);
    }
}

bool set_deadzone(int size, std::string &why)
{
    std::vector<byte> rec;
    int v = 0;

    if(!zq255_init_record(rec, &v))
    {
        why = "its init data can't be edited";
        return false;
    }

    Tape t;
    TapeParser p(rec.empty() ? NULL : &rec[0], rec.size(), 0, &t);

    if(!zq_tape_init(p, v) || p.bad || p.pos != rec.size())
    {
        why = "its init data doesn't read as its version says";
        return false;
    }

    TapeField *w = t.find("vf.deadzone_w"), *h = t.find("vf.deadzone_h");

    if(!w || !h)
    {
        why = "its init data has no viewport settings";
        return false;
    }

    w->value = size;
    h->value = size;
    std::vector<byte> out;
    t.encode(out);
    return out == rec || zq255_init_commit(out, why);
}

// A 2.55 release's own lists (zq_builds_255_data.h).
Gen release_gen(int patch)
{
    const Zq255Release *rel = NULL;

    for(int i = 0; i < zq255_release_count; ++i)
        if(zq255_releases[i].patch == patch)
            rel = &zq255_releases[i];

    if(!rel)
        return g255;

    const Zq255RuleLists &l = zq255_rule_lists[rel->rules];
    Gen g;
    g.compat = l.compat;
    g.zs_on = l.zs_on;
    g.zs_off = l.zs_off;
    g.keep = l.keep;
    g.always = l.always;
    g.sub_off = l.sub_off;
    g.sub_on = l.sub_on;

    for(int k = 0; k < 6; ++k)
    {
        g.rs[k] = l.rs[k];
        g.rs_templates[k] = l.rs_templates[k];
    }

    g.margins = l.margins;
    g.frame = l.frame;
    g.brang = l.brang;
    g.max = l.max;
    return g;
}

const Zq255RuleLists *release_lists(int patch)
{
    for(int i = 0; i < zq255_release_count; ++i)
        if(zq255_releases[i].patch == patch)
            return &zq255_rule_lists[zq255_releases[i].rules];

    return NULL;
}

bool new_quest_rules(const Gen &g, bool is30, int flow, const Zq255RuleLists *old_new, int ruleset, bool bugfix,
                     bool zs_bugfix, std::string &why);

} // namespace

// After the tileset was opened as a quest of the new quest's version (2.55 or 3.0): its rules
// with the bug fix templates and ruleset as picked (0: none, else upstream's ruleset number),
// and 3.0's deadzone. why: what failed.
bool zq_new_quest_from_tileset(int ruleset, bool bugfix, bool zs_bugfix, std::string &why)
{
    const bool is30 = q255_header_version[0] >= 3;
    return new_quest_rules(is30 ? g30 : g255, is30, 2, NULL, ruleset, bugfix, zs_bugfix, why);
}

// The same for a quest of a 2.55 release, with that release's lists, as its File > New does it:
// flow 2 (2.55.9 on) as above; flow 0 and 1 (2.55.0 to 2.55.8, onNew with NewQuestFile) the parser
// rules and alwaysOnRules after the load, then the ruleset, the rule templates picked (the script bug
// fixes) and the bug fix template last (zquest's auto_filenew_bugfixes, on by default).
bool zq_new_quest_255(int patch, int flow, int ruleset, bool bugfix, bool zs_bugfix, std::string &why)
{
    return new_quest_rules(release_gen(patch), false, flow, flow < 2 ? release_lists(patch) : NULL, ruleset, bugfix,
                           zs_bugfix, why);
}

namespace
{

// The rules as upstream's loader has them.
void loaded_rules(bool is30, const ZqRuleSection &s, byte *r)
{
    memcpy(r, s.rules, RULE_BYTES);
    char title[66], author[66];
    memcpy(title, header.title, 65);
    memcpy(author, header.author, 65);
    title[65] = author[65] = 0;
    ZqRuleQuest q;
    q.zelda_version = header.zelda_version;
    q.build = header.build;
    q.major = q255_header_version[0];
    q.minor = q255_header_version[1];
    q.patch = q255_header_version[2];
    q.title = title;
    q.author = author;
    q.s_version = s.version;
    q.compat = s.compat;
    zq_rules_upstream(is30, r, q);
}

bool new_quest_rules(const Gen &g, bool is30, int flow, const Zq255RuleLists *old_new, int ruleset, bool bugfix,
                     bool zs_bugfix, std::string &why)
{
    ZqRuleSection s;

    if(!zq255_rules_get(s) || s.total != RULE_BYTES)
    {
        why = "its rules can't be set this way";
        return false;
    }

    byte r[RULE_BYTES];
    loaded_rules(is30, s, r);       // (load_tileset clears the rules, then reads the tileset's)

    if(flow < 2 && old_new)
    {
        // onNew of 2.55.0 to 2.55.8
        put(r, old_new->short_circuit, true);
        put(r, old_new->true_int, true);
        put(r, old_new->animate_custom, false);
        put_list(r, g.always, true);

        if(ruleset >= 1 && ruleset <= 5)
            apply_ruleset(g, r, ruleset);

        if(zs_bugfix)
            fix_zs_compat(g, r);

        if(bugfix)
            fix_compat(g, r);
    }
    else
    {
        if(bugfix)
            fix_compat(g, r);

        if(zs_bugfix)
            fix_zs_compat(g, r);

        if(ruleset >= 1 && ruleset <= 5)
            apply_ruleset(g, r, ruleset);
    }

    memcpy(s.rules, r, RULE_BYTES);

    if(s.version >= 17)
        s.compat = zq_rules_latest_compat(is30);

    if(!zq255_rules_put(s, why))
        return false;

    // upstream's init_quest: "New quests start with a small viewport deadzone"
    if(is30 && !set_deadzone(32, why))
        return false;

    return true;
}

} // namespace

// ---- Pick Ruleset and Pick Rule Templates for the open quest ----------------------------------------

const ZqRulesetInfo zq_rulesets[5] =
{
    { 5, "Modern", "Everything 2.55 added: smooth Hero movement and step speeds, the new combo animations, the scripting "
                   "extensions, the freeform subscreen and the rest of the newer engine." },
    { 4, "SNES (Enhanced)", "SNES (BS), and diagonal movement, magic, real arrows, drowning, more sounds, newer message "
                            "strings, and boomerangs and items that work together as in later games." },
    { 3, "SNES (BS)", "Fixed NES, and the animations of a 16-bit game: more enemy tiles, fast and smooth scrolling, "
                      "newer push blocks, screen wipes." },
    { 2, "Fixed NES", "The oddities of the first game's engine corrected (bombs, for one): every rule of the NES Fixes." },
    { 1, "Authentic NES", "The first game's engine as it was, quirks and bugs too: nearly every rule is off." },
};

const ZqRulesetInfo zq_rule_templates[4] =
{
    { zqrtCOMPAT, "Bugfix", "Turns every 'Compat' rule off." },
    { zqrtZS_COMPAT, "ZScript Bugfix", "Turns the ZScript compatibility rules off." },
    { zqrtNEW_SUBSCREEN, "New Subscreen", "Sets the rules of the newer subscreen engine: items are equipped by pressing their "
                                          "button, the cursor moves freely." },
    { zqrtOLD_SUBSCREEN, "Old Subscreen", "The reverse of New Subscreen: the subscreen works as it did in 2.53." },
};

// A ruleset (0: none) and rule templates (zqrt... bits) on the open quest's rules, 100 bytes as upstream
// has them loaded. The two rules about old strings stay as they are: true when one of them is on and
// upstream would now offer its fix (Tools > Fix Tools > Old Strings Fix).
bool zq_apply_rules(unsigned char *r, int ruleset, int templates)
{
    const bool is30 = q255_header_version[0] >= 3;
    const Gen g = is30 ? g30 : release_gen(q255_header_version[2]);
    byte was[RULE_BYTES];
    memcpy(was, r, RULE_BYTES);

    if(ruleset >= 1 && ruleset <= 5)
        apply_ruleset(g, r, ruleset);

    if(templates & zqrtCOMPAT)
        fix_compat(g, r);

    if(templates & zqrtZS_COMPAT)
        fix_zs_compat(g, r);

    if(templates & zqrtNEW_SUBSCREEN)
    {
        put_list(r, g.sub_off, false);
        put_list(r, g.sub_on, true);
    }

    if(templates & zqrtOLD_SUBSCREEN)
    {
        put_list(r, g.sub_on, false);
        put_list(r, g.sub_off, true);
    }

    const short strings[2] = { g.margins, g.frame };
    bool on = false;

    for(int k = 0; k < 2; ++k)
        if(strings[k] >= 0 && strings[k] < RULE_BYTES * 8)
        {
            const bool set = (was[strings[k] >> 3] >> (strings[k] & 7)) & 1;
            put(r, strings[k], set);
            on = on || set;
        }

    return on && (ruleset || (templates & zqrtCOMPAT));
}

int onStrFix();     // zq_fix_tools.cpp

namespace
{

// strings: the string fix is left to ask about
bool put_rules(int ruleset, int templates, bool *strings, std::string &why)
{
    ZqRuleSection s;

    if(!zq255_rules_get(s) || s.total != RULE_BYTES)
    {
        why = "this quest's rules can't be set this way";
        return false;
    }

    const bool is30 = q255_header_version[0] >= 3;
    byte r[RULE_BYTES];
    loaded_rules(is30, s, r);
    *strings = zq_apply_rules(r, ruleset, templates);
    memcpy(s.rules, r, RULE_BYTES);

    if(s.version >= 17)
        s.compat = zq_rules_latest_compat(is30);

    if(!zq255_rules_put(s, why))
        return false;

    saved = false;
    return true;
}

void apply_to_quest(const char *title, int ruleset, int templates)
{
    std::string why;
    bool strings = false;

    if(!put_rules(ruleset, templates, &strings, why))
    {
        zq_tell(title, "Not done: " + why + ".");
        return;
    }

    if(strings)
        onStrFix();

    refresh(rALL);
}

int pick_ruleset()
{
    restore_mouse();
    ZqAsk a;
    a.title = "Pick Ruleset";
    a.text = "Sets the quest's rules for a kind of game. Every rule changes, but for the script compiler's. Single rules can be "
             "switched afterwards in Quest > Options > Rules.";

    for(int k = 0; k < 5; ++k)
    {
        a.help += (k ? "\n" : "") + std::string(zq_rulesets[k].name) + ": " + zq_rulesets[k].help;
        a.buttons.push_back(zq_rulesets[k].name);
    }

    a.buttons.push_back("Cancel");
    const int k = zq_ask(a);

    if(k >= 0 && k < 5)
        apply_to_quest("Pick Ruleset", zq_rulesets[k].id, 0);

    return D_O_K;
}

int pick_rule_templates()
{
    restore_mouse();
    ZqAsk a;
    a.title = "Pick Rule Template";
    a.text = "Which templates are to be applied?";

    for(int k = 0; k < 4; ++k)
    {
        ZqAskCheck c = { zq_rule_templates[k].name, false };
        a.checks.push_back(c);
        a.help += (k ? "\n" : "") + std::string(zq_rule_templates[k].name) + ": " + zq_rule_templates[k].help;
    }

    a.buttons.push_back("OK");
    a.buttons.push_back("Cancel");

    if(zq_ask(a) != 0)
        return D_O_K;

    int which = 0;

    for(int k = 0; k < 4; ++k)
        which |= a.checks[k].on ? zq_rule_templates[k].id : 0;

    if(which)
        apply_to_quest("Pick Rule Template", 0, which);

    return D_O_K;
}

void add_rule_actions()
{
    zq_ui_add_action("@rulesets", pick_ruleset, 0x255);
    zq_ui_add_action("@rule_templates", pick_rule_templates, 0x255);
}

zq_ui_registrar rule_registrar(add_rule_actions);

} // namespace

int zq_pick_ruleset() { return pick_ruleset(); }
int zq_pick_rule_templates() { return pick_rule_templates(); }

bool zq_apply_rule_templates(int templates, std::string &why)
{
    bool strings = false;
    return put_rules(0, templates, &strings, why);
}
