// The debugger itself: see dbg30_core.h. The rules for stepping, breakpoints and how values are
// written out follow upstream's zc/debugger/debugger.cpp.

#include "dbg30_core.h"

#include <cstdio>
#include <iterator>

#include "zcport/ui.h"

namespace dbg30
{

Core *g_core = nullptr;

Locked::Locked() { zcui::lock(); }
Locked::~Locked() { zcui::unlock(); }

// ---------------------------------------------------------------------------
// the quest's debug data
// ---------------------------------------------------------------------------

namespace
{

std::vector<byte> g_bytes;
bool g_decoded = false;
DebugData g_data;
Host *g_host = nullptr;
int paused_layer = 0;

bool g_quiet = false;

struct Quiet
{
	Host *host;
	bool was;
	Quiet(Host *h, bool on) : host(h), was(g_quiet) { host->quiet(g_quiet = on); }
	~Quiet() { host->quiet(g_quiet = was); }
};

std::string file_name(const std::string &path)
{
	return path.substr(path.find_last_of("/\\") + 1);
}

// The classes whose one object is named by 0: their null is -1 (upstream's GetClassNullValue).
int null_of(std::string_view name)
{
	static const char *const single[] = { "musicdata", "Audio", "Debug", "FileSystem", "Game", "Graphics", "hero", "Input",
	                                      "Region", "screendata", "Text", "Viewport", "ZInfo" };

	for (const char *s : single)
		if (name == s)
			return -1;

	return 0;
}

bool is_null(int value, std::string_view name)
{
	return (value == 0 || value == -1) && value == null_of(name);
}

const DebugScope *scope_of_class(const DebugType *type)
{
	return &debug().scopes[type->extra];
}

// Whether a class is one of the quest's own; the engine's have registers for members.
bool is_user_class(const DebugType *type)
{
	type = type->asNonConst(debug());

	if (type->tag != TYPE_CLASS)
		return false;

	for (const DebugScope *scope = scope_of_class(type);; scope = &debug().scopes[scope->inheritance_index])
	{
		for (auto symbol : debug().getChildSymbols(scope))
			if (symbol->storage == LOC_REGISTER)
				return false;

		if (scope->inheritance_index == -1)
			return true;
	}
}

const char *const kind_names[] = { "", "bitmap", "directory", "file", "paldata", "randgen", "stack", "websocket" };

const DebugType *type_of_element(Host &host, int kind, int value, const DebugType *array_type)
{
	const DebugType *untyped = &BasicTypes[TYPE_UNTYPED];
	std::string name;

	if (kind == KIND_OBJECT)
	{
		const int pc = host.class_pc(value);
		const DebugScope *scope = pc ? debug().resolveClassScope(pc) : nullptr;
		const DebugType *type = scope ? debug().getType(scope) : nullptr;
		return type ? type : untyped;
	}

	if (kind == KIND_ARRAY)
		return array_type;
	if (kind > KIND_NONE && kind <= KIND_WEBSOCKET)
		name = kind_names[kind];
	else if (kind == KIND_WEAPONDATA)
		name = "weapondata";
	else
		return untyped;

	for (auto &type : debug().types)
		if (type.tag == TYPE_CLASS && debug().getTypeName(&type) == name)
			return &type;

	return untyped;
}

int kind_of(Host &host, DebugValue value)
{
	if (value.type->isArray(debug()))
		return KIND_ARRAY;

	const std::string name = debug().getTypeName(value.type->asNonConst(debug()));

	for (int n = 1; n <= KIND_WEBSOCKET; ++n)
		if (name == kind_names[n])
			return n;

	if (name == "weapondata")
		return KIND_WEAPONDATA;

	return is_user_class(value.type) && host.class_pc(value.raw_value) ? KIND_OBJECT : KIND_NONE;
}

const DebugScope *function_of(const DebugScope *scope)
{
	while (scope && scope->tag != TAG_FUNCTION)
		scope = scope->parent_index != -1 ? &debug().scopes[scope->parent_index] : nullptr;

	return scope;
}

std::vector<std::string> split(const std::string &s, char at)
{
	std::vector<std::string> parts;
	size_t from = 0;

	while (from <= s.size() && !s.empty())
	{
		const size_t to = s.find(at, from);

		if (to == std::string::npos)
		{
			parts.push_back(s.substr(from));
			break;
		}

		parts.push_back(s.substr(from, to - from));
		from = to + 1;
	}

	return parts;
}

std::string joined(const std::vector<std::string> &parts, size_t from, const char *with)
{
	std::string s;

	for (size_t n = from; n < parts.size(); ++n)
		s += (n > from ? with : "") + parts[n];

	return s;
}

// ---- the settings: "[section]" and "name = value" lines, a section for each quest
typedef std::map<std::string, std::map<std::string, std::string>> Settings;

Settings read_settings(const std::string &path)
{
	Settings all;
	std::string section, text;

	if (FILE *f = std::fopen(path.c_str(), "rb"))
	{
		char buf[4096];
		size_t n;

		while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
			text.append(buf, n);

		std::fclose(f);
	}

	for (std::string line : split(text, '\n'))
	{
		if (!line.empty() && line.back() == '\r')
			line.pop_back();

		if (line.size() > 2 && line[0] == '[' && line.back() == ']')
			section = line.substr(1, line.size() - 2);
		else if (const size_t eq = line.find(" = "); eq != std::string::npos)
			all[section][line.substr(0, eq)] = line.substr(eq + 3);
	}

	return all;
}

void write_settings(const std::string &path, const Settings &all)
{
	FILE *f = std::fopen(path.c_str(), "wb");

	if (!f)
		return;

	for (auto &[section, values] : all)
	{
		fmt::print(f, "[{}]\n", section);

		for (auto &[name, value] : values)
			if (!value.empty())
				fmt::print(f, "{} = {}\n", name, value);

		fmt::print(f, "\n");
	}

	std::fclose(f);
}

} // namespace

DebugData &debug()
{
	if (!g_decoded)
	{
		g_decoded = true;
		g_data = DebugData();

		if (!g_bytes.empty())
			if (auto data = DebugData::decode(g_bytes))
				g_data = std::move(*data);

		g_bytes.clear();
		g_bytes.shrink_to_fit();
	}

	return g_data;
}

void load(const unsigned char *data, size_t n)
{
	if (g_core)
	{
		g_core->settings_save();
		Locked lock;
		g_core->clear();
		g_core->started = false;
	}

	Locked lock;        // (the window reads the old data's names and sources)
	g_bytes.assign(data, data + n);
	g_data = DebugData();
	g_decoded = false;
}

bool has_data()
{
	return (g_decoded || !g_bytes.empty()) && debug().exists() && !debug().scopes.empty();
}

// ---------------------------------------------------------------------------
// where a script is
// ---------------------------------------------------------------------------

std::string CallFrame::where(bool whole_path) const
{
	if (file < 0)
		return extra;

	const std::string &path = debug().source_files[file].path;
	return fmt::format("{}:{}", whole_path ? path : file_name(path), line);
}

bool make_trace(Host &host, ScriptId id, Trace &trace)
{
	trace.clear();
	std::vector<unsigned> pcs;

	if (!id || !has_data() || !host.calls(id, pcs))
		return false;

	DebugData &data = debug();
	int same = 0;

	for (size_t i = 0; i < pcs.size(); ++i)
	{
		const pc_t pc = pcs[i];
		same = i && pcs[i - 1] == pc ? same + 1 : 1;
		const auto [source, line] = data.resolveLocationSourceFile(pc);

		if (source && line > 0)
		{
			const DebugScope *scope = data.resolveFunctionScope(pc);
			CallFrame frame;
			frame.file = data.getSourceFileIndex(source);
			frame.line = line;
			frame.pc = pc;
			frame.function = scope ? data.getFullScopeName(scope) : "?";
			frame.depth = (int)i;
			trace.push_back(frame);
		}

		// a function that calls itself: twice, then how many more
		if (same == 2)
		{
			size_t j = i + 1;

			while (j < pcs.size() && pcs[j] == pc)
				++j;

			if (const size_t more = j - i - 1)
			{
				CallFrame frame;
				frame.extra = fmt::format("  ... (x{})", more);
				trace.push_back(frame);
				i = j - 1;
			}
		}
	}

	return !trace.empty();
}

std::string trace(Host &host, ScriptId id)
{
	Trace t;
	std::string s;

	if (make_trace(host, id, t))
		for (auto &frame : t)
			s += "\n  at " + frame.where(true);

	return s;
}

// ---------------------------------------------------------------------------
// the evaluator's way into the engine
// ---------------------------------------------------------------------------

int32_t Vm::readStack(int32_t offset) { return script ? host->read_stack(script, frame, offset) : 0; }
int32_t Vm::readGlobal(int32_t idx) { return host->read_global(idx); }
int32_t Vm::readScript(int32_t idx) { return script ? host->read_instance(script, idx) : 0; }
int32_t Vm::readRegister(int32_t id) { return id == THIS_REGISTER ? getThisPointer() : host->get_reg(id); }
int32_t Vm::getThisPointer() { return script ? host->this_of(script, frame) : 0; }
void Vm::writeGlobal(int32_t offset, int32_t value) { host->write_global(offset, value); }
void Vm::writeRegister(int32_t offset, int32_t value) { host->set_reg(offset, value); }

void Vm::writeScript(int32_t offset, int32_t value)
{
	if (script)
		host->write_instance(script, offset, value);
}

void Vm::writeStack(int32_t offset, int32_t value)
{
	if (script)
		host->write_stack(script, frame, offset, value);
}

std::optional<DebugValue> Vm::readObjectMember(DebugValue object, const DebugSymbol *sym)
{
	std::optional<int> raw;

	if (sym->storage == LOC_REGISTER)
	{
		const int ref = ref_register_of(sym->offset);

		if (debug().getType(sym->type_id)->asNonConst(debug())->isArray(debug()))
			raw = host->internal_array(sym->offset, ref, object.raw_value);
		else if (ref)
		{
			const int before = host->get_reg(ref);
			host->set_reg(ref, object.raw_value);
			raw = host->get_reg(sym->offset);
			host->set_reg(ref, before);
		}
		else
			raw = host->get_reg(sym->offset);
	}
	else if (sym->storage == LOC_CLASS)
	{
		int value;

		if (host->field_get(object.raw_value, sym->offset, value))
			raw = value;
	}

	if (!raw)
		return std::nullopt;

	return DebugValue{*raw, debug().getType(sym->type_id), true};
}

bool Vm::writeObjectMember(DebugValue object, const DebugSymbol *sym, DebugValue value)
{
	if (sym->storage == LOC_CLASS)
		return host->field_set(object.raw_value, sym->offset, value.raw_value);

	if (sym->storage != LOC_REGISTER || debug().getType(sym->type_id)->asNonConst(debug())->isArray(debug()))
		return false;

	if (const int ref = ref_register_of(sym->offset))
	{
		const int before = host->get_reg(ref);
		host->set_reg(ref, object.raw_value);
		host->set_reg(sym->offset, value.raw_value);
		host->set_reg(ref, before);
	}
	else
		host->set_reg(sym->offset, value.raw_value);

	return true;
}

std::optional<int32_t> Vm::readArraySize(DebugValue array)
{
	const int n = host->array_size(array.raw_value);
	return n < 0 ? std::nullopt : std::optional<int32_t>(n);
}

std::optional<DebugValue> Vm::readArrayElement(DebugValue array, int index)
{
	const int n = host->array_size(array.raw_value);

	if (index < 0)
		index += n;

	int value, kind;

	if (index < 0 || index >= n || !host->array_get(array.raw_value, index, value, kind))
		return std::nullopt;

	const DebugType *type = debug().getType(array.type->extra);

	if (type->isUntyped(debug()))
		type = type_of_element(*host, kind, value, array.type);

	return DebugValue{value, type, false};
}

std::optional<std::vector<DebugValue>> Vm::readArray(DebugValue array)
{
	const int n = host->array_size(array.raw_value);

	if (n < 0)
		return std::nullopt;

	std::vector<DebugValue> all;
	all.reserve(n);

	for (int i = 0; i < n; ++i)
	{
		auto value = readArrayElement(array, i);
		all.push_back(value ? *value : DebugValue{0, debug().getType(array.type->extra), false});
	}

	return all;
}

bool Vm::writeArrayElement(DebugValue array, int32_t index, DebugValue value)
{
	const int n = host->array_size(array.raw_value);

	if (index < 0)
		index += n;

	return index >= 0 && index < n && host->array_set(array.raw_value, index, value.raw_value, kind_of(*host, value));
}

std::optional<std::string> Vm::readString(int32_t ptr)
{
	const int n = host->array_size(ptr);

	if (n < 0)
		return std::nullopt;

	std::string s;

	for (int i = 0; i < n; ++i)
	{
		int value, kind;

		if (!host->array_get(ptr, i, value, kind) || !(value / 10000))
			break;

		s += (char)(value / 10000);
	}

	return s;
}

void Vm::decreaseObjectReference(DebugValue value, const DebugSymbol *) { host->ref(value.raw_value, false); }
void Vm::increaseObjectReference(DebugValue value, const DebugSymbol *) { host->ref(value.raw_value, true); }

expected<int32_t, std::string> Vm::executeSandboxed(pc_t start_pc, int this_zasm_var, int this_raw_value, const std::vector<int32_t> &args)
{
	int result = 0;
	std::string error;

	if (!host->call(start_pc, this_zasm_var, this_raw_value, args, result, error))
		return make_unexpected(error);

	return result;
}

DebugValue Vm::createArray(std::vector<int32_t> args, const DebugType *array_type)
{
	return DebugValue{host->new_array(args), array_type, false};
}

DebugValue Vm::createString(const std::string &str)
{
	for (auto &type : debug().types)
	{
		if (type.tag != TYPE_ARRAY || type.extra != TYPE_CHAR32)
			continue;

		std::vector<int> chars;

		for (char c : str)
			chars.push_back((unsigned char)c * 10000);

		chars.push_back(0);
		return DebugValue{host->new_array(chars), &type, false};
	}

	throw std::runtime_error("The quest's scripts have no strings");
}

// ---------------------------------------------------------------------------
// values as text
// ---------------------------------------------------------------------------

std::string Core::summary(DebugValue value)
{
	DebugData &data = debug();
	const DebugType *type = value.type = value.type->asNonConst(data);
	const int raw = value.raw_value;

	if (type->isVoid(data))
		return "";
	if (type->isBool(data))
		return raw ? "true" : "false";
	if (type->isLong(data))
		return fmt::format("{}L", raw);

	if (type->isFixed(data))
	{
		const int64_t v = raw, a = v < 0 ? -v : v;
		return fmt::format("{}{}.{:04}", v < 0 ? "-" : "", a / FIXED_ONE, a % FIXED_ONE);
	}

	if (type->isEnum(data))
	{
		const DebugScope *scope = scope_of_class(type);
		const auto symbols = data.getChildSymbols(scope);
		const bool fixed = !type->isLongValued(data);

		if (type->tag == TYPE_BITFLAGS && (!fixed || raw % FIXED_ONE == 0))
		{
			std::string s;
			// (divided while still signed: a negative value keeps its bits)
			uint32_t left = fixed ? raw / FIXED_ONE : raw;

			for (auto symbol : symbols)
			{
				const uint32_t flag = fixed ? symbol->offset / FIXED_ONE : symbol->offset;

				if (!flag || (flag & (flag - 1)) || (left & flag) != flag)
					continue;

				s += (s.empty() ? "" : " | ") + symbol->name;
				left &= ~flag;
			}

			if (left)
				s += fmt::format("{}0x{:X}", s.empty() ? "" : " | ", left);

			return fmt::format("({}) {}", scope->name, s);
		}

		for (auto symbol : symbols)
			if (symbol->offset == raw)
				return fmt::format("({}) {}", scope->name, symbol->name);

		return fmt::format("({}) {}", scope->name, summary(DebugValue{raw, &BasicTypes[fixed ? TYPE_INT : TYPE_LONG], false}));
	}

	if (type->isString(data))
	{
		if (auto text = vm.readString(raw))
		{
			std::string s;

			for (char c : *text)
				s += c == '\n' ? std::string("\\n") : std::string(1, c);

			return "\"" + s + "\"";
		}

		return raw ? "invalid" : "null (String)";
	}

	if (type->isArray(data))
	{
		if (!raw)
			return "null (Array)";
		if (auto size = vm.readArraySize(value))
			return fmt::format("Array[{}]", *size);

		return "invalid (Array)";
	}

	if (type->isClass(data))
	{
		const std::string &name = scope_of_class(type)->name;
		return is_null(raw, name) ? fmt::format("null ({})", name) : name;
	}

	return fmt::format("{}", raw);
}

struct Core::Printing
{
	std::vector<std::pair<int, int>> within;    // (-1 for an array, else the class; which)
	int left = 2000;                            // how many more are written in full

	bool enter(std::pair<int, int> key)
	{
		if (std::find(within.begin(), within.end(), key) != within.end() || left-- <= 0)
			return false;

		within.push_back(key);
		return true;
	}
};

namespace
{
struct Leave
{
	std::vector<std::pair<int, int>> &within;
	~Leave() { within.pop_back(); }
};
}

std::string Core::full(DebugValue value, TextOptions opts)
{
	Printing state;
	return full(value, opts, 0, state);
}

std::string Core::tooltip(DebugValue value)
{
	DebugData &data = debug();
	TextOptions opts;
	opts.newlines = opts.elide_arrays = opts.exclude_deprecated = true;
	const DebugType *type = value.type->asNonConst(data);

	if (type->isArray(data))
		opts.elide_arrays = false;

	if (type->isClass(data))
	{
		int n = 0;

		for (const DebugScope *scope = scope_of_class(type);; scope = &data.scopes[scope->inheritance_index])
		{
			for (auto symbol : data.getChildSymbols(scope))
				n += !(symbol->flags & SYM_FLAG_DEPRECATED);

			if (scope->inheritance_index == -1)
				break;
		}

		opts.elide_zero = n > 20;
		opts.compact = n > 100;
	}

	return full(value, opts);
}

std::string Core::full(DebugValue value, TextOptions opts, int depth, Printing &state)
{
	DebugData &data = debug();
	const DebugType *type = value.type = value.type->asNonConst(data);
	const int raw = value.raw_value;
	const std::string indent((depth + 1) * 2, ' '), close(depth * 2, ' ');

	if (type->isString(data))
		return summary(value);

	if (type->isArray(data))
	{
		if (!raw)
			return "null (Array)";
		if (!state.enter({-1, raw}))
			return "...";

		Leave leave{state.within};
		const auto values = vm.readArray(value);

		if (!values)
			return "invalid (Array)";
		if (values->empty())
			return "{}";
		if (opts.elide_arrays)
			return summary(value);

		std::string s = "{";

		if (!opts.newlines)
		{
			for (size_t i = 0; i < values->size(); ++i)
				s += (i ? ", " : "") + full((*values)[i], opts, depth + 1, state);

			return s + "}";
		}

		// numbers share lines of up to 80 letters, anything else has a line each
		const DebugType *elem = (*values)[0].type->asNonConst(data);
		const bool simple = elem->isBool(data) || elem->isFixed(data) || elem->isLong(data) || elem->isUntyped(data);
		s += "\n" + indent;
		size_t column = indent.size();

		for (size_t i = 0; i < values->size(); ++i)
		{
			std::string item = full((*values)[i], opts, depth + 1, state);

			if (i + 1 < values->size())
				item += ", ";

			if (simple && column + item.size() > 80)
			{
				s += "\n" + indent;
				column = indent.size();
			}

			s += item;
			column += item.size();

			if (!simple && i + 1 < values->size())
				s += "\n" + indent;
		}

		return s + "\n" + close + "}";
	}

	if (!type->isClass(data) || type->isEnum(data))
		return summary(value);

	const DebugScope *top = scope_of_class(type);

	if (is_null(raw, top->name))
		return null_of(top->name) ? fmt::format("null ({})", null_of(top->name)) : "null";
	if (!state.enter({type->extra, raw}))
		return "...";

	Leave leave{state.within};
	std::vector<const DebugScope *> scopes;

	for (const DebugScope *scope = top;; scope = &data.scopes[scope->inheritance_index])
	{
		scopes.insert(scopes.begin(), scope);

		if (scope->inheritance_index == -1)
			break;
	}

	const auto is_zero = [&](DebugValue v) {
		const DebugType *t = v.type->asNonConst(data);

		if (t->isArray(data))
			return !v.raw_value || host->array_size(v.raw_value) == 0;
		if (t->isClass(data) && !t->isEnum(data))
			return is_null(v.raw_value, scope_of_class(t)->name);

		return v.raw_value == 0;
	};

	std::vector<std::string> fields;
	int zeros = 0;

	for (const DebugScope *scope : scopes)
	{
		for (auto symbol : data.getChildSymbols(scope))
		{
			if ((symbol->flags & SYM_FLAG_HIDDEN) || (opts.exclude_deprecated && (symbol->flags & SYM_FLAG_DEPRECATED)))
				continue;

			const auto v = vm.readObjectMember(value, symbol);

			if (!v)
				continue;

			if (opts.newlines && opts.elide_zero && is_zero(*v))
				++zeros;
			else
				fields.push_back(symbol->name + " = " + full(*v, opts, depth + 1, state));
		}
	}

	std::string s = top->name + " {";

	if (!opts.newlines)
		return s + joined(fields, 0, ", ") + "}";

	size_t column = 0;

	for (size_t i = 0; i < fields.size(); ++i)
	{
		const std::string item = fields[i] + (i + 1 < fields.size() ? "," : "");
		const bool lines = item.find('\n') != std::string::npos;

		if (!opts.compact || lines || !column || column + 1 + item.size() > 50)
		{
			s += "\n" + indent;
			column = indent.size();
		}
		else
		{
			s += " ";
			++column;
		}

		s += item;
		column = lines ? 0 : column + item.size();
	}

	if (zeros)
		s += "\n" + indent + fmt::format("... {} elided vars (0, false, null, or an empty array)", zeros);

	return s + "\n" + close + "}";
}

// ---------------------------------------------------------------------------
// variables
// ---------------------------------------------------------------------------

Var Core::make_var(const std::string &name, DebugValue value)
{
	DebugData &data = debug();
	value.type = value.type->asNonConst(data);
	Var var;
	var.id = next_id++;
	var.name = name;
	var.value = value;
	var.text = summary(value);
	var.is_text = value.type->isString(data);
	var.expandable = (value.type->tag == TYPE_ARRAY && value.type->extra != TYPE_CHAR32) || value.type->tag == TYPE_CLASS;

	if (var.expandable && is_null(value.raw_value, value.type->tag == TYPE_CLASS ? data.getTypeName(value.type) : ""))
		var.expandable = false;

	return var;
}

std::vector<Var> Core::children_of(const Var &var)
{
	DebugData &data = debug();
	std::vector<Var> all;

	if (var.value.type->tag == TYPE_ARRAY)
	{
		if (auto values = vm.readArray(var.value))
			for (size_t i = 0; i < values->size(); ++i)
				all.push_back(make_var(fmt::format("[{}]", i), (*values)[i]));
	}
	else if (var.value.type->tag == TYPE_CLASS)
	{
		const DebugScope *scope = scope_of_class(var.value.type);

		if (is_null(var.value.raw_value, scope->name))
			return all;

		if (scope->inheritance_index != -1)
		{
			const DebugScope *parent = &data.scopes[scope->inheritance_index];

			if (const DebugType *type = data.getTypeForScope(parent))
			{
				Var child = make_var(parent->name, DebugValue{var.value.raw_value, type, false});
				child.synthetic = child.expandable = true;
				all.push_back(child);
			}
		}

		for (auto symbol : data.getChildSymbols(scope))
		{
			if (symbol->flags & SYM_FLAG_HIDDEN)
				continue;

			if (auto v = vm.readObjectMember(var.value, symbol))
			{
				all.push_back(make_var(symbol->name, *v));
				all.back().symbol = symbol;
			}
		}
	}

	return all;
}

// What was opened before stays filled, with the values of now.
void Core::refill(const std::vector<Var> &old, std::vector<Var> &now)
{
	for (size_t i = 0; i < now.size(); ++i)
	{
		const Var *was = i < old.size() && old[i].name == now[i].name ? &old[i] : nullptr;

		for (size_t j = 0; !was && j < old.size(); ++j)
			if (old[j].name == now[i].name)
				was = &old[j];

		if (was && was->filled && now[i].expandable)
		{
			now[i].children = children_of(now[i]);
			now[i].filled = true;
			refill(was->children, now[i].children);
		}
	}
}

namespace
{
Var *find_in(std::vector<Var> &vars, int id)
{
	for (Var &var : vars)
	{
		if (var.id == id)
			return &var;
		if (Var *child = find_in(var.children, id))
			return child;
	}

	return nullptr;
}
}

Var *Core::find_var(int id)
{
	for (VarGroup &group : groups)
		if (Var *var = find_in(group.vars, id))
			return var;

	if (Var *var = find_in(watch_vars, id))
		return var;

	for (auto line = console.rbegin(); line != console.rend(); ++line)
	{
		if (!line->var)
			continue;
		if (line->var->id == id)
			return line->var.get();
		if (Var *var = find_in(line->var->children, id))
			return var;
	}

	return nullptr;
}

void Core::update_variables()
{
	if (!has_data())
		return;

	Quiet quiet(host, true);
	DebugData &data = debug();
	std::vector<VarGroup> now = { {"Local", {}}, {"Class", {}}, {"Script", {}}, {"Global", {}} };
	bool past_static = false;

	for (const DebugScope *s = scope; s;)
	{
		ExpressionEvaluator eval{data, s, vm};
		const int group = s->tag == TAG_CLASS ? 1 : s->tag == TAG_SCRIPT ? 2 :
		                  s->tag == TAG_ROOT || s->tag == TAG_FILE || s->tag == TAG_NAMESPACE ? 3 : 0;

		for (auto symbol : data.getChildSymbols(s))
		{
			if (symbol->flags & SYM_FLAG_HIDDEN)
				continue;

			// (a static function has no object to read them from)
			if (past_static && (symbol->storage == LOC_CLASS || symbol->storage == LOC_SCRIPT_INSTANCE))
				continue;

			Var var;

			try
			{
				var = make_var(symbol->name, eval.readSymbol(symbol));
			}
			catch (const std::exception &)
			{
				var = make_var(symbol->name, DebugValue{0, &BasicTypes[TYPE_VOID], false});
				var.text = "not available";
				var.bad = true;
			}

			var.symbol = symbol;

			if (symbol->storage == LOC_GLOBAL)
				var.name = data.getFullSymbolName(symbol);

			now[group].vars.push_back(std::move(var));
		}

		if (s->parent_index == -1 || s->tag == TAG_FILE)
			break;
		if (s->tag == TAG_FUNCTION && (s->flags & SCOPE_FLAG_STATIC_FN))
			past_static = true;

		s = &data.scopes[s->parent_index];
	}

	for (size_t g = 0; g < now.size() && g < groups.size(); ++g)
		refill(groups[g].vars, now[g].vars);

	{
		Locked lock;
		groups.swap(now);
		++version;
	}

	update_watches();
}

void Core::update_watches()
{
	Quiet quiet(host, true);
	std::vector<Var> now;

	for (Watch &watch : watches)
	{
		if (watch.expr.empty())
			now.push_back(make_var(watch.label, watch.value));
		else if (auto v = evaluate(watch.expr, true))
			now.push_back(make_var(watch.expr, *v));
		else
		{
			now.push_back(make_var(watch.expr, DebugValue{0, &BasicTypes[TYPE_VOID], false}));
			now.back().text = "not available";
			now.back().bad = true;
		}
	}

	refill(watch_vars, now);
	Locked lock;
	watch_vars.swap(now);
	++version;
}

void Core::fill(int id)
{
	Var *var = find_var(id);

	if (!var || var->filled || !var->expandable)
		return;

	Quiet quiet(host, true);
	std::vector<Var> children = children_of(*var);
	Locked lock;
	var->children.swap(children);
	var->filled = true;
}

expected<DebugValue, std::string> Core::evaluate(const std::string &expr, bool quiet)
{
	if (!has_data())
		return make_unexpected(std::string("This quest has no debug data"));

	Quiet q(host, quiet);
	ExpressionParser parser{expr};
	const auto node = parser.parseExpression();

	if (!node)
		return make_unexpected(node.error());

	try
	{
		ExpressionEvaluator eval{debug(), scope ? scope : &debug().scopes[0], vm};
		return eval.evaluate(node.value());
	}
	catch (const std::exception &e)
	{
		return make_unexpected(std::string(e.what()));
	}
}

void Core::evaluate_typed(const std::string &expr)
{
	ConsoleLine typed;
	typed.body = expr;
	typed.asked = true;
	add_line(std::move(typed));
	const auto value = evaluate(expr, false);
	ConsoleLine line;

	if (value)
	{
		Quiet quiet(host, true);
		TextOptions opts;
		opts.newlines = true;
		line.body = full(*value, opts);
		line.var = std::make_shared<Var>(make_var(expr, *value));

		if (line.body.empty())
			line.body = "(no value)";
	}
	else
	{
		line.body = value.error();
		line.error = true;
	}

	add_line(std::move(line));
	update_variables();         // (it may have changed something)
}

void Core::tip(const std::string &key, const std::string &expr, int var_id)
{
	std::string text;
	std::vector<unsigned> picture;
	int sprite = 0, w = 0, h = 0;
	{
		Quiet quiet(host, true);
		std::optional<DebugValue> value;

		if (var_id)
		{
			if (Var *var = find_var(var_id); var && !var->bad)
				value = var->value;
		}
		else if (auto result = evaluate(expr, true))
			value = *result;

		if (value)
		{
			DebugData &data = debug();
			const DebugType *type = value->type->asNonConst(data);
			text = tooltip(*value);

			if (type->tag == TYPE_CLASS)
			{
				const DebugScope *scope = &data.scopes[type->extra];

				while (scope->inheritance_index != -1)
					scope = &data.scopes[scope->inheritance_index];

				if (scope->name == "sprite")
					sprite = value->raw_value;
				else if (data.getTypeName(type) != "bitmap" || !host->picture(value->raw_value, w, h, picture))
					w = h = 0;
			}
		}
	}

	Locked lock;
	tip_sprite = sprite;
	tip_w = w;
	tip_h = h;
	tip_picture.swap(picture);
	tip_key = key;
	tip_text = text;
	tip_version = version;
}

void Core::reveal(int var_id)
{
	Var *var = find_var(var_id);

	if (!var || !var->symbol)
		return;

	const auto [source, line] = debug().getSymbolLocation(var->symbol);

	if (!source)
		return;

	Locked lock;
	look.file = debug().getSourceFileIndex(source);
	look.go_line = line;
}

bool Core::has_value_break(const std::string &expr) const
{
	return std::any_of(breaks.begin(), breaks.end(), [&](const Break &b) { return b.file < 0 && b.expr == expr; });
}

int Core::watch_of(const std::string &expr) const
{
	for (size_t i = 0; i < watches.size(); ++i)
		if (watches[i].expr == expr)
			return (int)i;

	return -1;
}

// ---------------------------------------------------------------------------
// the console
// ---------------------------------------------------------------------------

void Core::add_line(ConsoleLine line)
{
	while (!line.body.empty() && (line.body.back() == '\n' || line.body.back() == '\r'))
		line.body.pop_back();

	if (line.body.empty())
		return;

	Locked lock;
	console.push_back(std::move(line));
	++console_serial;

	while (console.size() > 20000)
		console.pop_front();
}

void Core::say(std::string text, bool error, bool with_trace)
{
	ConsoleLine line;
	line.body = std::move(text);
	line.error = error;

	if (with_trace)
	{
		Trace t;

		if (make_trace(*host, host->current(), t))
			line.trace = std::make_shared<Trace>(std::move(t));
	}

	add_line(std::move(line));
}

// What scripts print can come in parts; a line is shown when it is whole.
void Core::printed(const std::string &text, bool error)
{
	if (error)
	{
		if (!partial.empty())
			say(std::exchange(partial, std::string()), false, true);

		say(text, true, true);
		return;
	}

	partial += text;
	size_t end;

	while ((end = partial.find('\n')) != std::string::npos)
	{
		say(partial.substr(0, end), false, true);
		partial.erase(0, end + 1);
	}
}

// ---------------------------------------------------------------------------
// breakpoints
// ---------------------------------------------------------------------------

void Core::breaks_changed()
{
	std::vector<bool> now;
	any_value_break = false;

	for (Break &b : breaks)
	{
		if (b.file < 0)
		{
			if (b.on && b.parsed)
				any_value_break = true;
			else
			{
				// (switched on again it doesn't stop for a change from before)
				b.last.reset();
				b.last_text.reset();
			}

			continue;
		}

		if (!b.on)
			continue;

		for (pc_t pc : b.pcs)
		{
			if (pc >= now.size())
				now.resize(pc + 1);

			now[pc] = true;
		}
	}

	stops.swap(now);
}

void Core::place_break(int file, int line, bool on)
{
	if (file < 0 || file >= (int)debug().source_files.size())
		return;

	Break b;
	b.on = on;
	b.file = file;
	b.line = line;
	b.pcs = debug().resolveAllPcsFromSourceLocation(&debug().source_files[file], line);

	if (b.pcs.empty())
		return;

	Locked lock;
	size_t at = 0;

	while (at < breaks.size() && breaks[at].file >= 0 && std::make_pair(breaks[at].file, breaks[at].line) < std::make_pair(file, line))
		++at;

	breaks.insert(breaks.begin() + at, std::move(b));
	breaks_changed();
}

void Core::toggle_line(int file, int line)
{
	for (size_t i = 0; i < breaks.size(); ++i)
	{
		if (breaks[i].file == file && breaks[i].line == line)
		{
			remove_break(i);
			return;
		}
	}

	place_break(file, line, true);
}

void Core::enable_line(int file, int line, bool on)
{
	Locked lock;

	for (Break &b : breaks)
		if (b.file == file && b.line == line)
			b.on = on;

	breaks_changed();
}

void Core::remove_break(size_t index)
{
	if (index >= breaks.size())
		return;

	Locked lock;
	breaks.erase(breaks.begin() + index);
	breaks_changed();
}

void Core::add_value_break(const std::string &expr, bool on)
{
	if (expr.empty() || has_value_break(expr))
		return;

	Break b;
	b.on = on;
	b.expr = expr;
	ExpressionParser parser{expr};

	if (auto node = parser.parseExpression())
		b.parsed = node.value();

	Locked lock;
	breaks.push_back(std::move(b));
	breaks_changed();
}

// Whether an expression's value changed since the last command. One that means nothing here (a
// local variable of another function) is passed over; its last value is kept.
bool Core::check_values(pc_t pc)
{
	DebugData &data = debug();
	const DebugScope *at = data.resolveScope(pc);
	const DebugScope *function = function_of(at);

	// (a function's parameters can't be read until its first commands have run)
	if (function && pc < data.findFunctionPrologueEnd(function))
		return false;

	const ScriptId id = host->current();
	const int depth = host->depth(id);
	const ScriptId was_script = vm.script;
	const int was_frame = vm.frame;
	vm.script = id;
	vm.frame = 0;
	Quiet quiet(host, true);
	ExpressionEvaluator eval{data, at ? at : &data.scopes[0], vm};
	bool hit = false;

	for (Break &b : breaks)
	{
		if (b.file >= 0 || !b.on || !b.parsed)
			continue;

		// The call the last value's variables belonged to has returned: a later one has its own.
		if (b.owner.stack == id && depth < b.owner.depth)
		{
			b.last.reset();
			b.last_text.reset();
			b.owner = {};
		}

		DebugValue value{};
		eval.read_stack_variable = eval.read_script_variable = eval.read_this_object = false;

		try
		{
			value = eval.evaluate(b.parsed);
		}
		catch (const std::exception &)
		{
			continue;
		}

		Break::Owner owner;

		if (eval.read_stack_variable)
		{
			owner.stack = id;
			owner.depth = depth;
		}

		if (eval.read_script_variable)
			owner.script = id;
		if (eval.read_this_object)
			owner.object = vm.getThisPointer();

		const bool same = owner == b.owner;
		b.owner = owner;
		const DebugType *type = value.type->asNonConst(data);
		const bool whole = type->isArray(data) || type->isClass(data);
		std::string shown;
		bool changed;

		if (whole)
		{
			shown = full(value);
			changed = same && b.last_text && *b.last_text != shown;
			b.last_text = shown;
			b.last.reset();
		}
		else
		{
			changed = same && b.last && *b.last != value.raw_value;

			if (!changed && b.last && *b.last == value.raw_value)
				continue;               // (nothing new to write out)

			shown = summary(value);
			b.last = value.raw_value;
			b.last_text.reset();
		}

		if (shown.size() > 120)
			shown = shown.substr(0, 120) + "...";

		if (changed)
		{
			Locked lock;
			b.now = shown;
			b.before = b.last_shown;
			b.hit = std::chrono::steady_clock::now();
			hit = true;
		}

		b.last_shown = shown;
	}

	vm.script = was_script;
	vm.frame = was_frame;
	return hit;
}

// ---------------------------------------------------------------------------
// stopping and stepping
// ---------------------------------------------------------------------------

void Core::refresh_scripts()
{
	std::vector<RunningScript> list;
	host->running(list);
	Locked lock;
	scripts.swap(list);
	script = -1;
}

void Core::set_state(State s)
{
	const ScriptId id = s == PLAYING ? nullptr : host->current();

	if (s != PLAYING && !id)
		return;

	Trace t;
	const bool traced = id && make_trace(*host, id, t);
	{
		Locked lock;

		if (s != PAUSED && s != PLAY_UNTIL)
			for (Break &b : breaks)
			{
				b.now.clear();
				b.before.clear();
			}

		if (!traced && s != PAUSED)
			s = PLAYING;

		if ((state == PAUSED) != (s == PAUSED))
			zcui::request_redraw();     // (the note in the game's window)

		state = s;
		target = s;
		last_script = nullptr;
		last_file = -1;
		last_line = last_depth = 0;
		trace.clear();
		has_trace = false;
		frame = 0;
		scope = nullptr;
		script = -1;
		stopped_in = nullptr;
		vm.script = nullptr;
		vm.frame = 0;
		refreshed = {};
	}

	if (s == PLAYING)
		return;

	if (traced)
	{
		last_script = id;
		last_file = t.front().file;
		last_line = t.front().line;
		last_depth = host->depth(id);
	}

	if (s != PAUSED)
		return;

	std::vector<unsigned> pcs;
	host->calls(id, pcs);
	const pc_t pc = pcs.empty() ? 0 : pcs[0];
	const DebugScope *at = debug().resolveScope(pc);

	// At a function's first command it goes on until its parameters can be read.
	if (const DebugScope *function = function_of(at); function && pc == function->start_pc)
	{
		const pc_t end = debug().findFunctionPrologueEnd(function);

		if (end != pc)
		{
			until = end;
			state = PLAY_UNTIL;
			target = PLAY_UNTIL;
			return;
		}
	}

	refresh_scripts();
	{
		Locked lock;

		for (size_t i = 0; i < scripts.size(); ++i)
			if (scripts[i].id == id)
				script = (int)i;

		stopped_in = id;
		vm.script = id;
		trace.swap(t);
		has_trace = traced;
		scope = at;

		if (traced)
		{
			look.file = trace.front().file;
			look.go_line = trace.front().line;
		}
	}
	update_variables();
}

void Core::look_at_script(int index)
{
	if (state != PAUSED || index < 0 || index >= (int)scripts.size())
		return;

	const ScriptId id = scripts[index].id;
	Trace t;
	const bool traced = make_trace(*host, id, t);
	{
		Locked lock;
		script = index;
		trace.swap(t);
		has_trace = traced;
		frame = 0;
		vm.script = id;
		vm.frame = 0;
		scope = nullptr;

		if (traced && trace.front().file >= 0)
		{
			scope = debug().resolveScope(trace.front().pc);
			look.file = trace.front().file;
			look.go_line = trace.front().line;
		}
	}
	update_variables();
}

void Core::look_at_frame(int row)
{
	if (state != PAUSED || row < 0 || row >= (int)trace.size() || trace[row].depth < 0)
		return;

	{
		Locked lock;
		frame = row;
		vm.frame = trace[row].depth;
		scope = debug().resolveScope(trace[row].pc);
		look.file = trace[row].file;
		look.go_line = trace[row].line;
	}
	update_variables();
}

void Core::command(pc_t pc)
{
	const int want = target.load(std::memory_order_relaxed);

	if (want != state)
		set_state((State)want);

	if (state == PLAY_UNTIL)
	{
		if (pc != until)
			return;

		set_state(PAUSED);
	}
	else
	{
		// (both kinds are looked at, so that a changed value is noticed on a line that stops anyway)
		const bool value_hit = any_value_break && check_values(pc);
		const bool line_hit = pc < stops.size() && stops[pc];

		if (line_hit || value_hit)
		{
			if (line_hit)
			{
				Locked lock;

				for (Break &b : breaks)
					if (b.file >= 0 && b.on && std::find(b.pcs.begin(), b.pcs.end(), pc) != b.pcs.end())
						b.hit = std::chrono::steady_clock::now();
			}

			set_state(PAUSED);
		}
	}

	if ((state == STEP_OVER || state == STEP_INTO || state == STEP_OUT) && host->current() == last_script)
	{
		const int depth = host->depth(last_script);
		bool stop = false;

		if (state == STEP_OUT)
			stop = depth < last_depth;
		else if (state == STEP_INTO || depth <= last_depth)
		{
			const auto [source, line] = debug().resolveLocationSourceFile(pc);
			stop = (source ? debug().getSourceFileIndex(source) : -1) != last_file || line != last_line;
		}

		if (stop)
			set_state(PAUSED);
	}

	while (state == PAUSED)
	{
		if (host->leaving() || zcui::side_close_asked() || !zcui::side_is_open())
		{
			host->highlight(0);
			set_state(PLAYING);
			break;
		}

		serve();

		if (target != state)
		{
			host->highlight(0);
			set_state((State)target.load());
		}
		else
		{
			int sprite;
			{
				Locked lock;
				sprite = highlight;
			}
			host->highlight(sprite);
			host->rest();
		}
	}
}

void Core::serve()
{
	std::vector<std::function<void()>> list;
	{
		Locked lock;
		list.swap(asked);
	}

	for (auto &what : list)
		what();
}

void Core::every_frame()
{
	serve();

	if (!partial.empty())
		say(std::exchange(partial, std::string()), false, false);

	if (!has_data())
		return;

	// A step ends within the script it began in. If that has ended, it never will.
	if (state != PLAYING && state != PAUSED && target == state)
	{
		std::vector<RunningScript> list;
		host->running(list);

		if (std::none_of(list.begin(), list.end(), [&](const RunningScript &r) { return r.id == last_script; }))
			set_state(PLAYING);
	}

	const auto now = std::chrono::steady_clock::now();

	if (now - refreshed >= std::chrono::seconds(1))
	{
		refresh_scripts();
		update_variables();
		refreshed = now;
	}
}

// ---------------------------------------------------------------------------
// a quest's settings
// ---------------------------------------------------------------------------

// (under the lock)
void Core::clear()
{
	target = PLAYING;
	state = PLAYING;
	look.file = -1;
	look.go_line = 0;
	scripts.clear();
	script = -1;
	stopped_in = last_script = nullptr;
	trace.clear();
	has_trace = false;
	frame = 0;
	scope = nullptr;
	vm.script = nullptr;
	vm.frame = 0;
	groups.clear();
	watches.clear();
	watch_vars.clear();
	breaks.clear();
	stops.clear();
	any_value_break = false;
	console.clear();
	++console_serial;
	partial.clear();
	tip_key.clear();
	tip_text.clear();
	code_lines.clear();
	asked.clear();
	++version;
}

void Core::start()
{
	has_data();     // (unpacked now: the window reads it once `started` is set)
	{
		Locked lock;
		clear();
		started = true;
		quest = host->quest();
		vm.host = host;
	}

	if (!has_data())
	{
		say("NOTE: This quest was made before debug data. For the debugger, only the console is enabled.", false, false);
		return;
	}

	// The lines a break can be on: those with commands, but not a function's own first line.
	DebugData &data = debug();
	std::vector<std::vector<bool>> lines(data.source_files.size());

	for (size_t i = 0; i < lines.size(); ++i)
		lines[i].resize(std::count(data.source_files[i].contents.begin(), data.source_files[i].contents.end(), '\n') + 2);

	const DebugLine *before = nullptr;
	const auto mark = [&](const DebugLine &l, bool on) {
		if (l.file_index >= 0 && l.file_index < (int)lines.size() && l.line_number > 0 && l.line_number < (int)lines[l.file_index].size())
			lines[l.file_index][l.line_number] = on;
	};

	for (const DebugLine &l : data.getLineTable())
	{
		mark(l, true);

		if (l.is_prologue_end && before)
			mark(*before, false);

		before = &l;
	}

	{
		Locked lock;
		code_lines.swap(lines);
		look.file = data.source_files.empty() ? -1 : 0;

		// (the quest's own script rather than the first of the compiler's headers)
		for (size_t i = 0; i < data.source_files.size(); ++i)
		{
			if (data.source_files[i].path.compare(0, 8, "include/") != 0)
			{
				look.file = (int)i;
				break;
			}
		}
		look.go_line = 1;
	}

	settings_load();
	update_variables();
}

void Core::settings_load()
{
	Settings all = read_settings(host->settings_file());
	auto &mine = all["quest " + quest];

	if (const SourceFile *source = debug().getSourceFile(mine["active_file"]))
	{
		Locked lock;
		look.file = debug().getSourceFileIndex(source);
	}

	for (const std::string &one : split(mine["breakpoints"], ';'))
	{
		const auto part = split(one, ',');

		if (part.size() == 4 && part[0] == "0")
		{
			if (const SourceFile *source = debug().getSourceFile(part[2]))
				place_break(debug().getSourceFileIndex(source), std::atoi(part[3].c_str()), part[1] == "1");
		}
		else if (part.size() >= 3 && part[0] == "1")
			add_value_break(joined(part, 2, ","), part[1] == "1");
	}

	Locked lock;

	for (const std::string &one : split(mine["watches"], ';'))
	{
		const auto part = split(one, ',');

		if (part.size() >= 2 && part[0] == "0")
			watches.push_back(Watch{joined(part, 1, ","), "", {}});
	}

	auto &view = all["window"];
	look.palette = std::atoi(view["palette"].c_str());
}

void Core::settings_save()
{
	if (!started)
		return;

	Settings all = read_settings(host->settings_file());
	int rect[4];

	if (zcui::side_rect(rect))
		all["window"]["rect"] = fmt::format("{},{},{},{}", rect[0], rect[1], rect[2], rect[3]);

	all["window"]["palette"] = fmt::format("{}", look.palette);

	// (without debug data nothing of the quest's was read)
	if (has_data())
	{
		auto &mine = all["quest " + quest];
		std::vector<std::string> parts;

		if (look.file >= 0)
			mine["active_file"] = debug().source_files[look.file].path;

		for (const Break &b : breaks)
			parts.push_back(b.file >= 0 ? fmt::format("0,{},{},{}", (int)b.on, debug().source_files[b.file].path, b.line) :
			                              fmt::format("1,{},{}", (int)b.on, b.expr));

		mine["breakpoints"] = joined(parts, 0, ";");
		parts.clear();

		for (const Watch &w : watches)
			if (!w.expr.empty())
				parts.push_back("0," + w.expr);

		mine["watches"] = joined(parts, 0, ";");
	}

	write_settings(host->settings_file(), all);
}

// ---------------------------------------------------------------------------
// for the engine
// ---------------------------------------------------------------------------

bool is_open()
{
	return g_core != nullptr;
}

bool wants_commands()
{
	return g_core && has_data();
}

bool open(Host *host)
{
	if (g_core)
		return true;

	g_host = host;
	Core *core = new Core();
	core->host = host;
	core->vm.host = host;
	{
		Locked lock;
		g_core = core;
	}
	core->start();
	int rect[4] = {0, 0, 0, 0};
	const auto at = split(read_settings(host->settings_file())["window"]["rect"], ',');

	for (size_t i = 0; i < 4 && at.size() == 4; ++i)
		rect[i] = std::atoi(at[i].c_str());

	paused_layer = zcui::add_layer(draw_paused, nullptr, 890);

	if (!zcui::side_open("ZScript Debugger", at.size() == 4 ? rect : nullptr, draw_window, nullptr))
	{
		zcui::remove_layer(paused_layer);
		Locked lock;
		g_core = nullptr;
		delete core;
		return false;
	}

	return true;
}

void close()
{
	if (!g_core)
		return;

	g_core->settings_save();
	zcui::side_close();
	zcui::remove_layer(paused_layer);
	window_closed();
	Locked lock;
	delete g_core;
	g_core = nullptr;
}

void before_command(unsigned pc)
{
	if (!g_core)
		return;
	if (!g_core->started)
		g_core->start();

	g_core->command(pc);
}

bool state_asked()
{
	return g_core && g_core->state_asked.exchange(false);
}

void script_starts()
{
	if (g_core && g_core->on_new_script && g_core->state == PLAYING && has_data())
		g_core->target = PAUSED;
}

void script_error()
{
	if (g_core && g_core->on_error && g_core->state != PAUSED && has_data())
		g_core->target = PAUSED;
}

void print(const std::string &text, bool error)
{
	if (g_core && g_core->started)
		g_core->printed(text, error);
}

void frame()
{
	if (!g_core)
		return;

	if (zcui::side_close_asked() || !zcui::side_is_open())
	{
		close();
		return;
	}

	if (!g_core->started)
		g_core->start();

	zcui::side_takes_f_keys(has_data());
	g_core->every_frame();
}

} // namespace dbg30
