// The "Show Walkability" overlay of 2.55 and 3.0 quests (zq_walk_overlay.cpp). Both answer false for an
// older quest, which 2.53's own overlay draws.
#ifndef ZQ_WALK_OVERLAY_H
#define ZQ_WALK_OVERLAY_H

struct BITMAP;
struct mapscr;

bool zq255_walk_combo(BITMAP *dest, int x, int y, int combo);       // one combo, as in the combo lists

// The squares first to last (every step-th) of a screen whose upper left corner is at x, y. shown: whether
// the screen's own combos, its layer 1 and its layer 2 are shown. preview: the six layers as the
// preview has them (NULL: the maps'). ffcs: its solid FFCs too.
bool zq255_walk_squares(BITMAP *dest, int x, int y, const mapscr *scr, const mapscr *preview, const int *shown,
                        int first, int last, int step, bool ffcs);

#endif
