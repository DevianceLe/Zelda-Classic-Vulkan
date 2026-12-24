// What the tile and combo pages of 2.55's and 3.0's ZQuest do and 2.53's don't: blank tiles put in between
// and tiles taken out, a paste that fills the selection, copied tiles laid over others, pixels shifted by
// any amount, a block of tiles scaled or turned by any angle, tiles saved to and loaded from .ztile files;
// combos turned by a quarter, moved through the tiles, and pasted part by part; and the pages' lists of
// keys. The pages themselves are in zq_tiles.cpp, which asks for these only while a 2.55 or 3.0 interface is
// shown.
//
// Written for the port (behavior from upstream ZQuest Classic 2.55/3.0, GPL; no jwin or Allegro code).

#ifndef ZQ_PAGE_TOOLS_H
#define ZQ_PAGE_TOOLS_H

#include "zq_moved.h"

// ---- the tile page: these ask what they have to know first, and say what stops them. false: nothing changed.

// As many blank tiles as are selected before the selection, or (remove) the selected ones taken out. Every
// tile after them moves along, with what uses it.
bool zq_tiles_insert(int &tile, int &tile2, int &copy, int &copycnt, bool rect, bool remove);
// The first copied tile in every selected one. Ctrl keeps the copy, as Paste does.
bool zq_tiles_fill(int &tile, int &tile2, int &copy, int copycnt, bool rect, bool keep);
// The copied tiles over (under: beneath) as many from the selection on; each: the first copied one over each
// selected one.
bool zq_tiles_overlay(int tile, int tile2, int copy, int copycnt, bool rect, int cs, bool under, bool each, bool right = false);
// Alt + arrows: the selected rectangle's pixels, coming in again on the other side or (clear) not.
bool zq_tiles_slide(int tile, int tile2, int dx, int dy, bool clear);
bool zq_tiles_scale(int tile, int tile2, int cs);
bool zq_tiles_turn(int tile, int tile2, int cs);
bool zq_tiles_save(int tile, int tile2, bool rect);
bool zq_tiles_load(int tile);

// ---- the combo page: combos first to last

enum { ZQC_FLIP_H, ZQC_FLIP_V, ZQC_TURN };
void zq_combos_flip(int first, int last, int how);          // solid and effect quarters and CSet2 with them
void zq_combos_add_tile(int first, int last, int by);
// Asks which parts of combo `from` to paste. false: cancelled.
bool zq_combos_paste_parts(int first, int last, int from);
// The tile a combo shows by now, for a page that shows them moving (nothing in the combo changes).
int zq_combo_tile_now(int combo);

// ---- both

enum { ZQ_KEYS_TILES, ZQ_KEYS_PICK_TILE, ZQ_KEYS_COMBOS, ZQ_KEYS_PICK_COMBO, ZQ_KEYS_TILE_EDITOR };
void zq_page_keys(int page);

// ---- without the questions

bool zq_tiles_do_insert(int first, int count, bool remove);
bool zq_tiles_do_fill(const ZqTileBlock &to, int from);
bool zq_tiles_do_overlay(const ZqTileBlock &to, const ZqTileBlock &from, int cs, bool under, bool each, bool right = false);
bool zq_tiles_do_shape(const ZqTileBlock &what, int w, int h, double degrees, int cs, std::string &why);
void zq_combos_do_paste(int first, int last, int from, unsigned parts);

#endif
