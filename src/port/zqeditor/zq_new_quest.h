// Upstream's rulesets and rule templates for the open 2.55 or 3.0 quest (zq_new_quest.cpp).

#ifndef ZQ_NEW_QUEST_H
#define ZQ_NEW_QUEST_H

#include <string>

enum { zqrtCOMPAT = 1, zqrtZS_COMPAT = 2, zqrtNEW_SUBSCREEN = 4, zqrtOLD_SUBSCREEN = 8 };

struct ZqRulesetInfo
{
    int id;                 // upstream's ruleset number, or a template's zqrt... bit
    const char *name, *help;
};

extern const ZqRulesetInfo zq_rulesets[5];          // Modern first, as upstream lists them
extern const ZqRulesetInfo zq_rule_templates[4];

bool zq_apply_rules(unsigned char *r, int ruleset, int templates);
bool zq_apply_rule_templates(int templates, std::string &why);      // to the open quest, without asking
int zq_pick_ruleset();                                              // the windows
int zq_pick_rule_templates();

#endif
