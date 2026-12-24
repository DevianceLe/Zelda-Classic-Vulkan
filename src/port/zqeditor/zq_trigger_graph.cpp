// The combo triggers of a screen or region as a graph (zq_trigger_graph.h). What is linked, folded and noted
// is as in 3.0's Combo Triggers diagram.

#include "precompiled.h" //always first

#include <allegro.h>

#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "q30_triggers.h"
#include "zq_autocombo.h"
#include "zq_class.h"
#include "zq_combo_names.h"
#include "zq_q255_store.h"
#include "zq_trigger_graph.h"

namespace
{

const size_t MOST_CARDS = 512;      // a chain of combo changes can lead through the whole list

const Q30Combo *with_triggers(int combo)
{
    return combo > 0 && combo < MAXCOMBOS && zq255.combos[combo] && !zq255.combos[combo]->triggers.empty() ? zq255.combos[combo] : NULL;
}

// Where a trigger's combo change leads, -1: nowhere.
int leads_to(int combo, const Q30Trigger &t)
{
    if(!t.trigchange)
        return -1;

    const int64_t to = (int64_t)t.trigchange + (t.flags.get(Q30TF_CMB_CHANGE_ABSOLUTE) ? 0 : combo);
    return to > 0 && to < MAXCOMBOS ? (int)to : -1;
}

// Each screen has its own of these; the rest a region, a level or the quest shares.
bool own_kind(int kind)
{
    return kind == ZQU_EXSTATE || kind == ZQU_EXDOOR || kind == ZQU_SECRETS;
}

struct Placed
{
    int combo;
    ZqGraphPlace at;
};

// The combos with triggers on a screen, its layers and among its freeform combos (changers never fire).
void placed_on(const ZqGraphScreen &s, std::vector<Placed> &out)
{
    out.clear();

    for(int layer = 0; layer < 7; ++layer)
    {
        const mapscr *m = s.layers[layer];

        if(!m)
            continue;

        for(int pos = 0; pos < 176 && pos < (int)m->data.size(); ++pos)
            if(with_triggers(m->data[pos]))
            {
                Placed p = { m->data[pos], { s.screen, layer, pos, -1 } };
                out.push_back(p);
            }

        for(int i = 0; layer == 0 && i < m->ffc_count(); ++i)
            if(with_triggers(m->ffdata[i]) && !(m->ffflags[i] & ffCHANGER))
            {
                Placed p = { m->ffdata[i], { s.screen, 0, -1, i } };
                out.push_back(p);
            }
    }
}

int root(std::vector<int> &up, int i)
{
    while(up[i] != i)
        i = up[i] = up[up[i]];

    return i;
}

struct HubKey
{
    int kind, screen;
    std::vector<int> ids;

    bool operator<(const HubKey &o) const
    {
        return kind != o.kind ? kind < o.kind : screen != o.screen ? screen < o.screen : ids < o.ids;
    }
};

struct Builder
{
    ZqTriggerGraph &g;
    std::map<std::pair<int, int>, int> card_at;     // combo and screen
    std::map<HubKey, int> hub_at;
    bool many;                                      // cards of more than one screen

    explicit Builder(ZqTriggerGraph &graph) : g(graph), many(false) {}

    int hub(int kind, std::vector<int> ids, int screen)
    {
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
        HubKey k;
        k.kind = kind;
        k.screen = many && own_kind(kind) ? screen : -1;
        k.ids = ids;
        std::map<HubKey, int>::const_iterator it = hub_at.find(k);

        if(it != hub_at.end())
            return it->second;

        ZqGraphHub h;
        h.kind = kind;
        h.screen = k.screen;
        h.ids = ids;
        g.hubs.push_back(h);
        return hub_at[k] = (int)g.hubs.size() - 1;
    }

    int card(int combo, int screen)
    {
        const std::pair<int, int> k(combo, screen);
        std::map<std::pair<int, int>, int>::const_iterator it = card_at.find(k);

        if(it != card_at.end())
            return it->second;

        ZqGraphCard c;
        c.combo = combo;
        c.screen = screen;
        c.count = 1;
        g.cards.push_back(c);
        return card_at[k] = (int)g.cards.size() - 1;
    }

    void add_cards(const std::vector<ZqGraphScreen> &screens, int only)
    {
        std::vector<Placed> placed;
        std::set<int> of;

        for(size_t s = 0; s < screens.size(); ++s)
        {
            if(only >= 0 && screens[s].screen != only)
                continue;

            placed_on(screens[s], placed);

            for(size_t i = 0; i < placed.size(); ++i)
            {
                g.cards[card(placed[i].combo, screens[s].screen)].places.push_back(placed[i].at);
                of.insert(screens[s].screen);
            }
        }

        many = of.size() > 1;

        // the combos they change into, and those these change into: on the screen of the one that does it
        for(size_t i = 0; i < g.cards.size(); ++i)
        {
            const int combo = g.cards[i].combo, screen = g.cards[i].screen;
            const Q30Combo *x = with_triggers(combo);

            for(size_t t = 0; x && t < x->triggers.size(); ++t)
            {
                const int to = leads_to(combo, x->triggers[t]);

                if(to >= 0 && (card_at.count(std::make_pair(to, screen)) || g.cards.size() < MOST_CARDS))
                    card(to, screen);
            }
        }

        for(size_t i = 0; i < g.cards.size(); ++i)
        {
            const int combo = g.cards[i].combo, screen = g.cards[i].screen;
            const Q30Combo *x = with_triggers(combo);

            for(size_t t = 0; x && t < x->triggers.size(); ++t)
            {
                ZqGraphTrigger n;
                n.label = x->triggers[t].label;
                zq_trigger_text(*x, x->triggers[t], combo, n.text);
                n.into = n.text.into_name;

                for(size_t u = 0; u < n.text.uses.size(); ++u)
                {
                    const ZqTriggerUse &use = n.text.uses[u];
                    const std::vector<int> id(1, use.id);
                    n.hubs.push_back(use.writes || use.reads ? hub(use.kind, id, screen) : -1);
                    n.names.push_back(zq_trigger_shared_name(use.kind, id));
                    n.numbers.push_back(zq_trigger_shared_number(use.kind, id));
                }

                std::map<std::pair<int, int>, int>::const_iterator to = card_at.find(std::make_pair(leads_to(combo, x->triggers[t]), screen));
                n.to = to == card_at.end() ? -1 : to->second;
                g.cards[i].triggers.push_back(n);
            }
        }
    }

    // The cards joined by combo changes: from one that nothing changes into (or the first placed), along the changes.
    void make_chains()
    {
        const int n = (int)g.cards.size();
        std::vector<int> up(n);
        std::vector<std::vector<int> > next(n);
        std::vector<bool> led_to(n, false), seen(n, false);

        for(int i = 0; i < n; ++i)
            up[i] = i;

        for(int i = 0; i < n; ++i)
            for(size_t t = 0; t < g.cards[i].triggers.size(); ++t)
            {
                const int to = g.cards[i].triggers[t].to;

                if(to < 0 || to == i)
                    continue;

                next[i].push_back(to);
                led_to[to] = true;
                up[root(up, i)] = root(up, to);
            }

        std::map<int, std::vector<int> > groups;
        std::vector<int> order;             // the groups by their first card

        for(int i = 0; i < n; ++i)
        {
            std::vector<int> &m = groups[root(up, i)];

            if(m.empty())
                order.push_back(root(up, i));

            m.push_back(i);
        }

        for(size_t k = 0; k < order.size(); ++k)
        {
            const std::vector<int> &m = groups[order[k]];
            int start = m[0];

            for(size_t i = m.size(); i-- > 0;)
                if(!led_to[m[i]])
                    start = m[i];

            std::vector<int> chain(1, start);
            seen[start] = true;

            for(size_t i = 0; i < chain.size(); ++i)
                for(size_t j = 0; j < next[chain[i]].size(); ++j)
                    if(!seen[next[chain[i]][j]])
                    {
                        seen[next[chain[i]][j]] = true;
                        chain.push_back(next[chain[i]][j]);
                    }

            for(size_t i = 0; i < m.size(); ++i)    // (what leads into the chain from elsewhere)
                if(!seen[m[i]])
                {
                    seen[m[i]] = true;
                    chain.push_back(m[i]);
                }

            g.chains.push_back(chain);
        }
    }

    // What a chain does, without the numbers of what it uses (only which are the same) and the labels.
    std::string likeness(const std::vector<int> &chain)
    {
        std::map<int, int> nth;
        std::string s;
        char b[96];

        for(size_t k = 0; k < chain.size(); ++k)
        {
            const ZqGraphCard &c = g.cards[chain[k]];
            const Q30Combo *x = with_triggers(c.combo);
            snprintf(b, sizeof(b), "#%d:", x ? x->type : zq255.combos[c.combo] ? zq255.combos[c.combo]->type : 0);
            s += b;

            for(size_t t = 0; t < c.triggers.size(); ++t)
            {
                const ZqGraphTrigger &n = c.triggers[t];
                const std::vector<std::string> *const parts[] =
                {
                    &n.text.notes, &n.text.causes, &n.text.weapon_causes, &n.text.conditions, &n.text.effects, &n.text.weapon_effects,
                    &n.text.fail_effects
                };

                for(size_t p = 0; p < sizeof(parts) / sizeof(parts[0]); ++p)
                {
                    for(size_t i = 0; i < parts[p]->size(); ++i)
                        s += (*parts[p])[i] + "\n";

                    s += "|";
                }

                for(size_t u = 0; u < n.hubs.size(); ++u)
                {
                    const ZqTriggerUse &use = n.text.uses[u];

                    if(n.hubs[u] < 0)
                        snprintf(b, sizeof(b), "(%d=%d)", use.kind, use.id);
                    else
                    {
                        const int seen = nth.insert(std::make_pair(n.hubs[u], (int)nth.size())).first->second;
                        snprintf(b, sizeof(b), "(%d.%d.%d.%d%d)", use.kind, seen, g.hubs[n.hubs[u]].screen, use.writes, use.reads);
                    }

                    s += b;
                }

                snprintf(b, sizeof(b), ">%d;", n.to < 0 ? -1 : (int)(std::find(chain.begin(), chain.end(), n.to) - chain.begin()));
                s += b;
            }
        }

        return s;
    }

    // Chains alike but for their numbers (eight switches, each with its own copycat) become one.
    void fold()
    {
        std::map<std::string, int> at;
        std::vector<std::vector<int> > groups;      // of chains

        for(size_t i = 0; i < g.chains.size(); ++i)
        {
            const std::string s = likeness(g.chains[i]);
            std::map<std::string, int>::const_iterator it = at.find(s);

            if(it == at.end())
            {
                it = at.insert(std::make_pair(s, (int)groups.size())).first;
                groups.push_back(std::vector<int>());
            }

            groups[it->second].push_back((int)i);
        }

        std::vector<bool> gone(g.cards.size(), false);
        std::vector<std::vector<int> > chains;

        for(size_t k = 0; k < groups.size(); ++k)
        {
            const std::vector<int> &group = groups[k];
            const std::vector<int> chain = g.chains[group[0]];
            chains.push_back(chain);

            for(size_t c = 0; c < chain.size() && group.size() > 1; ++c)
            {
                ZqGraphCard &card = g.cards[chain[c]];
                std::set<int> combos;
                combos.insert(card.combo);

                for(size_t m = 1; m < group.size(); ++m)
                {
                    const int other = g.chains[group[m]][c];
                    const std::vector<ZqGraphPlace> &places = g.cards[other].places;
                    combos.insert(g.cards[other].combo);
                    card.places.insert(card.places.end(), places.begin(), places.end());
                    gone[other] = true;
                }

                card.count = (int)combos.size();

                for(size_t t = 0; t < card.triggers.size(); ++t)
                {
                    ZqGraphTrigger &n = card.triggers[t];

                    for(size_t m = 1; m < group.size(); ++m)
                    {
                        const ZqGraphTrigger &o = g.cards[g.chains[group[m]][c]].triggers[t];

                        if(o.into != n.into)
                            n.into.clear();

                        if(o.label != n.label)
                            n.label.clear();
                    }

                    for(size_t u = 0; u < n.hubs.size(); ++u)
                    {
                        if(n.hubs[u] < 0)
                            continue;

                        const int kind = g.hubs[n.hubs[u]].kind, screen = g.hubs[n.hubs[u]].screen;
                        std::vector<int> ids;

                        for(size_t m = 0; m < group.size(); ++m)
                            ids.push_back(g.cards[g.chains[group[m]][c]].triggers[t].text.uses[u].id);

                        n.hubs[u] = hub(kind, ids, screen);
                        const std::vector<int> all = g.hubs[n.hubs[u]].ids;
                        n.names[u] = zq_trigger_shared_name(kind, all);
                        n.numbers[u] = zq_trigger_shared_number(kind, all);
                    }
                }
            }
        }

        g.chains = chains;
        join_hubs();
        drop(gone);
    }

    // Copycats 1-8 of the switches and copycat 3 of a door are the same thing.
    void join_hubs()
    {
        const int n = (int)g.hubs.size();
        std::vector<int> up(n), to(n);

        for(int i = 0; i < n; ++i)
            up[i] = i;

        for(int a = 0; a < n; ++a)
            for(int b = a + 1; b < n; ++b)
            {
                const std::vector<int> &x = g.hubs[a].ids, &y = g.hubs[b].ids;

                if(g.hubs[a].kind == g.hubs[b].kind && g.hubs[a].screen == g.hubs[b].screen &&
                   std::find_first_of(x.begin(), x.end(), y.begin(), y.end()) != x.end())
                    up[root(up, a)] = root(up, b);
            }

        std::map<int, std::vector<int> > ids;

        for(int i = 0; i < n; ++i)
            ids[root(up, i)].insert(ids[root(up, i)].end(), g.hubs[i].ids.begin(), g.hubs[i].ids.end());

        for(int i = 0; i < n; ++i)
        {
            const int kind = g.hubs[i].kind, screen = g.hubs[i].screen;
            to[i] = hub(kind, ids[root(up, i)], screen);
        }

        for(size_t c = 0; c < g.cards.size(); ++c)
            for(size_t t = 0; t < g.cards[c].triggers.size(); ++t)
            {
                std::vector<int> &h = g.cards[c].triggers[t].hubs;

                for(size_t u = 0; u < h.size(); ++u)
                    if(h[u] >= 0)
                        h[u] = to[h[u]];
            }
    }

    void drop(const std::vector<bool> &gone)
    {
        std::vector<int> card(g.cards.size(), -1), now(g.hubs.size(), -1);
        std::vector<ZqGraphCard> cards;
        std::vector<ZqGraphHub> hubs;

        for(size_t i = 0; i < g.cards.size(); ++i)
            if(!gone[i])
            {
                card[i] = (int)cards.size();
                cards.push_back(g.cards[i]);
            }

        for(size_t i = 0; i < cards.size(); ++i)
            for(size_t t = 0; t < cards[i].triggers.size(); ++t)
            {
                ZqGraphTrigger &n = cards[i].triggers[t];
                n.to = n.to < 0 ? -1 : card[n.to];

                for(size_t u = 0; u < n.hubs.size(); ++u)
                {
                    if(n.hubs[u] < 0)
                        continue;

                    if(now[n.hubs[u]] < 0)
                    {
                        now[n.hubs[u]] = (int)hubs.size();
                        hubs.push_back(g.hubs[n.hubs[u]]);
                    }

                    n.hubs[u] = now[n.hubs[u]];
                }
            }

        for(size_t i = 0; i < g.chains.size(); ++i)
            for(size_t k = 0; k < g.chains[i].size(); ++k)
                g.chains[i][k] = card[g.chains[i][k]];

        g.cards.swap(cards);
        g.hubs.swap(hubs);
    }

    // The copycats and trigger groups a combo and those it changes into use.
    const std::vector<ZqTriggerUse> &shared_by(int combo, std::map<int, std::vector<ZqTriggerUse> > &known)
    {
        std::map<int, std::vector<ZqTriggerUse> >::const_iterator it = known.find(combo);

        if(it != known.end())
            return it->second;

        std::vector<ZqTriggerUse> v;
        std::set<int> seen;
        std::vector<int> todo(1, combo);

        while(!todo.empty() && seen.size() < MOST_CARDS)
        {
            const int c = todo.back();
            const Q30Combo *x = with_triggers(c);
            todo.pop_back();

            if(!x || !seen.insert(c).second)
                continue;

            for(size_t t = 0; t < x->triggers.size(); ++t)
            {
                ZqTriggerText text;
                zq_trigger_text(*x, x->triggers[t], c, text);

                for(size_t u = 0; u < text.uses.size(); ++u)
                    if((text.uses[u].kind == ZQU_COPYCAT || text.uses[u].kind == ZQU_GROUP) && (text.uses[u].writes || text.uses[u].reads))
                        v.push_back(text.uses[u]);

                if(leads_to(c, x->triggers[t]) >= 0)
                    todo.push_back(leads_to(c, x->triggers[t]));
            }
        }

        return known[combo] = v;
    }

    void add_elsewhere(const std::vector<ZqGraphScreen> &screens, int only)
    {
        std::map<int, std::vector<ZqTriggerUse> > known;
        std::vector<Placed> placed;

        for(size_t s = 0; s < screens.size(); ++s)
        {
            if(screens[s].screen == only)
                continue;

            std::map<int, ZqGraphElsewhere> found;      // by hub
            placed_on(screens[s], placed);

            for(size_t i = 0; i < placed.size(); ++i)
            {
                const std::vector<ZqTriggerUse> &uses = shared_by(placed[i].combo, known);
                std::set<int> counted;

                for(size_t u = 0; u < uses.size(); ++u)
                    for(size_t h = 0; h < g.hubs.size(); ++h)
                    {
                        if(g.hubs[h].kind != uses[u].kind || !std::binary_search(g.hubs[h].ids.begin(), g.hubs[h].ids.end(), uses[u].id))
                            continue;

                        ZqGraphElsewhere none = { screens[s].screen, 0, false, false };
                        ZqGraphElsewhere &e = found.insert(std::make_pair((int)h, none)).first->second;
                        e.count += counted.insert((int)h).second ? 1 : 0;
                        e.writes |= uses[u].writes;
                        e.reads |= uses[u].reads;
                    }
            }

            for(std::map<int, ZqGraphElsewhere>::const_iterator it = found.begin(); it != found.end(); ++it)
                g.hubs[it->first].elsewhere.push_back(it->second);
        }
    }
};

} // namespace

std::string ZqGraphHub::name() const
{
    std::string s = zq_trigger_shared_name(kind, ids);

    if(screen >= 0)
    {
        char b[24];
        snprintf(b, sizeof(b), " (0x%02X)", screen);
        s += b;
    }

    return s;
}

void zq_trigger_screens(int map, int screen, std::vector<ZqGraphScreen> &out)
{
    std::vector<int> list;
    byte halves[64], ids[128];

    if(screen < 128 && zq_region_ids(map, halves))
    {
        for(int i = 0; i < 128; ++i)
            ids[i] = i & 1 ? halves[i / 2] & 15 : halves[i / 2] >> 4;

        std::vector<ZqRegionDesc> regions;
        zq_regions_valid(ids, &regions);

        for(size_t r = 0; r < regions.size() && list.empty(); ++r)
        {
            const ZqRegionDesc &d = regions[r];
            const int x = screen % 16 - d.screen % 16, y = screen / 16 - d.screen / 16;

            for(int i = 0; x >= 0 && y >= 0 && x < d.w && y < d.h && i < d.w * d.h; ++i)
                list.push_back(d.screen + i / d.w * 16 + i % d.w);
        }
    }

    if(list.empty())
        list.push_back(screen);

    out.clear();

    for(size_t i = 0; i < list.size(); ++i)
    {
        const size_t at = (size_t)map * MAPSCRS + list[i];

        if(at >= TheMaps.size())
            continue;

        ZqGraphScreen s;
        memset(s.layers, 0, sizeof(s.layers));
        s.screen = list[i];
        s.layers[0] = &TheMaps[at];

        for(int k = 0; k < 6; ++k)
        {
            const size_t layer = ((size_t)s.layers[0]->layermap[k] - 1) * MAPSCRS + s.layers[0]->layerscreen[k];

            if(s.layers[0]->layermap[k] > 0 && s.layers[0]->layerscreen[k] < MAPSCRS && layer < TheMaps.size())
                s.layers[k + 1] = &TheMaps[layer];
        }

        out.push_back(s);
    }
}

void zq_trigger_graph(const std::vector<ZqGraphScreen> &screens, int only, ZqTriggerGraph &out)
{
    out = ZqTriggerGraph();
    Builder b(out);
    b.add_cards(screens, only);
    b.make_chains();
    b.fold();

    if(only >= 0)
        b.add_elsewhere(screens, only);
}

std::string zq_trigger_graph_text(const ZqTriggerGraph &g)
{
    std::string s;
    char b[256];

    for(size_t k = 0; k < g.chains.size(); ++k)
        for(size_t i = 0; i < g.chains[k].size(); ++i)
        {
            const int at = g.chains[k][i];
            const ZqGraphCard &c = g.cards[at];
            snprintf(b, sizeof(b), "%s[%d] combo %d on 0x%02X, stands for %d, placed %d times:", i ? "  then " : "", at, c.combo, c.screen,
                     c.count, (int)c.places.size());
            s += b;

            for(size_t p = 0; p < c.places.size() && p < 12; ++p)
            {
                if(c.places[p].pos < 0)
                    snprintf(b, sizeof(b), " ffc %d", c.places[p].ffc + 1);
                else
                    snprintf(b, sizeof(b), " %d.%d", c.places[p].layer, c.places[p].pos);

                s += b;
            }

            s += "\n";

            for(size_t t = 0; t < c.triggers.size(); ++t)
            {
                const ZqGraphTrigger &n = c.triggers[t];
                struct { const char *head; const std::vector<std::string> *lines; } const parts[] =
                {
                    { "note", &n.text.notes }, { "cause", &n.text.causes }, { "weapon cause", &n.text.weapon_causes },
                    { "condition", &n.text.conditions }, { "effect", &n.text.effects }, { "weapon effect", &n.text.weapon_effects },
                    { "else", &n.text.fail_effects }
                };
                snprintf(b, sizeof(b), "    trigger %d%s%s\n", (int)t, n.label.empty() ? "" : " ", n.label.substr(0, 200).c_str());
                s += b;

                for(size_t p = 0; p < sizeof(parts) / sizeof(parts[0]); ++p)
                    for(size_t l = 0; l < parts[p].lines->size(); ++l)
                        s += std::string("      ") + parts[p].head + ": " + n.line((*parts[p].lines)[l]) + "\n";

                if(n.text.keeps_firing)
                    s += "      (keeps firing)\n";

                if(n.to >= 0)
                {
                    snprintf(b, sizeof(b), "      -> [%d]\n", n.to);
                    s += b;
                }

                for(size_t u = 0; u < n.hubs.size(); ++u)
                    if(n.hubs[u] >= 0)
                        s += std::string("      ") + (n.text.uses[u].writes ? "sets " : "") + (n.text.uses[u].reads ? "answers to " : "") + "<" +
                             g.hubs[n.hubs[u]].name() + ">\n";
            }
        }

    for(size_t h = 0; h < g.hubs.size(); ++h)
        for(size_t e = 0; e < g.hubs[h].elsewhere.size(); ++e)
        {
            const ZqGraphElsewhere &x = g.hubs[h].elsewhere[e];
            snprintf(b, sizeof(b), "<%s> elsewhere: %d on 0x%02X%s%s\n", g.hubs[h].name().c_str(), x.count, x.screen, x.writes ? ", set there" : "",
                     x.reads ? ", answered there" : "");
            s += b;
        }

    return s;
}
