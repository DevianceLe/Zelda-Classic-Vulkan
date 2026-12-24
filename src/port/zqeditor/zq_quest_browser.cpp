// The quests opened lately and 3.0's quest browser: see zq_quest_browser.h.
//
// The browser lists the quests opened lately, those in the quests folder and beside the program, and the files and
// folders added to it. A quest's title, author, version and icon are read from its file while its row can be seen,
// and kept in quest_browser.cache until the file changes.
//
// Written for the port (no jwin or Allegro code); what it lists, how it sorts and filters and its settings follow
// upstream ZQuest Classic 3.0 (quest_browser.cpp, quest_browser_data.cpp, GPL).

#include "precompiled.h" //always first

#include <allegro.h>

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#ifndef _WIN32
#include <unistd.h>
#endif

#include "zdefs.h"
#include "zsys.h"
#include "qst.h"
#include "zquest.h"
#include "zq_misc.h"
#include "zq_files.h"
#include "jwinfsel.h"
#include "port/game/ui_game.h"
#include "zcport/ui.h"
#include "zq_imgui_fit.h"
#include "zq_quest_browser.h"
#include "zq_quest_peek.h"
#include "zq_ui_profile.h"

#include <imgui.h>

void restore_mouse();
int checksave();
void go();
void comeback();

namespace
{

const char *const SECTION = "quest_browser";
const int MAX_ADDED = 5000, MAX_DEPTH = 6, RECENT = 10, NOT_RECENT = 0x7FFFFFFF;

#ifdef _WIN32
const char SLASH = '\\';
#else
const char SLASH = '/';
#endif

bool is_slash(char c)
{
#ifdef _WIN32
    return c == '\\' || c == '/';
#else
    return c == '/';
#endif
}

// ---- paths ------------------------------------------------------------------------------------------

std::string full_path(const std::string &path)
{
    if(path.empty())
        return path;

    std::string out;
#ifdef _WIN32
    char buf[2048];
    out = _fullpath(buf, path.c_str(), sizeof(buf)) ? buf : path;
#else
    char buf[PATH_MAX + 1];

    if(realpath(path.c_str(), buf))
        out = buf;
    else if(path[0] != '/' && getcwd(buf, sizeof(buf)))
        out = std::string(buf) + "/" + path;
    else
        out = path;
#endif

    while(out.size() > 1 && is_slash(out[out.size() - 1]) && out[out.size() - 2] != ':')
        out.erase(out.size() - 1);

    return out;
}

bool same_path(const std::string &a, const std::string &b)
{
#ifdef _WIN32
    return !stricmp(a.c_str(), b.c_str());
#else
    return a == b;
#endif
}

std::string with_slash(const std::string &folder)
{
    return folder.empty() || is_slash(folder[folder.size() - 1]) ? folder : folder + SLASH;
}

std::string file_part(const std::string &path)
{
    size_t at = path.size();

    while(at && !is_slash(path[at - 1]))
        --at;

    return path.substr(at);
}

bool is_quest_name(const std::string &name)
{
    return name.size() > 4 && !stricmp(name.c_str() + name.size() - 4, ".qst");
}

// a quest's backups: "<name>.qst.backups", on Windows "backups.<name>.qst"
bool is_backup_folder(const std::string &name)
{
    return !name.compare(0, 8, "backups.") || (name.size() >= 8 && !name.compare(name.size() - 8, 8, ".backups"));
}

bool in_backup_folder(const std::string &path)
{
    size_t from = 0;

    for(size_t i = 0; i < path.size(); ++i)
        if(is_slash(path[i]))
        {
            if(is_backup_folder(path.substr(from, i - from)))
                return true;

            from = i + 1;
        }

    return false;
}

bool file_stat(const std::string &path, bool &folder, int64_t &mtime, uint64_t &size)
{
    struct stat st;

    if(stat(path.c_str(), &st))
        return false;

    folder = (st.st_mode & S_IFMT) == S_IFDIR;
    mtime = (int64_t)st.st_mtime;
    size = (uint64_t)st.st_size;
    return true;
}

// inside the program's folder: from there on, as upstream shows a path
std::string short_path(const std::string &path)
{
    static const std::string base = with_slash(full_path("."));
    return path.size() > base.size() && same_path(path.substr(0, base.size()), base) ? path.substr(base.size()) : path;
}

// ---- the quests opened lately ---------------------------------------------------------------------------

std::vector<std::string> g_recent;
char g_recent_text[RECENT][64];

std::string recent_key(int i)
{
    char key[32];
    sprintf(key, "rec_qst_%d", i);
    return key;
}

int open_recent(int i)
{
    if(i >= (int)g_recent.size())
        return D_O_K;

    const std::string path = g_recent[i];
    restore_mouse();

    if(checksave())
        zq_open_quest(path.c_str());

    return D_O_K;
}

template<int I> int open_recent_n()
{
    return open_recent(I);
}

int (*const recent_procs[RECENT])() =
{
    open_recent_n<0>, open_recent_n<1>, open_recent_n<2>, open_recent_n<3>, open_recent_n<4>,
    open_recent_n<5>, open_recent_n<6>, open_recent_n<7>, open_recent_n<8>, open_recent_n<9>
};

void fill_recent_menu()
{
    zcui::Lock lock;        // (the menu is drawn on the other thread)

    for(int i = 0; i < RECENT; ++i)
    {
        const bool used = i < (int)g_recent.size();
        std::string text = used ? short_path(g_recent[i]) : "---";

        if(text.size() > 62)        // (its end: the quest's name is there)
            text = "..." + text.substr(text.size() - 59);

        strcpy(g_recent_text[i], text.c_str());
        zq_recent_menu[i].text = g_recent_text[i];
        zq_recent_menu[i].proc = used ? recent_procs[i] : NULL;
        zq_recent_menu[i].flags = used ? 0 : D_DISABLED;
    }
}

} // namespace

MENU zq_recent_menu[RECENT + 1] = {};

void zq_recent_load()
{
    g_recent.clear();

    for(int i = 0; i < RECENT; ++i)
    {
        const std::string path = get_config_string("recent", recent_key(i).c_str(), "");

        if(!path.empty() && path[0] != '-')
            g_recent.push_back(path);
    }

    fill_recent_menu();
}

void zq_recent_note(const char *path)
{
    const std::string full = full_path(path ? path : "");

    if(full.empty())
        return;

    for(size_t i = 0; i < g_recent.size();)
    {
        if(same_path(g_recent[i], full))
            g_recent.erase(g_recent.begin() + i);
        else
            ++i;
    }

    g_recent.insert(g_recent.begin(), full);

    if(g_recent.size() > (size_t)RECENT)
        g_recent.resize(RECENT);

    for(int i = 0; i < RECENT; ++i)
        set_config_string("recent", recent_key(i).c_str(), i < (int)g_recent.size() ? g_recent[i].c_str() : NULL);

    fill_recent_menu();
}

// ---- the list ---------------------------------------------------------------------------------------------

namespace
{

struct Entry
{
    std::string path;                   // native
    int64_t mtime;
    uint64_t size;
    int recent;                         // its place among the quests opened lately, or NOT_RECENT
    bool read, ok, icon_read;
    ZqQuestHead head;
    std::vector<unsigned> icon;         // 256 pixels, or empty

    Entry() : mtime(0), size(0), recent(NOT_RECENT), read(false), ok(false), icon_read(false) {}
};

enum Sort { SORT_RECENT, SORT_EDITED, SORT_VERSION };
enum Answer { PICK_NONE, PICK_OPEN, PICK_NEW, PICK_BROWSE, PICK_FOLDER, PICK_QUIT };

struct Window
{
    bool open, focus, started, reorder, to_row;
    Answer answer;
    std::vector<Entry> all;
    std::vector<int> rows;              // which of them are shown, in order
    std::string selected;               // its path
    int from, to;                       // the rows seen now
    char filter[65];
    int sort;
    bool reopen_last;

    Window() : open(false), focus(false), started(false), reorder(false), to_row(false), answer(PICK_NONE), from(0), to(0),
               sort(0), reopen_last(false) { filter[0] = 0; }
};

Window g_w;                             // under the UI lock
const char *const CACHE = "quest_browser.cache";

// ---- the cache: a line for each quest, its fields between tabs ---------------------------------------

std::string icon_text(const std::vector<unsigned> &icon)
{
    if(icon.empty())
        return "-";

    std::string out;
    char hex[8];

    for(size_t i = 0; i < icon.size(); ++i)
    {
        if(!icon[i])
            out += '.';
        else
        {
            sprintf(hex, "%06x", icon[i] & 0xFFFFFF);
            out += hex;
        }
    }

    return out;
}

bool icon_of(const std::string &text, std::vector<unsigned> &icon)
{
    icon.clear();

    if(text == "-")
        return true;

    for(size_t i = 0; i < text.size() && icon.size() < 256;)
    {
        if(text[i] == '.')
        {
            icon.push_back(0);
            ++i;
            continue;
        }

        if(i + 6 > text.size())
            break;

        icon.push_back(0xFF000000u | (unsigned)strtoul(text.substr(i, 6).c_str(), NULL, 16));
        i += 6;
    }

    if(icon.size() == 256)
        return true;

    icon.clear();
    return false;
}

void load_cache(std::map<std::string, Entry> &out)
{
    FILE *f = fopen(CACHE, "rb");

    if(!f)
        return;

    std::string all;
    char buf[4096];
    size_t n;

    while((n = fread(buf, 1, sizeof(buf), f)) > 0)
        all.append(buf, n);

    fclose(f);
    size_t at = all.find('\n');

    if(at == std::string::npos || all.compare(0, at, "zqqb 1"))
        return;

    while(++at < all.size())
    {
        size_t end = all.find('\n', at);

        if(end == std::string::npos)
            break;                      // (a line cut short)

        std::vector<std::string> field(1);

        for(size_t i = at; i < end; ++i)
        {
            if(all[i] == '\t')
                field.push_back("");
            else
                field[field.size() - 1] += all[i];
        }

        at = end;

        if(field.size() != 9)
            continue;

        Entry e;
        e.path = field[0];
        e.mtime = (int64_t)strtoll(field[1].c_str(), NULL, 10);
        e.size = (uint64_t)strtoull(field[2].c_str(), NULL, 10);
        e.ok = field[3] == "1";
        e.head.title = field[4];
        e.head.author = field[5];
        e.head.version = field[6];
        e.head.version_key = (uint64_t)strtoull(field[7].c_str(), NULL, 10);
        e.read = true;
        e.icon_read = !e.ok || (field[8] != "?" && icon_of(field[8], e.icon));
        out[e.path] = e;
    }
}

void save_cache(const std::vector<Entry> &all)
{
    // (what is known about quests that aren't listed now stays)
    std::map<std::string, Entry> known;
    load_cache(known);

    for(size_t i = 0; i < all.size(); ++i)
        if(all[i].read)
            known[all[i].path] = all[i];

    const std::string temp = std::string(CACHE) + ".new";
    FILE *f = fopen(temp.c_str(), "wb");

    if(!f)
        return;

    fputs("zqqb 1\n", f);
    int count = 0;

    for(std::map<std::string, Entry>::const_iterator i = known.begin(); i != known.end() && count < 2 * MAX_ADDED; ++i)
    {
        const Entry &e = i->second;

        if(e.path.find_first_of("\t\r\n") != std::string::npos)
            continue;

        fprintf(f, "%s\t%s\t%s\t%d\t%s\t%s\t%s\t%s\t%s\n", e.path.c_str(), std::to_string(e.mtime).c_str(),
                std::to_string(e.size).c_str(), e.ok ? 1 : 0, e.head.title.c_str(), e.head.author.c_str(),
                e.head.version.c_str(), std::to_string(e.head.version_key).c_str(),
                e.icon_read ? icon_text(e.icon).c_str() : "?");
        ++count;
    }

    const bool ok = !ferror(f);

    if(fclose(f) || !ok)
    {
        remove(temp.c_str());
        return;
    }

#ifdef _WIN32
    remove(CACHE);
#endif
    rename(temp.c_str(), CACHE);
}

// ---- finding the quests ----------------------------------------------------------------------------------

struct Found
{
    std::string path;
    int recent;
};

void add_folder(const std::string &folder, std::vector<Found> &out, int depth, int deepest)
{
    if(depth > deepest || (int)out.size() >= MAX_ADDED)
        return;

    std::vector<zcui_fs::Entry> in;

    if(!zcui_fs::list_dir(with_slash(folder), in))
        return;

    for(size_t i = 0; i < in.size() && (int)out.size() < MAX_ADDED; ++i)
    {
        const std::string &name = in[i].name;

        if(in[i].dir)
        {
            if(name[0] != '.' && !is_backup_folder(name))
                add_folder(with_slash(folder) + name, out, depth + 1, deepest);
        }
        else if(is_quest_name(name))
        {
            Found f = { with_slash(folder) + name, NOT_RECENT };
            out.push_back(f);
        }
    }
}

std::vector<std::string> added_paths()
{
    std::vector<std::string> out;
    const int count = vbound(get_config_int(SECTION, "imported_count", 0), 0, MAX_ADDED);

    for(int i = 0; i < count; ++i)
    {
        char key[32];
        sprintf(key, "imported_%d", i);
        const std::string path = get_config_string(SECTION, key, "");

        if(!path.empty())
            out.push_back(path);
    }

    return out;
}

void add_path(const std::string &given)
{
    const std::string path = full_path(given);
    const std::vector<std::string> now = added_paths();

    if(path.empty() || (int)now.size() >= MAX_ADDED)
        return;

    for(size_t i = 0; i < now.size(); ++i)
        if(same_path(full_path(now[i]), path))
            return;

    char key[32];
    sprintf(key, "imported_%d", (int)now.size());
    set_config_string(SECTION, key, path.c_str());
    set_config_int(SECTION, "imported_count", (int)now.size() + 1);
}

std::string quests_folder()
{
    return full_path(get_config_string("zeldadx", "quest_dir", "quests"));
}

void gather(std::vector<Entry> &out)
{
    std::vector<Found> found;

    for(size_t i = 0; i < g_recent.size(); ++i)
    {
        Found f = { g_recent[i], (int)i };
        found.push_back(f);
    }

    std::vector<Found> in;
    add_folder(quests_folder(), in, 0, MAX_DEPTH);
    found.insert(found.end(), in.begin(), in.end());
    in.clear();
    add_folder(full_path("."), in, 0, 0);           // the quests that come with the program
    found.insert(found.end(), in.begin(), in.end());
    const std::vector<std::string> added = added_paths();
    bool folder;
    int64_t mtime;
    uint64_t size;

    for(size_t i = 0; i < added.size(); ++i)
    {
        if(!file_stat(added[i], folder, mtime, size))
            continue;

        in.clear();

        if(folder)
            add_folder(added[i], in, 0, MAX_DEPTH);
        else
        {
            Found f = { added[i], NOT_RECENT };
            in.push_back(f);
        }

        found.insert(found.end(), in.begin(), in.end());
    }

    std::map<std::string, Entry> cache;
    load_cache(cache);
    std::map<std::string, size_t> listed;
    out.clear();

    for(size_t i = 0; i < found.size(); ++i)
    {
        const std::string path = full_path(found[i].path);

        if(in_backup_folder(path) || listed.count(path) || !file_stat(path, folder, mtime, size) || folder)
            continue;

        Entry e;
        std::map<std::string, Entry>::const_iterator c = cache.find(path);

        if(c != cache.end() && c->second.mtime == mtime && c->second.size == size)
            e = c->second;

        e.path = path;
        e.mtime = mtime;
        e.size = size;
        e.recent = found[i].recent;
        listed[path] = out.size();
        out.push_back(e);
    }
}

// ---- filter and order --------------------------------------------------------------------------------------

const int NO_MATCH = INT_MIN;

// The letters of what is looked for in order, not only side by side: the higher, the closer. (Upstream's scores: 30
// for a letter right after the last one, 15 for the first at the start, 20 after a separator, less the gap.)
struct Matcher
{
    const std::string &what, &in;
    std::vector<int> memo;

    Matcher(const std::string &w, const std::string &s) : what(w), in(s), memo(w.size() * (s.size() + 1), INT_MAX) {}

    int best(size_t w, size_t from)
    {
        if(w == what.size())
            return 0;

        const size_t slot = w * (in.size() + 1) + from;

        if(memo[slot] != INT_MAX)
            return memo[slot];

        const int c = tolower((byte)what[w]);
        int result = NO_MATCH;

        for(size_t s = from; s < in.size(); ++s)
        {
            if(tolower((byte)in[s]) != c)
                continue;

            int step = -(int)(s - from);

            if(s == from)
                step += w ? 30 : 15;
            else if(in[s - 1] == '/' || in[s - 1] == '\\' || in[s - 1] == '_' || in[s - 1] == '.')
                step += 20;

            const int rest = best(w + 1, s + 1);

            if(rest != NO_MATCH)
                result = (std::max)(result, step + rest);
        }

        return memo[slot] = result;
    }
};

int score_of(const std::string &what, const std::string &in)
{
    const int s = Matcher(what, in).best(0, 0);
    return s == NO_MATCH ? s : s - (int)in.size();
}

struct Order
{
    const std::vector<Entry> &all;
    const std::vector<int> &score;
    int sort;

    bool operator()(int x, int y) const
    {
        if(score[x] != score[y])
            return score[x] > score[y];

        const Entry &a = all[x], &b = all[y];

        if(sort == SORT_VERSION)
            return a.head.version_key > b.head.version_key;

        if(sort == SORT_RECENT && a.recent != b.recent)
            return a.recent < b.recent;

        return a.mtime > b.mtime;
    }
};

void order_rows(Window &w)
{
    const std::string what = w.filter;
    std::vector<int> score(w.all.size(), 0);
    w.rows.clear();

    for(size_t i = 0; i < w.all.size(); ++i)
    {
        const Entry &e = w.all[i];

        if(!what.empty())
            score[i] = (std::max)((std::max)(score_of(what, e.head.title), score_of(what, e.head.author)),
                                  score_of(what, zcui_fs::native_to_utf8(file_part(e.path).c_str())));

        if(score[i] != NO_MATCH)
            w.rows.push_back((int)i);
    }

    const Order order = { w.all, score, w.sort };
    std::stable_sort(w.rows.begin(), w.rows.end(), order);
}

int selected_row(const Window &w)
{
    for(size_t i = 0; i < w.rows.size(); ++i)
        if(w.all[w.rows[i]].path == w.selected)
            return (int)i;

    return -1;
}

// ---- the window ----------------------------------------------------------------------------------------------

std::string row_title(const Entry &e)
{
    if(!e.head.title.empty())
        return e.head.title;

    if(e.read && !e.ok)
        return "(unreadable quest)";

    if(!e.read)
        return "...";

    static const std::string folder = with_slash(quests_folder());

    if(e.path.size() > folder.size() && e.path.size() - folder.size() <= 40 &&
       same_path(e.path.substr(0, folder.size()), folder))
        return zcui_fs::native_to_utf8(e.path.substr(folder.size()).c_str());

    return zcui_fs::native_to_utf8(file_part(e.path).c_str());
}

void draw_icon(ImDrawList *dl, const Entry &e, ImVec2 at, float size)
{
    if(e.icon.empty())
    {
        dl->AddRect(at, ImVec2(at.x + size, at.y + size), ImGui::GetColorU32(ImGuiCol_Border));
        const ImVec2 t = ImGui::CalcTextSize("?");
        dl->AddText(ImVec2(at.x + (size - t.x) / 2, at.y + (size - t.y) / 2), ImGui::GetColorU32(ImGuiCol_TextDisabled), "?");
        return;
    }

    for(int y = 0; y < 16; ++y)
        for(int x = 0; x < 16;)
        {
            const unsigned c = e.icon[y * 16 + x];
            int to = x + 1;

            while(to < 16 && e.icon[y * 16 + to] == c)
                ++to;

            if(c)
                dl->AddRectFilled(ImVec2(floorf(at.x + x * size / 16), floorf(at.y + y * size / 16)),
                                  ImVec2(floorf(at.x + to * size / 16), floorf(at.y + (y + 1) * size / 16)), c);

            x = to;
        }
}

void draw_right(ImDrawList *dl, float right, float y, ImU32 color, const std::string &text)
{
    dl->AddText(ImVec2(right - ImGui::CalcTextSize(text.c_str()).x, y), color, text.c_str());
}

float brightness(const ImVec4 &c)
{
    return 0.3f * c.x + 0.59f * c.y + 0.11f * c.z;
}

// The text's colour on the selected row: another one when it would hardly show there (a build's own colours can
// have the two alike).
ImU32 on_selected(ImGuiCol which)
{
    const ImVec4 text = ImGui::GetStyleColorVec4(which), sel = ImGui::GetStyleColorVec4(ImGuiCol_Header);
    const ImVec4 back = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
    const float under = brightness(sel) * sel.w + brightness(back) * (1 - sel.w);
    const float seen = brightness(text) * text.w + under * (1 - text.w);

    if(fabsf(seen - under) >= 0.3f)
        return ImGui::GetColorU32(which);

    return which == ImGuiCol_Text ? (under < 0.55f ? IM_COL32(255, 255, 255, 255) : IM_COL32(0, 0, 0, 255))
                                  : (under < 0.55f ? IM_COL32(255, 255, 255, 190) : IM_COL32(0, 0, 0, 190));
}

int keep_arrows(ImGuiInputTextCallbackData *)
{
    return 0;       // (with it the arrow keys stay with the filter, and move the selection)
}

void list_of(Window &w, float height)
{
    const float sc = zcui::scale(), line = ImGui::GetTextLineHeight(), icon = 32 * sc;
    const float row_h = (std::max)(icon, 2 * line + 3 * sc) + 6 * sc;

    if(!ImGui::BeginChild("##quests", ImVec2(0, height), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoNav))
    {
        ImGui::EndChild();
        return;
    }

    if(w.rows.empty())
        ImGui::TextWrapped("%s", w.filter[0] ? "No quests match filter."
                                             : "No quests found - use \"Browse for File\" or \"Scan Folder\" to add some.");

    const int now = selected_row(w);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0));

    if(w.to_row && now >= 0)            // (its place, without drawing the rows before it)
    {
        const float top = now * row_h, view = ImGui::GetWindowHeight() - 2 * ImGui::GetStyle().WindowPadding.y;

        if(top < ImGui::GetScrollY())
            ImGui::SetScrollY(top);
        else if(top + row_h > ImGui::GetScrollY() + view)
            ImGui::SetScrollY(top + row_h - view);
    }

    w.to_row = false;
    ImGuiListClipper clip;
    clip.Begin((int)w.rows.size(), row_h);
    w.from = w.to = 0;
    ImDrawList *dl = ImGui::GetWindowDrawList();

    while(clip.Step())
    {
        if(clip.DisplayEnd > w.to)
        {
            w.from = w.to ? w.from : clip.DisplayStart;
            w.to = clip.DisplayEnd;
        }

        for(int r = clip.DisplayStart; r < clip.DisplayEnd; ++r)
        {
            const Entry &e = w.all[w.rows[r]];
            ImGui::PushID(r);
            const ImVec2 p = ImGui::GetCursorScreenPos();
            const float width = ImGui::GetContentRegionAvail().x;

            if(ImGui::Selectable("##row", r == now, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0, row_h)))
            {
                w.selected = e.path;

                if(ImGui::IsMouseDoubleClicked(0))
                    w.answer = PICK_OPEN;
            }

            const std::string version = e.head.version.substr(0, e.head.version.find('+'));
            const std::string date = zcui_fs::format_time(e.mtime);
            const float right = p.x + width - 4 * sc, y1 = p.y + (row_h - 2 * line - 3 * sc) / 2, y2 = y1 + line + 3 * sc;
            const float x = p.x + 4 * sc + icon + 12 * sc;
            const float side = (std::max)(ImGui::CalcTextSize(version.c_str()).x, ImGui::CalcTextSize(date.c_str()).x);
            const ImU32 text = r == now ? on_selected(ImGuiCol_Text) : ImGui::GetColorU32(ImGuiCol_Text);
            const ImU32 dim = r == now ? on_selected(ImGuiCol_TextDisabled) : ImGui::GetColorU32(ImGuiCol_TextDisabled);
            draw_icon(dl, e, ImVec2(p.x + 4 * sc, p.y + (row_h - icon) / 2), icon);
            dl->PushClipRect(ImVec2(x, p.y), ImVec2(right - side - 10 * sc, p.y + row_h), true);
            dl->AddText(ImVec2(x, y1), e.read && !e.ok ? dim : text, row_title(e).c_str());

            if(!e.head.author.empty())
                dl->AddText(ImVec2(x, y2), dim, ("By " + e.head.author).c_str());

            dl->PopClipRect();
            draw_right(dl, right, y1, text, date);
            draw_right(dl, right, y2, text, version);
            ImGui::PopID();
        }
    }

    ImGui::PopStyleVar();
    ImGui::EndChild();
}

void move_selection(Window &w, int page, bool typing)
{
    if(w.rows.empty())
        return;

    const int last = (int)w.rows.size() - 1;
    int to = selected_row(w);
    const int was = to;

    if(ImGui::IsKeyPressed(ImGuiKey_DownArrow))
        ++to;

    if(ImGui::IsKeyPressed(ImGuiKey_UpArrow))
        --to;

    if(ImGui::IsKeyPressed(ImGuiKey_PageDown))
        to += page;

    if(ImGui::IsKeyPressed(ImGuiKey_PageUp))
        to -= page;

    if(!typing && ImGui::IsKeyPressed(ImGuiKey_Home))
        to = 0;

    if(!typing && ImGui::IsKeyPressed(ImGuiKey_End))
        to = last;

    if(to == was)
        return;

    w.selected = w.all[w.rows[vbound(to, 0, last)]].path;
    w.to_row = true;
}

void browser_layer(void *)
{
    Window &w = g_w;

    if(!w.open)
        return;

    if(w.reorder)
    {
        order_rows(w);
        w.reorder = false;

        // the first one until another is picked: Enter opens it
        if(selected_row(w) < 0)
            w.selected = w.rows.empty() ? "" : w.all[w.rows[0]].path;
    }

    const float sc = zcui::scale();
    zq_fit_next_window(720 * sc, 560 * sc);

    if(w.focus)
        ImGui::SetNextWindowFocus();

    bool open = true, on_button = false;

    if(ImGui::Begin("Quests###zqquests", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        zq_keep_window_inside(720 * sc, 560 * sc);
        const ImGuiStyle &st = ImGui::GetStyle();

        if(ImGui::Button("New Quest"))
            w.answer = PICK_NEW;

        on_button = on_button || ImGui::IsItemFocused();
        ImGui::SameLine();

        if(ImGui::Button("Browse for File..."))
            w.answer = PICK_BROWSE;

        on_button = on_button || ImGui::IsItemFocused();
        ImGui::SetItemTooltip("Pick a quest file to open.\nIt is also added to this list.");
        const float sort_w = 150 * sc, filter_w = 120 * sc;
        const float side = ImGui::CalcTextSize("Filter:").x + filter_w + ImGui::CalcTextSize("Sort:").x + sort_w + 3 * st.ItemSpacing.x;
        ImGui::SameLine();
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (std::max)(0.0f, ImGui::GetContentRegionAvail().x - side));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Filter:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(filter_w);

        if(w.focus)
        {
            ImGui::SetKeyboardFocusHere();
            w.focus = false;
        }

        const bool empty = !w.filter[0];

        if(ImGui::InputText("##filter", w.filter, sizeof(w.filter), ImGuiInputTextFlags_EscapeClearsAll |
                            ImGuiInputTextFlags_CallbackHistory, keep_arrows))
        {
            w.reorder = true;
            w.selected = "";            // the best match, once they are in order
            w.to_row = true;
        }

        const bool typing = ImGui::IsItemActive();
        ImGui::SetItemTooltip("Filter by title, author, or filename.\nLetters only need to appear in order;\n"
                              "the best matches sort first.");
        ImGui::SameLine();
        ImGui::TextUnformatted("Sort:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(sort_w);

        if(ImGui::Combo("##sort", &w.sort, "Recently Opened\0Last Edited\0ZC Version\0"))
            w.reorder = w.to_row = true;

        on_button = on_button || ImGui::IsItemFocused();
        const bool popup = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
        const float line = ImGui::GetTextLineHeight(), below = line + 2 * ImGui::GetFrameHeight() + 4 * st.ItemSpacing.y;
        const float height = (std::max)(80 * sc, ImGui::GetContentRegionAvail().y - below);

        list_of(w, height);

        // the end of the path when it is too long: that part tells the quests apart
        std::string path = zcui_fs::native_to_utf8(selected_row(w) >= 0 ? w.selected.c_str() : "");
        const float room = ImGui::GetContentRegionAvail().x;

        if(ImGui::CalcTextSize(path.c_str()).x > room)
        {
            size_t cut = 0;

            while(cut < path.size() && ((path[cut] & 0xC0) == 0x80 ||
                                        ImGui::CalcTextSize(("..." + path.substr(cut)).c_str()).x > room))
                ++cut;

            path = "..." + path.substr(cut);
        }

        ImGui::TextUnformatted(path.c_str());

        if(ImGui::Button("Scan Folder..."))
            w.answer = PICK_FOLDER;

        on_button = on_button || ImGui::IsItemFocused();
        ImGui::SetItemTooltip("Add every quest in a folder to this list");
        const float open_w = 90 * sc;
        ImGui::SameLine();
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (std::max)(0.0f, ImGui::GetContentRegionAvail().x - open_w));
        ImGui::BeginDisabled(selected_row(w) < 0);

        if(ImGui::Button("Open", ImVec2(open_w, 0)))
            w.answer = PICK_OPEN;

        on_button = on_button || ImGui::IsItemFocused();
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("Open the selected quest\n(or press Enter / double-click it)");
        ImGui::Checkbox("Automatically open most recent quest", &w.reopen_last);
        on_button = on_button || ImGui::IsItemFocused();
        ImGui::SetItemTooltip("On startup, skip this window and open\nthe last quest you had open");

        if(!popup && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
        {
            const bool enter = ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
            on_button = on_button && ImGui::GetIO().NavVisible;

            if(!on_button)
                move_selection(w, (std::max)(1, (int)(height / (40 * sc)) - 1), typing);

            if(enter && !on_button && !w.reorder && selected_row(w) >= 0)
                w.answer = PICK_OPEN;

            // (in the filter, Escape clears it first)
            if(empty && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
                open = false;
        }
    }

    ImGui::End();

    if(!open)
        w.answer = PICK_QUIT;
}

// A row seen now whose file hasn't been read: its title first, for all of them, then the icons.
bool read_one(bool &changed)
{
    int which = -1;
    bool icon = false;
    std::string path;
    {
        zcui::Lock lock;

        for(int pass = 0; pass < 2 && which < 0; ++pass)
            for(int r = (std::max)(0, g_w.from - 1); r < (std::min)((int)g_w.rows.size(), g_w.to + 1); ++r)
            {
                const Entry &e = g_w.all[g_w.rows[r]];

                if(pass ? e.ok && !e.icon_read : !e.read)
                {
                    which = g_w.rows[r];
                    icon = pass != 0;
                    path = e.path;
                    break;
                }
            }
    }

    if(which < 0)
        return false;

    ZqQuestHead head;
    std::vector<unsigned> picture;
    const bool ok = icon ? zq_peek_icon(path.c_str(), picture) : zq_peek_head(path.c_str(), head);
    changed = true;
    zcui::Lock lock;
    Entry &e = g_w.all[which];

    if(icon)
    {
        e.icon.swap(picture);
        e.icon_read = true;
    }
    else
    {
        e.head = head;
        e.ok = ok;
        e.read = true;
        g_w.reorder = true;
    }

    return true;
}

Answer run_window(std::string &path)
{
    std::vector<Entry> all;
    gather(all);
    {
        zcui::Lock lock;

        if(!g_w.started)
        {
            g_w.sort = vbound(get_config_int(SECTION, "sort_mode", SORT_RECENT), (int)SORT_RECENT, (int)SORT_VERSION);
            g_w.started = true;
        }

        g_w.all.swap(all);
        g_w.answer = PICK_NONE;
        g_w.from = g_w.to = 0;
        g_w.reopen_last = OpenLastQuest != 0;
        g_w.reorder = g_w.open = g_w.focus = g_w.to_row = true;
    }

    const int layer = zcui::add_layer(browser_layer, NULL, 590);
    zcui::begin_session();
    Answer answer = PICK_NONE;
    bool changed = false;
    int sort = 0;

    while(answer == PICK_NONE && zcui::available())
    {
        if(!read_one(changed))
            zcui::wait_frame(100);

        zcui::Lock lock;
        answer = g_w.answer;
        path = g_w.selected;
    }

    zcui::end_session();
    zcui::remove_layer(layer);
    {
        zcui::Lock lock;
        g_w.open = false;
        all = g_w.all;
        sort = g_w.sort;
        OpenLastQuest = g_w.reopen_last ? 1 : 0;
    }

    set_config_int(SECTION, "sort_mode", sort);
    set_config_int("zquest", "open_last_quest", OpenLastQuest);

    if(changed)
        save_cache(all);

    return answer == PICK_NONE ? PICK_QUIT : answer;
}

bool pick_folder(std::string &out)
{
    char path[2048];
    strncpy(path, with_slash(quests_folder()).c_str(), sizeof(path) - 1);
    path[sizeof(path) - 1] = 0;
    go();
    const int ret = jwin_dfile_select_ex("Scan Folder for Quests", path, "qst", sizeof(path), -1, -1, lfont);
    comeback();

    if(!ret)
        return false;

    out = path;
    bool folder = false;
    int64_t mtime;
    uint64_t size;

    if(!file_stat(full_path(out), folder, mtime, size) || !folder)      // a file in it was picked
        out = out.substr(0, out.size() - file_part(out).size());

    return !out.empty();
}

} // namespace

bool zq_has_quest_browser()
{
    return zcui::available() && zq_ui_shows("@open_file");
}

bool zq_quest_browser()
{
    for(;;)
    {
        std::string path;
        const Answer answer = run_window(path);

        if(answer == PICK_QUIT)
            return false;

        if(answer == PICK_NEW && zq_new_quest())
            return true;

        if(answer == PICK_OPEN && zq_open_quest(path.c_str()) == qe_OK)
            return true;

        if(answer == PICK_BROWSE && zq_pick_quest_file())
        {
            path = temppath;

            if(is_quest_name(path))
                add_path(path);

            if(zq_open_quest(path.c_str()) == qe_OK)
                return true;
        }

        if(answer == PICK_FOLDER && pick_folder(path))
            add_path(path);
    }
}
