// 3.0's Layer Data and Undercombos windows (upstream's zq/dialog/layer_dialog.cpp and undercombo_dlg.cpp) for 2.55 and
// 3.0 quests; 2.53 quests keep 2.53's. Part of zq_cpool_editor.cpp, whose sessions, combo pictures and picker they use.
//
// Written for the port (behavior from upstream ZQuest Classic, GPL; no jwin or Allegro code).

int findblankcombo();                       // zquest.cpp

namespace
{

// ---- a screen's layers ----------------------------------------------------------------

enum { AUTOLAYER_SCREENS, AUTOLAYER_LAYERS, AUTOLAYER_ANY };    // for: unused screens, screens without this layer, all

struct LayerEditor
{
    int map, screen, maps;
    int lmap[6], lscr[6];
    bool see_through[6], see_through_set[6], back[2];
    bool blank[6];                          // the screen as it is has no such layer
    bool queued[6];                         // "Auto": the layer of every screen of the map
    int amap[6], amode[6];
    int setting, tmap, tmode;               // the one being set up (0: none)
    int now[6];                             // what the map's unused screens have
    bool busy;

    LayerEditor() { memset(this, 0, sizeof(*this)); }
};

LayerEditor g_le;

void auto_popup()
{
    LayerEditor &e = g_le;
    char title[96];
    snprintf(title, sizeof(title), "Autolayer %d for Map %d###zqautolayer", e.setting, e.map + 1);
    bool open = true;

    if(!ImGui::BeginPopupModal(title, &open, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize))
        return;

    const float sc = zcui::scale();
    const int l = e.setting - 1;
    char label[48];
    snprintf(label, sizeof(label), "Map for layer %d (0: none)", e.setting);
    ImGui::SetNextItemWidth(110 * sc);

    if(ImGui::InputInt(label, &e.tmap))
        e.tmap = clampi(e.tmap, 0, e.maps);

    ImGui::RadioButton("Only Blank Screens", &e.tmode, AUTOLAYER_SCREENS);
    ImGui::SetItemTooltip("Only the map's screens that aren't in use.");
    ImGui::RadioButton("Only Blank Layers", &e.tmode, AUTOLAYER_LAYERS);
    ImGui::SetItemTooltip("Only screens that have nothing on this layer.");
    ImGui::RadioButton("Overwrite Layers", &e.tmode, AUTOLAYER_ANY);
    ImGui::SetItemTooltip("Every screen of the map.");
    ImGui::TextDisabled("Each screen gets the screen of the same number of that map,");
    ImGui::TextDisabled("and so do screens of this map that are first used later.");

    if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
    {
        e.queued[l] = true;
        e.amap[l] = e.tmap;
        e.amode[l] = e.tmode;

        if(e.tmode != AUTOLAYER_LAYERS || e.blank[l])
        {
            e.lmap[l] = e.tmap;
            e.lscr[l] = e.tmap ? e.screen : 0;
        }

        open = false;
    }

    ImGui::SameLine();

    if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)))
        open = false;

    if(e.queued[l])
    {
        ImGui::SameLine();

        if(ImGui::Button("Don't set the map"))
        {
            e.queued[l] = false;
            open = false;
        }
    }

    if(zq_modal_escape(e.busy))
        open = false;

    if(!open)
    {
        e.setting = 0;
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void layers_layer(void *)
{
    LayerEditor &e = g_le;

    char title[96];
    snprintf(title, sizeof(title), "Layer Data for Map %d Screen %02X###zqlayers", e.map + 1, e.screen);

    if(!begin_window(title, 620, 330))
        return;

    const float sc = zcui::scale();
    bool setting = false;

    if(ImGui::BeginTable("layers", 6, ImGuiTableFlags_SizingStretchProp))
    {
        ImGui::TableSetupColumn("Layer");
        ImGui::TableSetupColumn("Map");
        ImGui::TableSetupColumn("Screen (hex)");
        ImGui::TableSetupColumn("Transparent");
        ImGui::TableSetupColumn("Background");
        ImGui::TableSetupColumn("Whole map");
        ImGui::TableHeadersRow();

        for(int q = 0; q < 6; ++q)
        {
            ImGui::PushID(q);
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::Text("%d", q + 1);
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(100 * sc);

            if(ImGui::InputInt("##map", &e.lmap[q]))
                e.lmap[q] = clampi(e.lmap[q], 0, e.maps);

            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(100 * sc);
            const int one = 1, row = 16;

            if(ImGui::InputScalar("##scr", ImGuiDataType_S32, &e.lscr[q], &one, &row, "%02X", ImGuiInputTextFlags_CharsHexadecimal))
                e.lscr[q] = clampi(e.lscr[q], 0, MAPSCRS - 1);

            ImGui::TableNextColumn();

            if(ImGui::Checkbox("##see", &e.see_through[q]))
                e.see_through_set[q] = true;

            ImGui::TableNextColumn();

            if(q == 1 || q == 2)
            {
                ImGui::Checkbox("##back", &e.back[q - 1]);
                ImGui::SetItemTooltip("The layer is drawn behind the screen's own combos.");
            }

            ImGui::TableNextColumn();

            if(ImGui::Button(e.queued[q] ? "Auto*" : "Auto", ImVec2(70 * sc, 0)))
            {
                e.setting = q + 1;
                e.tmap = e.queued[q] ? e.amap[q] : e.now[q] ? e.now[q] : e.lmap[q];
                e.tmode = e.queued[q] ? e.amode[q] : AUTOLAYER_LAYERS;
                setting = true;
            }

            ImGui::SetItemTooltip("Sets this layer for all the map's screens.");
            ImGui::PopID();
        }

        ImGui::EndTable();
    }

    if(setting)
        ImGui::OpenPopup("###zqautolayer");

    const bool sub = e.setting != 0;

    if(sub)
        auto_popup();

    int n = 0;

    for(int q = 0; q < 6; ++q)
        n += e.queued[q];

    if(n)
        ImGui::Text("* %d layer%s set for the whole map with OK", n, n == 1 ? " is" : "s are");
    else
        ImGui::TextUnformatted("");

    if(sub)
        ImGui::BeginDisabled();             // (an Escape that closes the small window isn't this one's too)

    ok_cancel_row();

    if(sub)
    {
        ImGui::EndDisabled();
        g_s.close = false;
    }

    ImGui::End();
}

// A layer's screen that isn't in use yet starts with a combo that shows nothing, as 2.53's Layer Data has it.
void layer_screen_used(int map, int screen)
{
    const size_t index = (size_t)map * MAPSCRS + screen;

    if(map < 0 || index >= TheMaps.size() || (TheMaps[index].valid & mVALID))
        return;

    mapscr &m = TheMaps[index];
    m.valid |= mVALID;
    const int blank = findblankcombo();

    for(int i = 0; i < 176; ++i)
        m.data[i] = blank;
}

bool layers_commit()
{
    LayerEditor e;
    {
        zcui::Lock lock;
        e = g_le;
    }

    mapscr &s = TheMaps[(size_t)e.map * MAPSCRS + e.screen];

    for(int q = 0; q < 6; ++q)
    {
        if(!e.queued[q])
            continue;

        for(int j = 0; j < 128; ++j)
        {
            mapscr &m = TheMaps[(size_t)e.map * MAPSCRS + j];

            if((e.amode[q] == AUTOLAYER_SCREENS && (m.valid & mVALID)) || (e.amode[q] == AUTOLAYER_LAYERS && m.layermap[q]))
                continue;

            m.layermap[q] = (byte)e.amap[q];
            m.layerscreen[q] = e.amap[q] ? (byte)j : 0;

            if(e.amap[q] && (m.valid & mVALID))
                layer_screen_used(e.amap[q] - 1, j);
        }
    }

    // and for the screens still unused, now and when the quest is opened again
    ZqMapDefaults d;

    if(zq255_map_defaults(e.map, d))
    {
        for(int q = 0; q < 6; ++q)
            if(e.queued[q])
                d.layers[q] = (word)e.amap[q];

        zq255_map_defaults_set(e.map, d);
    }

    for(int q = 0; q < 6; ++q)
    {
        s.layermap[q] = (byte)e.lmap[q];
        s.layerscreen[q] = (byte)e.lscr[q];

        if(e.see_through_set[q])
            s.layeropacity[q] = e.see_through[q] ? 128 : 255;

        if(e.lmap[q])
            layer_screen_used(e.lmap[q] - 1, e.lscr[q]);
    }

    s.flags7 = (byte)((s.flags7 & ~(fLAYER2BG | fLAYER3BG)) | (e.back[0] ? fLAYER2BG : 0) | (e.back[1] ? fLAYER3BG : 0));
    saved = false;
    return true;
}

// ---- undercombos ----------------------------------------------------------------------

struct UnderEditor
{
    int map, screen;
    bool has[7];                            // the screen has that layer
    int was[7], was_cs[7], now[7], now_cs[7];
    bool on[7], set[7];                     // the whole map: set for this layer
    bool whole, to_whole, overwrite, sure, busy;
    int draw, draw_cs;                      // the combo the map is drawn with

    UnderEditor() { memset(this, 0, sizeof(*this)); }
};

UnderEditor g_ue;

mapscr *under_screen(int map, int screen, int layer)
{
    const size_t index = (size_t)map * MAPSCRS + screen;

    if(!layer)
        return &TheMaps[index];

    const int lm = TheMaps[index].layermap[layer - 1];
    const size_t at = (size_t)(lm - 1) * MAPSCRS + TheMaps[index].layerscreen[layer - 1];
    return lm < 1 || lm > map_count || at >= TheMaps.size() ? NULL : &TheMaps[at];
}

void under_layer(void *)
{
    UnderEditor &e = g_ue;
    char title[96];

    if(e.whole)
        snprintf(title, sizeof(title), "Undercombos for Whole Map %d###zqunder", e.map + 1);
    else
        snprintf(title, sizeof(title), "Undercombos for Map %d Screen %02X###zqunder", e.map + 1, e.screen);

    if(!begin_window(title, 560, 520))
        return;

    if(g_s.pick_done)
    {
        const int l = g_s.pick_arg;
        g_s.pick_done = false;

        if(g_s.pick_ok && l >= 0 && l < 7)
        {
            e.now[l] = g_s.pick_cid;
            e.now_cs[l] = g_s.pick_cs;
            e.set[l] = true;
        }
    }

    const float sc = zcui::scale();
    ImGui::BeginChild("##body", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() * 2.2f));
    ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(e.whole ? "The undercombo of a layer past 0 is that of the screen a map's screen has as that layer. Unchecked layers and "
                                     "screens that aren't in use are left as they are."
                                   : "The undercombo of a layer past 0 is that of the screen assigned as that layer. Click a combo to pick another.");
    ImGui::PopTextWrapPos();

    if(ImGui::BeginTable("under", 4, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn("Layer");
        ImGui::TableSetupColumn(e.whole ? "" : "Now");
        ImGui::TableSetupColumn("New");
        ImGui::TableSetupColumn("");
        ImGui::TableHeadersRow();

        for(int q = 0; q < 7; ++q)
        {
            if(!e.whole && !e.has[q])
                continue;

            ImGui::PushID(q);
            ImGui::TableNextColumn();
            char l[8];
            snprintf(l, sizeof(l), "%d", q);

            if(e.whole)
                ImGui::Checkbox(l, &e.on[q]);
            else
                ImGui::TextUnformatted(l);

            ImGui::TableNextColumn();

            if(!e.whole)
            {
                ImGui::BeginDisabled();
                combo_swatch("##was", e.was[q], e.was_cs[q], 32 * sc);
                ImGui::EndDisabled();
            }

            ImGui::TableNextColumn();
            ImGui::BeginDisabled(e.whole && !e.on[q]);

            if(combo_swatch("##now", e.now[q], e.now_cs[q], 32 * sc))
                ask_pick(PK_UNDER, q, e.now[q], e.now_cs[q]);

            ImGui::TableNextColumn();
            ImGui::Text("Combo %d, CSet %d", e.now[q], e.now_cs[q]);

            if(ImGui::SmallButton("Use the drawing combo"))
            {
                e.now[q] = e.draw;
                e.now_cs[q] = e.draw_cs;
                e.set[q] = true;
            }

            ImGui::EndDisabled();
            ImGui::PopID();
        }

        ImGui::EndTable();
    }

    if(e.whole)
    {
        ImGui::Checkbox("Overwrite", &e.overwrite);
        ImGui::SameLine();
        help_marker("If checked, all undercombos will be overwritten.\nIf unchecked, only undercombos set to combo 0 will be overwritten.");
    }

    ImGui::EndChild();

    // the whole map is asked about before OK does it
    const bool asked = g_s.want_ok, asking = ImGui::IsPopupOpen("Are you sure?###zqundersure");
    ok_cancel_row();

    if(asking)
        g_s.close = false;                  // (an Escape is the box's then)

    if(!e.whole)
    {
        ImGui::SameLine();

        if(ImGui::Button("For Whole Map"))
            e.to_whole = g_s.want_ok = true;

        ImGui::SetItemTooltip("Sets these, then goes on to the undercombos of all of the map's screens.");
    }
    else if(!asked && g_s.want_ok && !e.sure)
    {
        g_s.want_ok = false;
        ImGui::OpenPopup("Are you sure?###zqundersure");
    }

    if(ImGui::BeginPopupModal("Are you sure?###zqundersure", NULL, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("This will set undercombos for this entire map, and the checked layers!");
        ImGui::TextUnformatted(e.overwrite ? "All undercombos will be overwritten!" : "Only blank undercombos (set to combo 0) will be overwritten.");

        if(ImGui::Button("Yes", ImVec2(90 * sc, 0)))
        {
            e.sure = g_s.want_ok = true;
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();

        if(ImGui::Button("No", ImVec2(90 * sc, 0)) || zq_modal_escape(e.busy))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
    }

    ImGui::End();
}

bool under_commit()
{
    UnderEditor e;
    {
        zcui::Lock lock;
        e = g_ue;
        g_ue.to_whole = g_ue.sure = false;
    }

    if(e.whole)
    {
        for(int j = 0; j < 128; ++j)
        {
            if(!(TheMaps[(size_t)e.map * MAPSCRS + j].valid & mVALID))
                continue;

            for(int q = 0; q < 7; ++q)
            {
                mapscr *const m = e.on[q] ? under_screen(e.map, j, q) : NULL;

                if(!m || (!e.overwrite && m->undercombo) || (m->undercombo == e.now[q] && m->undercset == e.now_cs[q]))
                    continue;

                m->undercombo = (word)e.now[q];
                m->undercset = (byte)e.now_cs[q];
                m->valid |= mVALID;
                saved = false;
            }
        }

        return true;
    }

    for(int q = 0; q < 7; ++q)
    {
        mapscr *const m = e.has[q] ? under_screen(e.map, e.screen, q) : NULL;

        if(!m || (m->undercombo == e.now[q] && m->undercset == e.now_cs[q]))
            continue;

        m->undercombo = (word)e.now[q];
        m->undercset = (byte)e.now_cs[q];
        saved = false;

        if(q)
            m->valid |= mVALID;
    }

    if(!e.to_whole)
        return true;

    zcui::Lock lock;
    g_ue.whole = true;
    return false;                           // (the window stays, for the map)
}

} // namespace

// Screen > Layers of 2.55 and 3.0 quests. True when OK was pressed.
bool zq_edit_layers(int map, int screen)
{
    if(!zcui::available() || (size_t)map * MAPSCRS + screen >= TheMaps.size())
        return false;

    {
        zcui::Lock lock;

        if(g_s.open)
            return false;

        const mapscr &s = TheMaps[(size_t)map * MAPSCRS + screen];
        LayerEditor &e = g_le;
        e = LayerEditor();
        e.map = map;
        e.screen = screen;
        e.maps = map_count;
        e.back[0] = (s.flags7 & fLAYER2BG) != 0;
        e.back[1] = (s.flags7 & fLAYER3BG) != 0;
        ZqMapDefaults d;
        const bool own = zq255_map_defaults(map, d);

        for(int q = 0; q < 6; ++q)
        {
            e.lmap[q] = s.layermap[q];
            e.lscr[q] = s.layerscreen[q];
            e.see_through[q] = s.layeropacity[q] < 255;
            e.blank[q] = !s.layermap[q];
            e.now[q] = own ? d.layers[q] : 0;
        }
    }

    return run_session(EK_LAYERS, layers_layer, layers_commit);
}

// Screen > Undercombo of 2.55 and 3.0 quests.
bool zq_edit_undercombos(int map, int screen)
{
    if(!zcui::available() || (size_t)map * MAPSCRS + screen >= TheMaps.size())
        return false;

    {
        zcui::Lock lock;

        if(g_s.open)
            return false;

        UnderEditor &e = g_ue;
        e = UnderEditor();
        e.map = map;
        e.screen = screen;
        e.draw = Combo;
        e.draw_cs = CSet;

        for(int q = 0; q < 7; ++q)
        {
            const mapscr *const m = under_screen(map, screen, q);
            e.has[q] = e.on[q] = m != NULL;
            e.was[q] = e.now[q] = m ? m->undercombo : 0;
            e.was_cs[q] = e.now_cs[q] = m ? m->undercset : CSet;
        }
    }

    return run_session(EK_UNDER, under_layer, under_commit);
}
