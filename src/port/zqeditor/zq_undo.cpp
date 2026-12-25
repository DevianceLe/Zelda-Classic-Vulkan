// ZQuest's undo in steps, and Edit > Redo (upstream's zmap::UndoCommand and RedoCommand,
// src/zq/zq_class.cpp). 2.53's own U key takes back the last change and, pressed again, makes it
// again; its interface does that when "Undo in Steps" is off in its options.
//
// zmap::Ugo keeps the map as it is before each change, so a step is made from it once the change is
// over (at the next one, or when the view goes to another screen): the screens that came out
// different, as they were. Undo and redo swap those with the screens as they are. As upstream, a
// step made on another screen first shows that screen; the next call takes it back.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL).

#include "precompiled.h" //always first

#include <stdint.h>
#include <stdio.h>
#include <algorithm>
#include <deque>
#include <map>
#include <memory>
#include <utility>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_class.h"
#include "zq_misc.h"
#include "zq_q255.h"
#include "zq_ui_profile.h"
#include "zq_options.h"

int zq_ui_profile_gen();                                    // zq_ui_profile.cpp
uint64_t zq255_screen_hash(const mapscr &m);                // zqw_maps.cpp
void zq_view_screens(std::vector<int> &out);                // zq_view_many.h

namespace
{

struct UndoScr
{
    int index;                              // of TheMaps
    mapscr scr;
    std::shared_ptr<ZqScreenRecord> record; // what 2.53's structure doesn't hold of it
    int move;                               // the last combo move this screen was here for (zq_undo_combos_moved)
    std::vector<short> moved;               // and what of it that move changed

    UndoScr() : index(0), move(0) {}
};

struct Step
{
    int map, screen;                        // where it was made
    std::vector<UndoScr> screens;
    std::shared_ptr<ZqScreenArrays> arrays; // 3.0's screen data arrays, if it changed them
};

// upstream lets its history take about 100 MB
const size_t MOST_SCREENS = 6000, MOST_STEPS = 1000;

std::deque<Step> g_undo, g_redo;
int g_maps = -1;            // the map count the steps are for

// the change under way: where Ugo took its screens from
struct Open
{
    bool on, swapped;       // swapped: taken back in one go (Uhuilai), so undomap holds the change
    int map, screen;
    int places[MAPSCRS+6];
    std::vector<std::shared_ptr<ZqScreenRecord> > records;
    std::vector<UndoScr> more;                  // the layers of the other screens shown (3.0's zoom)
    std::shared_ptr<ZqScreenArrays> arrays;
};

Open g_open = { false, false, 0, 0, { 0 } };

size_t screens_of(const std::deque<Step> &d)
{
    size_t n = 0;

    for(size_t i = 0; i < d.size(); ++i)
        n += d[i].screens.size();

    return n;
}

// The step's screens change places with the quest's.
void swap_step(Step &s)
{
    for(size_t i = 0; i < s.screens.size(); ++i)
    {
        UndoScr &x = s.screens[i];
        zc_swap(TheMaps[x.index], x.scr);
        std::shared_ptr<ZqScreenRecord> now = zq255_screen_record_take(x.index);
        zq255_screen_record_put(x.index, *x.record);
        x.record = now;
    }

    if(s.arrays)
    {
        std::shared_ptr<ZqScreenArrays> now = zq255_screen_arrays_take();
        zq255_screen_arrays_put(*s.arrays);
        s.arrays = now;
    }
}

// 3.0's Go Back and Go Forward (zmap::GoBack, GoForward): the screens seen. Its hotkeys are the mouse's
// back and forward buttons (zq_hotkeys.h).
struct Place
{
    int map, screen;
};

const size_t MOST_PLACES = 1000;
std::vector<Place> g_back, g_forward;
Place g_place = { -1, 0 };

void go_place(std::vector<Place> &from, std::vector<Place> &to)
{
    if(from.empty())
        return;

    const Place p = from.back();
    from.pop_back();
    to.push_back(g_place);
    g_place = p;
    Map.setCurrMap(p.map);
    Map.setCurrScr(p.screen);
    refresh(rALL);
}

bool gone_place(const Place &p)
{
    return p.map >= map_count;
}

} // namespace

void zq_history_forget()
{
    g_back.clear();
    g_forward.clear();
    g_place.map = -1;
}

// Once a pass of the main loop: a screen gone to since the last pass is one step, however many the
// way there took (upstream holds its history still while the minimap is dragged over).
void zq_history_poll()
{
    const Place at = { Map.getCurrMap(), Map.getCurrScr() };
    g_back.erase(std::remove_if(g_back.begin(), g_back.end(), gone_place), g_back.end());
    g_forward.erase(std::remove_if(g_forward.begin(), g_forward.end(), gone_place), g_forward.end());

    if(g_place.map >= 0 && !gone_place(g_place) && (at.map != g_place.map || at.screen != g_place.screen))
    {
        g_back.push_back(g_place);
        g_forward.clear();

        if(g_back.size() > MOST_PLACES)
            g_back.erase(g_back.begin());
    }

    g_place = at;
}

int zq_go_back()
{
    go_place(g_back, g_forward);
    return D_O_K;
}

int zq_go_forward()
{
    go_place(g_forward, g_back);
    return D_O_K;
}

bool zq_can_go_back() { return !g_back.empty(); }
bool zq_can_go_forward() { return !g_forward.empty(); }

int zq_undo_test_on = 0;

bool zq_undo_in_steps()
{
    return zq_undo_test_on || zq_opt.undo_steps || zq_ui_profile_gen() >= 0x255;
}

// The combo page has moved combos: the screens kept here name them where they are now, too, or an undo
// would bring back numbers of other combos. (Upstream's keep the old ones.)
namespace
{

int g_combo_moves = 0;

enum { SCR_SECRET = 176, SCR_UNDER = SCR_SECRET + 128, SCR_FFC };

// what names a combo in a screen: its squares, secret combos, under combo and FFCs; put: from now on
int combo_of(mapscr &m, int k, const int *put)
{
    int now = 0;

    if(k < SCR_SECRET)
    {
        now = m.data[k];

        if(put)
            m.data[k] = (word)*put;
    }
    else if(k < SCR_UNDER)
    {
        now = m.secretcombo[k-SCR_SECRET];

        if(put)
            m.secretcombo[k-SCR_SECRET] = (word)*put;
    }
    else if(k == SCR_UNDER)
    {
        now = m.undercombo;

        if(put)
            m.undercombo = (word)*put;
    }
    else if(k-SCR_FFC < m.ffc_count())
    {
        now = m.ffdata[k-SCR_FFC];

        if(put)
            m.ffdata[k-SCR_FFC] = (word)*put;
    }

    return now;
}

void combos_moved(std::deque<Step> &steps, int from, int to, int count, bool back)
{
    for(size_t i = 0; i < steps.size(); ++i)
        for(size_t j = 0; j < steps[i].screens.size(); ++j)
        {
            UndoScr &x = steps[i].screens[j];
            const bool known = back && x.move == g_combo_moves;     // (else it was made after the move)
            const int places = SCR_FFC + x.scr.ffc_count();
            std::vector<short> moved;

            for(int k = 0; k < (known ? (int)x.moved.size() : places); ++k)
            {
                const int place = known ? x.moved[k] : k, now = combo_of(x.scr, place, NULL);

                if(now < from || now >= from+count || now-from+to >= int(MAXCOMBOS))
                    continue;

                if(!now && (place >= SCR_FFC || zq255_quest_is_newer()))
                    continue;       // none (2.53's squares have combo 0)

                const int then = now-from+to;
                combo_of(x.scr, place, &then);
                moved.push_back((short)place);
            }

            if(!back)
            {
                x.move = g_combo_moves;
                x.moved.swap(moved);
            }
        }
}

} // namespace

void zq_undo_combos_moved(int from, int to, int count)
{
    ++g_combo_moves;
    combos_moved(g_undo, from, to, count, false);
    combos_moved(g_redo, from, to, count, false);
}

void zq_undo_combos_back(int from, int to, int count)
{
    combos_moved(g_undo, to, from, count, true);
    combos_moved(g_redo, to, from, count, true);
}

void zmap::UndoForget()
{
    g_undo.clear();
    g_redo.clear();
    g_open.on = false;
    g_open.records.clear();
    g_open.arrays.reset();
    g_maps = map_count;
    zq_history_forget();
}

// Ugo's end: a change starts here.
void zmap::UndoOpen()
{
    if(!zq_undo_in_steps())
        return;

    if(g_maps != map_count)
        UndoForget();

    g_open.on = true;
    g_open.swapped = false;
    g_open.map = currmap;
    g_open.screen = currscr;
    g_open.records.assign(MAPSCRS+6, std::shared_ptr<ZqScreenRecord>());

    for(int x = 0; x < MAPSCRS; ++x)
        g_open.places[x] = currmap*MAPSCRS+x;

    for(int k = 0; k < 6; ++k)
    {
        const int layermap = screens[currscr].layermap[k]-1;
        g_open.places[MAPSCRS+k] = layermap > -1 && layermap < map_count ? layermap*MAPSCRS + screens[currscr].layerscreen[k] : -1;
    }

    for(int x = 0; x < MAPSCRS+6; ++x)
        if(g_open.places[x] >= 0)
            g_open.records[x] = zq255_screen_record_take(g_open.places[x]);

    g_open.arrays = zq255_screen_arrays_take();
    g_open.more.clear();
    std::vector<int> shown;
    zq_view_screens(shown);

    for(size_t i = 0; i < shown.size(); ++i)
        for(int k = 0; k < 6 && shown[i] != currscr; ++k)
        {
            const mapscr &m = screens[shown[i]];
            const int layermap = m.layermap[k]-1, at = layermap*MAPSCRS + m.layerscreen[k];

            if(layermap < 0 || layermap >= map_count || layermap == currmap || (size_t)at >= TheMaps.size())
                continue;

            bool twice = false;

            for(int x = MAPSCRS; x < MAPSCRS+6; ++x)
                twice = twice || g_open.places[x] == at;

            for(size_t x = 0; x < g_open.more.size(); ++x)
                twice = twice || g_open.more[x].index == at;

            if(twice)
                continue;

            g_open.more.push_back(UndoScr());
            g_open.more.back().index = at;
            g_open.more.back().scr = TheMaps[at];
            g_open.more.back().record = zq255_screen_record_take(at);
        }
}

// The change is over: what it changed becomes a step.
void zmap::UndoClose()
{
    if(!g_open.on)
        return;

    g_open.on = false;

    if(g_open.swapped || g_maps != map_count)
        return;

    Step s;
    s.map = g_open.map;
    s.screen = g_open.screen;

    for(int x = 0; x < MAPSCRS+6; ++x)
    {
        const int at = g_open.places[x];

        if(at < 0 || (size_t)at >= TheMaps.size())
            continue;

        bool twice = false;     // (a layer that is a screen of this map)

        for(size_t i = 0; x >= MAPSCRS && i < s.screens.size(); ++i)
            twice = twice || s.screens[i].index == at;

        if(twice || (zq255_screen_hash(undomap[x]) == zq255_screen_hash(TheMaps[at]) && zq255_screen_record_same(at, *g_open.records[x])))
            continue;

        s.screens.push_back(UndoScr());
        s.screens.back().index = at;
        s.screens.back().scr = undomap[x];
        s.screens.back().record = g_open.records[x];
    }

    for(size_t i = 0; i < g_open.more.size(); ++i)
        if((size_t)g_open.more[i].index < TheMaps.size() &&
           (zq255_screen_hash(g_open.more[i].scr) != zq255_screen_hash(TheMaps[g_open.more[i].index]) ||
            !zq255_screen_record_same(g_open.more[i].index, *g_open.more[i].record)))
            s.screens.push_back(g_open.more[i]);

    g_open.more.clear();

    if(zq255_screen_arrays_pasted() && !zq255_screen_arrays_same(*g_open.arrays))
        s.arrays = g_open.arrays;

    g_open.records.clear();
    g_open.arrays.reset();

    if(s.screens.empty() && !s.arrays)
        return;

    g_redo.clear();
    g_undo.push_back(s);

    while(g_undo.size() > MOST_STEPS || (g_undo.size() > 1 && screens_of(g_undo) > MOST_SCREENS))
        g_undo.pop_front();
}

// Uhuilai took the change back (or made it again).
void zmap::UndoSwapped()
{
    g_open.swapped = !g_open.swapped;
}

bool zmap::CanUndoStep()
{
    return !g_undo.empty() || (g_open.on && !g_open.swapped);
}

bool zmap::CanRedoStep()
{
    return !g_redo.empty();
}

// true: something was taken back or made again; false: nothing left, or the view went there first.
bool zmap::UndoStep(bool redo)
{
    UndoClose();

    if(g_maps != map_count)
        UndoForget();

    std::deque<Step> &from = redo ? g_redo : g_undo, &to = redo ? g_undo : g_redo;

    if(from.empty())
        return false;

    if(from.back().map != currmap || from.back().screen != currscr)
    {
        const int map = from.back().map, screen = from.back().screen;
        setCurrMap(map);
        setCurrScr(screen);
        return false;
    }

    swap_step(from.back());
    to.push_back(from.back());
    from.pop_back();
    can_undo = false;       // (2.53's one step isn't this one)
    setlayertarget();
    return true;
}

// -qst-undo-test: changes on two screens as the editor makes them (Ugo, then the change), all taken
// back and made again in steps, whatever interface is set.
extern int zq_undo_test_on;

int zq_undo_test(FILE *out)
{
    zq_undo_test_on = 1;
    int bad = 0;
    std::vector<int> used;

    for(int i = 0; i < MAPSCRS && used.size() < 2; ++i)
        if(TheMaps[i].valid & mVALID)
            used.push_back(i);

    if(used.size() < 2)
    {
        fprintf(out, "undo: fewer than two used screens on map 1\n");
        return 1;
    }

    Map.setCurrMap(0);
    Map.setCurrScr(used[0]);
    Map.UndoForget();
    const uint64_t a0 = zq255_screen_hash(TheMaps[used[0]]), b0 = zq255_screen_hash(TheMaps[used[1]]);

    // three changes on the first screen, one on the second
    for(int i = 0; i < 3; ++i)
    {
        Map.Ugo();
        TheMaps[used[0]].data[i] = (word)(TheMaps[used[0]].data[i] + 1);
    }

    Map.setCurrScr(used[1]);
    Map.Ugo();
    TheMaps[used[1]].cset[5] ^= 1;
    Map.UndoClose();
    const uint64_t a1 = zq255_screen_hash(TheMaps[used[0]]), b1 = zq255_screen_hash(TheMaps[used[1]]);

    for(int pass = 0; pass < 2; ++pass)
    {
        int steps = 0, went = 0;

        while(Map.CanUndoStep() && steps + went < 20)
            ++(Map.UndoStep(false) ? steps : went);

        const bool back = zq255_screen_hash(TheMaps[used[0]]) == a0 && zq255_screen_hash(TheMaps[used[1]]) == b0;
        fprintf(out, "undo %d: %d steps, %d views (4, 1), %s\n", pass, steps, went, back ? "as before" : "NOT AS BEFORE");
        bad += !back || steps != 4;
        steps = went = 0;

        while(Map.CanRedoStep() && steps + went < 20)
            ++(Map.UndoStep(true) ? steps : went);

        const bool again = zq255_screen_hash(TheMaps[used[0]]) == a1 && zq255_screen_hash(TheMaps[used[1]]) == b1;
        fprintf(out, "redo %d: %d steps, %d views (4, 1), %s\n", pass, steps, went, again ? "as changed" : "NOT AS CHANGED");
        bad += !again || steps != 4;
    }

    // a change after some undo leaves nothing to redo
    while(Map.CanUndoStep() && !Map.UndoStep(false)) {}

    Map.Ugo();
    TheMaps[Map.getCurrMap()*MAPSCRS + Map.getCurrScr()].data[9] ^= 1;
    Map.UndoClose();
    fprintf(out, "redo after a change: %s\n", Map.CanRedoStep() ? "THERE IS ONE" : "none");
    bad += Map.CanRedoStep();
    zq_undo_test_on = 0;
    return bad ? 2 : 0;
}
