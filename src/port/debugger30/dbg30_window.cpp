// The debugger's window (upstream's zc/debugger/debugger_gui.cpp shows the same things). Drawn on
// the platform thread with the UI lock held: it reads the debugger's state and asks the game
// thread for everything else (dbg30_core.h). Nothing here may call a lookup of the debug data:
// they keep caches that belong to the game thread.

#include "dbg30_core.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <cmath>
#include <cstring>

#include "zcport/ui.h"

namespace dbg30
{

namespace
{

enum Color { C_BACK, C_TEXT, C_DIM, C_KEYWORD, C_NUMBER, C_STRING, C_COMMENT, C_PREPROCESSOR, C_LINE, C_EDGE, C_SELECT, C_ERROR, C_COUNT };

struct Palette
{
	const char *name;
	bool light;
	ImU32 color[C_COUNT];
};

const Palette palettes[] = {
	{ "Dark palette", false, { IM_COL32(24, 24, 28, 255), IM_COL32(205, 208, 214, 255), IM_COL32(110, 124, 138, 255), IM_COL32(104, 168, 232, 255),
	  IM_COL32(140, 205, 130, 255), IM_COL32(226, 148, 120, 255), IM_COL32(108, 142, 96, 255), IM_COL32(190, 160, 220, 255), IM_COL32(92, 84, 24, 160),
	  IM_COL32(66, 70, 80, 255), IM_COL32(44, 72, 112, 255), IM_COL32(240, 96, 88, 255) } },
	{ "Light palette", true, { IM_COL32(250, 250, 250, 255), IM_COL32(48, 48, 52, 255), IM_COL32(120, 134, 146, 255), IM_COL32(10, 40, 220, 255),
	  IM_COL32(0, 120, 20, 255), IM_COL32(164, 32, 32, 255), IM_COL32(40, 118, 40, 255), IM_COL32(120, 60, 150, 255), IM_COL32(255, 232, 120, 160),
	  IM_COL32(190, 194, 200, 255), IM_COL32(176, 206, 244, 255), IM_COL32(204, 24, 16, 255) } },
	{ "Retro blue palette", false, { IM_COL32(0, 0, 128, 255), IM_COL32(255, 255, 0, 255), IM_COL32(0, 168, 168, 255), IM_COL32(255, 255, 255, 255),
	  IM_COL32(0, 255, 0, 255), IM_COL32(0, 255, 255, 255), IM_COL32(170, 170, 170, 255), IM_COL32(0, 200, 0, 255), IM_COL32(0, 128, 128, 150),
	  IM_COL32(70, 70, 190, 255), IM_COL32(0, 90, 160, 255), IM_COL32(255, 110, 110, 255) } },
};
const int NUM_PALETTES = sizeof(palettes) / sizeof(palettes[0]);

// what only this file needs from one picture to the next
struct View
{
	int file = -2;                              // the source `lines` are of
	int version = -1;                           // (of the quest: the same number can be another file)
	const char *text = nullptr;
	std::vector<std::pair<int, int>> lines;     // where each begins and ends
	std::vector<bool> in_comment;               // it begins inside /* */
	int widest = 0;
	std::string word;                           // the expression under the pointer at a right click
	int word_line = 0;
	float left = 0, console = 0;
	int sprite = 0;                             // the one the pointer is over in this frame
	int serial = -1;
	bool to_bottom = true;
	int history = -1;
	bool find_file = false;
	std::string tip_asked;
	int tip_version = -1;
	char input[4096] = "";
	char filter[256] = "";
	char popup[1024] = "";
	int choice = 0;
};

View v;
Core *c;

ImU32 color(Color which)
{
	const int n = c->look.palette;
	return palettes[n >= 0 && n < NUM_PALETTES ? n : 0].color[which];
}

ImVec4 color4(Color which) { return ImGui::ColorConvertU32ToFloat4(color(which)); }

void go_to(int file, int line)
{
	if (file < 0)
		return;

	c->look.file = file;
	c->look.go_line = line;
}

bool is_word(char ch) { return std::isalnum((unsigned char)ch) || ch == '_'; }

// ---------------------------------------------------------------------------
// tooltips of values: asked of the game thread once for each value and version
// ---------------------------------------------------------------------------

// The picture of the bitmap a tooltip is about: always in the corner of one texture.
const int TIP_SIDE = 1024;
ImTextureData *tip_texture = nullptr;
std::vector<unsigned> tip_shown;
int tip_shown_w = 0;

void draw_tip_picture(ImVec2 room)
{
	const int w = c->tip_w, h = c->tip_h;

	if (w <= 0 || h <= 0 || w > TIP_SIDE || h > TIP_SIDE || c->tip_picture.size() != (size_t)w * h)
		return;

	if (!tip_texture)
	{
		tip_texture = IM_NEW(ImTextureData)();
		tip_texture->Create(ImTextureFormat_RGBA32, TIP_SIDE, TIP_SIDE);
		ImGui::RegisterUserTexture(tip_texture);
	}

	if (tip_shown_w != w || tip_shown != c->tip_picture)
	{
		tip_shown = c->tip_picture;
		tip_shown_w = w;

		for (int y = 0; y < h; ++y)
			std::memcpy(tip_texture->GetPixelsAt(0, y), &tip_shown[(size_t)y * w], (size_t)w * 4);

		if (tip_texture->Status == ImTextureStatus_OK || tip_texture->Status == ImTextureStatus_WantUpdates)
			ImTextureDataQueueUpload(tip_texture, 0, 0, w, h);
	}

	const float fit = std::min(1.0f, std::min((room.x - 40) / w, room.y * 0.7f / h));
	ImGui::Image(tip_texture->GetTexRef(), ImVec2(w * fit, h * fit), ImVec2(0, 0), ImVec2((float)w / TIP_SIDE, (float)h / TIP_SIDE));
}

void value_tip(const std::string &key, const std::string &expr, int var_id, bool text)
{
	if (v.tip_asked != key || v.tip_version != c->version)
	{
		v.tip_asked = key;
		v.tip_version = c->version;
		c->ask([key, expr, var_id] { g_core->tip(key, expr, var_id); });
	}

	if (c->tip_key != key || c->tip_text.empty())
		return;

	if (c->tip_sprite)
		v.sprite = c->tip_sprite;

	const ImGuiViewport *view = ImGui::GetMainViewport();
	ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(view->WorkSize.x - 20, view->WorkSize.y - 20));
	ImGui::BeginTooltip();
	draw_tip_picture(view->WorkSize);
	ImGui::PushTextWrapPos(ImGui::GetFontSize() * 40);
	ImGui::PushStyleColor(ImGuiCol_Text, color(text ? C_STRING : C_KEYWORD));
	ImGui::TextUnformatted(c->tip_text.c_str());
	ImGui::PopStyleColor();
	ImGui::PopTextWrapPos();
	ImGui::EndTooltip();
}

// ---------------------------------------------------------------------------
// variables
// ---------------------------------------------------------------------------

std::string expression_of(const std::vector<const Var *> &parents, const Var &var)
{
	std::string s;

	const auto add = [&](const Var &one) {
		if (one.synthetic)
			return;
		if (s.empty() || one.name[0] == '[')
			s += one.name;
		else
			s += "->" + one.name;
	};

	for (const Var *p : parents)
		add(*p);

	add(var);
	return s;
}

void value_menu(const std::string &expr)
{
	const bool stops = c->has_value_break(expr);

	if (ImGui::MenuItem(stops ? "Remove breakpoint when value changes" : "Add breakpoint when value changes"))
		c->ask([expr, stops] {
			if (!stops)
				g_core->add_value_break(expr);
			else
				for (size_t i = 0; i < g_core->breaks.size(); ++i)
					if (g_core->breaks[i].file < 0 && g_core->breaks[i].expr == expr)
					{
						g_core->remove_break(i);
						break;
					}
		});

	const bool watched = c->watch_of(expr) >= 0;

	if (ImGui::MenuItem(watched ? "Unwatch (expression)" : "Watch (expression)"))
		c->ask([expr, watched] {
			{
				Locked lock;

				if (watched)
				{
					if (const int n = g_core->watch_of(expr); n >= 0)
						g_core->watches.erase(g_core->watches.begin() + n);
				}
				else
					g_core->watches.push_back(Watch{expr, "", {}});
			}
			g_core->update_watches();
		});
}

void draw_var(const Var &var, std::vector<const Var *> &parents, bool with_name)
{
	ImGui::PushID(var.name.c_str());
	const int id = var.id;
	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanAvailWidth;

	if (!var.expandable)
		flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;

	const bool open = ImGui::TreeNodeEx("##row", flags) && var.expandable;
	const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_NoSharedDelay);

	if (ImGui::BeginPopupContextItem("menu"))
	{
		const std::string expr = expression_of(parents, var);

		if (ImGui::MenuItem("Copy name"))
			ImGui::SetClipboardText(var.name.c_str());
		if (ImGui::MenuItem("Copy value"))
			ImGui::SetClipboardText((c->tip_key == fmt::format("var {}", id) ? c->tip_text : var.text).c_str());
		if (var.symbol && ImGui::MenuItem("Reveal declaration"))
			c->ask([id] { g_core->reveal(id); });

		if (!var.bad)
		{
			ImGui::Separator();
			value_menu(expr);

			if (ImGui::MenuItem("Watch (value)"))
				c->ask([value = var.value, expr] {
					{
						Locked lock;
						g_core->watches.push_back(Watch{"", expr, value});
					}
					g_core->update_watches();
				});
		}

		ImGui::EndPopup();
	}

	ImGui::SameLine(0, 0);

	if (with_name)
	{
		ImGui::TextUnformatted(var.name.c_str());
		ImGui::SameLine(0, 0);
		ImGui::TextUnformatted(": ");
		ImGui::SameLine(0, 0);
	}

	ImGui::PushStyleColor(ImGuiCol_Text, color(var.bad ? C_ERROR : var.is_text ? C_STRING : C_KEYWORD));
	ImGui::TextUnformatted(var.synthetic ? "this" : var.text.c_str());
	ImGui::PopStyleColor();

	if (hovered && !var.bad && !var.synthetic)
		value_tip(fmt::format("var {}", id), "", id, var.is_text);

	if (open)
	{
		if (!var.filled)
		{
			c->ask([id] { g_core->fill(id); });
			ImGui::TextDisabled("...");
		}

		parents.push_back(&var);

		for (const Var &child : var.children)
			draw_var(child, parents, true);

		parents.pop_back();
		ImGui::TreePop();
	}

	ImGui::PopID();
}

void draw_vars(const std::vector<Var> &vars)
{
	std::vector<const Var *> parents;

	for (size_t i = 0; i < vars.size(); ++i)
	{
		ImGui::PushID((int)i);
		draw_var(vars[i], parents, true);
		ImGui::PopID();
	}
}

// ---------------------------------------------------------------------------
// the left pane
// ---------------------------------------------------------------------------

bool begin_section(const char *title, float lines, bool open = true)
{
	if (!ImGui::CollapsingHeader(title, open ? ImGuiTreeNodeFlags_DefaultOpen : 0))
		return false;

	ImGui::BeginChild(title, ImVec2(0, ImGui::GetTextLineHeightWithSpacing() * lines), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY,
	                  ImGuiWindowFlags_HorizontalScrollbar);
	return true;
}

void draw_files()
{
	// the folders of the names, as a tree
	struct Node
	{
		std::map<std::string, Node> folders;
		std::map<std::string, int> files;
	};
	static Node root;
	static int of = -2;

	if (of != v.version)
	{
		of = v.version;
		root = Node();
		const auto &sources = debug().source_files;

		for (size_t i = 0; i < sources.size(); ++i)
		{
			Node *at = &root;
			size_t from = 0, to;
			const std::string &path = sources[i].path;

			while ((to = path.find_first_of("/\\", from)) != std::string::npos)
			{
				if (to > from)
					at = &at->folders[path.substr(from, to - from)];

				from = to + 1;
			}

			at->files[path.substr(from)] = (int)i;
		}
	}

	const auto draw = [](const auto &self, const Node &node) -> void {
		for (auto &[name, folder] : node.folders)
		{
			if (ImGui::TreeNode(name.c_str()))
			{
				self(self, folder);
				ImGui::TreePop();
			}
		}

		for (auto &[name, file] : node.files)
			if (ImGui::Selectable(name.c_str(), c->look.file == file))
				go_to(file, 1);
	};

	draw(draw, root);
}

// A field for an expression in a popup; true once, when it is given.
bool ask_expression(const char *id, std::string &result)
{
	bool done = false;

	if (ImGui::BeginPopup(id))
	{
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();

		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 20);
		done = ImGui::InputTextWithHint("##expr", "Expression", v.popup, sizeof(v.popup), ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::SameLine();
		done = ImGui::Button("OK") || done;

		if (done)
		{
			result = v.popup;
			done = !result.empty();
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}

	return done;
}

void draw_watches()
{
	if (ImGui::SmallButton("+"))
	{
		v.popup[0] = 0;
		ImGui::OpenPopup("add watch");
	}

	ImGui::SetItemTooltip("Add an expression to watch");
	ImGui::SameLine();

	if (ImGui::SmallButton("-"))
		c->ask([] {
			{
				Locked lock;
				g_core->watches.clear();
			}
			g_core->update_watches();
		});

	ImGui::SetItemTooltip("Remove all");
	std::string expr;

	if (ask_expression("add watch", expr))
		c->ask([expr] {
			{
				Locked lock;
				g_core->watches.push_back(Watch{expr, "", {}});
			}
			g_core->update_watches();
		});

	std::vector<const Var *> parents;

	for (size_t i = 0; i < c->watch_vars.size(); ++i)
	{
		ImGui::PushID((int)i);

		if (ImGui::SmallButton("x"))
			c->ask([i] {
				{
					Locked lock;

					if (i < g_core->watches.size())
						g_core->watches.erase(g_core->watches.begin() + i);
				}
				g_core->update_watches();
			});

		ImGui::SetItemTooltip("Remove");
		ImGui::SameLine();

		if (i < c->watches.size() && !c->watches[i].expr.empty())
		{
			if (ImGui::SmallButton("..."))
			{
				std::snprintf(v.popup, sizeof(v.popup), "%s", c->watches[i].expr.c_str());
				ImGui::OpenPopup("edit watch");
			}

			ImGui::SetItemTooltip("Change");
			ImGui::SameLine();
			std::string changed;

			if (ask_expression("edit watch", changed))
				c->ask([i, changed] {
					{
						Locked lock;

						if (i < g_core->watches.size())
							g_core->watches[i].expr = changed;
					}
					g_core->update_watches();
				});
		}

		draw_var(c->watch_vars[i], parents, true);
		ImGui::PopID();
	}
}

void set_all_breaks(bool on)
{
	c->ask([on] {
		Locked lock;

		for (Break &b : g_core->breaks)
			b.on = on;

		g_core->breaks_changed();
	});
}

void draw_breaks()
{
	if (ImGui::SmallButton("Enable all"))
		set_all_breaks(true);

	ImGui::SameLine();

	if (ImGui::SmallButton("Disable all"))
		set_all_breaks(false);

	ImGui::SameLine();

	if (ImGui::SmallButton("Clear"))
		c->ask([] {
			Locked lock;
			g_core->breaks.clear();
			g_core->breaks_changed();
		});

	ImGui::SameLine();

	if (ImGui::SmallButton("+"))
	{
		v.popup[0] = 0;
		ImGui::OpenPopup("add break");
	}

	ImGui::SetItemTooltip("Stop when an expression's value changes");
	std::string expr;

	if (ask_expression("add break", expr))
		c->ask([expr] { g_core->add_value_break(expr); });

	ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);       // (an empty box is as dark as what it is on)
	ImGui::Checkbox("on script start", &c->on_new_script);
	ImGui::Checkbox("on error", &c->on_error);
	ImGui::PopStyleVar();
	const auto now = std::chrono::steady_clock::now();

	for (size_t i = 0; i < c->breaks.size(); ++i)
	{
		const Break &b = c->breaks[i];
		const bool line = b.file >= 0;
		const std::string label = line ? fmt::format("{}:{}", debug().source_files[b.file].path.substr(debug().source_files[b.file].path.find_last_of("/\\") + 1), b.line) : b.expr;
		ImGui::PushID((int)i);
		bool on = b.on;

		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
		const bool ticked = ImGui::Checkbox("##on", &on);
		ImGui::PopStyleVar();

		if (ticked)
			c->ask([i, on] {
				Locked lock;

				if (i < g_core->breaks.size())
					g_core->breaks[i].on = on;

				g_core->breaks_changed();
			});

		ImGui::SameLine();
		// the one that stopped it lights up for a second
		const float since = std::chrono::duration<float>(now - b.hit).count();
		const bool lit = since >= 0 && since < 1 && std::fmod(since, 0.34f) < 0.2f;
		ImGui::PushStyleColor(ImGuiCol_Text, color(lit || (!line && !b.parsed) ? C_ERROR : line ? C_TEXT : C_KEYWORD));

		if (ImGui::Selectable(label.c_str()) && line)
			go_to(b.file, b.line);

		ImGui::PopStyleColor();

		if (line)
			ImGui::SetItemTooltip("%s:%d", debug().source_files[b.file].path.c_str(), b.line);
		else
			ImGui::SetItemTooltip("%s", b.parsed ? "Stops when this value changes" : "This expression can't be read");

		bool edit = false;

		if (ImGui::BeginPopupContextItem("menu"))
		{
			if (!line && ImGui::MenuItem("Edit"))
				edit = true;
			if (ImGui::MenuItem(b.on ? "Disable" : "Enable"))
				c->ask([i, on = !b.on] {
					Locked lock;

					if (i < g_core->breaks.size())
						g_core->breaks[i].on = on;

					g_core->breaks_changed();
				});
			if (ImGui::MenuItem("Remove"))
				c->ask([i] { g_core->remove_break(i); });

			ImGui::EndPopup();
		}

		if (edit)
		{
			std::snprintf(v.popup, sizeof(v.popup), "%s", b.expr.c_str());
			ImGui::OpenPopup("edit break");
		}

		std::string changed;

		if (ask_expression("edit break", changed) && changed != b.expr)
			c->ask([old = b.expr, changed] {
				for (size_t n = 0; n < g_core->breaks.size(); ++n)
				{
					if (g_core->breaks[n].file < 0 && g_core->breaks[n].expr == old && !g_core->has_value_break(changed))
					{
						const bool was = g_core->breaks[n].on;
						g_core->remove_break(n);
						g_core->add_value_break(changed, was);
						break;
					}
				}
			});

		if (!b.now.empty())
		{
			ImGui::Indent();
			ImGui::TextWrapped("%s -> %s", b.before.empty() ? "?" : b.before.c_str(), b.now.c_str());
			ImGui::Unindent();
		}

		ImGui::PopID();
	}
}

void draw_scripts()
{
	ImGui::BeginDisabled(c->state != PAUSED);

	for (size_t i = 0; i < c->scripts.size(); ++i)
	{
		const RunningScript &s = c->scripts[i];
		const bool looked_at = (int)i == c->script;
		ImGui::PushID((int)i);
		ImGui::PushStyleColor(ImGuiCol_Text, color(looked_at ? C_KEYWORD : C_TEXT));

		if (ImGui::Selectable(((s.id == c->stopped_in ? "*" : "") + s.name).c_str(), looked_at))
			c->ask([i] { g_core->look_at_script((int)i); });

		if (s.sprite && ImGui::IsItemHovered())
			v.sprite = s.sprite;

		ImGui::PopStyleColor();
		ImGui::PopID();
	}

	ImGui::EndDisabled();
}

void draw_calls()
{
	if (c->state != PAUSED || !c->has_trace)
	{
		ImGui::TextDisabled(c->state == PAUSED ? "No source for this script." : "Not paused.");
		return;
	}

	for (size_t i = 0; i < c->trace.size(); ++i)
	{
		const CallFrame &f = c->trace[i];
		const bool looked_at = (int)i == c->frame;
		ImGui::PushID((int)i);
		ImGui::PushStyleColor(ImGuiCol_Text, color(looked_at ? C_KEYWORD : C_TEXT));

		if (ImGui::Selectable((f.function.empty() ? f.where(false) : f.function).c_str(), looked_at))
			c->ask([i] { g_core->look_at_frame((int)i); });

		ImGui::PopStyleColor();

		if (f.file >= 0)
			ImGui::SetItemTooltip("%s", f.where(true).c_str());

		ImGui::PopID();
	}
}

void ask_state(State state)
{
	c->target = state;
	c->state_asked = true;
}

void draw_controls()
{
	const bool playing = c->state != PAUSED;
	const float space = ImGui::GetStyle().ItemSpacing.x, w = (ImGui::GetContentRegionAvail().x - space * 3) / 4;
	const bool shift = ImGui::GetIO().KeyShift;
	const ImGuiInputFlags route = ImGuiInputFlags_RouteGlobal;

	if (playing)
	{
		if (ImGui::Button("Pause", ImVec2(w, 0)) || ImGui::Shortcut(ImGuiKey_F6, route))
			ask_state(PAUSED);

		ImGui::SetItemTooltip("Pause (F6)");
	}
	else
	{
		if (ImGui::Button("Continue", ImVec2(w, 0)) || ImGui::Shortcut(ImGuiKey_F5, route))
			ask_state(PLAYING);

		ImGui::SetItemTooltip("Continue (F5)");
	}

	ImGui::BeginDisabled(playing);
	ImGui::SameLine();

	if (ImGui::Button("Over", ImVec2(w, 0)) || (!playing && ImGui::IsKeyPressed(ImGuiKey_F10)))
		ask_state(STEP_OVER);

	ImGui::SetItemTooltip("Step Over (F10)");
	ImGui::SameLine();

	if (ImGui::Button("Into", ImVec2(w, 0)) || (!playing && !shift && ImGui::IsKeyPressed(ImGuiKey_F11)))
		ask_state(STEP_INTO);

	ImGui::SetItemTooltip("Step Into (F11)");
	ImGui::SameLine();

	if (ImGui::Button("Out", ImVec2(w, 0)) || (!playing && shift && ImGui::IsKeyPressed(ImGuiKey_F11)))
		ask_state(STEP_OUT);

	ImGui::SetItemTooltip("Step Out (Shift+F11)");
	ImGui::EndDisabled();
}

void draw_left()
{
	draw_controls();
	ImGui::BeginChild("sections");

	if (begin_section("Files", 7))
	{
		draw_files();
		ImGui::EndChild();
	}

	if (begin_section("Variables", 13))
	{
		if (c->state != PAUSED)
			ImGui::TextDisabled("Not paused.");
		else
		{
			for (const VarGroup &group : c->groups)
			{
				if (group.vars.empty())
					continue;

				ImGui::SetNextItemOpen(true, ImGuiCond_FirstUseEver);

				if (ImGui::TreeNode(group.label))
				{
					draw_vars(group.vars);
					ImGui::TreePop();
				}
			}
		}

		ImGui::EndChild();
	}

	if (begin_section("Watch", 5))
	{
		draw_watches();
		ImGui::EndChild();
	}

	if (begin_section("Breakpoints", 7))
	{
		draw_breaks();
		ImGui::EndChild();
	}

	if (begin_section("Scripts", 5))
	{
		draw_scripts();
		ImGui::EndChild();
	}

	if (begin_section("Call Stack", 5))
	{
		draw_calls();
		ImGui::EndChild();
	}

	ImGui::EndChild();
}

// ---------------------------------------------------------------------------
// the source
// ---------------------------------------------------------------------------

const std::unordered_set<std::string_view> keywords = {
	"always", "auto", "bool", "break", "case", "catch", "char32", "class", "const", "constexpr", "continue", "default", "delete", "do", "else", "enum",
	"exists", "extends", "false", "float", "for", "if", "import", "include", "inline", "int", "internal", "long", "loop", "namespace", "new", "NULL",
	"null", "nullptr", "option", "private", "public", "repeat", "return", "rgb", "script", "static", "switch", "this", "true", "typedef", "unless",
	"until", "untyped", "using", "void", "while"
};

void read_lines()
{
	const std::string empty;
	const auto &files = debug().source_files;
	const int file = c->look.file;
	const std::string &text = file >= 0 && file < (int)files.size() ? files[file].contents : empty;
	v.file = file;
	v.text = file >= 0 && file < (int)files.size() ? text.data() : "";
	v.lines.clear();
	v.in_comment.clear();
	v.widest = 0;
	bool comment = false;
	size_t from = 0;

	while (from <= text.size())
	{
		size_t to = text.find('\n', from);

		if (to == std::string::npos)
			to = text.size();

		const size_t end = to > from && text[to - 1] == '\r' ? to - 1 : to;
		v.lines.push_back({(int)from, (int)end});
		v.in_comment.push_back(comment);
		v.widest = std::max(v.widest, (int)(end - from));
		char quote = 0;

		for (size_t i = from; i < end; ++i)
		{
			const char ch = text[i], next = i + 1 < end ? text[i + 1] : 0;

			if (comment)
			{
				if (ch == '*' && next == '/')
				{
					comment = false;
					++i;
				}
			}
			else if (quote)
			{
				if (ch == '\\')
					++i;
				else if (ch == quote)
					quote = 0;
			}
			else if (ch == '"' || ch == '\'')
				quote = ch;
			else if (ch == '/' && next == '/')
				break;
			else if (ch == '/' && next == '*')
			{
				comment = true;
				++i;
			}
		}

		from = to + 1;
	}
}

void draw_code(ImDrawList *draw, ImVec2 at, float cell, const char *s, int n, bool comment)
{
	// tabs are four letters wide
	int column = 0;

	const auto put = [&](int from, int to, Color which) {
		int run = from;

		for (int i = from; i <= to; ++i)
		{
			if (i < to && s[i] != '\t')
				continue;

			if (i > run)
			{
				draw->AddText(ImVec2(at.x + column * cell, at.y), color(which), s + run, s + i);
				column += i - run;
			}

			if (i < to)
				column = (column / 4 + 1) * 4;

			run = i + 1;
		}
	};

	for (int i = 0; i < n;)
	{
		const int from = i;

		if (comment || (s[i] == '/' && i + 1 < n && s[i + 1] == '*'))
		{
			i += comment ? 0 : 2;

			while (i < n && !(s[i] == '*' && i + 1 < n && s[i + 1] == '/'))
				++i;

			i = std::min(n, i + 2);
			comment = false;
			put(from, i, C_COMMENT);
		}
		else if (s[i] == '/' && i + 1 < n && s[i + 1] == '/')
		{
			put(from, n, C_COMMENT);
			i = n;
		}
		else if (s[i] == '"' || s[i] == '\'')
		{
			const char quote = s[i++];

			while (i < n && s[i] != quote)
				i += s[i] == '\\' ? 2 : 1;

			i = std::min(n, i + 1);
			put(from, i, C_STRING);
		}
		else if (s[i] == '#')
		{
			while (++i < n && is_word(s[i]))
				;

			put(from, i, C_PREPROCESSOR);
		}
		else if (std::isdigit((unsigned char)s[i]))
		{
			while (++i < n && (is_word(s[i]) || s[i] == '.'))
				;

			put(from, i, C_NUMBER);
		}
		else if (is_word(s[i]))
		{
			while (++i < n && is_word(s[i]))
				;

			put(from, i, keywords.count(std::string_view(s + from, i - from)) ? C_KEYWORD : C_TEXT);
		}
		else
		{
			while (++i < n && !is_word(s[i]) && !std::strchr("/\"'#", s[i]))
				;

			put(from, i, C_TEXT);
		}
	}
}

// The name at a column of a line, with what leads to it: "this->Item[0]->ID" up to the pointer's name.
std::string expression_at(const char *s, int n, int column)
{
	int i = 0, at = 0;

	while (i < n && at < column)
	{
		at = s[i] == '\t' ? (at / 4 + 1) * 4 : at + 1;

		if (at <= column)
			++i;
	}

	if (i >= n || !is_word(s[i]))
		return "";

	int from = i, to = i;

	while (from > 0 && is_word(s[from - 1]))
		--from;
	while (to < n && is_word(s[to]))
		++to;

	if (std::isdigit((unsigned char)s[from]))
		return "";

	for (;;)
	{
		int back = from;

		if (back >= 2 && ((s[back - 1] == '>' && s[back - 2] == '-') || (s[back - 1] == ':' && s[back - 2] == ':')))
			back -= 2;
		else
			break;

		// (an index of what comes before; a call isn't made just to look)
		if (back > 0 && s[back - 1] == ']')
		{
			int deep = 0;

			do
			{
				--back;
				deep += s[back] == ']' ? 1 : s[back] == '[' ? -1 : 0;

				if (s[back] == '(' || s[back] == '=')
					return "";
			} while (back > 0 && deep);
		}

		if (back <= 0 || !is_word(s[back - 1]))
			return "";

		while (back > 0 && is_word(s[back - 1]))
			--back;

		from = back;
	}

	return std::string(s + from, to - from);
}

void draw_source()
{
	if (c->look.file != v.file)
		read_lines();

	const int file = c->look.file;
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImGui::BeginChild("source", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
	ImGui::PopStyleVar();
	const ImGuiIO &io = ImGui::GetIO();
	ImGui::PushFont(io.Fonts->Fonts.Size > 1 ? io.Fonts->Fonts[1] : nullptr, 0.0f);
	const float cell = ImGui::CalcTextSize("0").x, high = std::floor(ImGui::GetTextLineHeight() * 1.25f);
	const float gutter = high * 1.2f, number = cell * 6, left = gutter + number + cell;
	const int lines = (int)v.lines.size();

	if (c->look.go_line > 0)
	{
		ImGui::SetScrollY(std::max(0.0f, (c->look.go_line - 1) * high - ImGui::GetWindowHeight() * 0.4f));
		c->look.go_line = 0;
	}

	const ImVec2 origin = ImGui::GetCursorScreenPos();
	ImGui::InvisibleButton("code", ImVec2(std::max(ImGui::GetContentRegionAvail().x, left + (v.widest + 4) * cell), std::max(1.0f, lines * high)),
	                       ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
	const bool over = ImGui::IsItemHovered();
	const ImVec2 mouse = ImGui::GetMousePos();
	const int row = over ? (int)((mouse.y - origin.y) / high) : -1;
	const float view = ImGui::GetWindowPos().x;     // the gutter stays at the left
	const bool on_gutter = over && mouse.x - view < gutter + number;
	const std::vector<bool> *code = file >= 0 && file < (int)c->code_lines.size() ? &c->code_lines[file] : nullptr;
	const auto can_stop = [&](int line) { return code && line > 0 && line < (int)code->size() && (*code)[line]; };
	int now = 0;

	if (c->state == PAUSED && c->has_trace && c->frame < (int)c->trace.size() && c->trace[c->frame].file == file)
		now = c->trace[c->frame].line;

	if (row >= 0 && row < lines)
	{
		if (on_gutter && can_stop(row + 1) && ImGui::IsItemClicked(ImGuiMouseButton_Left))
			c->ask([file, line = row + 1] { g_core->toggle_line(file, line); });

		const auto [from, to] = v.lines[row];
		const std::string word = on_gutter ? "" : expression_at(v.text + from, to - from, (int)((mouse.x - origin.x - left) / cell));

		if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
		{
			v.word = word;
			v.word_line = row + 1;
			ImGui::OpenPopup("code menu");
		}

		if (!word.empty() && c->state == PAUSED && !ImGui::IsPopupOpen("code menu") && !keywords.count(word))
			value_tip("word " + word, word, 0, false);
	}

	ImDrawList *draw = ImGui::GetWindowDrawList();
	const ImVec2 clip0 = draw->GetClipRectMin(), clip1 = draw->GetClipRectMax();
	const int first = std::max(0, (int)((clip0.y - origin.y) / high)), last = std::min(lines, (int)((clip1.y - origin.y) / high) + 1);
	const float drop = (high - ImGui::GetTextLineHeight()) * 0.5f;

	for (int i = first; i < last; ++i)
	{
		const float y = origin.y + i * high;

		if (i + 1 == now)
			draw->AddRectFilled(ImVec2(view, y), ImVec2(clip1.x, y + high), color(C_LINE));

		draw_code(draw, ImVec2(origin.x + left, y + drop), cell, v.text + v.lines[i].first, v.lines[i].second - v.lines[i].first, v.in_comment[i]);
	}

	draw->AddRectFilled(ImVec2(view, clip0.y), ImVec2(view + gutter + number + cell * 0.5f, clip1.y), color(C_BACK));

	for (int i = first; i < last; ++i)
	{
		const float y = origin.y + i * high;
		const std::string n = fmt::format("{:>5}", i + 1);
		draw->AddText(ImVec2(view + gutter, y + drop), color(i + 1 == now ? C_TEXT : C_DIM), n.c_str());

		if (i + 1 == now)
		{
			const float x = view + gutter + number - cell * 0.6f, m = y + high * 0.5f, r = high * 0.22f;
			draw->AddTriangleFilled(ImVec2(x, m - r), ImVec2(x + r * 1.3f, m), ImVec2(x, m + r), color(C_NUMBER));
		}
	}

	const auto dot = [&](int line, bool filled, ImU32 col) {
		const ImVec2 at(view + gutter * 0.5f, origin.y + (line - 0.5f) * high);

		if (filled)
			draw->AddCircleFilled(at, high * 0.3f, col);
		else
			draw->AddCircle(at, high * 0.3f, col, 0, std::max(1.0f, high * 0.08f));
	};

	for (const Break &b : c->breaks)
		if (b.file == file && b.line > first && b.line <= last)
			dot(b.line, b.on, color(C_ERROR));

	if (on_gutter && can_stop(row + 1))
		dot(row + 1, false, color(C_DIM));

	ImGui::PopFont();

	if (ImGui::BeginPopup("code menu"))
	{
		if (!v.word.empty())
		{
			if (ImGui::MenuItem(("Copy \"" + v.word + "\"").c_str()))
				ImGui::SetClipboardText(v.word.c_str());

			value_menu(v.word);
			ImGui::Separator();
		}

		if (v.word_line > 0 && v.word_line <= lines && ImGui::MenuItem("Copy line"))
			ImGui::SetClipboardText(std::string(v.text + v.lines[v.word_line - 1].first, v.text + v.lines[v.word_line - 1].second).c_str());

		const Break *here = nullptr;

		for (const Break &b : c->breaks)
			if (b.file == file && b.line == v.word_line)
				here = &b;

		if (ImGui::MenuItem(here ? "Remove breakpoint" : "Add breakpoint", nullptr, false, here || can_stop(v.word_line)))
			c->ask([file, line = v.word_line] { g_core->toggle_line(file, line); });
		if (here && ImGui::MenuItem(here->on ? "Disable breakpoint" : "Enable breakpoint"))
			c->ask([file, line = v.word_line, on = !here->on] { g_core->enable_line(file, line, on); });

		ImGui::EndPopup();
	}

	ImGui::EndChild();
}

// ---------------------------------------------------------------------------
// the console
// ---------------------------------------------------------------------------

void draw_line(const ConsoleLine &line, int id)
{
	ImGui::PushID(id);
	ImGui::TableNextRow();
	ImGui::TableNextColumn();
	const CallFrame *top = line.trace && !line.trace->empty() && line.trace->front().file >= 0 ? &line.trace->front() : nullptr;

	if (line.var)
	{
		ImGui::TextColored(color4(C_NUMBER), "=>");
		ImGui::SameLine();
		std::vector<const Var *> parents;
		draw_var(*line.var, parents, false);
	}
	else
	{
		bool open = false;

		if (line.trace)
		{
			open = ImGui::TreeNodeEx("##trace", ImGuiTreeNodeFlags_OpenOnArrow);
			ImGui::SameLine();
		}

		ImGui::PushStyleColor(ImGuiCol_Text, color(line.error ? C_ERROR : line.asked ? C_DIM : C_TEXT));
		ImGui::PushTextWrapPos(0);
		ImGui::TextUnformatted(((line.asked ? "> " : "") + line.body).c_str());
		ImGui::PopTextWrapPos();
		ImGui::PopStyleColor();

		if (top && ImGui::IsItemClicked())
			go_to(top->file, top->line);

		if (ImGui::BeginPopupContextItem("menu"))
		{
			if (ImGui::MenuItem("Copy"))
			{
				std::string s = line.body;

				if (line.trace)
					for (const CallFrame &f : *line.trace)
						s += "\n  at " + f.where(true);

				ImGui::SetClipboardText(s.c_str());
			}

			ImGui::EndPopup();
		}

		if (open)
		{
			for (size_t i = 0; i < line.trace->size(); ++i)
			{
				const CallFrame &f = (*line.trace)[i];
				ImGui::PushID((int)i);
				ImGui::PushStyleColor(ImGuiCol_Text, color(C_COMMENT));

				if (ImGui::Selectable((f.file >= 0 ? "at " + f.where(true) : f.extra).c_str()))
					go_to(f.file, f.line);

				ImGui::PopStyleColor();
				ImGui::PopID();
			}

			ImGui::TreePop();
		}
	}

	ImGui::TableNextColumn();

	if (top)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, color(C_PREPROCESSOR));

		if (ImGui::Selectable(top->where(false).c_str()))
			go_to(top->file, top->line);

		ImGui::PopStyleColor();
	}

	ImGui::PopID();
}

int history_key(ImGuiInputTextCallbackData *data)
{
	if (data->EventFlag != ImGuiInputTextFlags_CallbackHistory)
		return 0;

	const int n = (int)c->look.typed.size(), was = v.history;

	if (data->EventKey == ImGuiKey_UpArrow)
		v.history = was == -1 ? n - 1 : std::max(0, was - 1);
	else if (data->EventKey == ImGuiKey_DownArrow && was != -1)
		v.history = was + 1 >= n ? -1 : was + 1;

	if (v.history != was)
	{
		data->DeleteChars(0, data->BufTextLen);
		data->InsertChars(0, v.history >= 0 ? c->look.typed[v.history].c_str() : "");
	}

	return 0;
}

void draw_console(bool with_input)
{
	if (ImGui::BeginChild("log", ImVec2(0, with_input ? -ImGui::GetFrameHeightWithSpacing() : 0)))
	{
		const bool at_end = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 2;

		if (ImGui::BeginTable("lines", 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable))
		{
			ImGui::TableSetupColumn("Output", ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableSetupColumn("Location", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 11);
			const int n = (int)c->console.size(), sure = std::max(0, n - 40), base = c->console_serial - n;
			// (lines differ in height: the last ones are always drawn, so the end is where it should be)
			ImGuiListClipper clipper;
			clipper.Begin(sure);

			while (clipper.Step())
				for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
					draw_line(c->console[i], base + i);

			for (int i = sure; i < n; ++i)
				draw_line(c->console[i], base + i);

			ImGui::EndTable();
		}

		if (v.serial != c->console_serial)
		{
			v.serial = c->console_serial;
			v.to_bottom = v.to_bottom || at_end;
		}

		if (v.to_bottom)
		{
			ImGui::SetScrollHereY(1.0f);
			v.to_bottom = false;
		}
	}

	ImGui::EndChild();

	if (!with_input)
		return;

	ImGui::SetNextItemWidth(-FLT_MIN);

	if (ImGui::InputTextWithHint("##input", "Evaluate expression...", v.input, sizeof(v.input),
	                             ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackHistory, history_key) && v.input[0])
	{
		const std::string expr = v.input;

		if (c->look.typed.empty() || c->look.typed.back() != expr)
			c->look.typed.push_back(expr);

		c->ask([expr] { g_core->evaluate_typed(expr); });
		v.input[0] = 0;
		v.history = -1;
		v.to_bottom = true;
		ImGui::SetKeyboardFocusHere(-1);
	}
}

// ---------------------------------------------------------------------------
// the whole window
// ---------------------------------------------------------------------------

// How well a file's name goes with what was typed: its letters in order, close together. 0: not.
int match(const char *typed, const std::string &path)
{
	int score = 1, run = 0;
	size_t at = 0;

	for (const char *t = typed; *t; ++t)
	{
		const char want = (char)std::tolower((unsigned char)*t);
		const size_t from = at;

		while (at < path.size() && std::tolower((unsigned char)path[at]) != want)
			++at;

		if (at >= path.size())
			return 0;

		run = at == from ? run + 1 : 1;
		score += run * 4 + (at == 0 || !is_word(path[at - 1]) ? 6 : 0);
		++at;
	}

	return score;
}

void draw_find_file()
{
	if (v.find_file)
	{
		v.find_file = false;
		v.filter[0] = 0;
		v.choice = 0;
		ImGui::OpenPopup("Go to file");
	}

	const ImGuiViewport *view = ImGui::GetMainViewport();
	const float font = ImGui::GetFontSize();
	ImGui::SetNextWindowPos(ImVec2(view->GetCenter().x, view->WorkPos.y), ImGuiCond_Always, ImVec2(0.5f, 0));
	ImGui::SetNextWindowSize(ImVec2(std::min(font * 42, view->WorkSize.x), std::min(font * 28, view->WorkSize.y)));

	if (!ImGui::BeginPopup("Go to file"))
		return;

	if (ImGui::IsWindowAppearing())
		ImGui::SetKeyboardFocusHere();

	ImGui::SetNextItemWidth(-FLT_MIN);
	const bool enter = ImGui::InputTextWithHint("##filter", "File name", v.filter, sizeof(v.filter), ImGuiInputTextFlags_EnterReturnsTrue);
	const bool edited = ImGui::IsItemEdited();
	const auto &files = debug().source_files;
	std::vector<std::pair<int, int>> found;

	for (size_t i = 0; i < files.size(); ++i)
		if (const int score = match(v.filter, files[i].path))
			found.push_back({v.filter[0] ? -score : 0, (int)i});

	std::stable_sort(found.begin(), found.end());
	const int n = (int)found.size();
	bool moved = edited;

	if (edited)
		v.choice = 0;

	if (n && ImGui::IsKeyPressed(ImGuiKey_DownArrow))
	{
		v.choice = (v.choice + 1) % n;
		moved = true;
	}

	if (n && ImGui::IsKeyPressed(ImGuiKey_UpArrow))
	{
		v.choice = (v.choice + n - 1) % n;
		moved = true;
	}

	int pick = enter && v.choice < n ? found[v.choice].second : -1;

	if (ImGui::BeginChild("found", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoNav))
	{
		for (int i = 0; i < n; ++i)
		{
			ImGui::PushID(i);

			if (ImGui::Selectable(files[found[i].second].path.c_str(), i == v.choice))
				pick = found[i].second;
			if (i == v.choice && moved)
				ImGui::SetScrollHereY(0.5f);

			ImGui::PopID();
		}
	}

	ImGui::EndChild();

	if (pick >= 0)
	{
		go_to(pick, 1);
		ImGui::CloseCurrentPopup();
	}

	ImGui::EndPopup();
}

void draw_menu(bool data)
{
	if (!ImGui::BeginMenuBar())
		return;

	if (ImGui::BeginMenu("View"))
	{
		for (int i = 0; i < NUM_PALETTES; ++i)
			if (ImGui::MenuItem(palettes[i].name, nullptr, c->look.palette == i))
				c->look.palette = i;

		ImGui::EndMenu();
	}

	if (data && ImGui::BeginMenu("File"))
	{
		if (ImGui::MenuItem("Go to file...", "Ctrl+P"))
			v.find_file = true;

		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("Console"))
	{
		if (ImGui::MenuItem("Copy console"))
		{
			std::string s;

			for (const ConsoleLine &line : c->console)
				s += (line.asked ? "> " : "") + line.body + "\n";

			ImGui::SetClipboardText(s.c_str());
		}

		if (ImGui::MenuItem("Clear console"))
			c->ask([] {
				Locked lock;
				g_core->console.clear();
				++g_core->console_serial;
			});

		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("Help"))
	{
		if (ImGui::MenuItem("Open docs"))
			if (auto open = ImGui::GetPlatformIO().Platform_OpenInShellFn)
				open(ImGui::GetCurrentContext(), "https://docs.zquestclassic.com/zscript/lang/debugger/");

		ImGui::EndMenu();
	}

	if (data && c->look.file >= 0)
	{
		const char *name = debug().source_files[c->look.file].path.c_str();
		ImGui::SameLine(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowWidth() - ImGui::CalcTextSize(name).x - ImGui::GetFontSize() * 2));
		ImGui::TextDisabled("%s", name);
	}

	ImGui::EndMenuBar();
}

bool splitter(const char *id, bool upright, float *size, float sign, ImVec2 area)
{
	ImGui::InvisibleButton(id, area);
	const bool held = ImGui::IsItemActive();

	if (held)
		*size += sign * (upright ? ImGui::GetIO().MouseDelta.x : ImGui::GetIO().MouseDelta.y);
	if (held || ImGui::IsItemHovered())
		ImGui::SetMouseCursor(upright ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS);

	return held;
}

struct Colors
{
	int n = 0;

	void set(ImGuiCol which, ImU32 value)
	{
		ImGui::PushStyleColor(which, value);
		++n;
	}

	Colors()
	{
		set(ImGuiCol_WindowBg, color(C_BACK));
		set(ImGuiCol_ChildBg, color(C_BACK));
		set(ImGuiCol_PopupBg, color(C_BACK));
		set(ImGuiCol_MenuBarBg, color(C_BACK));
		set(ImGuiCol_Text, color(C_TEXT));
		set(ImGuiCol_TextDisabled, color(C_DIM));
		set(ImGuiCol_Header, color(C_SELECT));
		set(ImGuiCol_HeaderHovered, color(C_SELECT));
		set(ImGuiCol_HeaderActive, color(C_SELECT));
		set(ImGuiCol_Button, color(C_SELECT));
		set(ImGuiCol_ButtonHovered, color(C_EDGE));
		set(ImGuiCol_ButtonActive, color(C_EDGE));
		set(ImGuiCol_FrameBg, color(C_BACK));
		set(ImGuiCol_FrameBgHovered, color(C_SELECT));
		set(ImGuiCol_CheckMark, color(C_KEYWORD));
		set(ImGuiCol_Border, color(C_EDGE));
		set(ImGuiCol_Separator, color(C_EDGE));
		set(ImGuiCol_TableBorderLight, color(C_EDGE));
		set(ImGuiCol_TableBorderStrong, color(C_EDGE));
		set(ImGuiCol_TableRowBg, 0);
		set(ImGuiCol_TableRowBgAlt, (color(C_EDGE) & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 40));
	}

	~Colors() { ImGui::PopStyleColor(n); }
};

} // namespace

void draw_window(void *)
{
	c = g_core;
	const ImGuiViewport *view = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(view->WorkPos);
	ImGui::SetNextWindowSize(view->WorkSize);

	if (!c)
		return;

	// (what the frame below finds goes to the game thread when it is done)
	struct Mark
	{
		Mark() { v.sprite = 0; }
		~Mark() { c->highlight = v.sprite; }
	} mark;
	Colors colors;
	ImGui::Begin("debugger", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
	             ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_MenuBar);

	if (!c->started)
	{
		// (another quest is being read: nothing of the last one may be kept)
		v.file = -2;
		++v.version;
		ImGui::TextDisabled("No quest is loaded.");
		ImGui::End();
		return;
	}

	const bool data = !c->code_lines.empty();       // (set once the debug data has been read)
	draw_menu(data);

	if (!data)
	{
		draw_console(false);
		ImGui::End();
		return;
	}

	if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_P, ImGuiInputFlags_RouteGlobal))
		v.find_file = true;

	const float font = ImGui::GetFontSize(), gap = std::floor(font * 0.5f);
	const ImVec2 room = ImGui::GetContentRegionAvail();

	if (v.left <= 0)
	{
		v.left = font * 21;
		v.console = font * 15;
	}

	v.left = std::max(font * 12, std::min(v.left, room.x - font * 12));
	v.console = std::max(font * 5, std::min(v.console, room.y - font * 12));
	const float top = std::max(font * 5, room.y - v.console - gap);
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
	ImGui::BeginChild("left", ImVec2(v.left, top));
	ImGui::PopStyleVar();
	draw_left();
	ImGui::EndChild();
	ImGui::SameLine(0, 0);
	splitter("split left", true, &v.left, 1, ImVec2(gap, top));
	ImGui::SameLine(0, 0);
	ImGui::BeginChild("right", ImVec2(0, top));
	draw_source();
	ImGui::EndChild();
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
	splitter("split console", false, &v.console, -1, ImVec2(-1, gap));
	ImGui::PopStyleVar();
	ImGui::BeginChild("console", ImVec2(0, 0), ImGuiChildFlags_Borders);
	draw_console(true);
	ImGui::EndChild();
	draw_find_file();
	ImGui::End();
}

void draw_paused(void *)
{
	if (!g_core || g_core->state != PAUSED)
		return;

	const ImGuiViewport *view = ImGui::GetMainViewport();
	const float s = zcui::scale();
	ImGui::SetNextWindowPos(ImVec2(view->WorkPos.x + view->WorkSize.x - 8 * s, view->WorkPos.y + view->WorkSize.y - 8 * s), ImGuiCond_Always, ImVec2(1, 1));
	ImGui::SetNextWindowBgAlpha(0.55f);

	if (ImGui::Begin("##debugger_paused", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
	                 ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove))
		ImGui::TextUnformatted("PAUSED (DEBUGGER)");

	ImGui::End();
}

// (its context is gone, and its renderer with the texture's copy)
void window_closed()
{
	if (tip_texture)
		IM_DELETE(tip_texture);

	tip_texture = nullptr;
	tip_shown.clear();
	tip_shown_w = 0;
}

} // namespace dbg30
