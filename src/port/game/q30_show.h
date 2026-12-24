// The player's "Show" cheats for 2.55 and 3.0 quests: 3.0's walkability and effect squares, the reach of
// Proximity triggers, how the view follows Link, and the trigger log (q30_show.cpp). 2.53's quests keep
// 2.53's walkability (maps.cpp).
#ifndef Q30_SHOW_H
#define Q30_SHOW_H

#include <string>

struct BITMAP;
struct mapscr;

extern bool show_effectflags, show_trigger_prox, show_trigger_log, show_viewport_follow;

int q30_show_opacity();                 // of what they draw, 0 to 255 (zc.cfg [zc] debug_info_opacity)
void q30_show_set_opacity(int v);

void q30_show_draw(BITMAP *dest);       // over the finished playing field
// A screen of a scroll, its upper left corner at -x, -y; old: the one that leaves
void q30_show_scroll(BITMAP *dest, const mapscr *scr, bool old, int x, int y);
void q30_show_text(BITMAP *dest);       // the trigger log's last lines
void q30_show_forget();                 // a game starts: all off

// ---- the trigger log: what each combo trigger did, and why one did not fire -------------------------
// It goes to allegro.log and the debug console, the last lines also to the screen.

struct Q30TrigAt                        // which trigger, and where
{
    int screen, layer, pos, ffc;        // layer 0 to 6 and pos, or ffc (else -1)
    int x, y, w, h;                     // its combo, in region pixels
    int combo, index;
    std::string label;
};

enum Q30TrigEnd
{
    Q30TL_NOTHING,                      // nothing worth a line
    Q30TL_FIRED,
    Q30TL_WEAPON_EFFECTS,               // only its weapon effects
    Q30TL_REAPPLIED,                    // its state was set already
    Q30TL_FAILED,                       // a condition
    Q30TL_TYPE_FAILED,                  // its combo type's effect
    Q30TL_COOLDOWN
};

struct Q30TrigRun                       // a trigger while it runs: its line comes before those of the ones it sets off
{
    int slot;
    std::string cause;
    const std::string *outer;
};

void q30_triglog_begin(Q30TrigRun &r);
// weapon: what set it off (its id), or -1. reason and detail: the condition, for Q30TL_FAILED.
void q30_triglog_end(const Q30TrigRun &r, const Q30TrigAt &at, int weapon, Q30TrigEnd end, const char *reason, const std::string &detail);
void q30_triglog_note(const Q30TrigAt &at, int weapon, const std::string &text);    // something about one that did not run
void q30_triglog_group(int group, int count, const std::string &waits);             // a trigger group's count
void q30_triglog_frame();                                                           // a new frame of the game begins
std::string q30_text(const char *format, ...);

// What sets off the triggers run while it is there ("Copycat 3")
class Q30TrigCause
{
    bool on;
    std::string name;
    const std::string *outer;
    void begin();
    Q30TrigCause(const Q30TrigCause &);
    Q30TrigCause &operator=(const Q30TrigCause &);

public:
    explicit Q30TrigCause(const char *n) : on(show_trigger_log && n && *n), outer(NULL) { if(on) { name = n; begin(); } }
    explicit Q30TrigCause(const std::string &n) : on(show_trigger_log && !n.empty()), outer(NULL) { if(on) { name = n; begin(); } }
    ~Q30TrigCause();
};

#endif
