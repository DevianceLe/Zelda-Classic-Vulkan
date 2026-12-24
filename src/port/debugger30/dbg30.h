// The script debugger for 3.0 quests (upstream's zc/debugger): what the game's script engine and
// the debugger know of each other. The engine's side is port/game/q30_scripts_debug.h; the
// debugger is built apart from the game (C++20, with upstream's own debug data reader and
// expression evaluator from port/zscript30), so this header takes nothing from either.
//
// Everything here is for the game thread. The window is drawn on the platform thread
// (dbg30_window.cpp): it reads the debugger's state under the UI lock and changes nothing itself.

#ifndef ZC_DBG30_H
#define ZC_DBG30_H

#include <stddef.h>
#include <string>
#include <vector>

namespace dbg30
{

typedef const void *ScriptId;       // a script that is running or waits for a later frame; NULL: none

struct RunningScript
{
    ScriptId id;
    std::string name;
    int sprite;                     // the uid of the sprite it belongs to, 0: none
};

// what an untyped array's element or an object is (upstream's script_object_type)
enum { KIND_NONE, KIND_BITMAP, KIND_DIR, KIND_FILE, KIND_PALDATA, KIND_RNG, KIND_STACK, KIND_WEBSOCKET, KIND_OBJECT,
       KIND_ARRAY, KIND_UNTYPED, KIND_WEAPONDATA };

struct Host
{
    virtual ~Host() {}

    // the scripts
    virtual void running(std::vector<RunningScript> &list) = 0;
    virtual ScriptId current() = 0;                                     // whose command runs now
    virtual bool calls(ScriptId id, std::vector<unsigned> &pcs) = 0;    // where it is, the innermost call first
    virtual int depth(ScriptId id) = 0;                                 // how many calls deep
    // (frame: 0 is the innermost call)
    virtual int read_stack(ScriptId id, int frame, int offset) = 0;
    virtual void write_stack(ScriptId id, int frame, int offset, int value) = 0;
    virtual int this_of(ScriptId id, int frame) = 0;
    virtual int read_instance(ScriptId id, int index) = 0;
    virtual void write_instance(ScriptId id, int index, int value) = 0;

    // values
    virtual int read_global(int index) = 0;
    virtual void write_global(int index, int value) = 0;
    virtual int get_reg(int reg) = 0;
    virtual void set_reg(int reg, int value) = 0;
    virtual int array_size(int ptr) = 0;                                // -1: no such array
    virtual bool array_get(int ptr, int index, int &value, int &kind) = 0;
    virtual bool array_set(int ptr, int index, int value, int kind) = 0;
    virtual int internal_array(int reg, int ref_reg, int ref) = 0;      // npc->Misc[] and its like
    virtual int new_array(const std::vector<int> &values) = 0;
    virtual bool field_get(int object, int index, int &value) = 0;      // a class's object
    virtual bool field_set(int object, int index, int value) = 0;
    virtual int class_pc(int object) = 0;                               // a place in its constructor; 0: no such object
    virtual void ref(int id, bool more) = 0;

    // Runs a function of the quest's scripts to its end. False: `error` says why it didn't.
    virtual bool call(unsigned pc, int this_reg, int this_value, const std::vector<int> &args, int &result, std::string &error) = 0;
    virtual void quiet(bool on) = 0;                                    // script errors aren't logged

    // the rest
    virtual std::string quest() = 0;                                    // the quest's file name
    virtual std::string settings_file() = 0;
    virtual bool picture(int bitmap, int &w, int &h, std::vector<unsigned> &rgba) = 0;  // a script's bitmap; false: there is none
    virtual void highlight(int sprite) = 0;                             // stopped: shows where a sprite is; 0: none
    virtual void rest() = 0;                                            // stopped: let a little time pass
    virtual bool leaving() = 0;                                         // the game is being quit
};

// The quest's debug data (its scripts section's last part), kept as it is until something needs
// it. n = 0: it has none.
void load(const unsigned char *data, size_t n);
bool has_data();

// "\n  at scripts/npcs.zs:120\n  at ..." for the log; empty without debug data.
std::string trace(Host &host, ScriptId id);

bool open(Host *host);              // false: this system can't show its window
void close();
bool is_open();
bool wants_commands();              // it is open and the quest has debug data: before_command() is needed

void before_command(unsigned pc);   // stops there while the user looks around
void script_starts();
void script_error();                // one is about to be logged
void print(const std::string &text, bool error);
void frame();                       // once a frame, and in the menus
bool state_asked();                 // since the last call, the user asked to go on, to stop or for a step

} // namespace dbg30

#endif
