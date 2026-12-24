// The favorites of 2.55 and 3.0 quests in ZQuest: nine pages of 20 by 7, each a combo, a combo alias, a
// combo pool or an autocombo. Those quests keep them in the FAVS section from version 2 on, with the
// first entries of the combo panes' lists and the map tabs. A quest whose section is 2.53's (version 1)
// has 100 combos and 100 aliases, as ever: favorite_combos and favorite_comboaliases (zquest.cpp).
//
// Written for the port (layout and rules from upstream ZQuest Classic 2.55/3.0: core/qst_favorites.cpp
// and zq/zquest.cpp, GPL; no jwin or Allegro code).

#ifndef ZQ_FAVORITES_H
#define ZQ_FAVORITES_H

enum { ZQ_FAV_PER_ROW = 20, ZQ_FAV_ROWS = 7, ZQ_FAV_PER_PAGE = 140, ZQ_FAV_PAGES = 9, ZQ_FAV_COUNT = 1260 };
// what one is: the number the file has, which is the drawing mode's (dm_normal and so on, zquest.cpp)
enum { ZQ_FAV_COMBO = 0, ZQ_FAV_ALIAS = 3, ZQ_FAV_POOL = 4, ZQ_FAV_AUTO = 5 };

bool zq_favs_newer();                   // the open quest has these
int zq_fav_id(int slot);                // -1: empty
int zq_fav_kind(int slot);              // one of the four above
bool zq_fav_holds(int kind);            // sections before version 4 hold combos only
bool zq_fav_put(int slot, int id, int kind);    // id -1: clears it. false: it can't be held
void zq_favs_clear();
// 2.53's combo move: combos [from, from + count) went to `to` on.
void zq_favs_combos_moved(int from, int to, int count);

// What else the section keeps (zquest.cpp): which 0, 1 and 2 are the first combo, alias and pool of
// combo pane i (0 to 2), 3 and 4 map tab i's map and screen (0 to 8). NULL: there is no such one.
int *zq_kept_position(int which, int i);
// Whether the lists' and tabs' places are to be saved as they are now; a run without an editor's view
// keeps the quest's own.
bool zq_favs_keep_view();

// -qst-favs-test (zquest.cpp)
int zq_favs_test(const char *in, const char *out, const char *report);

#endif
