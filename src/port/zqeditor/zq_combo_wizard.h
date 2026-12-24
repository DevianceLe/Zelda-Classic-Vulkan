// 3.0's combo wizard (zq_combo_wizard.cpp): a window in the 2.55/3.0 combo editor that sets up a combo by what
// its type does, in place of its numbered attributes and flags.

#ifndef ZQ_COMBO_WIZARD_H
#define ZQ_COMBO_WIZARD_H

struct newcombo;
struct Q30Combo;
struct Q30WeaponData;

bool zq_combo_wizard_has(int type);         // whether there is one for this type

// All with the UI lock held. It works on its own copies. old_shallow: the quest's rule for where shallow water keeps
// its sound; weapon(true) opens the editor's weapon data window for zq_combo_wizard_weapon(), weapon(false) shows it.
void zq_combo_wizard_open(const Q30Combo &x, const newcombo &c, bool old_shallow, void (*weapon)(bool));
bool zq_combo_wizard_shown();
// The window, in the one it was opened from. True: OK, with x and c as set up.
bool zq_combo_wizard_window(Q30Combo &x, newcombo &c);
const Q30Combo &zq_combo_wizard_combo();
Q30WeaponData &zq_combo_wizard_weapon();

// Whether a combo is to be picked for a prompt: the one it has now. Then the one picked.
bool zq_combo_wizard_picks(int &combo, int &cset);
void zq_combo_wizard_picked(bool ok, int combo, int cset);

#endif
