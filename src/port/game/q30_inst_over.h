// The values a 3.0 quest's author set for a script's @Export'ed variables, per place the script is used
// (upstream's script_config::inst_init): an FFC, a screen, an item, an enemy and so on. Each lot is kept
// once under a number, 0 meaning none, and what holds the script keeps that number beside its InitD.
#ifndef _Q30_INST_OVER_H_
#define _Q30_INST_OVER_H_

#include <map>

enum
{
    Q30IV_ITEM, Q30IV_ITEM_COLLECT, Q30IV_ITEM_SPRITE, Q30IV_ITEM_WEAPON, Q30IV_NPC, Q30IV_NPC_WEAPON,
    Q30IV_COMBO, Q30IV_SCREEN,
    Q30IV_DMAP,                 // + q30_dmap_active and so on
    Q30IV_GENERIC = Q30IV_DMAP + 4, Q30IV_GLOBAL, Q30IV_HERO
};

void q30_inst_clear();
long q30_inst_add(const std::map<int, long> &values);               // 0 when there are none
const std::map<int, long> *q30_inst_values(long id);                // NULL: none
#ifdef ZC_PLAYER_BUILD
void q30_inst_set(int kind, int index, long id);                    // what the script at (kind, index) starts with
#else
inline void q30_inst_set(int, int, long) {}
#endif
long q30_inst_get(int kind, int index);

// Reads a script_config's (word count, then word -> long). ZQuest keeps them in the quest's own bytes.
// wide: the count is a dword (p_getlmap).
template<class S> long q30_read_inst(S &s, bool wide = false)
{
    const dword count = wide ? s.igetl() : (dword)s.igetw();

    if(count > s.left() / 6)
    {
        s.failed = true;
        return 0;
    }

#ifdef ZC_PLAYER_BUILD
    if(s.keep && count)
    {
        std::map<int, long> v;

        for(dword i = 0; i < count; ++i)
        {
            const int key = s.igetw();
            v[key] = s.igetl_s();
        }

        return s.failed ? 0 : q30_inst_add(v);
    }
#endif
    s.skip((size_t)count * 6);
    return 0;
}

#endif
