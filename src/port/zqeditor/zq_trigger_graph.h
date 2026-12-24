// How the combo triggers of a screen, or of every screen of its scrolling region, hang together
// (zq_trigger_graph.cpp), for Screen > Combo Triggers (zq_screen_triggers.cpp): a card for each combo
// with triggers and for those they change into, and the copycats, trigger groups, states and secrets they
// share. Nothing is run: it is what the triggers' settings say.

#ifndef ZQ_TRIGGER_GRAPH_H
#define ZQ_TRIGGER_GRAPH_H

#include <string>
#include <vector>

#include "zq_trigger_text.h"

struct mapscr;

struct ZqGraphPlace
{
    int screen, layer;
    int pos;                // -1: a freeform combo,
    int ffc;                // ... this one
};

struct ZqGraphTrigger
{
    std::string label;
    ZqTriggerText text;     // its lines, with marks for what is in 'uses'
    // for each of text.uses: the hub (-1: the trigger neither sets it nor answers to it) and how the lines name it
    std::vector<int> hubs;
    std::vector<std::string> names, numbers;
    std::string into;       // the combo its combo change leads to, when that has a label
    int to;                 // that combo's card, -1: none

    ZqGraphTrigger() : to(-1) {}
    std::string line(const std::string &l) const { return zq_trigger_line(l, names, numbers, into); }
};

// The same combo on two screens is two cards (their secrets and ExStates are each screen's own).
struct ZqGraphCard
{
    int combo, screen;
    int count;                          // combos it stands for: several that only differ in their numbers are one card
    std::vector<ZqGraphPlace> places;   // empty: the combo only comes by a combo change
    std::vector<ZqGraphTrigger> triggers;
};

// Combos on another screen of the region that use a copycat or trigger group of this screen's.
struct ZqGraphElsewhere
{
    int screen, count;
    bool writes, reads;
};

struct ZqGraphHub
{
    int kind;                           // ZqTriggerShared
    int screen;                         // whose, when the cards are of more than one screen and each has its own; or -1
    std::vector<int> ids;
    std::vector<ZqGraphElsewhere> elsewhere;
    std::string name() const;
};

struct ZqTriggerGraph
{
    std::vector<ZqGraphCard> cards;
    std::vector<ZqGraphHub> hubs;
    std::vector<std::vector<int> > chains;      // the cards joined by combo changes, in their order
};

struct ZqGraphScreen
{
    int screen;
    mapscr *layers[7];                  // the screen and its layers 1-6 (NULL: none)
};

// The screens of the region a screen of the map is in, or that screen alone.
void zq_trigger_screens(int map, int screen, std::vector<ZqGraphScreen> &out);

// only: the cards are of this one of the screens (the rest is noted as 'elsewhere'); -1: of all of them.
void zq_trigger_graph(const std::vector<ZqGraphScreen> &screens, int only, ZqTriggerGraph &out);

// The graph as plain text (for tests).
std::string zq_trigger_graph_text(const ZqTriggerGraph &g);

#endif
