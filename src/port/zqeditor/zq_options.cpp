// ZQuest's options that 2.55's and 3.0's ZQuest have (zq_options.h), and their window (Dear ImGui), a
// port of upstream's OptionsDialog (src/zq/dialog/zq_options.cpp): its labels, help texts and lists, the
// settings under upstream's names in zquest.cfg.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro code).

#include "precompiled.h" //always first

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "zq_misc.h"
#include "zsys.h"
#include "zcport/display.h"
#include "zcport/input.h"
#include "zcport/ui.h"
#include "zq_imgui_fit.h"
#include "zq_options.h"
#include "port/game/ui_dialogs.h"

#include <imgui.h>

extern SAMPLE customsfxdata[WAV_COUNT];
extern bool NoHighlightLayer0;
extern int zq_view_dither;
extern int GridColor, UseSmall, EnableTooltips;
extern int KeyboardRepeatDelay, KeyboardRepeatRate;

ZqOptions zq_opt;

namespace
{

// ---- the settings ----------------------------------------------------------------------------------

struct Key
{
    const char *section, *name;
    int ZqOptions::*v;
    int def, lo, hi;
};

const Key kKeys[] =
{
    { "zquest", "dis_lpal_shortcut", &ZqOptions::lpal_keys_off, 1, 0, 1 },
    { "zquest", "show_dithered_dark", &ZqOptions::dark_corner, 0, 0, 1 },
    { "zquest", "skip_layer_warning", &ZqOptions::no_layer_warning, 0, 0, 1 },
    { "zquest", "numerical_flags", &ZqOptions::flags_by_number, 0, 0, 1 },
    { "ZQ_GUI", "info_text_bg", &ZqOptions::info_bg, 0, 0, 1 },
    { "ZQ_GUI", "allowHideMouse", &ZqOptions::hide_mouse, 0, 0, 1 },
    { "zquest", "quick_compile_on_save", &ZqOptions::compile_on_save, 0, 0, 1 },
    { "zquest", "lister_pattern_matching", &ZqOptions::list_search, 1, 0, 1 },
    { "zquest", "autobrush", &ZqOptions::auto_brush, 1, 0, 1 },
    { "ZQ_GUI", "show_fav_combo_modes", &ZqOptions::favorite_modes, 1, 0, 1 },
    { "zquest", "drag_squares_from_center", &ZqOptions::drag_from_center, 0, 0, 1 },
    { "zquest", "smart_ffc_placement", &ZqOptions::smart_ffcs, 0, 0, 1 },
    { "zquest", "ttip_highlight", &ZqOptions::tip_frame, 1, 0, 1 },
    { "zquest", "no_preview", &ZqOptions::no_edges, 0, 0, 1 },
    { "zquest", "combo_protection", &ZqOptions::combo_protection, 1, 0, 1 },
    { "zquest", "save_drag_resize", &ZqOptions::save_window_size, 1, 0, 1 },
    { "zquest", "save_window_position", &ZqOptions::save_window_pos, 0, 0, 1 },
    { "zquest", "cursorblink_style", &ZqOptions::minimap_cursor, 1, 0, 2 },
    { "zquest", "combo_cursor_color", &ZqOptions::combo_cursor, 15, 0, 15 },
    { "zquest", "tpage_cursor_color", &ZqOptions::tile_page_cursor, 15, 0, 15 },
    { "zquest", "cpage_cursor_color", &ZqOptions::combo_page_cursor, 15, 0, 15 },
    { "zquest", "ttip_hl_color", &ZqOptions::tip_color, 13, 0, 15 },
    { "zquest", "checker_color_1", &ZqOptions::checker1, 7, 0, 15 },
    { "zquest", "checker_color_2", &ZqOptions::checker2, 8, 0, 15 },
    { "zquest", "layer_dither_bg", &ZqOptions::dither_bg, -1, -1, 15 },
    { "Compiler", "compile_success_sample", &ZqOptions::sfx_ok, 20, 0, WAV_COUNT - 1 },
    { "Compiler", "compile_error_sample", &ZqOptions::sfx_failed, 28, 0, WAV_COUNT - 1 },
    { "Compiler", "compile_finish_sample", &ZqOptions::sfx_slots, 20, 0, WAV_COUNT - 1 },
    { "Compiler", "compile_audio_volume", &ZqOptions::sfx_volume, 100, 0, 255 },
    { "zquest", "ttip_timer", &ZqOptions::tip_timer, 30, 0, 3600 },
    { "ZQ_GUI", "bottom_8_pixels", &ZqOptions::bottom8, 0, 0, 2 },
    { "zquest", "snapshot_scale", &ZqOptions::snapshot_scale, 2, 1, 5 },
    { "zquest", "undo_steps", &ZqOptions::undo_steps, 1, 0, 1 }
};

ZqOptions g_read;           // as in the file: only what has changed is written (2.53's own defaults differ)

// ---- the window ------------------------------------------------------------------------------------

struct Values : ZqOptions
{
    // 2.53's own options
    int mouse_scroll, save_paths, cycle, vsync, fps, brush, float_brush, reload, misaligned, animate, overwrite, tiles_protected,
        small_mode, ruleset, tips, plain_autosaves, hl_layer0;
    int invalid, backups, save_every, autosaves, grid_color, format, delay, rate, dither;
    int lock_aspect;        // the video settings' scaling

    Values() { memset((void *)this, 0, sizeof(*this)); }
};

struct OptEd
{
    bool open, close, want_ok, focus;
    Values v;
    std::vector<std::string> sounds;
    ImU32 colors[16];

    OptEd() : open(false), close(false), want_ok(false), focus(false) { memset(colors, 0, sizeof(colors)); }
};

OptEd g_ed;

struct Toggle
{
    const char *label;
    int Values::*v;
    int gen;                // the first interface that has it
    const char *help;
};

const Toggle kLeft[] =
{
    { "Save Paths", &Values::save_paths, 0x255, NULL },
    { "Palette Cycle", &Values::cycle, 0x255, NULL },
    { "Show FPS", &Values::fps, 0x255, NULL },
    { "Vsync", &Values::vsync, 0x255, NULL },
    { "Reload Last Quest", &Values::reload, 0x255, NULL },
    { "Animate Combos", &Values::animate, 0x255, NULL },
    { "Overwrite Protection", &Values::overwrite, 0x255, "Saving never writes over a quest file: only Save As with a new name saves." },
    { "Tile Protection", &Values::tiles_protected, 0x255, "Moving tiles, or copying over tiles that are used, asks first." },
    { "Combo Protection", &Values::combo_protection, 0x255, "Moving combos, or copying over combos that are used, asks first." },
    { "Show Ruleset Dialog on New Quest", &Values::ruleset, 0x255, NULL },
    { "Enable Tooltips", &Values::tips, 0x255, NULL },
    { "Tooltips Highlight Target", &Values::tip_frame, 0x255, NULL },
    { "No Next-Screen Preview", &Values::no_edges, 0x255, "The row or column of the neighboring screens around the map's screen isn't shown." },
    { "Disable Level Palette Shortcuts", &Values::lpal_keys_off, 0x255, "The keys that change the screen's level palette ([, ], { and }, and the numbers) do nothing but say so." },
    { "Show Darkness Corner Dither", &Values::dark_corner, 0x255, "If enabled, the upper-left of a dark screen will show a dithered indicator." },
    { "Skip Wrong Layer Flag Warning", &Values::no_layer_warning, 0x255, NULL },
    { "Sort Flag List by Flag Number", &Values::flags_by_number, 0x255, NULL },
    { "Use Small Mode", &Values::small_mode, 0x255, "ZQuest's small (320 by 240) screen. An interface with a size of its own keeps that." }
};

const Toggle kRight[] =
{
    { "Autosave Window Size Changes", &Values::save_window_size, 0x255, NULL },
    { "Lock Aspect Ratio", &Values::lock_aspect, 0x255, "The picture keeps its shape in a window of another shape (off: it fills the window)." },
    { "Autosave Window Position", &Values::save_window_pos, 0x255, NULL },
    { "Mouse Scroll", &Values::mouse_scroll, 0x255, "Bars above the combo columns: the pointer on one scrolls the column." },
    { "Combo Brush", &Values::brush, 0x255, "Show the combo you would place if you clicked" },
    { "Floating Brush", &Values::float_brush, 0x255, "Make the Combo Brush float above the screen instead of aligning flatly" },
    { "AutoBrush", &Values::auto_brush, 0x255, "Dragging over the combo columns sizes the brush by the combos dragged over (with Alt: for the next drawing only)." },
    { "Show Misaligns", &Values::misaligned, 0x255, "Show arrows at the edge of the screen to indicate solidity misalignments." },
    { "Show BG behind infotext", &Values::info_bg, 0x255, "Show black behind the top-left info text" },
    { "Allow Hiding Mouse", &Values::hide_mouse, 0x255, "When displaying the combo or alias brush, allow the normal cursor to be hidden." },
    { "Compile ZScript on Save", &Values::compile_on_save, 0x255, "Perform a 'quick compile', recompiling existing scripts and assigning to slots, when saving the quest." },
    { "Listers Use Pattern-Matching Search", &Values::list_search, 0x255, "Typing in a list goes to the row that starts with everything typed so far, or to the number typed (Backspace takes a letter back). Off: each letter goes to the next row that starts with it." },
    { "Show Favorite Combo Modes", &Values::favorite_modes, 0x255, "Overlays indicators over special entries in the Favorite Combos list for different drawing modes. (Aliases, Pools, Autocombos)" },
    { "No Highlight on Layer 0", &Values::hl_layer0, 0x255, "The View setting \"Highlight Current Layer\" does not hide layers when selecting Layer 0." },
    { "Drag Squares From Center", &Values::drag_from_center, 0x300, "When dragging 'squares' (FFCs, items, warp squares), drag by their center instead of their top-left." },
    { "Smart FFC Placement", &Values::smart_ffcs, 0x300, "When placing a new FFC, the 'Layer' will be set to the current layer being edited, and the 'Combo-Based Solid' flag will be checked." }
};

const char *const kColors[17] = { "Use Color 0", "Black", "Blue", "Green", "Cyan", "Red", "Magenta", "Brown", "Light Gray", "Dark Gray",
                                  "Light Blue", "Light Green", "Light Cyan", "Light Red", "Light Magenta", "Yellow", "White" };
const char *const kIntervals[11] = { "Disabled", "1 Minute", "2 Minutes", "3 Minutes", "4 Minutes", "5 Minutes", "6 Minutes", "7 Minutes",
                                     "8 Minutes", "9 Minutes", "10 Minutes" };
const char *const kMinimap[3] = { "White", "Black+White", "Red+Blue" };
const char *const kInvalid[3] = { "X Out", "Static", "Checkerboard" };
const char *const kDither[9] = { "Hide Layer", "1", "2", "3", "4", "5", "6", "7", "8" };
const char *const kFormats[6] = { "BMP", "GIF", "JPG", "PNG", "PCX", "TGA" };
const char *const kBottom[3] = { "No Cover", "Pixelated Cover", "Normal Cover" };
const char *const kScales[5] = { "1x", "2x", "3x", "4x", "5x" };

void tip(const char *text)
{
    if(text && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled) && ImGui::BeginTooltip())
    {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 26);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

void toggles(Values &v, const Toggle *t, int n)
{
    const int gen = zq_ui_profile_gen();

    for(int i = 0; i < n; ++i)
    {
        if(gen < t[i].gen)
            continue;

        bool on = v.*t[i].v != 0;

        if(ImGui::Checkbox(t[i].label, &on))
            v.*t[i].v = on ? 1 : 0;

        tip(t[i].help);
    }
}

// A setting's label, in the left part of its column; the control comes beside it.
void label(const char *text)
{
    const float x = ImGui::GetCursorPosX(), wide = ImGui::GetContentRegionAvail().x;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(text);
    ImGui::SameLine();
    ImGui::SetCursorPosX(x + wide * 0.54f);
    ImGui::SetNextItemWidth(wide * 0.46f);
}

void pick(const char *text, int &v, const char *const *names, int n, int first, const char *help = NULL)
{
    label(text);
    ImGui::PushID(text);
    int i = v - first;

    if(ImGui::Combo("##v", &i, names, n, n))
        v = i + first;

    ImGui::PopID();
    tip(help);
}

void color_square(int c)
{
    const float s = ImGui::GetFontSize();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + s, p.y + s), g_ed.colors[c & 15]);
    ImGui::GetWindowDrawList()->AddRect(p, ImVec2(p.x + s, p.y + s), ImGui::GetColorU32(ImGuiCol_Border));
    ImGui::Dummy(ImVec2(s, s));
    ImGui::SameLine();
}

void pick_color(const char *text, int &v, bool none = false, const char *help = NULL)
{
    label(text);
    ImGui::PushID(text);

    if(ImGui::BeginCombo("##v", kColors[v + 1], ImGuiComboFlags_HeightLargest))
    {
        for(int c = none ? -1 : 0; c < 16; ++c)
        {
            ImGui::PushID(c);

            if(c >= 0)
                color_square(c);

            if(ImGui::Selectable(kColors[c + 1], c == v))
                v = c;

            ImGui::PopID();
        }

        ImGui::EndCombo();
    }

    ImGui::PopID();
    tip(help);
}

void pick_sound(const char *text, int &v)
{
    const std::vector<std::string> &s = g_ed.sounds;
    label(text);
    ImGui::PushID(text);

    if(ImGui::BeginCombo("##v", v < (int)s.size() ? s[v].c_str() : "", ImGuiComboFlags_HeightLarge))
    {
        ImGuiListClipper clip;
        clip.Begin((int)s.size());

        if(ImGui::IsWindowAppearing())
            clip.IncludeItemByIndex(v);

        while(clip.Step())
            for(int i = clip.DisplayStart; i < clip.DisplayEnd; ++i)
            {
                ImGui::PushID(i);

                if(ImGui::Selectable(s[i].c_str(), i == v))
                    v = i;

                if(i == v && ImGui::IsWindowAppearing())
                    ImGui::SetScrollHereY(0.5f);

                ImGui::PopID();
            }

        ImGui::EndCombo();
    }

    ImGui::PopID();
}

void number(const char *text, int &v, int lo, int hi, const char *help = NULL)
{
    label(text);
    ImGui::PushID(text);
    ImGui::InputInt("##v", &v, 1, 10);

    if(!ImGui::IsItemActive())
        v = v < lo ? lo : v > hi ? hi : v;

    ImGui::PopID();
    tip(help);
}

void settings_left(Values &v)
{
    number("Auto-Backup Retention:", v.backups, -1, 1000, "How many backups to store for each qst file. Every time you save, a backup is made. Set to 0 to disable. -1 means no limit.");
    pick("Auto-Save Interval:", v.save_every, kIntervals, 11, 0);
    number("Auto-Save Retention:", v.autosaves, 1, 100, "How many timed-save backups to store for each qst file. Every x minutes, a backup of your unsaved changes is made.");
    bool plain = v.plain_autosaves != 0;

    if(ImGui::Checkbox("Uncompressed Auto Saves", &plain))
        v.plain_autosaves = plain ? 1 : 0;

    pick("Minimap Cursor:", v.minimap_cursor, kMinimap, 3, 0, "The color of the current screen outline on the minimap. Either solid or blinking between two colors.");
    pick_color("Grid Color:", v.grid_color);
    pick_color("Combo Column SelColor:", v.combo_cursor);
    pick_color("Tile Page SelColor:", v.tile_page_cursor);
    pick_color("Combo Page SelColor:", v.combo_page_cursor);
    pick_color("Tooltip Highlight SelColor:", v.tip_color);
    pick_color("Checker Color 1:", v.checker1);
    pick_color("Checker Color 2:", v.checker2);
    pick("Invalid Data BG:", v.invalid, kInvalid, 3, 0, "The background used for invalid data in the tile pages, favorite combos, map, and adjacent screens");
    pick_color("Layer Dither BG:", v.dither_bg, true, "The color used for the background when dithering the bottom layer.");
    pick("Layer Dither Size:", v.dither, kDither, 9, 0, "The size of the dither pattern used for non-highlighted layers.");
}

void settings_right(Values &v)
{
    number("Keyboard Repeat Delay:", v.delay, 0, 99999);
    number("Keyboard Repeat Rate:", v.rate, 0, 99999);
    label("Cursor Scale:");
    float scale = v.cursor_scale / 100.0f;

    if(ImGui::InputFloat("##cursor", &scale, 0.25f, 1.0f, "%.2f"))
        v.cursor_scale = int(scale * 100 + (scale < 0 ? -0.5f : 0.5f));

    if(!ImGui::IsItemActive())
        v.cursor_scale = v.cursor_scale < 100 ? 100 : v.cursor_scale > 500 ? 500 : v.cursor_scale;

    pick_sound("Compile SFX (OK):", v.sfx_ok);
    pick_sound("Compile SFX (Fail):", v.sfx_failed);
    pick_sound("Compile SFX (Slots):", v.sfx_slots);
    number("Compile SFX Volume:", v.sfx_volume, 0, 255, "0 to 255 (full volume)");
    pick("Bottom 8 pixels:", v.bottom8, kBottom, 3, 0, "The last 8 lines of a screen, which the player doesn't show in a 2.53 quest.");
    number("Tooltip Timer:", v.tip_timer, 0, 3600, "How many frames (60 a second) the pointer rests before a tooltip shows");
    pick("Snapshot Format:", v.format, kFormats, 6, 0);
    pick("Snapshot Scale:", v.snapshot_scale, kScales, 5, 1);
}

void options_layer(void *)
{
    OptEd &e = g_ed;

    if(!e.open)
        return;

    const float sc = zcui::scale();
    zq_fit_next_window(640 * sc, 540 * sc);

    if(e.focus)
    {
        ImGui::SetNextWindowFocus();
        e.focus = false;
    }

    bool open = true;

    if(ImGui::Begin("ZQuest Options###zqoptions", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        zq_keep_window_inside(640 * sc, 540 * sc);
        const float foot = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;

        if(ImGui::BeginTabBar("##tabs"))
        {
            for(int tab = 0; tab < 2; ++tab)
            {
                if(!ImGui::BeginTabItem(tab ? "Settings" : "Toggles"))
                    continue;

                if(ImGui::BeginChild("##page", ImVec2(0, -foot)))
                {
                    if(ImGui::BeginTable("##columns", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_PadOuterX))
                    {
                        ImGui::TableNextColumn();

                        if(tab)
                            settings_left(e.v);
                        else
                            toggles(e.v, kLeft, int(sizeof(kLeft) / sizeof(*kLeft)));

                        ImGui::TableNextColumn();

                        if(tab)
                            settings_right(e.v);
                        else
                            toggles(e.v, kRight, int(sizeof(kRight) / sizeof(*kRight)));

                        ImGui::EndTable();
                    }
                }

                ImGui::EndChild();
                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::Separator();

        if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
            e.want_ok = true;

        ImGui::SameLine();

        if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)))
            e.close = true;

        if(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))
        {
            if(ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsAnyItemActive())
                e.close = true;
        }
    }

    ImGui::End();

    if(!open)
        e.close = true;
}

void read_values(Values &v)
{
    static_cast<ZqOptions &>(v) = zq_opt;
    v.dark_corner = Flags & cNODARK ? 0 : 1;        // (View > Show Darkness changes it as well)
    v.mouse_scroll = MouseScroll;
    v.save_paths = SavePaths;
    v.cycle = CycleOn;
    v.vsync = Vsync;
    v.fps = ShowFPS;
    v.brush = ComboBrush;
    v.float_brush = FloatBrush;
    v.reload = OpenLastQuest;
    v.misaligned = ShowMisalignments;
    v.animate = AnimationOn;
    v.overwrite = OverwriteProtection;
    v.tiles_protected = TileProtection;
    v.small_mode = UseSmall;
    v.ruleset = RulesetDialog;
    v.tips = EnableTooltips;
    v.plain_autosaves = UncompressedAutoSaves;
    v.hl_layer0 = NoHighlightLayer0;
    v.invalid = vbound(InvalidStatic, 0, 2);
    v.backups = vbound(AutoBackupRetention, -1, 1000);
    v.save_every = vbound(AutoSaveInterval, 0, 10);
    v.autosaves = vbound(AutoSaveRetention + 1, 1, 100);    // (the number kept is stored less one, 2.53's way)
    v.grid_color = vbound(GridColor, 0, 15);
    v.format = vbound(SnapshotFormat, 0, 5);
    v.delay = KeyboardRepeatDelay;
    v.rate = KeyboardRepeatRate;
    v.dither = vbound(zq_view_dither, 0, 8);
    v.lock_aspect = zcdisplay::get().scaling != zcdisplay::SCALING_STRETCH;
}

void write_values(const Values &v, const Values &was)
{
    zq_opt = v;
    MouseScroll = v.mouse_scroll;
    SavePaths = v.save_paths;
    CycleOn = v.cycle;
    Vsync = v.vsync != 0;
    ShowFPS = v.fps != 0;
    ComboBrush = v.brush;
    FloatBrush = v.float_brush;
    OpenLastQuest = v.reload;
    ShowMisalignments = v.misaligned;
    AnimationOn = v.animate;
    OverwriteProtection = v.overwrite != 0;
    TileProtection = v.tiles_protected;
    UseSmall = v.small_mode;
    RulesetDialog = v.ruleset;
    EnableTooltips = v.tips;
    UncompressedAutoSaves = v.plain_autosaves;
    NoHighlightLayer0 = v.hl_layer0;
    InvalidStatic = v.invalid;
    AutoBackupRetention = v.backups;

    if(v.save_every != was.save_every)      // (a longer one than the list has stays)
        AutoSaveInterval = v.save_every;

    AutoSaveRetention = v.autosaves - 1;
    GridColor = v.grid_color;
    SnapshotFormat = v.format;
    KeyboardRepeatDelay = v.delay;
    KeyboardRepeatRate = v.rate;
    zq_view_dither = v.dither;

    if(v.dark_corner)
        Flags &= ~cNODARK;
    else
        Flags |= cNODARK;

    if(v.lock_aspect != was.lock_aspect)
    {
        zcdisplay::Settings s = zcdisplay::get();
        s.scaling = v.lock_aspect ? zcdisplay::SCALING_FIT : zcdisplay::SCALING_STRETCH;
        zcdisplay::set(s);
    }
}

int g_applied = -1;         // the interface the settings below are applied for: 0 2.53's, 1 a newer one
int g_nodark[2];            // each one's own darkness switch, while the other is shown

} // namespace

void zq_options_load()
{
    for(size_t i = 0; i < sizeof(kKeys) / sizeof(*kKeys); ++i)
        zq_opt.*kKeys[i].v = vbound(get_config_int(kKeys[i].section, kKeys[i].name, kKeys[i].def), kKeys[i].lo, kKeys[i].hi);

    // (as upstream: Tile Protection's, until it has been set on its own)
    zq_opt.combo_protection = get_config_int("zquest", "combo_protection", get_config_int("zquest", "tile_protection", 1)) ? 1 : 0;
    zq_opt.cursor_scale = vbound(int(get_config_float("zquest", "cursor_scale_large", 1.5f) * 100 + 0.5f), 100, 500);
    g_read = zq_opt;
    g_nodark[1] = zq_opt.dark_corner ? 0 : cNODARK;
}

void zq_options_save()
{
    if(g_applied == 1)      // (the View menu's own switch)
        zq_opt.dark_corner = Flags & cNODARK ? 0 : 1;

    for(size_t i = 0; i < sizeof(kKeys) / sizeof(*kKeys); ++i)
        if(zq_opt.*kKeys[i].v != g_read.*kKeys[i].v)
            set_config_int(kKeys[i].section, kKeys[i].name, zq_opt.*kKeys[i].v);

    if(zq_opt.cursor_scale != g_read.cursor_scale)
        set_config_float("zquest", "cursor_scale_large", zq_opt.cursor_scale / 100.0f);

    g_read = zq_opt;
}

void zq_options_apply()
{
    const int on = zq_opt_on() ? 1 : 0;

    if(on != g_applied)
    {
        if(g_applied >= 0)
            g_nodark[g_applied] = Flags & cNODARK;

        Flags = (Flags & ~cNODARK) | g_nodark[on];
        g_applied = on;
    }

    tooltip_maxtimer = on ? zq_opt.tip_timer : 30;
    zcui_dialogs_list_typing(on ? (zq_opt.list_search ? 2 : 1) : 0);
    zcport_mouse_set_scale(on ? zq_opt.cursor_scale : 100);
}

bool zq_options_window()
{
    if(!zcui::available())
        return false;

    Values was;
    read_values(was);
    {
        zcui::Lock lock;

        if(g_ed.open)
            return true;

        g_ed = OptEd();
        g_ed.open = g_ed.focus = true;
        g_ed.v = was;

        for(int i = 0; i < WAV_COUNT; ++i)
        {
            char l[64];
            snprintf(l, sizeof(l), "%3d: %.36s", i, i && sfx_string[i] ? sfx_string[i] : i ? "" : "(None)");
            g_ed.sounds.push_back(l);
        }

        for(int i = 0; i < 16; ++i)
        {
            const RGB &c = RAMpal[vc(i)];
            g_ed.colors[i] = IM_COL32(c.r * 255 / 63, c.g * 255 / 63, c.b * 255 / 63, 255);
        }
    }

    const int layer = zcui::add_layer(options_layer, NULL, 590);
    zcui::begin_session();
    OptEd now;

    for(;;)
    {
        zcui::wait_frame(100);
        {
            zcui::Lock lock;
            now = g_ed;
        }

        if(now.want_ok || now.close || !zcui::available())
            break;
    }

    zcui::end_session();
    zcui::remove_layer(layer);
    {
        zcui::Lock lock;
        g_ed.open = false;
    }

    if(now.want_ok && !now.close)
    {
        // (a number being typed when OK was pressed)
        now.v.backups = vbound(now.v.backups, -1, 1000);
        now.v.autosaves = vbound(now.v.autosaves, 1, 100);
        now.v.delay = vbound(now.v.delay, 0, 99999);
        now.v.rate = vbound(now.v.rate, 0, 99999);
        now.v.cursor_scale = vbound(now.v.cursor_scale, 100, 500);
        now.v.sfx_volume = vbound(now.v.sfx_volume, 0, 255);
        now.v.tip_timer = vbound(now.v.tip_timer, 0, 3600);
        write_values(now.v, was);
        zq_options_apply();
    }

    return true;
}

bool zq_checkers(BITMAP *dest, int x, int y, int w, int h, int square)
{
    if(InvalidStatic != 2 || !zq_opt_on())      // (2.53's interface: its static)
        return false;

    const int cell = square / 2 > 0 ? square / 2 : 1;

    for(int cy = 0; cy * cell < h; ++cy)
        for(int cx = 0; cx * cell < w; ++cx)
        {
            const int x2 = (cx + 1) * cell < w ? (cx + 1) * cell : w, y2 = (cy + 1) * cell < h ? (cy + 1) * cell : h;
            rectfill(dest, x + cx * cell, y + cy * cell, x + x2 - 1, y + y2 - 1, vc((cx ^ cy) & 1 ? zq_opt.checker1 : zq_opt.checker2));
        }

    return true;
}

void zq_compile_sound(int sample)
{
    if(sample <= 0 || sample >= WAV_COUNT || !customsfxdata[sample].data)
        return;

    play_sample(&customsfxdata[sample], zq_opt.sfx_volume, 128, 1000, 0);
}
