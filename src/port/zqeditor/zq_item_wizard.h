// 3.0's item wizard, part of the record editor (zq_record_editor.cpp includes it): a window that sets up an item by what
// its class does, in place of its numbered attributes and flags. Shields, stomp boots and notes have one, and in 3.0
// quests lanterns and enemy ambushes too, as upstream's (dialog/itemwizard.cpp of 2.55.17 and 3.0).
//
// It works on its own copy of the numbers it sets; OK puts them in the item's fields.
//
// Written for the port (behavior from upstream ZQuest Classic, GPL; no jwin or Allegro code).

enum { IC_NOTE = 277, IC_LANTERN = 268, IC_AMBUSH = 284 };      // (those past 2.53's own classes)

struct ItemWizard
{
    struct Values
    {
        int64_t misc[10];
        unsigned flags;
        int64_t sound[2];
    };

    bool shown, busy;
    int type;
    Values x, was;

    ItemWizard() : shown(false), busy(false), type(0)
    {
        memset(&x, 0, sizeof(x));
        memset(&was, 0, sizeof(was));
    }
};

ItemWizard g_iw;

bool item_wizard_has(int type)
{
    return type == itype_shield || type == itype_stompboots || type == IC_NOTE || (g_re.is30 && (type == IC_LANTERN || type == IC_AMBUSH));
}

std::string iw_misc_key(int q)
{
    char k[16];
    snprintf(k, sizeof(k), "misc%d", q + 1);
    return k;
}

void item_wizard_open()
{
    const Tape &t = g_re.tape;
    ItemWizard &w = g_iw;
    w.type = (int)t.get("family");

    for(int q = 0; q < 10; ++q)
        w.x.misc[q] = t.get(iw_misc_key(q).c_str());

    w.x.flags = (unsigned)t.get("flags");
    w.x.sound[0] = t.get("usesound");
    w.x.sound[1] = t.get("usesound2");

    if(w.type == IC_AMBUSH && w.x.misc[0] < 1)
        w.x.misc[0] = 1;

    w.was = w.x;
    w.shown = true;
}

// The item's flags 1 to 15, as upstream counts them: bits 4 and 5, then 10 to 22.
unsigned iw_flag(int n) { return 1u << (n <= 2 ? n + 3 : n + 7); }
bool iw_on(int n) { return (g_iw.x.flags & iw_flag(n)) != 0; }

void iw_set(unsigned bits, bool on)
{
    if(on)
        g_iw.x.flags |= bits;
    else
        g_iw.x.flags &= ~bits;
}

void iw_check(const char *label, int n, const char *h = "")
{
    bool on = iw_on(n);

    if(ImGui::Checkbox(label, &on))
        iw_set(iw_flag(n), on);

    help(h);
}

void iw_number(const char *label, int q, int64_t lo, int64_t hi, const char *h)
{
    int64_t v = g_iw.x.misc[q];
    ImGui::SetNextItemWidth(field_w());

    if(ImGui::InputScalar(label, ImGuiDataType_S64, &v))
        g_iw.x.misc[q] = v < lo ? lo : v > hi ? hi : v;

    help(h);
}

void iw_named(const char *label, int list, int64_t &v, int lo, int hi, const char *h)
{
    int n = (int)v;

    if(zq_named_field(label, list, n, lo, hi, field_w() * 2.4f))
        v = n;

    help(h);
}

const int64_t IW_MOST = 2147483647;

// What a shield or stomp boots block or reflect.
void iw_weapons(const char *id, int q, bool reflect)
{
    static const struct { const char *name; int bit; } kinds[] =
    {
        { "Rocks", 0 }, { "Arrows", 1 }, { "Boomerangs", 2 }, { "Fireballs", 3 }, { "Fireballs (Boss)", 8 }, { "Swords", 4 },
        { "Magic", 5 }, { "Flames", 6 }, { "Flames 2", 20 }, { "Light Beams", 9 }, { "LW and EW Wind", 21 }, { "Custom W. (ALL)", 7 },
        { "Custom W. 1", 10 }, { "Custom W. 2", 11 }, { "Custom W. 3", 12 }, { "Custom W. 4", 13 }, { "Custom W. 5", 14 },
        { "Custom W. 6", 15 }, { "Custom W. 7", 16 }, { "Custom W. 8", 17 }, { "Custom W. 9", 18 }, { "Custom W. 10", 19 }
    };
    int64_t &v = g_iw.x.misc[q];

    if(!ImGui::BeginTable(id, 3, ImGuiTableFlags_SizingStretchSame))
        return;

    for(size_t k = 0; k < sizeof(kinds) / sizeof(kinds[0]); ++k)
    {
        const int b = kinds[k].bit;

        if(b == 21 && !g_re.is30)           // (2.55 has no flag for wind)
            continue;

        // 3.0 can't reflect boomerangs, nor stop light beams with the boots
        const bool can = reflect ? b != 2 : q == 0 || b != 9 || g_iw.type != itype_stompboots;
        ImGui::TableNextColumn();
        ImGui::BeginDisabled(!can);
        bool on = ((v >> b) & 1) != 0;

        if(ImGui::Checkbox(kinds[k].name, &on))
            v = on ? v | (1LL << b) : v & ~(1LL << b);

        ImGui::EndDisabled();

        if(b == 7)
            help("Checking this has the same effect as checking all 10 of the custom weapons.");
        else if(b == 20 && !reflect)
            help("Might ALWAYS be blocked regardless, depending on the quest rule 'Broken Enemy Fire/Arrow Reflecting'.");
        else if(reflect && (b == 1 || b == 6 || b == 20))
            help("Might not be reflectable, depending on the quest rule 'Broken Enemy Fire/Arrow Reflecting'.");
    }

    ImGui::EndTable();
}

void iw_sides(const char *title, int first, const char *h)
{
    static const char *const names[4] = { "Front", "Back", "Left", "Right" };
    ImGui::PushID(first);
    ImGui::SeparatorText(title);
    help(h);

    for(int q = 0; q < 4; ++q)
    {
        if(q)
            ImGui::SameLine();

        iw_check(names[q], first + q);
    }

    ImGui::PopID();
}

void iw_shield()
{
    if(!ImGui::BeginTabBar("iwtabs"))
        return;

    if(ImGui::BeginTabItem("Block"))
    {
        iw_weapons("block", 0, false);
        ImGui::EndTabItem();
    }

    if(ImGui::BeginTabItem("Reflect"))
    {
        iw_weapons("reflect", 1, true);
        ImGui::TextDisabled("What is reflected is blocked too.");
        ImGui::EndTabItem();
    }

    if(ImGui::BeginTabItem("Other"))
    {
        iw_sides("Protects", 1, "These sides of the Hero are protected while the shield is in effect.");
        iw_named("Block SFX", ZQN_SOUND, g_iw.x.sound[0], 0, 65535, "Plays when the shield successfully blocks or reflects a weapon.");
        ImGui::Separator();
        const bool wide = !g_re.tape.find("flags") || g_re.tape.find("flags")->width >= 4;     // (old formats have 16 flags)
        ImGui::BeginDisabled(!wide);
        iw_check("Active Use", 9, "If enabled, the shield only protects the Hero (and provides its LTM) while it is equipped to a button that is being held.");
        ImGui::EndDisabled();
        const bool active = iw_on(9), move = active && iw_on(10);
        ImGui::BeginDisabled(!active);
        iw_check("Change Speed", 10, "Change the Hero's walking speed while the shield is active.");
        iw_check("Lock Direction", 11, "When the shield is activated, lock the Hero's direction until it is released.");
        ImGui::BeginDisabled(!g_re.tape.find("usesound2"));
        iw_named("Active SFX", ZQN_SOUND, g_iw.x.sound[1], 0, 65535, "Plays when the shield button is pressed.");
        ImGui::EndDisabled();
        iw_number("Inactive PTM", 5, -IW_MOST - 1, IW_MOST, "Hero Tile Modifier to use while the shield is inactive.");
        ImGui::BeginDisabled(!move);
        iw_number("Speed Percentage", 6, -IW_MOST - 1, IW_MOST, "A percentage multiplier for the Hero's movement speed. A negative value will give that amount *more* speed; "
                                                          "i.e. '-100' is the same as '200'.");
        iw_number("Speed Bonus", 7, -IW_MOST - 1, IW_MOST, "A step value (in 100ths of a pixel per frame) to be added to the Hero's speed.");
        ImGui::EndDisabled();
        iw_sides("Inactive Prot", 5, "These sides of the Hero are protected while the shield is NOT in effect.");

        if(g_re.is30)
        {
            static const char *const btns[8] = { "A", "B", "L", "R", "Ex1", "Ex2", "Ex3", "Ex4" };
            ImGui::SeparatorText("Buttons");
            help("If checked, these buttons will activate the shield, even if it isn't assigned to a button.");

            for(int q = 0; q < 8; ++q)
            {
                if(q % 4)
                    ImGui::SameLine(field_w() * 0.7f * (q % 4));

                bool on = ((g_iw.x.misc[4] >> q) & 1) != 0;

                if(ImGui::Checkbox(btns[q], &on))
                    g_iw.x.misc[4] = on ? g_iw.x.misc[4] | (1LL << q) : g_iw.x.misc[4] & ~(1LL << q);
            }
        }

        ImGui::EndDisabled();
        ImGui::EndTabItem();
    }

    ImGui::EndTabBar();
}

void iw_body()
{
    ItemWizard::Values &x = g_iw.x;

    switch(g_iw.type)
    {
    case itype_shield:
        iw_shield();
        break;

    case itype_stompboots:
        if(ImGui::BeginTabBar("iwtabs"))
        {
            if(ImGui::BeginTabItem("Block"))
            {
                iw_weapons("block", 1, false);
                ImGui::EndTabItem();
            }

            if(ImGui::BeginTabItem("Other"))
            {
                ImGui::SeparatorText("Enemy Bouncing");
                iw_check("Can Bounce On Enemies", 1);
                ImGui::BeginDisabled(!iw_on(1));
                iw_number("Bounce Power", 0, -IW_MOST - 1, IW_MOST, "The bounce strength when bouncing off of enemies.");
                ImGui::EndDisabled();
                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        break;

    case IC_NOTE:
        iw_named("String", ZQN_STRING, x.misc[0], -32768, 65535, "The string to play. Negative values are special, reading the string number from somewhere else.");
        iw_named("Opening Sound", ZQN_SOUND, x.sound[0], 0, 65535, "Plays when the note is opened.");
        break;

    case IC_LANTERN:
    {
        static const char *const shapes[3] = { "Circle", "Cone", "Square" };
        iw_number("Size", 1, 0, 255, "The size in pixels of the light area. Acts as a radius for most shapes.");
        ImGui::SetNextItemWidth(field_w() * 1.4f);

        if(ImGui::BeginCombo("Shape", x.misc[0] >= 0 && x.misc[0] < 3 ? shapes[x.misc[0]] : "?"))
        {
            for(int q = 0; q < 3; ++q)
                if(ImGui::Selectable(shapes[q], x.misc[0] == q))
                    x.misc[0] = q;

            ImGui::EndCombo();
        }

        help("The shape to cast light in.");
        iw_number("Offset", 2, -255, 255, "An offset for the source of the light, in pixels.\nPositive offsets are in the direction the player is facing, "
                                          "negative offsets are in the opposite direction.");
        break;
    }

    case IC_AMBUSH:
        iw_number("Count", 0, 1, 214748, "How many enemies to spawn.");
        iw_check("On Pickup", 1, "If checked, waits until being picked up to spawn the enemies. Otherwise, enemies are spawned immediately when the item exists.");
        iw_check("No Randomness", 2, "If checked, spawns enemies starting at the top of the list, in order. Otherwise, spawns enemies picked randomly from the list.");
        ImGui::SeparatorText("Enemies");
        help("Enemies to pick from (either in order, or randomly, depending on 'No Randomness'). Those set to none are skipped.");

        for(int q = 5; q < 10; ++q)
        {
            char l[16];
            snprintf(l, sizeof(l), "Enemy %d", q - 4);
            iw_named(l, ZQN_ENEMY, x.misc[q], 0, 65535, "");
        }

        break;
    }
}

void iw_default()
{
    ItemWizard::Values &x = g_iw.x;
    memset(x.misc, 0, sizeof(x.misc));

    for(int n = 1; n <= 15; ++n)
        x.flags &= ~iw_flag(n);

    switch(g_iw.type)
    {
    case itype_shield:
        x.flags |= iw_flag(1);          // the front
        x.misc[0] = 7;                  // rocks, arrows, boomerangs
        break;

    case itype_stompboots:
        x.misc[1] = 7;
        break;

    case IC_LANTERN:
        x.misc[0] = 1;                  // a cone
        x.misc[1] = 40;
        break;

    case IC_AMBUSH:
        x.misc[0] = 1;
        break;
    }
}

// OK: what was greyed out is cleared where the wizard switched it off, and stays as it was where it was off before.
void iw_finish()
{
    ItemWizard::Values &x = g_iw.x;
    const ItemWizard::Values &was = g_iw.was;

    if(g_iw.type == itype_shield)
    {
        const bool active = iw_on(9), move = active && iw_on(10);
        const bool had = (was.flags & iw_flag(9)) != 0, had_move = had && (was.flags & iw_flag(10)) != 0;

        if(!move)
            for(int q = 6; q < 8; ++q)
                x.misc[q] = had_move ? 0 : was.misc[q];

        if(!active)
        {
            const unsigned own = iw_flag(5) | iw_flag(6) | iw_flag(7) | iw_flag(8) | iw_flag(10) | iw_flag(11);
            x.misc[5] = had ? 0 : was.misc[5];
            x.flags = (x.flags & ~own) | (had ? 0 : was.flags & own);
        }

        x.misc[0] |= x.misc[1];         // what is reflected must be blocked
    }
    else if(g_iw.type == itype_stompboots && !iw_on(1))
        x.misc[0] = was.flags & iw_flag(1) ? 0 : was.misc[0];

    Tape &t = g_re.tape;

    for(int q = 0; q < 10; ++q)
        if(TapeField *f = t.find(iw_misc_key(q).c_str()))
            f->value = x.misc[q];

    if(TapeField *f = t.find("flags"))
        f->value = f->width >= 4 ? (f->sign ? (int64_t)(int)x.flags : (int64_t)x.flags) : (int64_t)(x.flags & 0xFFFF);

    if(TapeField *f = t.find("usesound"))
        f->value = x.sound[0];

    if(TapeField *f = t.find("usesound2"))
        f->value = x.sound[1];
}

// The button for it, and its window. In the item editor's own.
void item_wizard()
{
    ItemWizard &w = g_iw;
    const float sc = zcui::scale();
    const char *const id = "Item Wizard###itmwizard";
    ImGui::SameLine();
    ImGui::BeginDisabled(!item_wizard_has((int)g_re.tape.get("family")));

    if(ImGui::Button("Wizard...", ImVec2(90 * sc, 0)))
    {
        item_wizard_open();
        ImGui::OpenPopup(id);
    }

    ImGui::EndDisabled();
    ImGui::SetItemTooltip("Sets the item up by what its class does. Shields, stomp boots%s", g_re.is30 ? ", notes, lanterns and enemy ambushes have one."
                                                                                                : " and notes have one.");

    if(!w.shown)
        return;

    char title[200];
    snprintf(title, sizeof(title), "Item Wizard (%s)###itmwizard", q30_itemclass_name(w.type));
    ImGui::SetNextWindowSize(ImVec2(560 * sc, 500 * sc), ImGuiCond_Appearing);
    bool open = true;

    if(!ImGui::BeginPopupModal(title, &open, ImGuiWindowFlags_NoSavedSettings))
    {
        w.shown = false;
        return;
    }

    const float bottom = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;

    if(ImGui::BeginChild("iwbody", ImVec2(0, -bottom)))
        iw_body();

    ImGui::EndChild();
    const ImVec2 size(90 * sc, 0);

    if(ImGui::Button("OK", size))
    {
        iw_finish();
        open = false;
    }

    ImGui::SameLine();

    if(ImGui::Button("Default...", size))
        ImGui::OpenPopup("iwdefault");

    ImGui::SameLine();

    if(ImGui::Button("Cancel", size))
        open = false;

    if(ImGui::BeginPopup("iwdefault"))
    {
        ImGui::TextUnformatted("Reset the item's attributes and flags to default?");

        if(ImGui::Selectable("Yes"))
            iw_default();

        ImGui::Selectable("No");
        ImGui::EndPopup();
    }

    if(zq_modal_escape(w.busy))
        open = false;

    if(!open)
    {
        w.shown = false;
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}
