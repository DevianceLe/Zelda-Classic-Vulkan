// A combo trigger of a 2.55 or 3.0 quest in words (zq_trigger_text.cpp): what fires it, what else has to
// hold, what it does, and what looks wrong with it. And as text for the clipboard, in the form 3.0's own
// combo editor copies and pastes triggers.

#ifndef ZQ_TRIGGER_TEXT_H
#define ZQ_TRIGGER_TEXT_H

#include <string>
#include <vector>

struct Q30Combo;
struct Q30Trigger;

// What triggers share without being combos.
enum ZqTriggerShared
{
    ZQU_COPYCAT, ZQU_GROUP, ZQU_EXSTATE, ZQU_EXDOOR, ZQU_LEVELSTATE, ZQU_GLOBALSTATE, ZQU_SECRETS, ZQU_COUNT
};

struct ZqTriggerUse
{
    int kind, id;           // an ExDoor's id: direction * 256 + number; secrets: 0
    bool writes, reads;     // it sets, activates or adds to it; it fires from it or asks for it
};

// The lines hold marks where they name one of the uses, which zq_trigger_line fills in: so the same
// lines serve for one trigger and for several that only differ in those numbers.
struct ZqTriggerText
{
    std::vector<std::string> causes, conditions, effects;
    std::vector<std::string> weapon_causes, weapon_effects;     // only when 'apart'
    std::vector<std::string> fail_effects;                      // what a failed condition does
    std::vector<std::string> notes;
    std::vector<ZqTriggerUse> uses;
    bool apart;                     // 'Weapon Separate Triggers': weapons run the weapon effects only
    bool keeps_firing;              // a cause that holds for as long as it's true, or comes back on a clock
    int into;                       // the combo its combo change leads to, -1: none
    std::string into_name;          // that combo's label and number, empty: it has no label

    ZqTriggerText() : apart(false), keeps_firing(false), into(-1) {}
};

// combo: the combo's number (-1: not known, then a relative combo change leads nowhere).
void zq_trigger_text(const Q30Combo &c, const Q30Trigger &t, int combo, ZqTriggerText &out);

// The names of what is shared: "Copycat 3", "Copycats 1-8", and the numbers alone.
std::string zq_trigger_shared_name(int kind, const std::vector<int> &ids);
std::string zq_trigger_shared_number(int kind, const std::vector<int> &ids);

// A line with its marks filled in. names, numbers: one for each use; into: for the combo a change leads
// to (empty: it isn't named).
std::string zq_trigger_line(const std::string &line, const std::vector<std::string> &names,
                            const std::vector<std::string> &numbers, const std::string &into);
// Whether a line names one of the uses, and whether it is the combo change's.
bool zq_trigger_line_names(const std::string &line, int use);
bool zq_trigger_line_changes(const std::string &line);
// The first with each use's own name.
std::string zq_trigger_own_line(const ZqTriggerText &t, const std::string &line);

// All of a trigger as text with headings.
std::string zq_trigger_summary(const Q30Combo &c, const Q30Trigger &t, int combo);

// What looks wrong with a trigger of the combo, a sentence each (3.0's Warnings).
void zq_trigger_warnings(const Q30Combo &c, const Q30Trigger &t, std::vector<std::string> &out);

// Whether the combo's type has causes and effects of its own that triggers can use.
bool zq_trigger_type_causes(const Q30Combo &c);
bool zq_trigger_type_effects(const Q30Combo &c);
const char *zq_trigger_type_effect(const Q30Combo &c);  // what those effects are (NULL: none, or it depends)

// For the clipboard: 3.0's JSON text of a trigger, and back. False (why says so) when the text isn't one.
std::string zq_trigger_copy(const Q30Trigger &t);
bool zq_trigger_paste(const std::string &text, Q30Trigger &t, std::string &why);

// Names, with "?" where the quest has none: a counter (3.0 also counts keys and maximums, below 0), a
// level item, a screen state, a combo ("Label (12)" or "12"), an item, an enemy, a sound.
std::string zq_trigger_counter(int counter);
extern const int ZQ_TRIGGER_FIRST_COUNTER;      // the lowest number (-17)
std::string zq_trigger_level_item(int q);
const char *zq_trigger_screen_state(int q);     // NULL past the last one
const char *zq_trigger_button(int q);           // ... likewise
std::string zq_trigger_combo(int combo);
std::string zq_trigger_item(int item);
std::string zq_trigger_enemy(int enemy);
std::string zq_trigger_sound(int sfx);
std::string zq_trigger_script(int slot);        // a generic script

#endif
