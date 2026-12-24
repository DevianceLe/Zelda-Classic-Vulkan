// Weapon sprites past 2.53's 256 (zq_sprites.h).
//
// Written for the port (no jwin or Allegro code).

#include "precompiled.h" //always first

#include <allegro.h>

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "zdefs.h"
#include "qst.h"
#include "zq_misc.h"
#include "zq_writers.h"
#include "zq_sprites.h"

extern wpndata *wpnsbuf;
extern char *weapon_string[WPNCNT];
bool zq255_quest_is_newer();                // q255_store_zq.cpp

namespace
{
// From sprite WPNCNT on. (In a function: the store's constructor clears them before this file's own
// variables are set up.)
std::vector<std::string> &names()
{
    static std::vector<std::string> v;
    return v;
}

bool blank(const wpndata &w)
{
    return !w.tile && !w.misc && !w.csets && !w.frames && !w.speed && !w.type && !w.script;
}

// 2.53's writer, which tells whether the sprites changed, knows of the first 256 only (nothing is added for
// a quest without more).
void hash_more_sprites(uint64_t *h)
{
    const int n = zq_sprite_count();

    for(int i = MAXWPNS; i < n; ++i)
    {
        const wpndata &w = wpnsbuf[i];
        const int f[] = { i, (int)w.tile, w.misc, w.csets, w.frames, w.speed, w.type, w.script };
        zq_hash_add(h, f, sizeof(f));
    }

    for(int i = WPNCNT; i < n; ++i)
    {
        const std::string name = zq_sprite_name(i);

        if(i < MAXWPNS && name.empty())
            continue;

        zq_hash_add(h, &i, sizeof(i));
        zq_hash_add(h, name.c_str(), name.size() + 1);
    }
}

ZqStoreHashRegistration g_hash_more_sprites(ID_WEAPONS, hash_more_sprites);
}

int zq_sprite_limit()
{
    // (from sprite format 9 on the file says how many there are; before it, and in 2.55, 256)
    const ZqQuestPart *part = zq255_quest_is_newer() ? zq_find_part(ID_WEAPONS) : NULL;
    word v = 0, cv = 0;
    return part && zq_part_versions(*part, &v, &cv) && v >= 9 ? Q30_SPRITES : MAXWPNS;
}

int zq_sprite_count()
{
    if(!zq255_quest_is_newer() || !wpnsbuf)
        return MAXWPNS;

    // (a sprite past the names can't be: whoever fills one names it)
    int n = WPNCNT + (int)names().size();

    while(n > MAXWPNS && names()[n - WPNCNT - 1].empty() && blank(wpnsbuf[n - 1]))
        --n;

    return n;
}

std::string zq_default_sprite_name(int i)
{
    char b[16];
    snprintf(b, sizeof(b), "zz%03d", i);
    return b;
}

std::string zq_sprite_name(int i)
{
    if(i < 0 || i >= Q30_SPRITES)
        return std::string();

    if(i < WPNCNT)
        return weapon_string[i] ? weapon_string[i] : "";

    return i - WPNCNT < (int)names().size() ? names()[i - WPNCNT] : std::string();
}

void zq_set_sprite_name(int i, const std::string &name)
{
    if(i < 0 || i >= Q30_SPRITES)
        return;

    const std::string kept = std::string(name.c_str()).substr(0, 63);

    if(i < WPNCNT)
    {
        memset(weapon_string[i], 0, 64);
        memcpy(weapon_string[i], kept.c_str(), kept.size());
        return;
    }

    // (every sprite up to the last one has its place, named or not)
    if((int)names().size() <= i - WPNCNT)
        names().resize(i - WPNCNT + 1);

    names()[i - WPNCNT] = kept;
}

void zq_forget_more_sprites()
{
    names().clear();

    if(wpnsbuf)
        memset(wpnsbuf + MAXWPNS, 0, sizeof(wpndata) * (Q30_SPRITES - MAXWPNS));
}
