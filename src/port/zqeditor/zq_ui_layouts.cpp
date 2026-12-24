// zq_ui_layouts.cpp: the main screens of 2.55's and 3.0's ZQuest, 912x684: Compact (the map at 3x beside a
// narrow combo pane) and expanded (the map at 2x with its edges beside a wide one), each with its combo
// columns apart (combos at 16 px) or merged (half as many columns, the combos at 32 px).
// The main screen's buttons change between them (zq_ui_change_mode); zq_ui_profile.h says what a row is.
//
// Written for the port, data only (places from upstream ZQuest Classic's load_size_poses, GPL). This
// editor has all nine page tabs (upstream's Compact: six), its layer panel is a row of its own there,
// and each combo column has its alias preview (upstream: one for all).

#include "precompiled.h" //always first

#include "port/zqeditor/zq_ui_profile.h"

namespace
{

const zq_ui_rect compact[] =
{
    { "mapscreen", -1, 0, 16, 3, 0 },
    { "combolist_window", -1, 768, 0, 144, 548 },
    { "combo_preview", -1, 872, 6, 32, 32 },
    { "favorites_window", -1, 768, 548, 144, 136 },
    { "favorites_list", -1, 776, 564, 8, 7 },
    { "map_page_bar", 0, 0, 544, 32, 20 },
    { "map_page_bar", 1, 32, 544, 32, 20 },
    { "map_page_bar", 2, 64, 544, 32, 20 },
    { "map_page_bar", 3, 96, 544, 32, 20 },
    { "map_page_bar", 4, 128, 544, 32, 20 },
    { "map_page_bar", 5, 160, 544, 32, 20 },
    { "map_page_bar", 6, 192, 544, 32, 20 },
    { "map_page_bar", 7, 224, 544, 32, 20 },
    { "map_page_bar", 8, 256, 544, 32, 20 },
    { "layer_panel", -1, 0, 564, 768, 20 },
    { "minimap", -1, 3, 587, 151, 97 },
    { "panel", -1, 154, 584, 226, 100 },
    { "commands_window", -1, 380, 584, 388, 100 },
    { "commands_list", -1, 410, 587, 4, 5 },
};

const zq_ui_rect compact_apart[] =
{
    { "combocolumns", -1, 0, 0, 2, 16 },
    { "combolist", 0, 773, 54, 4, 30 },
    { "combolist", 1, 842, 54, 4, 30 },
    { "comboaliaslist", 0, 773, 54, 4, 26 },
    { "comboaliaslist", 1, 842, 54, 4, 26 },
    { "comboalias_preview", 0, 773, 476, 64, 64 },
    { "comboalias_preview", 1, 842, 476, 64, 64 },
    { "combolistscrollers", 0, 794, 40, 11, 11 },
    { "combolistscrollers", 1, 863, 40, 11, 11 },
};

const zq_ui_rect compact_merged[] =
{
    { "combocolumns", -1, 0, 0, 1, 32 },
    { "combolist", 0, 776, 54, 4, 15 },
    { "comboaliaslist", 0, 776, 54, 4, 13 },
    { "comboalias_preview", 0, 808, 476, 64, 64 },
    { "combolistscrollers", 0, 863, 40, 11, 11 },
};

// 2.55's expanded screen: 2.53's Large one grown
const zq_ui_rect expanded_255[] =
{
    { "combolist_window", -1, 576, 0, 336, 548 },
    { "combo_preview", -1, 704, 6, 32, 32 },
    { "favorites_window", -1, 576, 548, 336, 136 },
    { "favorites_list", -1, 584, 564, 20, 7 },
    { "panel", -1, 154, ZQ_UI_KEEP, 54, 192 },
    { "commands_window", -1, 208, ZQ_UI_KEEP, 368, 192 },
    { "commands_list", -1, 216, ZQ_UI_KEEP, 4, 9 },
};

const zq_ui_rect expanded_300[] =
{
    { "mapscreen", -1, 0, 16, 2, 1 },
    { "combolist_window", -1, 576, 0, 336, 548 },
    { "combo_preview", -1, 704, 6, 32, 32 },
    { "favorites_window", -1, 576, 548, 336, 136 },
    { "favorites_list", -1, 584, 564, 20, 7 },
    { "layer_panel", -1, 0, 452, 576, 16 },
    { "minimap", -1, 3, 472, 151, 97 },
    { "panel", -1, 154, 468, 54, 216 },
    { "commands_window", -1, 208, 468, 368, 216 },
    { "commands_list", -1, 216, 490, 4, 10 },
};

const zq_ui_rect expanded_apart[] =
{
    { "combocolumns", -1, 0, 0, 4, 16 },
    { "combolist", 0, 592, 60, 4, 30 },
    { "combolist", 1, 672, 60, 4, 30 },
    { "combolist", 2, 752, 60, 4, 30 },
    { "combolist", 3, 832, 60, 4, 30 },
    { "comboaliaslist", 0, 592, 60, 4, 25 },
    { "comboaliaslist", 1, 672, 60, 4, 25 },
    { "comboaliaslist", 2, 752, 60, 4, 25 },
    { "comboaliaslist", 3, 832, 60, 4, 25 },
    { "comboalias_preview", 0, 592, 476, 64, 64 },
    { "comboalias_preview", 1, 672, 476, 64, 64 },
    { "comboalias_preview", 2, 752, 476, 64, 64 },
    { "comboalias_preview", 3, 832, 476, 64, 64 },
    { "combolistscrollers", 0, 613, 47, 11, 11 },
    { "combolistscrollers", 1, 693, 47, 11, 11 },
    { "combolistscrollers", 2, 773, 47, 11, 11 },
    { "combolistscrollers", 3, 853, 47, 11, 11 },
};

const zq_ui_rect expanded_merged[] =
{
    { "combocolumns", -1, 0, 0, 2, 32 },
    { "combolist", 0, 602, 60, 4, 15 },
    { "combolist", 1, 756, 60, 4, 15 },
    { "comboaliaslist", 0, 602, 60, 4, 12 },
    { "comboaliaslist", 1, 756, 60, 4, 12 },
    { "comboalias_preview", 0, 634, 476, 64, 64 },
    { "comboalias_preview", 1, 788, 476, 64, 64 },
    { "combolistscrollers", 0, 655, 47, 11, 11 },
    { "combolistscrollers", 1, 809, 47, 11, 11 },
};

#define ROWS(a) a, (int)(sizeof(a) / sizeof(a[0]))

const zq_ui_layout l_255[4] =
{
    { "2.55 expanded", 1, 912, 684, ROWS(expanded_255), ROWS(expanded_apart), zq_ui_modes_255 },
    { "2.55 expanded, merged", 1, 912, 684, ROWS(expanded_255), ROWS(expanded_merged), zq_ui_modes_255 },
    { "2.55 compact", 1, 912, 684, ROWS(compact), ROWS(compact_apart), zq_ui_modes_255 },
    { "2.55 compact, merged", 1, 912, 684, ROWS(compact), ROWS(compact_merged), zq_ui_modes_255 },
};

const zq_ui_layout l_300[4] =
{
    { "3.0 expanded", 1, 912, 684, ROWS(expanded_300), ROWS(expanded_apart), zq_ui_modes_300 },
    { "3.0 expanded, merged", 1, 912, 684, ROWS(expanded_300), ROWS(expanded_merged), zq_ui_modes_300 },
    { "3.0 compact", 1, 912, 684, ROWS(compact), ROWS(compact_apart), zq_ui_modes_300 },
    { "3.0 compact, merged", 1, 912, 684, ROWS(compact), ROWS(compact_merged), zq_ui_modes_300 },
};

} // namespace

extern const zq_ui_layout *const zq_ui_modes_255[4] = { &l_255[0], &l_255[1], &l_255[2], &l_255[3] };
extern const zq_ui_layout *const zq_ui_modes_300[4] = { &l_300[0], &l_300[1], &l_300[2], &l_300[3] };
