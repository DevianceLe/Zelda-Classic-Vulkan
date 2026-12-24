// The favorites of 2.55 and 3.0 quests (zq_favorites.h): reading and writing their section, FAVS.
//
// Its data (upstream's readfavorites and writefavorites):
//   favorites to a row (from version 3) and to a page (from version 4), their number, and each one's
//   kind (from version 4) and number, up to the last one set
//   before version 4: the favorite aliases, a list of their own, which upstream leaves out on load
//   the combo panes (4): the first combo, alias and pool each shows
//   the map tabs (9): map and screen
// An old list of 100 has 13 to a row; upstream moves each to the same place in rows of 20.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro code).

#include "precompiled.h" //always first

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zsys.h"
#include "qst.h"
#include "zq_favorites.h"
#include "zq_q255_store.h"
#include "zq_sections.h"
#include "zq_writers.h"
#include "zqw_init.h"

extern bool zq_batch_load;
extern zinitdata zinit;
extern int favorite_combos[MAXFAVORITECOMBOS];
void zq_pick_map_tab(int map, int screen);      // zquest.cpp

using namespace zqwe;

namespace
{

const int KEPT = 5, KEPT_MOST = 9;      // zq_kept_position's lists and the longest one's length
int g_kept[KEPT][KEPT_MOST];            // each as it was right after the load or the last save
bool g_test_view = false;               // -qst-favs-test: this run has a view of its own

int kept_count(int which)
{
    return which < 3 ? 3 : 9;
}

void note_kept()
{
    for(int k = 0; k < KEPT; ++k)
        for(int i = 0; i < kept_count(k); ++i)
            g_kept[k][i] = zq_kept_position(k, i) ? *zq_kept_position(k, i) : 0;
}

struct List
{
    int per_row, per_page, count;
    std::vector<int> id;                // ZQ_FAV_COUNT, as ZQuest shows them
    std::vector<byte> kind;
};

// The section's data up to the end of the favorites.
bool read_list(Src &s, int version, List &v)
{
    v.per_row = version >= 3 ? s.w() : (int)ZQ_FAV_PER_ROW;
    v.per_page = version >= 4 ? s.w() : (int)ZQ_FAV_PER_PAGE;
    v.count = s.w();
    v.id.assign(ZQ_FAV_COUNT, -1);
    v.kind.assign(ZQ_FAV_COUNT, 0);

    if(version < 3 && v.count == 100)
        v.per_row = 13;

    for(int i = 0; i < v.count && !s.bad; ++i)
    {
        const int kind = version >= 4 ? s.c() : 0;
        const int id = s.l();
        const int at = v.per_row == ZQ_FAV_PER_ROW ? i : v.per_row > 0 ? i % v.per_row + i / v.per_row * ZQ_FAV_PER_ROW : -1;

        if(at >= 0 && at < ZQ_FAV_COUNT && !s.bad)
        {
            v.id[at] = id;
            v.kind[at] = (byte)kind;
        }
    }

    return !s.bad;
}

int last_used(const std::vector<int> &id)
{
    for(int i = (int)id.size(); i > 0; --i)
        if(id[i - 1] != -1)
            return i;

    return 0;
}

const ZqQuestPart *favs_part()
{
    for(size_t i = 0; i < zq_quest_file.parts.size(); ++i)
        if(zq_quest_file.parts[i].id == ID_FAVORITES)
            return &zq_quest_file.parts[i];

    return NULL;
}

// After every load, and after every save in the quest's own version.
void loaded()
{
    if(zq255.favs_version > 0)          // a save: the file has what ZQuest has
    {
        note_kept();
        return;
    }

    const ZqQuestPart *part = favs_part();
    Src s;
    Head h;
    List v;

    if(part && zq_quest_file.zelda_version >= 0x255 && load_part(*part, s) && read_head(s, 0, h) &&
       h.version >= 2 && h.version <= 4 && read_list(s, h.version, v))
    {
        zq255.favs_version = h.version;
        zq255.fav_ids = v.id;
        zq255.fav_kinds = v.kind;

        if(h.version < 4)
            s.skip((size_t)s.w() * 4);

        for(int part2 = 0; part2 < 2; ++part2)
        {
            const int n = s.w(), first = part2 ? 3 : 0, each = part2 ? 2 : 3;

            for(int i = 0; i < n && !s.bad; ++i)
                for(int k = 0; k < each; ++k)
                {
                    const int value = s.l();
                    int *to = zq_kept_position(first + k, i);

                    if(to && !s.bad)
                        *to = value;
                }
        }

        zq_pick_map_tab(zinit.last_map, zinit.last_screen);
    }

    note_kept();
}

ZqLoadHookRegistration g_hook(loaded);

void hash(uint64_t *h)
{
    if(!zq_favs_newer())
        return;

    zq_hash_add(h, &zq255.fav_ids[0], zq255.fav_ids.size() * sizeof(int));
    zq_hash_add(h, &zq255.fav_kinds[0], zq255.fav_kinds.size());

    if(zq_favs_keep_view())
        for(int k = 0; k < KEPT; ++k)
            for(int i = 0; i < kept_count(k); ++i)
                zq_hash_add(h, zq_kept_position(k, i), sizeof(int));
}

ZqStoreHashRegistration g_hash(ID_FAVORITES, hash);

void put_list(Buf &o, int version, int count, const List &was)
{
    if(version < 3 && count == 100)     // (would be read as 13 to a row)
        ++count;

    if(version >= 3)
        o.w(ZQ_FAV_PER_ROW);

    if(version >= 4)
        o.w(was.per_page);

    o.w(count);

    for(int i = 0; i < count; ++i)
    {
        if(version >= 4)
            o.c(zq255.fav_kinds[i]);

        o.l(zq255.fav_ids[i]);
    }
}

int write_favs(PACKFILE *f, const ZqPartContext &ctx)
{
    if(ctx.zelda_version < 0x255 || ctx.version < 2 || ctx.version > 4)
        return ZQW_UNSUPPORTED;

    Src s;
    Head h;

    if(!load_part(*ctx.part, s) || !read_head(s, 0, h))
    {
        set_why(zq_part_name(*ctx.part) + ": the kept copy of the part couldn't be read");
        return BAD_PART;
    }

    Buf body;
    Patch p(s, body);
    List was;

    if(read_list(s, h.version, was) && zq_favs_newer())
    {
        const bool same = was.id == zq255.fav_ids && was.kind == zq255.fav_kinds;

        if(same && (!p.force || was.per_row != ZQ_FAV_PER_ROW))
            body.put(&s.d[h.body], s.pos - h.body);
        else
        {
            if(h.version < 4)
                for(int i = 0; i < ZQ_FAV_COUNT; ++i)
                    if(zq255.fav_ids[i] != -1 && zq255.fav_kinds[i] != ZQ_FAV_COMBO)
                        p.fail("favorite aliases, pools or autocombos");

            put_list(body, h.version, same ? was.count : last_used(zq255.fav_ids), was);
        }

        if(h.version < 4)
        {
            const int aliases = s.w();
            s.pos -= 2;
            p.copy(2 + (size_t)aliases * 4);
        }

        const bool view = zq_favs_keep_view();

        for(int part = 0; part < 2; ++part)
        {
            const int n = s.w(), first = part ? 3 : 0, each = part ? 2 : 3;
            s.pos -= 2;
            p.copy(2);

            for(int i = 0; i < n && !s.bad; ++i)
                for(int k = 0; k < each; ++k)
                {
                    const int *now = zq_kept_position(first + k, i);

                    if(now && view)
                        p.x32(*now, g_kept[first + k][i]);
                    else
                        p.copy(4);
                }
        }
    }

    if(s.bad)
    {
        set_why(zq_part_name(*ctx.part) + ": the part doesn't have the layout its version says");
        return BAD_PART;
    }

    if(p.cant)
        return cant_hold(zq_part_name(*ctx.part), p.what);

    p.copy(s.left());
    return emit(f, ctx.part->id, s, h, body);
}

ZqWriterRegistration g_reg(ID_FAVORITES, write_favs, "favorites v2 to v4, 2.55 and 3.0", 110);

} // namespace

bool zq_favs_newer()
{
    return zq255.favs_version > 0;
}

bool zq_favs_keep_view()
{
    return !zq_batch_load || g_test_view;
}

int zq_fav_id(int slot)
{
    return zq_favs_newer() && slot >= 0 && slot < ZQ_FAV_COUNT ? zq255.fav_ids[slot] : -1;
}

int zq_fav_kind(int slot)
{
    const int kind = zq_favs_newer() && slot >= 0 && slot < ZQ_FAV_COUNT ? zq255.fav_kinds[slot] : 0;
    return kind == ZQ_FAV_ALIAS || kind == ZQ_FAV_POOL || kind == ZQ_FAV_AUTO ? kind : (int)ZQ_FAV_COMBO;
}

bool zq_fav_holds(int kind)
{
    return zq255.favs_version >= 4 || kind == ZQ_FAV_COMBO;
}

bool zq_fav_put(int slot, int id, int kind)
{
    if(!zq_favs_newer() || slot < 0 || slot >= ZQ_FAV_COUNT || (id >= 0 && !zq_fav_holds(kind)))
        return false;

    zq255.fav_ids[slot] = id < 0 ? -1 : id;
    zq255.fav_kinds[slot] = (byte)(id < 0 ? 0 : kind);
    return true;
}

void zq_favs_clear()
{
    if(!zq_favs_newer())
        return;

    zq255.fav_ids.assign(ZQ_FAV_COUNT, -1);
    zq255.fav_kinds.assign(ZQ_FAV_COUNT, 0);
}

void zq_favs_combos_moved(int from, int to, int count)
{
    if(!zq_favs_newer())
        return;

    for(int i = 0; i < ZQ_FAV_COUNT; ++i)
        if(zq_fav_kind(i) == ZQ_FAV_COMBO && zq255.fav_ids[i] >= from && zq255.fav_ids[i] < from + count)
            zq255.fav_ids[i] += to - from;
}

// ---- -qst-favs-test in.qst out.qst report.txt -----------------------------------------------------------

namespace
{

void report_favs(FILE *f, const char *title)
{
    fprintf(f, "%s: section version %d\n", title, zq255.favs_version);

    for(int i = 0; i < ZQ_FAV_COUNT; ++i)
        if(zq_fav_id(i) != -1)
            fprintf(f, "  %d: %s %d\n", i, zq_fav_kind(i) == ZQ_FAV_ALIAS ? "alias" : zq_fav_kind(i) == ZQ_FAV_POOL ? "pool" :
                    zq_fav_kind(i) == ZQ_FAV_AUTO ? "autocombo" : "combo", zq_fav_id(i));

    if(!zq_favs_newer())
        for(int i = 0; i < MAXFAVORITECOMBOS; ++i)
            if(favorite_combos[i] != -1)
                fprintf(f, "  2.53's %d: combo %d\n", i, favorite_combos[i]);

    static const char *const names[KEPT] = { "first combos", "first aliases", "first pools", "tabs' maps", "tabs' screens" };

    for(int k = 0; k < KEPT; ++k)
    {
        fprintf(f, "  %s:", names[k]);

        for(int i = 0; i < kept_count(k); ++i)
            fprintf(f, " %d", *zq_kept_position(k, i));

        fprintf(f, "\n");
    }
}

} // namespace

int load_quest(const char *filename, bool compressed, bool encrypted);      // zq_class.cpp
extern bool skip_quest_password;
void zq_cpool_combos_moved(int copy, int tile, int count);                  // zq_cpool.cpp

int zq_favs_test(const char *in, const char *out, const char *report)
{
    skip_quest_password = true;
    zq_batch_load = true;
    FILE *f = fopen(report, "w");

    if(!f)
        return 9;

    int ret = load_quest(in, true, true);
    std::string why;

    if(ret == qe_OK)
    {
        report_favs(f, "loaded");
        g_test_view = true;

        if(zq_favs_newer())
        {
            zq_fav_put(0, 1000, ZQ_FAV_COMBO);
            zq_fav_put(1, 1010, ZQ_FAV_COMBO);
            zq_fav_put(2, -1, ZQ_FAV_COMBO);
            const bool alias = zq_fav_put(25, 3, ZQ_FAV_ALIAS), pool = zq_fav_put(150, 2, ZQ_FAV_POOL);
            const bool autoc = zq_fav_put(ZQ_FAV_COUNT - 1, 1, ZQ_FAV_AUTO);
            fprintf(f, "held: alias %d, pool %d, autocombo %d; past the end %d\n", (int)alias, (int)pool, (int)autoc,
                    (int)zq_fav_put(ZQ_FAV_COUNT, 1, ZQ_FAV_COMBO));
            zq_favs_combos_moved(1005, 2005, 10);      // the second goes to 2010
        }
        else
            favorite_combos[0] = favorite_combos[0] == 5 ? 6 : 5;

        *zq_kept_position(0, 0) += 256;
        *zq_kept_position(1, 1) += 8;
        *zq_kept_position(2, 2) += 4;
        *zq_kept_position(3, 3) = 0;
        *zq_kept_position(4, 3) = 0x25;
        report_favs(f, "changed");
        ret = zq_save_own_format(out, true, why);
        fprintf(f, "save: %d %s\n", ret, why.c_str());
    }

    if(ret == qe_OK)
    {
        ret = load_quest(out, true, true);
        fprintf(f, "opened again: %d\n", ret);
        report_favs(f, "read back");
    }

    fclose(f);
    g_test_view = false;
    return ret;
}
