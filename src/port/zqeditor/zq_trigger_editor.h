// The Triggers tab of the 2.55/3.0 combo editor (zq_trigger_editor.cpp, shown by zq_combo_editor.cpp).

#ifndef ZQ_TRIGGER_EDITOR_H
#define ZQ_TRIGGER_EDITOR_H

struct Q30Combo;

// All with the UI lock held. An editor is opening: the combo's number, whether the quest is 3.0's, its combo
// section's version and the trigger to show.
void zq_trigger_tab_open(int combo, bool is30, int version, int trigger);
// The tab's contents.
void zq_trigger_tab(Q30Combo &x);
// Whether a combo is to be picked for one of the trigger's fields: the one it has now. Then the one picked.
bool zq_trigger_tab_picks(const Q30Combo &x, int &combo, int &cset);
void zq_trigger_tab_picked(Q30Combo &x, bool ok, int combo, int cset);

#endif
