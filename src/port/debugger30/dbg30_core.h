// The debugger itself (upstream's zc/debugger/debugger.*): its state, and what the window asks of it.
//
// Two threads meet here. The game's changes the state, always under the UI lock; the window
// (platform thread) reads it under the same lock, and asks for anything that needs the script
// engine or the debug data's lookups (they keep caches) through ask(), which the game thread
// answers in serve(). What only the window cares for (Look) is the window's to change.

#ifndef ZC_DBG30_CORE_H
#define ZC_DBG30_CORE_H

#include "dbg30.h"
#include "dbg30_data.h"

#include <atomic>
#include <chrono>
#include <deque>

namespace dbg30
{

struct CallFrame
{
	int file = -1;                  // in the debug data's source files
	int line = 0;
	pc_t pc = 0;
	std::string function;
	std::string extra;              // "... (x20)" for calls left out
	int depth = -1;                 // which call it is, 0 the innermost; -1: none

	std::string where(bool whole_path) const;
};

typedef std::vector<CallFrame> Trace;

struct Var
{
	int id = 0;
	DebugValue value{};
	std::string name, text;
	const DebugSymbol *symbol = nullptr;
	bool is_text = false;           // a string
	bool bad = false;               // it couldn't be read
	bool synthetic = false;         // the part an object has from its parent class
	bool expandable = false;
	bool filled = false;            // its children are here
	std::vector<Var> children;
};

struct VarGroup
{
	const char *label;
	std::vector<Var> vars;
};

struct Watch
{
	std::string expr;               // empty: a value kept as it was found
	std::string label;
	DebugValue value{};
};

struct ConsoleLine
{
	std::string body;
	bool error = false;
	bool asked = false;             // what the user typed
	std::shared_ptr<Trace> trace;
	std::shared_ptr<Var> var;
};

struct Break
{
	bool on = true;
	// on a line
	int file = -1;
	int line = 0;
	std::vector<pc_t> pcs;
	// as an expression's value changes
	std::string expr;
	std::shared_ptr<ExprNode> parsed;
	std::optional<int32_t> last;
	std::optional<std::string> last_text;
	std::string last_shown;
	struct Owner                    // whose variables the last value came from: others' aren't compared
	{
		ScriptId stack = nullptr;
		int depth = 0;
		ScriptId script = nullptr;
		std::optional<int> object;

		bool operator==(const Owner &) const = default;
	} owner;
	// while the script is stopped because of it
	std::string now, before;
	std::chrono::steady_clock::time_point hit;
};

struct TextOptions
{
	bool newlines = false, elide_arrays = false, exclude_deprecated = false, compact = false, elide_zero = false;
};

class Vm : public VMInterface
{
public:
	Host *host = nullptr;
	ScriptId script = nullptr;
	int frame = 0;
	bool quiet = true;

	int32_t readStack(int32_t offset) override;
	int32_t readGlobal(int32_t idx) override;
	int32_t readScript(int32_t idx) override;
	int32_t readRegister(int32_t id) override;
	std::optional<DebugValue> readObjectMember(DebugValue object, const DebugSymbol *sym) override;
	std::optional<std::vector<DebugValue>> readArray(DebugValue array) override;
	std::optional<DebugValue> readArrayElement(DebugValue array, int index) override;
	std::optional<int32_t> readArraySize(DebugValue array) override;
	std::optional<std::string> readString(int32_t string_ptr) override;
	void writeGlobal(int32_t offset, int32_t value) override;
	void writeScript(int32_t offset, int32_t value) override;
	void writeStack(int32_t offset, int32_t value) override;
	void writeRegister(int32_t offset, int32_t value) override;
	bool writeObjectMember(DebugValue object, const DebugSymbol *sym, DebugValue value) override;
	bool writeArrayElement(DebugValue array, int32_t index, DebugValue value) override;
	void decreaseObjectReference(DebugValue value, const DebugSymbol *sym) override;
	void increaseObjectReference(DebugValue value, const DebugSymbol *sym) override;
	expected<int32_t, std::string> executeSandboxed(pc_t start_pc, int this_zasm_var, int this_raw_value, const std::vector<int32_t> &args) override;
	DebugValue createArray(std::vector<int32_t> args, const DebugType *array_type) override;
	DebugValue createString(const std::string &str) override;
	int32_t getThisPointer() override;
};

enum State { PLAYING, PAUSED, PLAY_UNTIL, STEP_OVER, STEP_INTO, STEP_OUT };

// What the window alone changes (under the lock all the same: a stop shows its line).
struct Look
{
	int file = -1;                  // the source shown
	int go_line = 0;                // scroll there (0: no)
	int palette = 0;
	std::vector<std::string> typed; // the console's
};

struct Core
{
	Host *host = nullptr;
	Vm vm;
	std::string quest;              // whose settings are in use
	bool started = false;

	std::atomic<int> target{PLAYING};
	State state = PLAYING;
	Look look;

	std::vector<RunningScript> scripts;
	int script = -1;                // the one looked at, while stopped
	ScriptId stopped_in = nullptr;
	Trace trace;
	bool has_trace = false;
	int frame = 0;                  // the row of `trace` looked at
	const DebugScope *scope = nullptr;

	std::vector<VarGroup> groups;
	std::vector<Watch> watches;
	std::vector<Var> watch_vars;
	int next_id = 1;
	int version = 0;                // of the variables

	std::vector<Break> breaks;
	std::vector<bool> stops;        // by command: a line's break is there
	bool any_value_break = false;
	bool on_new_script = false, on_error = false;

	std::deque<ConsoleLine> console;
	int console_serial = 0;
	std::string partial;            // what scripts printed of a line so far

	std::string tip_key, tip_text;  // what the pointer is over: `key` as asked, `text` when known
	int tip_version = -1;
	int tip_sprite = 0;             // the value is a sprite: its number
	int tip_w = 0, tip_h = 0;       // ... or a bitmap: its picture
	std::vector<unsigned> tip_picture;
	int highlight = 0;              // the sprite the pointer is over (set by the window)
	std::atomic<bool> state_asked{false};

	std::vector<std::vector<bool>> code_lines;      // by file: the lines a break can be on

	// stepping
	ScriptId last_script = nullptr;
	int last_file = -1, last_line = 0, last_depth = 0;
	pc_t until = 0;
	std::chrono::steady_clock::time_point refreshed;

	std::vector<std::function<void()>> asked;

	// ---- for the window (under the lock)
	void ask(std::function<void()> what) { asked.push_back(std::move(what)); }
	Var *find_var(int id);
	bool has_value_break(const std::string &expr) const;
	int watch_of(const std::string &expr) const;

	// ---- game thread
	void start();                   // for the quest as it is now
	void clear();
	void settings_load();
	void settings_save();

	void serve();
	void command(pc_t pc);
	void every_frame();
	void set_state(State s);
	void refresh_scripts();
	void look_at_script(int index);
	void look_at_frame(int row);
	void update_variables();
	void update_watches();
	void fill(int id);
	void tip(const std::string &key, const std::string &expr, int var_id);
	void evaluate_typed(const std::string &expr);
	void reveal(int var_id);
	void place_break(int file, int line, bool on);

	void toggle_line(int file, int line);
	void enable_line(int file, int line, bool on);
	void remove_break(size_t index);
	void add_value_break(const std::string &expr, bool on = true);
	void breaks_changed();
	bool check_values(pc_t pc);

	void say(std::string text, bool error, bool with_trace);
	void printed(const std::string &text, bool error);
	void add_line(ConsoleLine line);

	expected<DebugValue, std::string> evaluate(const std::string &expr, bool quiet);
	Var make_var(const std::string &name, DebugValue value);
	std::vector<Var> children_of(const Var &var);
	void refill(const std::vector<Var> &old, std::vector<Var> &now);
	std::string summary(DebugValue value);
	std::string full(DebugValue value, TextOptions opts = {});
	std::string tooltip(DebugValue value);

private:
	struct Printing;
	std::string full(DebugValue value, TextOptions opts, int depth, Printing &state);
};

extern Core *g_core;                // while it is open
DebugData &debug();                 // read from the quest's bytes as it is first needed
bool make_trace(Host &host, ScriptId id, Trace &trace);

void draw_window(void *);           // dbg30_window.cpp
void draw_paused(void *);           // ... a note in the game's window
void window_closed();

struct Locked
{
	Locked();
	~Locked();
};

} // namespace dbg30

#endif
