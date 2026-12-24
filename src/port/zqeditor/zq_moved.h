// What uses the tiles and combos that a move or a copy in ZQuest's tile and combo pages is about to take
// away or write over: the lists that ask first, and the uses that follow what is moved, also back again
// with an undo.
//
// In a 2.55 or 3.0 quest that is everything upstream's ZQuest looks at (_handle_tile_move and
// _handle_combo_move, zq/zq_tiles.cpp): combos with all their newer data, items, sprites, the Hero's
// sprites, map styles, DMaps, enemies, subscreen widgets, strings, save menus; combo pools, autocombos,
// aliases, favorites, bottle shops, door sets and screens. A 2.53 quest's tiles are looked up by 2.53's
// own lists (zq_tiles.cpp), and its uses are only noted here for the undo.
//
// Written for the port (rules from upstream ZQuest Classic 2.55/3.0, GPL; no jwin or Allegro code).

#ifndef ZQ_MOVED_H
#define ZQ_MOVED_H

#include <string>

// Tiles from first to last, or (rect) the rectangle whose corners they are.
struct ZqTileBlock
{
    bool rect;
    int first, last;
};

// ---- tiles ----------------------------------------------------------------------------------------

bool zq_tiles_looked_up_here();             // a newer quest: the functions below, not 2.53's lists

// Before tiles are written over or (from) moved: asks when something uses them (Tile Protection), and
// notes what moves along. false: not to go on.
bool zq_tiles_may_go(const ZqTileBlock &to, const ZqTileBlock *from);
// After go_tiles(), with the tiles moved: what was noted shows them where they are now.
void zq_tiles_went();

// 2.53's lists: one use they found moves along.
enum { ZQ_TU_COMBO, ZQ_TU_BEAM, ZQ_TU_ITEM, ZQ_TU_SPRITE, ZQ_TU_HERO, ZQ_TU_STYLE, ZQ_TU_ICON, ZQ_TU_DMAP, ZQ_TU_GUY,
       ZQ_TU_WIDGET, ZQ_TU_OBJECT, ZQ_TU_STRING, ZQ_TU_MENU, ZQ_TU_KINDS };
void zq_tile_use_goes(int what, int id, int part, int diff);

void zq_tiles_move_forget();                // go_tiles(): the next undo isn't the move's any more
void zq_tiles_move_back();                  // comeback_tiles()

// A newer quest's uses that register_used_tiles() (zq_tiles.cpp) doesn't know.
void zq_mark_used_tiles(bool *used);

// ---- combos ---------------------------------------------------------------------------------------

// Before count combos are written over from `to` on, or (from not -1) moved there: asks when something
// uses them (Combo Protection), and notes what moves along. false: not to go on.
bool zq_combos_may_go(int to, int count, int from);
// After go_combos() and before the combos are moved: what was noted names them where they will be.
void zq_combos_went();

void zq_combos_move_forget();               // go_combos()
void zq_combos_move_back();                 // comeback_combos()

// ---- both -----------------------------------------------------------------------------------------

void zq_moves_forget();                     // another quest is open

// The window that shows such a list (zq_tiles.cpp). true: go on.
bool zq_move_list_window(const char *title, const char *line1, const char *line2, const char *line3, const std::string &list);

// -qst-move-test (zquest.cpp)
int zq_move_test(const char *in, const char *out, const char *report, const char *steps);

#endif
