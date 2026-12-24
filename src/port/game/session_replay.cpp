// session_replay.cpp - replays from the player's menu (session_replay.h; docs/zplayer-replay.md).
//
// The file is text, one thing a line, so a recording that was cut short plays as far as it goes:
//
//   zcplay 1
//   made <version>, game <name>, date <when>
//   session <save slot> <frame counter>            a stay in the game begins
//   start <name> <value>                           settings and held buttons it began with
//   save <bytes>, base64 lines, "."                the saved game it began with (zero runs packed)
//   quest <bytes> <FNV-1a> <path>
//   v <n> <what> <call> <value>                    from this call of zc_session_value(what) on
//   w <n> <name> <value>   c <n> <cheat>   l <n> <offset> <value> ...   q <n> <Quit>
//   k <n> <x> <y> <dmap> <screen> <life> <random>  p <n> <picture>     checks, once a second
//   end <n>
//
// n counts the calls of syskeys() that a game's frame makes; a paused game makes none, and what is done meanwhile
// has a + after its n.
//
// Written for the port. What the menu offers is upstream ZQuest Classic 3.0's (zc_sys.cpp, GPL); the format and
// the way it works are not: 3.0 records its engine's own events.

#include "precompiled.h" //always first

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "zc_alleg.h"
#include "zdefs.h"
#include "zelda.h"
#include "zsys.h"
#include "zc_sys.h"
#include "link.h"
#include "jwin.h"
#include "jwinfsel.h"
#include "gamedata.h"
#include "zcport/entry.h"               // ZPLAYER_WINDOW_TITLE
#include "port/game/player_options.h"
#include "port/game/q30_show.h"
#include "port/game/replay_saves.h"
#include "port/game/save_backups.h"
#include "port/game/session_replay.h"
#include "port/game/zc_rng.h"

extern FONT *lfont;
extern LinkClass Link;
extern byte emulation_patches[emuLAST], zc_192b163_compatibility, epilepsyFlashReduction;
extern bool button_hold[18], ignoreSideview;
extern int cheat_goto_dmap, cheat_goto_screen, repaircharge;
extern bool do_cheat_goto, do_cheat_light, cheat_superman, gofast, toogam;
bool replay_active();                       // replay.cpp
bool q30_f6_asked();                        // q30_scripts_sys.h: a 2.55/3.0 quest's F6 menu comes next
void q30_f6_ask(bool on);
int onKillCheat();
int onCheatBombs();
int onSecretsCheat();
int onSecretsCheatPerm();
void zc_link_data_apply(const int *pairs, int count);   // zc_init.cpp
void go();
void comeback();

bool zc_session_on = false;

namespace
{

enum Mode { MODE_OFF, MODE_RECORD, MODE_PLAY };

const char *const FOLDER = "replays";
const char *const INDEX = "replays/index.txt";
const char *const ENDING = "zcplay";
const int CHECK_EVERY = 60;

struct Value { int call, value; };

struct Event
{
    int at;
    bool still;             // while the game was paused after that
    char kind;              // w a setting, c a cheat, l link data, q Quit, k check, p picture
    std::string name;
    std::vector<int> v;
};

struct Session
{
    int slot = 0, frame = 0, end = 0;
    std::vector<std::pair<std::string, int> > start;
    std::vector<unsigned char> save;
    std::vector<std::vector<Value> > values;
    std::vector<Event> events;
    std::string quest, quest_here;      // where it was, and where it is now when that is another place
    unsigned int quest_size = 0, quest_mark = 0;
};

struct Track { size_t next; int last, calls; };

Mode g_mode = MODE_OFF;
int g_n = 0;                            // system key passes of this session
int g_depth = 0;
bool g_paused = false, g_cheating = false;
int g_quit_before = 0;
int g_pictured = 0;                     // the last pass whose picture was looked at
std::vector<int> g_before;
std::vector<Track> g_tracks;

// recording
FILE *g_out = NULL;
std::string g_file;                     // the recording in progress, or the one played back

// playing back
std::vector<Session> g_sessions, g_waiting;
size_t g_at = 0, g_event = 0;
bool g_pending = false, g_guest = false, g_told = false, g_switch = false;
int g_differs = -1;                     // where it first went another way (-1: nowhere)
int g_picture_differs = -1;
int g_played = 0;                       // passes of the sessions before this one
int g_shots = 0;                        // pictures saved of this playback
bool g_frames = false;
std::vector<int> g_kept;                // the player's own settings meanwhile

// ---- what menus, system keys and cheats change -------------------------------------------------------------

enum { W_START = 1, W_SETTING = 2 };    // written as a session begins; the player's own come back after it

struct Watch
{
    const char *name;
    char type;
    void *at;
    int flags;
};

const Watch WATCHES[] =
{
    { "up", 'b', &Udown, W_START }, { "down", 'b', &Ddown, W_START }, { "left", 'b', &Ldown, W_START }, { "right", 'b', &Rdown, W_START },
    { "a", 'b', &Adown, W_START }, { "b", 'b', &Bdown, W_START }, { "start", 'b', &Sdown, W_START },
    { "l", 'b', &LBdown, W_START }, { "r", 'b', &RBdown, W_START }, { "map", 'b', &Pdown, W_START },
    { "ex1", 'b', &Ex1down, W_START }, { "ex2", 'b', &Ex2down, W_START }, { "ex3", 'b', &Ex3down, W_START }, { "ex4", 'b', &Ex4down, W_START },
    { "axis_up", 'b', &AUdown, W_START }, { "axis_down", 'b', &ADdown, W_START }, { "axis_left", 'b', &ALdown, W_START }, { "axis_right", 'b', &ARdown, W_START },
    { "fast_quit", 'b', &NESquit, W_START | W_SETTING }, { "see_through_layers", 'b', &TransLayers, W_START | W_SETTING },
    { "less_flashing", 'y', &epilepsyFlashReduction, W_START | W_SETTING }, { "bottom_8_px", 'i', &zc_player_opt.bottom_8_px, W_START | W_SETTING },
    { "compat_192b163", 'y', &zc_192b163_compatibility, W_START | W_SETTING },
    { "standalone", 'b', &standalone_mode, W_START | W_SETTING },
    { "cheat", 'i', &cheat, 0 }, { "through_walls", 'b', &toogam, 0 }, { "fast", 'b', &gofast, 0 }, { "no_sideview", 'b', &ignoreSideview, 0 },
    { "superman", 'b', &cheat_superman, 0 }, { "light", 'b', &do_cheat_light, 0 },
    { "goto_dmap", 'i', &cheat_goto_dmap, 0 }, { "goto_screen", 'i', &cheat_goto_screen, 0 }, { "goto", 'b', &do_cheat_goto, 0 },
    { "repair_charge", 'i', &repaircharge, 0 },
    { "show_0", 'b', &show_layer_0, 0 }, { "show_1", 'b', &show_layer_1, 0 }, { "show_2", 'b', &show_layer_2, 0 }, { "show_3", 'b', &show_layer_3, 0 },
    { "show_4", 'b', &show_layer_4, 0 }, { "show_5", 'b', &show_layer_5, 0 }, { "show_6", 'b', &show_layer_6, 0 },
    { "show_over", 'b', &show_layer_over, 0 }, { "show_push", 'b', &show_layer_push, 0 }, { "show_sprites", 'b', &show_sprites, 0 },
    { "show_ffcs", 'b', &show_ffcs, 0 }, { "show_hitboxes", 'b', &show_hitboxes, 0 }, { "show_walk", 'b', &show_walkflags, 0 },
    { "show_scripts", 'b', &show_ff_scripts, 0 }, { "show_effects", 'b', &show_effectflags, 0 }, { "show_prox", 'b', &show_trigger_prox, 0 },
    { "show_log", 'b', &show_trigger_log, 0 }, { "show_viewport", 'b', &show_viewport_follow, 0 },
};
const int WATCHED = (int)(sizeof(WATCHES) / sizeof(WATCHES[0]));
const int PATCHES = WATCHED, HOLDS = PATCHES + emuLAST, COUNTERS = HOLDS + 18, SPECIAL = COUNTERS + 3 * 32;
enum { S_CLOCK, S_FROZEN, S_F6, S_COUNT };
const int ALL = SPECIAL + S_COUNT;

int flags_of(int i) { return i < WATCHED ? WATCHES[i].flags : i < HOLDS ? W_START | W_SETTING : i < COUNTERS ? W_START : 0; }

std::string name_of(int i)
{
    static const char *const special[S_COUNT] = { "clock", "frozen", "f6" };
    char s[32];

    if(i < WATCHED)
        return WATCHES[i].name;

    if(i < HOLDS)
        snprintf(s, sizeof(s), "patch%d", i - PATCHES);
    else if(i < COUNTERS)
        snprintf(s, sizeof(s), "hold%d", i - HOLDS);
    else if(i < SPECIAL)
        snprintf(s, sizeof(s), "%s%d", (i - COUNTERS) % 3 == 0 ? "counter" : (i - COUNTERS) % 3 == 1 ? "max" : "change", (i - COUNTERS) / 3);
    else
        return special[i - SPECIAL];

    return s;
}

int index_of(const std::string &name)
{
    static std::map<std::string, int> names;

    if(names.empty())
        for(int i = 0; i < ALL; ++i)
            names[name_of(i)] = i;

    const std::map<std::string, int>::const_iterator it = names.find(name);
    return it == names.end() ? -1 : it->second;
}

int look(int i)
{
    if(i < WATCHED)
        return WATCHES[i].type == 'b' ? (*(bool *)WATCHES[i].at ? 1 : 0) : WATCHES[i].type == 'y' ? *(byte *)WATCHES[i].at : *(int *)WATCHES[i].at;

    if(i < HOLDS)
        return emulation_patches[i - PATCHES];

    if(i < COUNTERS)
        return button_hold[i - HOLDS] ? 1 : 0;

    if(i < SPECIAL)
    {
        const int c = (i - COUNTERS) / 3, k = (i - COUNTERS) % 3;
        return !game ? 0 : k == 0 ? game->get_counter(c) : k == 1 ? game->get_maxcounter(c) : game->get_dcounter(c);
    }

    return i == SPECIAL + S_CLOCK ? getClock() : i == SPECIAL + S_FROZEN ? Link.getAction() == freeze : q30_f6_asked();
}

void put(int i, int v)
{
    if(i < 0 || look(i) == v)
        return;

    if(i < WATCHED)
    {
        if(WATCHES[i].type == 'b')
            *(bool *)WATCHES[i].at = v != 0;
        else if(WATCHES[i].type == 'y')
            *(byte *)WATCHES[i].at = (byte)v;
        else
            *(int *)WATCHES[i].at = v;

        if(WATCHES[i].at == &cheat && game)
            game->set_cheat(game->get_cheat() | cheat);
    }
    else if(i < HOLDS)
        emulation_patches[i - PATCHES] = (byte)v;
    else if(i < COUNTERS)
        button_hold[i - HOLDS] = v != 0;
    else if(i < SPECIAL)
    {
        const int c = (i - COUNTERS) / 3, k = (i - COUNTERS) % 3;

        if(!game)
            return;

        if(k == 0)
            game->set_counter(v, c);
        else if(k == 1)
            game->set_maxcounter(v, c);
        else
            game->set_dcounter(v, c);
    }
    else if(i == SPECIAL + S_CLOCK)
        setClock(v != 0);
    else if(i == SPECIAL + S_FROZEN)
    {
        if(v)
            Link.Freeze();
        else
            Link.unfreeze();
    }
    else
        q30_f6_ask(v != 0);
}

void look_at_all(std::vector<int> &to)
{
    to.resize(ALL);

    for(int i = 0; i < ALL; ++i)
        to[i] = look(i);
}

void settings_back()
{
    if((int)g_kept.size() == ALL)
        for(int i = 0; i < ALL; ++i)
            if(flags_of(i) & W_SETTING)
                put(i, g_kept[i]);

    g_kept.clear();
}

// ---- packing -----------------------------------------------------------------------------------------------

// A saved game is mostly runs of one value: 0-127 is that many bytes and one more as they are; 128 is a run,
// its length in 7-bit groups and the value.
void pack(const std::vector<unsigned char> &in, std::vector<unsigned char> &out)
{
    size_t from = 0;

    for(size_t i = 0; i <= in.size();)
    {
        size_t run = 0;

        while(i + run < in.size() && in[i + run] == in[i])
            ++run;

        if(run >= 5 || i == in.size())
        {
            while(from < i)
            {
                const size_t n = i - from < 128 ? i - from : 128;
                out.push_back((unsigned char)(n - 1));
                out.insert(out.end(), in.begin() + from, in.begin() + from + n);
                from += n;
            }

            if(i == in.size())
                break;

            out.push_back(128);

            for(size_t n = run; ; n >>= 7)
            {
                out.push_back((unsigned char)((n & 127) | (n > 127 ? 128 : 0)));

                if(n <= 127)
                    break;
            }

            out.push_back(in[i]);
            from = i + run;
        }

        i += run;
    }
}

bool unpack(const std::vector<unsigned char> &in, std::vector<unsigned char> &out, size_t size)
{
    for(size_t i = 0; i < in.size();)
    {
        const int c = in[i++];

        if(c < 128)
        {
            if(i + c + 1 > in.size())
                return false;

            out.insert(out.end(), in.begin() + i, in.begin() + i + c + 1);
            i += c + 1;
        }
        else
        {
            size_t n = 0;
            int shift = 0;

            for(;;)
            {
                if(i >= in.size() || shift > 28)
                    return false;

                n |= (size_t)(in[i] & 127) << shift;
                shift += 7;

                if(!(in[i++] & 128))
                    break;
            }

            if(i >= in.size() || n > size)
                return false;

            out.insert(out.end(), n, in[i++]);
        }

        if(out.size() > size)
            return false;
    }

    return out.size() == size;
}

const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

void write_base64(FILE *f, const std::vector<unsigned char> &d)
{
    std::string line;

    for(size_t i = 0; i < d.size(); i += 3)
    {
        const size_t left = d.size() - i;
        const unsigned int v = d[i] << 16 | (left > 1 ? d[i + 1] << 8 : 0) | (left > 2 ? d[i + 2] : 0);
        line += B64[v >> 18];
        line += B64[v >> 12 & 63];
        line += left > 1 ? B64[v >> 6 & 63] : '=';
        line += left > 2 ? B64[v & 63] : '=';

        if(line.size() >= 100)
        {
            fprintf(f, "%s\n", line.c_str());
            line.clear();
        }
    }

    if(!line.empty())
        fprintf(f, "%s\n", line.c_str());
}

void read_base64(const std::string &line, std::vector<unsigned char> &to)
{
    unsigned int v = 0;
    int bits = 0;

    for(size_t i = 0; i < line.size(); ++i)
    {
        const char *const p = line[i] ? strchr(B64, line[i]) : NULL;

        if(!p)
            break;

        v = v << 6 | (unsigned int)(p - B64);
        bits += 6;

        if(bits >= 8)
        {
            bits -= 8;
            to.push_back((unsigned char)(v >> bits & 255));
        }
    }
}

// ---- files -------------------------------------------------------------------------------------------------

unsigned int fnv(unsigned int h, const unsigned char *p, size_t n)
{
    for(size_t i = 0; i < n; ++i)
        h = (h ^ p[i]) * 16777619u;

    return h;
}

bool mark_file(const char *path, unsigned int &size, unsigned int &mark)
{
    FILE *f = fopen(path, "rb");

    if(!f)
        return false;

    std::vector<unsigned char> part(1 << 16);
    size = 0;
    mark = 2166136261u;

    for(size_t n; (n = fread(&part[0], 1, part.size(), f)) > 0;)
    {
        mark = fnv(mark, &part[0], n);
        size += (unsigned int)n;
    }

    fclose(f);
    return true;
}

std::string plain_name(const std::string &s)
{
    std::string r;

    for(size_t i = 0; i < s.size(); ++i)
    {
        const unsigned char c = (unsigned char)s[i];

        if((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_')
            r += (char)c;
        else if(!r.empty() && r[r.size() - 1] != '_')
            r += '_';
    }

    while(!r.empty() && r[r.size() - 1] == '_')
        r.erase(r.size() - 1);

    return r;
}

std::string stem_of(const std::string &path)
{
    const size_t slash = path.find_last_of("/\\"), from = slash == std::string::npos ? 0 : slash + 1, dot = path.rfind('.');
    return path.substr(from, dot != std::string::npos && dot > from ? dot - from : std::string::npos);
}

// Which recording a saved game goes on in. A save has no room for it (2.53's stay as they are), so they are
// told apart by what changes whenever they are saved: a copy goes on with the recording until either is saved.
std::string key_of(gamedata &g)
{
    char s[64];
    snprintf(s, sizeof(s), "|%d|%u|%d|", (int)g.get_quest(), (unsigned int)g.get_time(), (int)g.get_deaths());
    std::string r = std::string(g.get_name()) + s + g.qstpath;

    for(size_t i = 0; i < r.size(); ++i)
        if(r[i] == '\t' || r[i] == '\n' || r[i] == '\r')
            r[i] = ' ';

    return r;
}

typedef std::vector<std::pair<std::string, std::string> > Index;

Index read_index()
{
    Index r;

    if(FILE *f = fopen(INDEX, "rb"))
    {
        std::vector<char> line(8192);

        while(fgets(&line[0], (int)line.size(), f))
        {
            std::string s = &line[0];

            while(!s.empty() && (s[s.size() - 1] == '\n' || s[s.size() - 1] == '\r'))
                s.erase(s.size() - 1);

            const size_t tab = s.find('\t');

            if(tab != std::string::npos)
                r.push_back(std::make_pair(s.substr(0, tab), s.substr(tab + 1)));
        }

        fclose(f);
    }

    return r;
}

// The recording's line: under a new key, or gone (key "").
void note_index(const std::string &file, const std::string &key)
{
    Index all = read_index();

    if(FILE *f = fopen(INDEX, "wb"))
    {
        for(size_t i = 0; i < all.size(); ++i)
            if(all[i].second != file && all[i].first != key && exists(all[i].second.c_str()))
                fprintf(f, "%s\t%s\n", all[i].first.c_str(), all[i].second.c_str());

        if(!key.empty())
            fprintf(f, "%s\t%s\n", key.c_str(), file.c_str());

        fclose(f);
    }
}

// ---- recording ---------------------------------------------------------------------------------------------

void reset_counts()
{
    const Track none = { 0, 0, 0 };
    g_tracks.assign(SV_COUNT, none);
    g_n = g_depth = 0;
    g_event = 0;
    g_pictured = 0;
    g_paused = g_cheating = false;
}

// A line of what happens now.
void stamp(char kind)
{
    fprintf(g_out, "%c %d%s", kind, g_n, g_paused ? "+" : "");
}

void record_begin(const std::string &file, bool fresh)
{
    std::vector<unsigned char> save, packed;

    if(!zc_save_slot_write(currgame, save))
        return;

    if(!save_make_folder(FOLDER) || !(g_out = fopen(file.c_str(), fresh ? "wb" : "ab")))
    {
        al_trace("replay: %s can't be written\n", file.c_str());
        return;
    }

    g_file = file;

    if(fresh)
    {
        char when[40] = "";
        const time_t now = time(NULL);

        if(const struct tm *t = localtime(&now))
            strftime(when, sizeof(when), "%Y-%m-%d %H:%M", t);

        fprintf(g_out, "zcplay 1\nmade %s\ngame %s\ndate %s\n", ZPLAYER_WINDOW_TITLE, saves[currgame].get_name(), when);
    }

    // (a recording cut short may end within a line)
    fprintf(g_out, "\nsession %d %d\n", currgame, frame);

    for(int i = 0; i < ALL; ++i)
        if((flags_of(i) & W_START) && look(i))
            fprintf(g_out, "start %s %d\n", name_of(i).c_str(), look(i));

    pack(save, packed);
    fprintf(g_out, "save %u\n", (unsigned int)save.size());
    write_base64(g_out, packed);
    fprintf(g_out, ".\n");
    fflush(g_out);
    reset_counts();
    g_mode = MODE_RECORD;
    zc_session_on = true;
    al_trace("replay: recording to %s\n", file.c_str());
}

void record_end()
{
    if(g_out)
    {
        fprintf(g_out, "end %d\n", g_n);
        fclose(g_out);
        g_out = NULL;
    }

    g_mode = MODE_OFF;
    zc_session_on = false;
}

unsigned int random_mark()
{
    if(!zc_rng_upstream)
        return 0;

    const zc_mt &m = zc_rng_main;
    return m.s[0] ^ m.s[623] * 31u ^ (unsigned int)m.i * 65537u;
}

void check_values(int *v)
{
    v[0] = (int)Link.getX();
    v[1] = (int)Link.getY();
    v[2] = currdmap;
    v[3] = currscr;
    v[4] = game ? game->get_life() : 0;
    v[5] = (int)random_mark();
}

// ---- reading a recording -----------------------------------------------------------------------------------

bool read_line(FILE *f, std::string &line)
{
    char part[4096];
    line.clear();

    while(fgets(part, sizeof(part), f))
    {
        line += part;

        if(line[line.size() - 1] == '\n')
            break;
    }

    if(line.empty())
        return false;

    while(!line.empty() && (line[line.size() - 1] == '\n' || line[line.size() - 1] == '\r'))
        line.erase(line.size() - 1);

    return true;
}

bool load(const char *path, std::vector<Session> &all, std::string &why)
{
    FILE *f = fopen(path, "rb");

    if(!f)
    {
        why = "The file can't be opened.";
        return false;
    }

    std::string line;

    if(!read_line(f, line) || line.compare(0, 7, "zcplay "))
    {
        fclose(f);
        why = "It is not a replay of this player.";
        return false;
    }

    if(atoi(line.c_str() + 7) != 1)
    {
        fclose(f);
        why = "It was made by a newer version of this player.";
        return false;
    }

    all.clear();

    while(read_line(f, line))
    {
        if(line.empty() || line[0] == '#')
            continue;

        const size_t space = line.find(' ');
        const std::string word = line.substr(0, space);
        const char *rest = space == std::string::npos ? "" : line.c_str() + space + 1;

        if(word == "session")
        {
            Session s;
            s.values.resize(SV_COUNT);

            if(sscanf(rest, "%d %d", &s.slot, &s.frame) == 2)
                all.push_back(s);

            continue;
        }

        if(all.empty())
            continue;

        Session &s = all.back();

        if(word == "save")
        {
            std::vector<unsigned char> packed;
            const size_t size = (size_t)strtoul(rest, NULL, 10);

            while(read_line(f, line) && line != ".")
                read_base64(line, packed);

            s.save.clear();

            if(size > (64u << 20) || !unpack(packed, s.save, size))
                s.save.clear();
        }
        else if(word == "start")
        {
            char name[64];
            int v;

            if(sscanf(rest, "%63s %d", name, &v) == 2)
                s.start.push_back(std::make_pair(std::string(name), v));
        }
        else if(word == "quest")
        {
            int used = 0;

            if(sscanf(rest, "%u %u %n", &s.quest_size, &s.quest_mark, &used) >= 2 && used > 0)
                s.quest = rest + used;
        }
        else if(word == "end")
            s.end = (std::max)(s.end, atoi(rest));
        else if(word == "v")
        {
            int at, what, call, value;

            if(sscanf(rest, "%d %d %d %d", &at, &what, &call, &value) == 4 && what >= 0 && what < SV_COUNT)
            {
                const Value v = { call, value };
                s.values[what].push_back(v);
                s.end = (std::max)(s.end, at);
            }
        }
        else if(word.size() == 1 && strchr("wclqkp", word[0]))
        {
            Event e;
            char *next = NULL;
            e.kind = word[0];
            e.at = (int)strtol(rest, &next, 10);
            e.still = *next == '+';

            if(e.still)
                ++next;

            if(e.kind == 'w')
            {
                while(*next == ' ')
                    ++next;

                const char *const from = next;

                while(*next && *next != ' ')
                    ++next;

                e.name.assign(from, next - from);
            }

            for(const char *p = next; ; p = next)
            {
                const long v = strtoll(p, &next, 10);

                if(next == p)
                    break;

                e.v.push_back((int)v);
            }

            const size_t needs = e.kind == 'k' ? 6 : 1;

            if(e.v.size() >= needs)
            {
                s.events.push_back(e);
                s.end = (std::max)(s.end, e.at);
            }
        }
    }

    fclose(f);

    // (one whose saved game didn't make it into the file, or that never got to a frame, has nothing to show)
    for(size_t i = all.size(); i-- > 0;)
        if(all[i].save.empty() || !all[i].end)
            all.erase(all.begin() + i);

    if(all.empty())
        why = "There is no game in it.";

    return !all.empty();
}

// The quests a recording needs: another place for one that is gone, a word about one that changed.
bool find_quests(std::vector<Session> &all, bool ask)
{
    std::map<std::string, std::string> found;

    for(size_t i = 0; i < all.size(); ++i)
    {
        Session &s = all[i];

        if(s.quest.empty())
            continue;

        if(!found.count(s.quest))
        {
            std::string here = s.quest;

            if(!exists(here.c_str()))
            {
                al_trace("replay: the quest %s isn't there\n", here.c_str());

                if(!ask)
                    return false;

                if(jwin_alert("Load Replay", "The quest it was recorded with isn't there:", get_filename(here.c_str()), "Where is it now?",
                              "&Choose...", "Cancel", 'c', 27, lfont) != 1)
                    return false;

                char path[2048] = "";

                if(!jwin_dfile_select_ex("The Replay's Quest", path, "qst", sizeof(path), -1, -1, lfont))
                    return false;

                here = path;
            }

            unsigned int size = 0, mark = 0;

            if(mark_file(here.c_str(), size, mark) && (size != s.quest_size || mark != s.quest_mark))
            {
                al_trace("replay: the quest %s isn't as it was\n", here.c_str());

                if(ask && jwin_alert("Load Replay", get_filename(here.c_str()), "isn't the file it was when this was recorded.",
                                     "The replay can go another way than the game did.", "&Play it", "Cancel", 'p', 27, lfont) != 1)
                    return false;
            }

            found[s.quest] = here;
        }

        if(found[s.quest] != s.quest)
            s.quest_here = found[s.quest];
    }

    return true;
}

// ---- playing back ------------------------------------------------------------------------------------------

int total(size_t before)
{
    int n = 0;

    for(size_t i = 0; i < before && i < g_sessions.size(); ++i)
        n += g_sessions[i].end;

    return n;
}

void differs(const char *what, int a, int b)
{
    if(g_differs >= 0)
        return;

    g_differs = g_n;
    char s[200];
    snprintf(s, sizeof(s), "replay: session %d goes another way from %d on (%s is %d, was %d)", (int)g_at + 1, g_n, what, a, b);
    al_trace("%s\n", s);
    fprintf(stderr, "%s\n", s);
}

void play_end(bool whole)
{
    char s[2200];
    snprintf(s, sizeof(s), "replay: %s %s, %d sessions, %d frames, %s%s", whole ? "played" : "left", g_file.c_str(), (int)g_sessions.size(),
             g_played + g_n, g_differs >= 0 ? "went another way" : "as recorded", g_picture_differs >= 0 ? ", pictures differ" : "");
    al_trace("%s\n", s);
    fprintf(stderr, "%s\n", s);
    g_sessions.clear();
    g_at = 0;
}

void run_cheat(const Event &e)
{
    g_cheating = true;

    if(e.kind == 'l')
        zc_link_data_apply(e.v.empty() ? NULL : &e.v[0], (int)e.v.size() / 2);
    else switch(e.v[0])
    {
    case SC_BOMBS: onCheatBombs(); break;
    case SC_KILL: onKillCheat(); break;
    case SC_SECRETS: onSecretsCheat(); break;
    case SC_SECRETS_PERM: onSecretsCheatPerm(); break;
    }

    g_cheating = false;
}

void run_events(bool still)
{
    const Session &s = g_sessions[g_at];

    for(; g_event < s.events.size(); ++g_event)
    {
        const Event &e = s.events[g_event];

        if(e.at > g_n || (e.at == g_n && e.still && !still))
            break;

        switch(e.kind)
        {
        case 'w':
            put(index_of(e.name), e.v[0]);
            break;

        case 'c':
        case 'l':
            run_cheat(e);
            break;

        case 'q':
            Quit = e.v[0] == qEXIT ? (int)qRESET : e.v[0];
            break;

        case 'k':
        {
            static const char *const names[6] = { "x", "y", "the DMap", "the screen", "the life", "the random numbers" };
            int now[6];
            check_values(now);

            for(int i = 0; i < 6; ++i)
                if(now[i] != e.v[i])
                {
                    differs(names[i], now[i], e.v[i]);
                    break;
                }

            break;
        }
        }
    }
}

// The recording ends within the game (it was cut short, or its last session still goes on).
void ran_out()
{
    if(g_at + 1 < g_sessions.size() || g_switch)
    {
        Quit = qRESET;
        return;
    }

    system_pal();
    music_pause();
    pause_all_sfx();
    show_mouse(screen);
    const bool on = jwin_alert("Replay", "The recording ends here.", "Play on yourself? Nothing of it is saved.", NULL,
                               "&Play on", "&Title screen", 'p', 't', lfont) == 1;
    show_mouse(NULL);
    game_pal();
    music_resume();
    resume_all_sfx();

    if(on)
        zc_session_take_over();
    else
        Quit = qRESET;
}

bool pick(const char *title, char *path, int size)
{
    go();
    const bool r = jwin_dfile_select_ex(title, path, ENDING, size, -1, -1, lfont) != 0;
    comeback();
    return r;
}

} // namespace

// The replay stops and the player goes on from here; the game stays one that isn't saved.
void zc_session_take_over()
{
    if(g_mode != MODE_PLAY)
        return;

    play_end(false);
    settings_back();
    g_mode = MODE_OFF;
    zc_session_on = false;
}

int zc_session_value_(int what, int live)
{
    if(what < 0 || what >= SV_COUNT || g_tracks.empty() || g_depth)     // (the menus' own are live)
        return live;

    Track &t = g_tracks[what];
    const int call = t.calls++;

    if(g_mode == MODE_RECORD)
    {
        if(live != t.last)
        {
            fprintf(g_out, "v %d %d %d %d\n", g_n, what, call, live);
            t.last = live;
        }

        return live;
    }

    const std::vector<Value> &list = g_sessions[g_at].values[what];

    while(t.next < list.size() && list[t.next].call <= call)
        t.last = list[t.next++].value;

    return t.last;
}

void zc_session_leave()
{
    if(g_mode == MODE_RECORD)
        record_end();
    else if(g_mode == MODE_PLAY)
    {
        g_mode = MODE_OFF;
        zc_session_on = false;
        g_played += g_n;

        if(g_n >= g_sessions[g_at].end && g_waiting.empty() && g_at + 1 < g_sessions.size())
        {
            ++g_at;
            g_pending = true;
        }
        else
        {
            const bool whole = g_n >= g_sessions[g_at].end;
            g_n = 0;
            play_end(whole);
        }
    }

    if(g_guest)
    {
        zc_save_slot_return();
        g_guest = false;

        if(!g_pending)
            settings_back();
    }

    if(!g_waiting.empty())
    {
        g_sessions.swap(g_waiting);
        g_waiting.clear();
        g_at = 0;
        g_played = 0;
        g_shots = 0;
        g_differs = g_picture_differs = -1;
        g_pending = true;
    }
}

bool zc_session_pending()
{
    return g_pending;
}

void zc_session_begin()
{
    if(g_pending)
    {
        const Session &s = g_sessions[g_at];
        g_pending = false;

        if(g_kept.empty())
            look_at_all(g_kept);

        if(!zc_save_slot_borrow(s.slot, s.save, s.quest_here.c_str()))
        {
            al_trace("replay: session %d's saved game can't be read\n", (int)g_at + 1);
            play_end(false);
            settings_back();
            Quit = qRESET;
            return;
        }

        g_guest = true;
        g_told = false;

        for(int i = 0; i < ALL; ++i)
            if(flags_of(i) & W_START)
                put(i, 0);

        for(size_t i = 0; i < s.start.size(); ++i)
            put(index_of(s.start[i].first), s.start[i].second);

        frame = s.frame;
        reset_counts();
        g_mode = MODE_PLAY;
        zc_session_on = true;
        return;
    }

    if(zc_test_mode || replay_active() || g_mode != MODE_OFF || currgame < 0 || currgame >= MAXSAVES)
        return;

    gamedata &g = saves[currgame];

    if(g.get_hasplayed())
    {
        const std::string key = key_of(g);
        const Index all = read_index();

        for(size_t i = 0; i < all.size(); ++i)
            if(all[i].first == key && exists(all[i].second.c_str()))
            {
                record_begin(all[i].second, false);
                return;
            }
    }
    else if(get_config_int("zeldadx", "replay_new_saves", 0))
    {
        const std::string quest = g.get_quest() == 255 ? stem_of(g.qstpath) : std::string("quest") + (char)('0' + g.get_quest() % 10);
        char when[32] = "";
        const time_t now = time(NULL);

        if(const struct tm *t = localtime(&now))
            strftime(when, sizeof(when), "%Y%m%d-%H%M%S", t);

        std::string name = plain_name(quest), who = plain_name(g.get_name());

        if(name.size() > 60)
            name.erase(60);

        record_begin(std::string(FOLDER) + "/" + name + (who.empty() ? "" : "-" + who) + "-" + when + "." + ENDING, true);
    }
}

void zc_session_loaded()
{
    unsigned int size, mark;

    if(g_mode == MODE_RECORD && !Quit && mark_file(qstpath, size, mark))
        fprintf(g_out, "quest %u %u %s\n", size, mark, qstpath);
}

void zc_session_sys_enter(bool paused)
{
    if(!zc_session_on || g_depth++)
        return;

    g_paused = paused;

    if(!paused)
        ++g_n;

    g_quit_before = Quit;
    look_at_all(g_before);
}

void zc_session_sys_leave()
{
    if(!zc_session_on || g_depth <= 0 || --g_depth)
        return;

    if(g_mode == MODE_RECORD)
    {
        for(int i = 0; i < ALL; ++i)
            if(look(i) != g_before[i])
            {
                stamp('w');
                fprintf(g_out, " %s %d\n", name_of(i).c_str(), look(i));
            }

        if(Quit != g_quit_before)
        {
            stamp('q');
            fprintf(g_out, " %d\n", Quit);
        }

        if(!g_paused && g_n % CHECK_EVERY == 0)
        {
            int v[6];
            check_values(v);
            fprintf(g_out, "k %d %d %d %d %d %d %d\n", g_n, v[0], v[1], v[2], v[3], v[4], v[5]);
            fflush(g_out);
        }

        return;
    }

    // The menus and keys stay the player's, but the game is the recording's.
    for(int i = 0; i < ALL; ++i)
        put(i, g_before[i]);

    if(Quit != g_quit_before)
    {
        if(Quit == qRESET || Quit == qEXIT)
            return;

        Quit = g_quit_before;
    }

    if(g_paused)
        return;

    run_events(false);

    if(!Quit && g_n > g_sessions[g_at].end)
        ran_out();
}

void zc_session_stand()
{
    if(g_mode == MODE_PLAY && !g_depth)
        run_events(true);
}

bool zc_session_cheat(ZcSessionCheat c)
{
    if(!zc_session_on || g_cheating)
        return false;

    if(g_mode == MODE_PLAY)
        return true;

    stamp('c');
    fprintf(g_out, " %d\n", (int)c);
    return false;
}

bool zc_session_link_data(const void *before, const void *after, int size)
{
    if(!zc_session_on || g_cheating)
        return false;

    if(g_mode == MODE_PLAY)
        return true;

    const unsigned char *const a = (const unsigned char *)before, *const b = (const unsigned char *)after;
    stamp('l');
    fprintf(g_out, " -1 0");        // (closing the window does something even when nothing was changed)

    for(int i = 0; i < size; ++i)
        if(a[i] != b[i])
            fprintf(g_out, " %d %d", i, b[i]);

    fputc('\n', g_out);
    return false;
}

bool zc_session_playing()
{
    return g_mode == MODE_PLAY;
}

bool zc_session_guest()
{
    return g_guest;
}

void zc_session_tell_unsaved()
{
    if(!g_guest || g_mode == MODE_PLAY || g_told)
        return;

    g_told = true;
    system_pal();
    jwin_alert("Replay", "This game came from a replay:", "it can be played on, but it isn't saved.", NULL, "O&K", NULL, 'o', 0, lfont);
    game_pal();
}

void zc_session_saved()
{
    if(g_mode == MODE_RECORD)
        note_index(g_file, key_of(saves[currgame]));
}

static std::vector<int> g_config_swap;

void zc_session_config_begin()
{
    if((int)g_kept.size() != ALL)
        return;

    look_at_all(g_config_swap);

    for(int i = 0; i < ALL; ++i)
        if(flags_of(i) & W_SETTING)
            put(i, g_kept[i]);
}

void zc_session_config_end()
{
    if((int)g_kept.size() != ALL || (int)g_config_swap.size() != ALL)
        return;

    for(int i = 0; i < ALL; ++i)
        if(flags_of(i) & W_SETTING)
            put(i, g_config_swap[i]);
}

void zc_session_picture(BITMAP *b)
{
    if(!zc_session_on || !b || g_depth || g_pictured == g_n)    // (a paused game shows the same one again)
        return;

    g_pictured = g_n;

    // ZC_TEST_SESSION_PICTURE=pass (tests): that picture, rec.bmp while recording and play.bmp in the playback
    static const char *const test = getenv("ZC_TEST_SESSION_PICTURE");

    if(test && atoi(test) == g_n)
        save_bitmap(g_mode == MODE_RECORD ? "rec.bmp" : "play.bmp", b, RAMpal);

    if(g_n % CHECK_EVERY == 0)
    {
        unsigned int h = 2166136261u;

        for(int y = 0; y < b->h && y < 224; ++y)
            h = fnv(h, b->line[y], (std::min)(b->w, 256));

        if(g_mode == MODE_RECORD)
            fprintf(g_out, "p %d %d\n", g_n, (int)h);
        else if(g_picture_differs < 0)
        {
            const std::vector<Event> &all = g_sessions[g_at].events;

            for(size_t i = g_event; i-- > 0 && all[i].at == g_n;)
                if(all[i].kind == 'p' && all[i].v[0] != (int)h)
                {
                    g_picture_differs = g_n;
                    al_trace("replay: session %d's picture is another one at %d\n", (int)g_at + 1, g_n);
                    fprintf(stderr, "replay: session %d's picture is another one at %d\n", (int)g_at + 1, g_n);
                }
        }
    }

    if(g_frames && g_mode == MODE_PLAY)
    {
        const std::string folder = std::string(FOLDER) + "/" + stem_of(g_file) + "-frames";
        char name[40];

        if(++g_shots == 1)
            save_make_folder(folder.c_str());

        snprintf(name, sizeof(name), "/%07d.%s", g_shots, snapshotformat_str[SnapshotFormat][1]);

        if(!exists((folder + name).c_str()) && save_bitmap((folder + name).c_str(), b, RAMpal) != 0 && save_make_folder(folder.c_str()))
            save_bitmap((folder + name).c_str(), b, RAMpal);
    }
}

std::string zc_session_text()
{
    if(g_mode != MODE_PLAY)
        return "";

    char s[64];
    const int at = (g_played + g_n) / 60, all = total(g_sessions.size()) / 60;
    snprintf(s, sizeof(s), "REPLAY %d:%02d/%d:%02d%s", at / 60, at % 60, all / 60, all % 60, g_differs >= 0 ? " ?" : "");
    return s;
}

// ---- the menu ----------------------------------------------------------------------------------------------

int onReplayRecordNew()
{
    const bool on = !get_config_int("zeldadx", "replay_new_saves", 0);
    set_config_int("zeldadx", "replay_new_saves", on ? 1 : 0);
    flush_config_file();

    if(on)
        jwin_alert("Record New Games", "Games started from now on are recorded,", "each into a file in the folder \"replays\",", "and go on being recorded whenever they are played.",
                   "O&K", NULL, 'o', 0, lfont);

    return D_O_K;
}

int onReplayStop()
{
    if(g_mode == MODE_PLAY)
    {
        if(jwin_alert("Stop Replay", "Play on yourself from here?", "Nothing of it is saved.", NULL, "&Play on", "Cancel", 'p', 27, lfont) != 1)
            return D_O_K;

        // (what the menu changes goes back first, as after every frame)
        for(int i = 0; i < ALL && g_depth && (int)g_before.size() == ALL; ++i)
            put(i, g_before[i]);

        zc_session_take_over();
        g_depth = 0;
        return D_CLOSE;
    }

    if(g_mode == MODE_RECORD)
    {
        if(jwin_alert("Stop Recording", "This game isn't recorded any further, now or later.", "What there is stays in the file", get_filename(g_file.c_str()),
                      "&Stop", "Cancel", 's', 27, lfont) != 1)
            return D_O_K;

        record_end();
        g_depth = 0;
        note_index(g_file, "");
    }

    return D_O_K;
}

static bool load_replay(const char *path, bool ask)
{
    std::vector<Session> all;
    std::string why;

    if(!load(path, all, why))
    {
        al_trace("replay: %s: %s\n", path, why.c_str());

        if(ask)
            jwin_alert("Load Replay", get_filename(path), why.c_str(), NULL, "O&K", NULL, 'o', 0, lfont);

        return false;
    }

    if(!find_quests(all, ask))
        return false;

    g_waiting.swap(all);
    return true;
}

int onReplayLoad()
{
    if(Playing && jwin_alert("Load Replay", "The game in progress ends for it,", "and what isn't saved of it is lost.", NULL, "&Go on", "Cancel", 'g', 27, lfont) != 1)
        return D_O_K;

    char path[2048];
    save_make_folder(FOLDER);
    strcpy(path, FOLDER);
    put_backslash(path);

    if(!pick("Load Replay (.zcplay)", path, sizeof(path)))
        return D_O_K;

    // (the one being recorded is written up to here before it is read)
    if(g_out)
        fflush(g_out);

    if(!load_replay(path, true))
        return D_O_K;

    if(g_mode == MODE_PLAY)
        play_end(false);

    if(g_mode == MODE_RECORD)
    {
        stamp('q');
        fprintf(g_out, " %d\n", (int)qRESET);
        record_end();
    }

    g_mode = MODE_OFF;
    zc_session_on = false;
    g_depth = 0;
    g_file = path;
    g_switch = false;
    disableClickToFreeze = false;
    Quit = qRESET;
    return D_CLOSE;
}

int onReplaySave()
{
    if(g_mode != MODE_RECORD)
        return D_O_K;

    // (a free name to start with)
    std::string free_name;

    for(int i = 1; i < 1000 && (free_name.empty() || exists(free_name.c_str())); ++i)
    {
        char number[24] = "";

        if(i > 1)
            snprintf(number, sizeof(number), "%d", i);

        free_name = std::string(FOLDER) + "/" + stem_of(g_file) + "-copy" + number + "." + ENDING;
    }

    char path[2048];
    snprintf(path, sizeof(path), "%s", free_name.c_str());

    if(!pick("Save a Copy of the Replay (.zcplay)", path, sizeof(path)))
        return D_O_K;

    if(!strchr(get_filename(path), '.') && strlen(path) + 8 < sizeof(path))
        strcat(strcat(path, "."), ENDING);

    if(exists(path))
    {
        jwin_alert("Save Replay", get_filename(path), "is there already. Another file isn't replaced.", NULL, "O&K", NULL, 'o', 0, lfont);
        return D_O_K;
    }

    fflush(g_out);
    bool good = save_copy_file(g_file.c_str(), path);

    if(good)
        if(FILE *f = fopen(path, "ab"))
        {
            fprintf(f, "end %d\n", g_n);
            good = fclose(f) == 0;
        }

    if(!good)
        jwin_alert("Save Replay", get_filename(path), "could not be written.", NULL, "O&K", NULL, 'o', 0, lfont);

    return D_O_K;
}

int onReplayFrames()
{
    g_frames = !g_frames;

    if(g_frames)
        jwin_alert("Snapshot All Frames", "While a replay runs, every picture of it is saved", "in a folder beside it. This takes a lot of room.", NULL,
                   "O&K", NULL, 'o', 0, lfont);

    return D_O_K;
}

void zc_session_menu_state(bool &record_new, bool &frames, bool &can_stop, bool &can_save)
{
    record_new = get_config_int("zeldadx", "replay_new_saves", 0) != 0;
    frames = g_frames;
    can_stop = g_mode != MODE_OFF;
    can_save = g_mode == MODE_RECORD;
}

bool zc_session_play_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    char head[8] = "";

    if(!f)
        return false;

    const bool ours = fread(head, 1, 7, f) == 7 && !memcmp(head, "zcplay ", 7);
    fclose(f);

    if(!ours)
        return false;

    if(!load_replay(path, false))
    {
        fprintf(stderr, "replay: %s can't be played (see allegro.log)\n", path);
        exit(2);
    }

    g_file = path;
    g_switch = true;
    return true;
}

bool zc_session_from_switch()
{
    return g_switch;
}
