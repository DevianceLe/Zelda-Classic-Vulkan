// zq_cset_window.cpp - Edit CSet in 3.0's interface: the sixteen colours, a colour picker, and a colour typed
// as 0-255 values or in hex. (2.53's own window, in zq_cset.cpp, stays with the interfaces up to 2.55.)
//
// Written for the port (no jwin or Allegro code). What it can do follows upstream's (zq/zq_cset.cpp).

#include "precompiled.h" //always first

#include <math.h>
#include <string.h>

#include "zc_alleg.h"
#include "zdefs.h"
#include "colors.h"
#include "pal.h"
#include "zquest.h"
#include "zcport/ui.h"
#include "zq_imgui_fit.h"

#include <imgui.h>

extern bool saved;

namespace
{

struct CsetEd
{
    bool open, focus, ok, close;
    int cur, copied;
    byte was[16][3], now[16][3];    // 0 to 63, as the quest has them
    float edit[3];                  // the current one as the picker has it, finer than that
    int edit_of;                    // whose that is (-1: to be read again)
};

CsetEd g_ed;

int wide(int v)                     // 0-63 as 0-255, as upstream scales them
{
    return (v << 2) | (v >> 4);
}

ImU32 shown(const byte *c)
{
    return IM_COL32(wide(c[0]), wide(c[1]), wide(c[2]), 255);
}

void swap_colors(byte *a, byte *b)
{
    byte t[3];
    memcpy(t, a, 3);
    memcpy(a, b, 3);
    memcpy(b, t, 3);
}

// A row of the sixteen; 'now' ones can be picked and dragged.
void row(CsetEd &e, bool now, float size, float gap)
{
    ImDrawList *d = ImGui::GetWindowDrawList();

    for(int i = 0; i < 16; ++i)
    {
        ImGui::PushID(now ? i : i + 16);

        if(i)
            ImGui::SameLine(0, gap);

        byte *c = now ? e.now[i] : e.was[i];
        const bool pressed = ImGui::InvisibleButton("##c", ImVec2(size, size));
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        d->AddRectFilled(a, b, shown(c));
        d->AddRect(a, b, ImGui::GetColorU32(ImGuiCol_Border));

        if(now && i == e.cur)
        {
            d->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), IM_COL32_BLACK, 0.0f, 3.0f);
            d->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), IM_COL32_WHITE, 0.0f, 1.5f);
        }

        if(now && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip))
        {
            ImGui::SetDragDropPayload("cset color", &i, sizeof(i));
            ImGui::EndDragDropSource();
        }

        if(now && ImGui::BeginDragDropTarget())
        {
            if(const ImGuiPayload *p = ImGui::AcceptDragDropPayload("cset color"))
            {
                const int from = *(const int *)p->Data;

                if(ImGui::GetIO().KeyCtrl)
                    memcpy(e.now[i], e.now[from], 3);
                else
                    swap_colors(e.now[i], e.now[from]);

                e.cur = i;
                e.edit_of = -1;
            }

            ImGui::EndDragDropTarget();
        }

        if(pressed)
        {
            if(now)
                e.cur = i;
            else
                memcpy(e.now[e.cur], c, 3);     // (one of before, for the current one)

            e.edit_of = -1;
        }

        ImGui::SetItemTooltip("%s %d: #%02X%02X%02X%s", now ? "Color" : "Before, color", i, wide(c[0]), wide(c[1]), wide(c[2]),
                              now ? "\nDrag it onto another one to swap them (with Ctrl: to copy it there)." : "\nClick: the current color becomes this one.");
        ImGui::PopID();
    }
}

void keys(CsetEd &e)
{
    if(ImGui::GetIO().WantTextInput || !ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) || ImGui::IsAnyItemActive())
        return;

    const int before = e.cur;

    if(ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
        e.cur = (e.cur + 15) & 15;

    if(ImGui::IsKeyPressed(ImGuiKey_RightArrow))
        e.cur = (e.cur + 1) & 15;

    if(before != e.cur)
    {
        if(ImGui::GetIO().KeyCtrl)
            swap_colors(e.now[before], e.now[e.cur]);

        e.edit_of = -1;
    }

    if(ImGui::IsKeyPressed(ImGuiKey_C, false))
        e.copied = e.cur;

    if(e.copied >= 0 && ImGui::IsKeyPressed(ImGuiKey_V, false))
    {
        memcpy(e.now[e.cur], e.now[e.copied], 3);
        e.edit_of = -1;
    }

    if(e.copied >= 0 && ImGui::IsKeyPressed(ImGuiKey_M, false))
    {
        swap_colors(e.now[e.cur], e.now[e.copied]);
        e.edit_of = -1;
    }

    if(ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        e.close = true;

    if(ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))
        e.ok = true;
}

void layer(void *)
{
    CsetEd &e = g_ed;

    if(!e.open)
        return;

    const float sc = zcui::scale();
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), vp->WorkSize);

    if(e.focus)
    {
        ImGui::SetNextWindowFocus();
        e.focus = false;
    }

    bool open = true;

    if(ImGui::Begin("Edit CSet###zqcset", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize |
                    ImGuiWindowFlags_NoNavInputs))
    {
        const float size = 26 * sc, gap = 4 * sc;
        ImGui::TextDisabled("Before");
        row(e, false, size, gap);
        ImGui::TextDisabled("Now");
        row(e, true, size, gap);
        ImGui::Spacing();

        if(e.edit_of != e.cur)
        {
            for(int j = 0; j < 3; ++j)
                e.edit[j] = e.now[e.cur][j] / 63.0f;

            e.edit_of = e.cur;
        }

        // The picker, and beside it (the window has to fit an 800 x 600 screen) the numbers.
        const ImGuiColorEditFlags common = ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoSmallPreview | ImGuiColorEditFlags_NoOptions |
                                           ImGuiColorEditFlags_Uint8;
        const float whole = 16 * size + 15 * gap, left = 250 * sc, right = whole - left - 12 * sc;
        const float from = ImGui::GetCursorPosX() + left + 12 * sc;
        ImGui::SetNextItemWidth(left);
        bool changed = ImGui::ColorPicker3("##picker", e.edit, ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoSidePreview |
                                           ImGuiColorEditFlags_PickerHueBar | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoOptions);
        ImGui::SameLine(from);
        ImGui::BeginGroup();
        ImGui::SetNextItemWidth(right);
        changed = ImGui::ColorEdit3("##rgb", e.edit, common | ImGuiColorEditFlags_DisplayRGB) || changed;
        ImGui::SetNextItemWidth(right);
        changed = ImGui::ColorEdit3("##hsv", e.edit, common | ImGuiColorEditFlags_DisplayHSV) || changed;
        ImGui::SetNextItemWidth(right);
        changed = ImGui::ColorEdit3("##hex", e.edit, common | ImGuiColorEditFlags_DisplayHex) || changed;

        if(changed)
            for(int j = 0; j < 3; ++j)
            {
                const int v = (int)(e.edit[j] * 63 + 0.5f);
                e.now[e.cur][j] = (byte)(v < 0 ? 0 : v > 63 ? 63 : v);
            }

        const byte *c = e.now[e.cur];
        ImGui::Spacing();
        ImGui::PushTextWrapPos(from + right);
        ImGui::Text("Color %d is kept as #%02X%02X%02X.", e.cur, wide(c[0]), wide(c[1]), wide(c[2]));
        ImGui::SetItemTooltip("Red, green and blue have 64 steps each: the nearest one is taken.");
        ImGui::Spacing();
        ImGui::TextDisabled("Arrow keys: another color (with Ctrl: swap).");
        ImGui::TextDisabled("C, V, M: copy, paste, swap.");
        ImGui::PopTextWrapPos();
        ImGui::EndGroup();
        ImGui::Spacing();

        if(ImGui::Button("OK", ImVec2(90 * sc, 0)))
            e.ok = true;

        ImGui::SameLine();

        if(ImGui::Button("Cancel", ImVec2(90 * sc, 0)))
            e.close = true;

        ImGui::SameLine(0, 24 * sc);

        if(ImGui::Button("Color as Before"))
        {
            memcpy(e.now[e.cur], e.was[e.cur], 3);
            e.edit_of = -1;
        }

        keys(e);
    }

    ImGui::End();

    if(!open)
        e.close = true;
}

} // namespace

// CSet 'dataset' of colordata. False: not shown (the caller has a window of its own).
bool zq_cset_window(int dataset)
{
    if(!zcui::available())
        return false;

    byte *const at = colordata + CSET(dataset) * 3;
    {
        zcui::Lock lock;

        if(g_ed.open)
            return true;

        memset(&g_ed, 0, sizeof(g_ed));
        memcpy(g_ed.was, at, sizeof(g_ed.was));
        memcpy(g_ed.now, at, sizeof(g_ed.now));
        g_ed.open = g_ed.focus = true;
        g_ed.copied = g_ed.edit_of = -1;
    }

    const int id = zcui::add_layer(layer, NULL, 590);
    zcui::begin_session();
    CsetEd e;

    for(;;)
    {
        zcui::wait_frame(100);
        {
            zcui::Lock lock;
            e = g_ed;
        }

        if(e.ok || e.close || !zcui::available())
            break;
    }

    zcui::end_session();
    zcui::remove_layer(id);
    {
        zcui::Lock lock;
        g_ed.open = false;
    }

    if(e.ok && !e.close && memcmp(at, e.now, sizeof(e.now)))
    {
        memcpy(at, e.now, sizeof(e.now));
        saved = false;
    }

    return true;
}
