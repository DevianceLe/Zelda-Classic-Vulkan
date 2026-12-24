// 3.0's pages of combo aliases, combo pools and autocombos (zq/dialog/object_pages.cpp), included at the end of
// zq_cpool_editor.cpp: all of them as pictures, 260 to a page, to pick, copy, paste, clear and edit. As there, a change
// counts at once and one undo takes back the last. Done also picks the one marked for the map editor's drawing mode.

namespace
{

enum { PG_ALIASES, PG_POOLS, PG_AUTOS };
enum { PG_ROW = 20, PG_ROWS = 13, PG_PAGE = PG_ROW * PG_ROWS, PG_BLOCK = 4 * PG_ROWS };
enum { DO_COPY, DO_PASTE, DO_PASTE_KEEP, DO_PASTE_FILL, DO_CLEAR, DO_UNDO };

// A combo alias with its combos.
struct AliasData
{
    byte width, height, layermask, cset;
    word combo;
    std::vector<word> combos;
    std::vector<byte> csets;

    AliasData() : width(0), height(0), layermask(0), cset(0), combo(0), combos(1, 0), csets(1, 0) {}

    bool operator==(const AliasData &o) const
    {
        return width == o.width && height == o.height && layermask == o.layermask && cset == o.cset && combo == o.combo && combos == o.combos &&
               csets == o.csets;
    }
};

struct PageThing
{
    AliasData alias;
    combo_pool pool;
    combo_auto aut;
};

struct Pages
{
    int kind, sel, other;               // other: the far end of what is marked (-1: only sel)
    int copy_from, copy_to;             // (-1: nothing copied)
    bool rect, columns, cycle;
    int rate;                           // frames between two combos of a pool
    bool edit, done;                    // what the window was left for
    bool keys_busy, want_menu, want_clear, want_help, want_goto;
    int goto_page;
    std::vector<int> todo;
    std::map<int, PageThing> undo;

    Pages() : kind(PG_ALIASES), sel(0), other(-1), copy_from(-1), copy_to(-1), rect(true), columns(true), cycle(false), rate(16), edit(false), done(false),
              keys_busy(false), want_menu(false), want_clear(false), want_help(false), want_goto(false), goto_page(0) {}
};

Pages g_pg;
int g_pg_last[3] = { -1, -1, -1 };

int pg_count()
{
    return g_pg.kind == PG_ALIASES ? MAXCOMBOALIASES : g_pg.kind == PG_POOLS ? MAXCOMBOPOOLS : MAXAUTOCOMBOS;
}

const char *pg_name()
{
    static const char *const names[3] = { "Combo Alias", "Combo Pool", "Autocombo" };
    return names[g_pg.kind];
}

// ---- where a number is on the pages: rows of 20, or blocks four wide as in ZQuest's combo list ----

int pg_col(int i)
{
    return g_pg.columns ? i % 4 + i % PG_PAGE / PG_BLOCK * 4 : i % PG_ROW;
}

int pg_row(int i)
{
    return g_pg.columns ? i % PG_BLOCK / 4 + i / PG_PAGE * PG_ROWS : i / PG_ROW;
}

int pg_at(int col, int row)
{
    return g_pg.columns ? col % 4 + col / 4 * PG_BLOCK + row / PG_ROWS * PG_PAGE + row % PG_ROWS * 4 : col + row * PG_ROW;
}

// Everything between two numbers, in order.
std::vector<int> pg_area(int a, int b)
{
    std::vector<int> r;

    if(b < 0)
        b = a;

    if(!g_pg.rect)
    {
        for(int i = (std::min)(a, b); i <= (std::max)(a, b); ++i)
            r.push_back(i);

        return r;
    }

    for(int y = (std::min)(pg_row(a), pg_row(b)); y <= (std::max)(pg_row(a), pg_row(b)); ++y)
        for(int x = (std::min)(pg_col(a), pg_col(b)); x <= (std::max)(pg_col(a), pg_col(b)); ++x)
            if(pg_at(x, y) < pg_count())
                r.push_back(pg_at(x, y));

    return r;
}

// ---- the things themselves (game thread) --------------------------------------------------

size_t alias_size(int w, int h, int mask)
{
    int layers = 1;

    for(int k = 0; k < 8; ++k)
        layers += (mask >> k) & 1;

    return (size_t)(w + 1) * (h + 1) * layers;
}

PageThing pg_get(int i)
{
    PageThing t;

    if(g_pg.kind == PG_POOLS)
        t.pool = combo_pools[i];
    else if(g_pg.kind == PG_AUTOS)
        t.aut = combo_autos[i];
    else
    {
        const combo_alias &a = combo_aliases[i];
        AliasData &d = t.alias;
        d.width = a.width;
        d.height = a.height;
        d.layermask = a.layermask;
        d.combo = a.combo;
        d.cset = a.cset;
        const size_t n = alias_size(a.width, a.height, a.layermask);

        if(a.combos && a.csets)
        {
            d.combos.assign(a.combos, a.combos + n);
            d.csets.assign(a.csets, a.csets + n);
        }
    }

    return t;
}

void pg_put(int i, const PageThing &t)
{
    if(g_pg.kind == PG_POOLS)
        combo_pools[i] = t.pool;
    else if(g_pg.kind == PG_AUTOS)
        combo_autos[i] = t.aut;
    else
    {
        combo_alias &a = combo_aliases[i];
        const AliasData &d = t.alias;
        delete[] a.combos;
        delete[] a.csets;
        a.combos = new word[d.combos.size()];
        a.csets = new byte[d.csets.size()];
        std::copy(d.combos.begin(), d.combos.end(), a.combos);
        std::copy(d.csets.begin(), d.csets.end(), a.csets);
        a.width = d.width;
        a.height = d.height;
        a.layermask = d.layermask;
        a.combo = d.combo;
        a.cset = d.cset;
    }
}

bool pg_same(const PageThing &a, const PageThing &b)
{
    return g_pg.kind == PG_POOLS ? pool_same(a.pool, b.pool) : g_pg.kind == PG_AUTOS ? auto_same(a.aut, b.aut) : a.alias == b.alias;
}

// The picture of number i: its key in the atlas (-1: it is empty).
int pg_picture(int i, int tick)
{
    if(g_pg.kind == PG_ALIASES)
    {
        const combo_alias &a = combo_aliases[i];
        bool any = a.combo || a.width || a.height;

        if(!any && a.combos)
            for(size_t k = 0, n = alias_size(0, 0, a.layermask); k < n; ++k)
                any = any || a.combos[k];

        return any ? (MAXCOMBOS + i) * 16 : -1;
    }

    int32_t cid = 0;
    int8_t cs = (int8_t)CSet;

    if(g_pg.kind == PG_POOLS)
    {
        if(!combo_pools[i].valid() || !combo_pools[i].get_w_wrap(cid, cs, tick))
            return -1;
    }
    else if(!combo_autos[i].valid())
        return -1;
    else
        cid = combo_autos[i].getDisplay();

    return cid >= 0 && cid < MAXCOMBOS ? cid * 16 + (cs & 15) : -1;
}

void pg_do(int what)
{
    Pages &e = g_pg;

    if(what == DO_COPY)
    {
        e.copy_from = e.sel;
        e.copy_to = e.other < 0 ? e.sel : e.other;
        return;
    }

    std::map<int, PageThing> now;

    if(what == DO_UNDO)
    {
        if(e.undo.empty())
            return;

        now.swap(e.undo);                       // (once more brings the change back)
    }
    else if(what == DO_CLEAR)
    {
        const std::vector<int> to = pg_area(e.sel, e.other);
        PageThing none;
        none.aut.clear(true);

        for(size_t k = 0; k < to.size(); ++k)
            now[to[k]] = none;
    }
    else if(e.copy_from < 0)
        return;
    else if(what == DO_PASTE_FILL)
    {
        const std::vector<int> to = pg_area(e.sel, e.other);
        const PageThing first = pg_get(e.copy_from);

        for(size_t k = 0; k < to.size(); ++k)
            now[to[k]] = first;
    }
    else
    {
        const std::vector<int> from = pg_area(e.copy_from, e.copy_to);
        const int c0 = (std::min)(pg_col(e.copy_from), pg_col(e.copy_to)), r0 = (std::min)(pg_row(e.copy_from), pg_row(e.copy_to));

        for(size_t k = 0; k < from.size(); ++k)
        {
            int to = e.sel + (int)k;

            if(e.rect)
            {
                const int col = pg_col(e.sel) + pg_col(from[k]) - c0;
                to = col < PG_ROW ? pg_at(col, pg_row(e.sel) + pg_row(from[k]) - r0) : -1;
            }

            if(to >= 0 && to < pg_count())
                now[to] = pg_get(from[k]);
        }
    }

    e.undo.clear();

    for(std::map<int, PageThing>::const_iterator i = now.begin(); i != now.end(); ++i)
    {
        e.undo[i->first] = pg_get(i->first);
        pg_put(i->first, i->second);
    }

    if(what != DO_PASTE_KEEP && what != DO_UNDO && what != DO_CLEAR)
        e.copy_from = e.copy_to = -1;

    saved = false;

    if(e.kind == PG_ALIASES)                    // (their pictures go by number)
    {
        g_atlas.cell.clear();
        g_atlas.asked.clear();
        g_atlas.used = 0;
    }
}

// ---- the window ----------------------------------------------------------------------------

void pg_draw(ImDrawList *dl, const ImVec2 &p, float s, int i, int tick)
{
    const int key = i < 0 ? -1 : pg_picture(i, tick);
    const ImVec2 q(p.x + s, p.y + s);
    dl->AddRectFilled(p, q, IM_COL32(0, 0, 0, 255));

    if(key < 0)
    {
        const ImU32 c = IM_COL32(110, 110, 110, 255);
        dl->AddRect(ImVec2(p.x + 1, p.y + 1), q, c);
        dl->AddLine(ImVec2(p.x + 1, p.y + 1), q, c);
        dl->AddLine(ImVec2(p.x + 1, q.y), ImVec2(q.x, p.y + 1), c);
        return;
    }

    Atlas &a = g_atlas;
    std::map<int, int>::iterator it = a.cell.find(key);

    if(it == a.cell.end())
    {
        a.cell[key] = -1;
        a.asked.push_back(key);
    }
    else if(it->second >= 0 && a.tex)
    {
        const int c = it->second;
        const ImVec2 uv((c % Atlas::COLS) * (float)Atlas::PX / Atlas::W, (c / Atlas::COLS) * (float)Atlas::PX / Atlas::H);
        dl->AddImage(a.tex->GetTexRef(), p, q, uv, ImVec2(uv.x + (float)Atlas::PX / Atlas::W, uv.y + (float)Atlas::PX / Atlas::H));
    }
}

void pg_go(int to, bool more)
{
    Pages &e = g_pg;
    const int was = e.sel;
    e.sel = clampi(to, 0, pg_count() - 1);

    if(!more)
        e.other = -1;
    else if(e.other < 0)
        e.other = was;
}

void pg_keys()
{
    Pages &e = g_pg;
    const bool was = e.keys_busy;
    e.keys_busy = ImGui::IsAnyItemActive() || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup);

    if(e.keys_busy || was || !ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
        return;

    const ImGuiIO &io = ImGui::GetIO();
    const bool ctrl = io.KeyCtrl, shift = io.KeyShift;
    const int s = e.sel, last = pg_count() - 1, page = s / PG_PAGE * PG_PAGE, col = pg_col(s), row = pg_row(s), top = row / PG_ROWS * PG_ROWS;
    const int down = e.columns ? 4 : PG_ROW;
    struct Key { ImGuiKey key; int plain, with_ctrl; };
    const Key keys[] =
    {
        { ImGuiKey_LeftArrow, s - 1, pg_at(0, row) },
        { ImGuiKey_RightArrow, s + 1, pg_at(PG_ROW - 1, row) },
        { ImGuiKey_UpArrow, s - down, pg_at(col, top) },
        { ImGuiKey_DownArrow, s + down, pg_at(col, top + PG_ROWS - 1) },
        { ImGuiKey_PageUp, s - PG_PAGE, pg_at(col, 0) },
        { ImGuiKey_PageDown, s + PG_PAGE, pg_at(col, pg_row(last)) },
        { ImGuiKey_Home, page, 0 },
        { ImGuiKey_End, (std::min)(page + PG_PAGE - 1, last), last }
    };

    for(size_t k = 0; k < sizeof(keys) / sizeof(keys[0]); ++k)
        if(ImGui::IsKeyPressed(keys[k].key))
            pg_go(ctrl ? keys[k].with_ctrl : keys[k].plain, shift);

    if(ImGui::IsKeyPressed(ImGuiKey_Equal) || ImGui::IsKeyPressed(ImGuiKey_KeypadAdd))
        CSet = (CSet + 1) % (zq_last_cset() + 1);

    if(ImGui::IsKeyPressed(ImGuiKey_Minus) || ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract))
        CSet = (CSet + zq_last_cset()) % (zq_last_cset() + 1);

    if(ImGui::IsKeyPressed(ImGuiKey_C, false))
        e.todo.push_back(DO_COPY);

    if(ImGui::IsKeyPressed(ImGuiKey_V, false))
        e.todo.push_back(shift ? DO_PASTE_FILL : ctrl ? DO_PASTE_KEEP : DO_PASTE);

    if(ImGui::IsKeyPressed(ImGuiKey_U, false) || (ctrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)))
        e.todo.push_back(DO_UNDO);

    if(ImGui::IsKeyPressed(ImGuiKey_Delete, false))
        e.want_clear = true;

    if(ImGui::IsKeyPressed(ImGuiKey_P, false))
        e.want_goto = true;

    if(ImGui::IsKeyPressed(ImGuiKey_F1, false) || ((ctrl || shift) && ImGui::IsKeyPressed(ImGuiKey_Slash, false)))
        e.want_help = true;

    if(ImGui::IsKeyPressed(ImGuiKey_Space, false))
    {
        e.rect = !e.rect;
        e.copy_from = e.copy_to = -1;
    }

    if(ImGui::IsKeyPressed(ImGuiKey_E, false))
        e.edit = true;

    if(ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))
        e.done = true;

    if(ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        g_s.close = true;
}

std::string pg_span(int a, int b)
{
    if(b < 0 || a == b)
        return std::to_string(a);

    // (the corners of a rectangle, whichever way it was marked)
    const std::vector<int> all = pg_area(a, b);
    return std::to_string(all.front()) + " - " + std::to_string(all.back());
}

void pg_popups()
{
    Pages &e = g_pg;
    const float sc = zcui::scale();
    static bool busy = false;

    if(e.want_menu)
        ImGui::OpenPopup("##pgmenu");

    if(e.want_clear)
        ImGui::OpenPopup("Clear###pgclear");

    if(e.want_goto)
    {
        e.goto_page = e.sel / PG_PAGE;
        ImGui::OpenPopup("Go to Page###pggoto");
    }

    if(e.want_help)
        ImGui::OpenPopup("Keys###pghelp");

    if(e.want_clear || e.want_goto || e.want_help)
        busy = true;

    e.want_menu = e.want_clear = e.want_goto = e.want_help = false;

    if(ImGui::BeginPopup("##pgmenu"))
    {
        if(ImGui::MenuItem("Copy", "C"))
            e.todo.push_back(DO_COPY);

        if(ImGui::MenuItem("Paste", "V", false, e.copy_from >= 0))
            e.todo.push_back(DO_PASTE);

        if(ImGui::MenuItem("Edit", "E"))
            e.edit = true;

        if(ImGui::MenuItem("Clear...", "Del"))
            e.want_clear = true;

        ImGui::EndPopup();
    }

    if(ImGui::BeginPopupModal("Clear###pgclear", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
    {
        const size_t n = pg_area(e.sel, e.other).size();
        ImGui::Text("Clear %s %s?", pg_name(), pg_span(e.sel, e.other).c_str());

        if(n > 1)
            ImGui::Text("%d will be cleared.", (int)n);

        if(ImGui::Button("Yes", ImVec2(90 * sc, 0)))
        {
            e.todo.push_back(DO_CLEAR);
            ImGui::CloseCurrentPopup();
        }

        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();

        if(ImGui::Button("No", ImVec2(90 * sc, 0)) || zq_modal_escape(busy))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
    }

    if(ImGui::BeginPopupModal("Go to Page###pggoto", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
    {
        const int last = (pg_count() - 1) / PG_PAGE;

        if(ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();

        ImGui::SetNextItemWidth(120 * sc);
        const bool enter = ImGui::InputInt("Page", &e.goto_page, 1, 5, ImGuiInputTextFlags_EnterReturnsTrue) && ImGui::IsKeyPressed(ImGuiKey_Enter, false);
        e.goto_page = clampi(e.goto_page, 0, last);

        if(ImGui::Button("OK", ImVec2(90 * sc, 0)) || enter)
        {
            pg_go(e.sel % PG_PAGE + e.goto_page * PG_PAGE, false);
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();

        if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)) || zq_modal_escape(busy))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
    }

    if(ImGui::BeginPopupModal("Keys###pghelp", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
    {
        static const char *const help[][2] =
        {
            { "Enter", "Close, and draw with the marked one" }, { "Esc", "Close" }, { "+ and -", "Change the CSet" },
            { "Arrows", "Move (with Ctrl: to the edge)" }, { "PgUp, PgDn", "Move a page (with Ctrl: to the first or last)" },
            { "Home, End", "Start or end of the page (with Ctrl: of all)" }, { "Shift", "Held while moving or clicking: mark several" },
            { "P", "Go to a page" }, { "E, double click", "Edit" }, { "C", "Copy" }, { "V", "Paste (Ctrl: keep the copy; Shift: fill what is marked)" },
            { "Del", "Clear what is marked" }, { "U", "Undo the last change, or bring it back" }, { "Space", "Rect Select on or off" }
        };

        if(ImGui::BeginTable("keys", 2, ImGuiTableFlags_SizingFixedFit))
        {
            for(size_t k = 0; k < sizeof(help) / sizeof(help[0]); ++k)
            {
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(help[k][0]);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(help[k][1]);
            }

            ImGui::EndTable();
        }

        if(ImGui::Button("Close", ImVec2(90 * sc, 0)) || zq_modal_escape(busy))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
    }
}

void pages_layer(void *)
{
    Pages &e = g_pg;
    const std::string title = std::string("Select ") + pg_name() + "###zqpages";

    if(!begin_window(title.c_str(), 680, 560))
        return;

    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    const float sc = zcui::scale(), row_h = ImGui::GetFrameHeightWithSpacing();
    const ImVec2 room = ImGui::GetContentRegionAvail();
    const float s = (float)(int)ImMax(12.0f, ImMin(room.x / PG_ROW, (room.y - row_h * 2 - 8 * sc) / PG_ROWS));
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const int page = e.sel / PG_PAGE * PG_PAGE, count = pg_count();
    const int frame = (int)(ImGui::GetTime() * 60), tick = e.cycle ? frame / (std::max)(1, e.rate) : 0;
    ImDrawList *const dl = ImGui::GetWindowDrawList();
    ImGui::InvisibleButton("grid", ImVec2(s * PG_ROW, s * PG_ROWS), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    int over = -1;

    if(ImGui::IsItemHovered() || ImGui::IsItemActive())
    {
        const ImVec2 m = ImGui::GetIO().MousePos;
        const int col = (int)floorf((m.x - at.x) / s), row = (int)floorf((m.y - at.y) / s);

        if(col >= 0 && col < PG_ROW && row >= 0 && row < PG_ROWS && pg_at(col, row) + page < count)
            over = pg_at(col, row) + page;
    }

    if(ImGui::IsItemActive() && over >= 0 && over != e.sel)
        pg_go(over, ImGui::GetIO().KeyShift);
    else if(ImGui::IsItemActivated() && over >= 0 && !ImGui::GetIO().KeyShift && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        e.other = -1;

    if(ImGui::IsItemHovered())
    {
        if(ImGui::IsMouseReleased(ImGuiMouseButton_Right) && over >= 0)
            e.want_menu = true;

        if(ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && over >= 0)
            e.edit = true;

        if(ImGui::GetIO().MouseWheel != 0)
            pg_go(e.sel + (ImGui::GetIO().MouseWheel > 0 ? -PG_PAGE : PG_PAGE), false);
    }

    const int first = e.sel / PG_PAGE * PG_PAGE;        // (it can have moved)

    for(int i = first; i < first + PG_PAGE; ++i)
    {
        const ImVec2 p(at.x + pg_col(i) * s, at.y + pg_row(i) % PG_ROWS * s);

        if(i < count)
            pg_draw(dl, p, s, i, tick);
    }

    if(e.columns)
        for(int k = 1; k < 5; ++k)
            dl->AddLine(ImVec2(at.x + k * 4 * s, at.y), ImVec2(at.x + k * 4 * s, at.y + s * PG_ROWS), IM_COL32(255, 255, 255, 255), 2 * sc);

    if(frame & 8)
    {
        const std::vector<int> marked = pg_area(e.sel, e.other);

        for(size_t k = 0; k < marked.size(); ++k)
            if(marked[k] / PG_PAGE == first / PG_PAGE)
            {
                const ImVec2 p(at.x + pg_col(marked[k]) * s, at.y + pg_row(marked[k]) % PG_ROWS * s);
                dl->AddRect(ImVec2(p.x + 1, p.y + 1), ImVec2(p.x + s - 1, p.y + s - 1), IM_COL32(255, 230, 60, 255), 0, 0, 2 * sc);
            }
    }

    if(over >= 0 && over != e.sel && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
        ImGui::SetTooltip("%s %d", pg_name(), over);

    // below: what is copied, what is marked, the CSet, the boxes and the page
    const float big = row_h * 2 - ImGui::GetStyle().ItemSpacing.y;
    ImVec2 p = ImGui::GetCursorScreenPos();
    pg_draw(dl, p, big, e.copy_from, tick);
    pg_draw(dl, ImVec2(p.x + big + 4 * sc, p.y), big, e.sel, tick);
    ImGui::Dummy(ImVec2(big * 2 + 4 * sc, big));
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::Text("Marked: %s", pg_span(e.sel, e.other).c_str());
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", e.copy_from < 0 ? "Nothing copied" : ("Copied: " + pg_span(e.copy_from, e.copy_to)).c_str());
    ImGui::EndGroup();
    ImGui::SameLine(big * 2 + 170 * sc);
    ImGui::BeginGroup();
    const bool was_rect = e.rect, was_columns = e.columns;
    ImGui::Checkbox("Rect Select", &e.rect);
    ImGui::SameLine();
    ImGui::Checkbox("4-Columns", &e.columns);

    if(was_rect != e.rect || was_columns != e.columns)
        e.copy_from = e.copy_to = -1;

    ImGui::AlignTextToFramePadding();
    ImGui::Text("CSet: %d", CSet);

    if(e.kind == PG_POOLS)
    {
        ImGui::SameLine();
        ImGui::Checkbox("Cycle Pools", &e.cycle);

        if(e.cycle)
        {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(80 * sc);
            ImGui::InputInt("##rate", &e.rate, 1, 10);
            e.rate = clampi(e.rate, 1, 9999);

            if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
                ImGui::SetTooltip("How many frames each combo of a pool is shown");
        }
    }

    ImGui::EndGroup();
    ImGui::SameLine(ImMax(ImGui::GetCursorPosX(), room.x - 190 * sc));
    ImGui::BeginGroup();

    if(ImGui::ArrowButton("##up", ImGuiDir_Up))
        pg_go(e.sel - PG_PAGE, false);

    ImGui::SameLine();
    ImGui::Text("Page %d", e.sel / PG_PAGE);
    ImGui::SameLine();

    if(ImGui::ArrowButton("##down", ImGuiDir_Down))
        pg_go(e.sel + PG_PAGE, false);

    ImGui::SameLine();

    if(ImGui::Button("?"))
        e.want_help = true;

    if(ImGui::Button("Edit", ImVec2(90 * sc, 0)))
        e.edit = true;

    ImGui::SameLine();

    if(ImGui::Button("Done", ImVec2(90 * sc, 0)))
        e.done = true;

    ImGui::EndGroup();
    ImGui::PopItemFlag();
    pg_popups();
    pg_keys();
    ImGui::End();
}

const char *pg_setting(const char *what)
{
    static char name[40];
    static const char *const kinds[3] = { "aliases", "cpool", "autocmb" };
    snprintf(name, sizeof(name), "%s_%s_pages", what, kinds[g_pg.kind]);
    return name;
}

void pg_open_editor()
{
    const int i = g_pg.sel;
    std::vector<PageThing> was((size_t)pg_count());

    for(int k = 0; k < pg_count(); ++k)
        was[k] = pg_get(k);

    if(g_pg.kind == PG_POOLS)
        zq_edit_cpools(i, &g_pg.sel);
    else if(g_pg.kind == PG_AUTOS)
        zq_edit_autocombos(i, &g_pg.sel);
    else
    {
        comboa_cnt = i;
        onEditComboAlias();
        g_pg.sel = clampi(comboa_cnt, 0, pg_count() - 1);
    }

    g_pg.other = -1;
    std::map<int, PageThing> undo;

    for(int k = 0; k < pg_count(); ++k)
        if(!pg_same(was[k], pg_get(k)))
            undo[k] = was[k];

    if(!undo.empty())
        g_pg.undo.swap(undo);
}

} // namespace

// The pages of the combo aliases (kind 0), combo pools (1) or autocombos (2). at: the one to start at (-1: where they were
// left). The number to draw with, or -1 (closed with Escape or the window's close box).
int zq_object_pages(int kind, int at)
{
    if(!zcui::available())
        return -1;

    {
        zcui::Lock lock;

        if(g_s.open)
            return -1;

        g_pg = Pages();
        g_pg.kind = kind;
        g_pg.sel = clampi(at >= 0 ? at : g_pg_last[kind], 0, pg_count() - 1);
        g_pg.rect = get_config_int("zquest", pg_setting("rect_sel"), 1) != 0;
        g_pg.columns = get_config_int("zquest", pg_setting("column_mode"), 1) != 0;
        g_pg.cycle = kind == PG_POOLS && get_config_int("zquest", "pool_pages_cycle", 0) != 0;
        g_pg.rate = clampi(get_config_int("zquest", "cpool_cycle_rate", 16), 1, 9999);
    }

    const int cset = CSet;
    bool done = false;

    for(bool again = true; again; )
    {
        {
            zcui::Lock lock;
            g_s.open = true;
            g_s.close = g_s.want_ok = g_s.busy = g_s.pick_want = false;
            g_s.focus = true;
            g_pg.edit = g_pg.done = false;
            g_pg.keys_busy = true;              // (the key that led here isn't one for the pages)
        }

        atlas_reset();
        const int id = zcui::add_layer(pages_layer, NULL, 600);
        zcui::begin_session();
        bool edit = false;

        while(zcui::available())
        {
            zcui::wait_frame(100);
            atlas_service();
            zcui::Lock lock;

            for(size_t k = 0; k < g_pg.todo.size(); ++k)
                pg_do(g_pg.todo[k]);

            g_pg.todo.clear();
            edit = g_pg.edit;
            done = g_pg.done;

            if(edit || done || g_s.close)
                break;
        }

        zcui::end_session();
        zcui::remove_layer(id);
        {
            zcui::Lock lock;
            g_s.open = false;
        }
        again = edit && !done;

        if(again)
            pg_open_editor();
    }

    CSet = cset;                                // (as 3.0: only for looking)
    set_config_int("zquest", pg_setting("rect_sel"), g_pg.rect);
    set_config_int("zquest", pg_setting("column_mode"), g_pg.columns);

    if(kind == PG_POOLS)
    {
        set_config_int("zquest", "pool_pages_cycle", g_pg.cycle);
        set_config_int("zquest", "cpool_cycle_rate", g_pg.rate);
    }

    zcui::Lock lock;
    g_pg_last[kind] = g_pg.sel;
    g_pg.undo.clear();
    return done ? g_pg.sel : -1;
}
