// How 3.0 draws walkability, for a 2.55 or 3.0 quest: solid squares, deep and shallow liquid by the
// quest's rules and the effect squares, what a bridge covers, damage, slopes, sideview ladders and
// platforms, and solid FFCs. ZQuest's "Show Walkability" (zq_walk_overlay.cpp) and the player's cheat
// (q30_show.cpp) include it inside their own unnamed namespace, after defining:
//   bool walk_rule(int rule);              a quest rule by upstream's number
//   const Q30Combo *walk_extra(int id);    a combo's 2.55/3.0 data, or NULL
//   int walk_type(int id);                 its type by upstream's number
//   int walk_flag_number(int flag);        a stored flag by upstream's number
//   int walk_color(int c);                 one of the system colors below

enum { WALK_SOLID = 4, WALK_STEP = 6, WALK_HOOK = 7, WALK_WATER = 11, WALK_SLOPE = 13, WALK_HURT = 14 };
enum { RULE_NO_SOLID_SWIM = 219, RULE_WATER_ON_LAYER_1 = 220, RULE_WATER_ON_LAYER_2 = 221,
       RULE_OLD_BRIDGE_COMBOS = 313, RULE_BRIDGES_ABOVE_2 = 594 };
enum { FLAG_SVLADDER = 161, FLAG_SVPLATFORM = 162 };
enum { FFC_SOLID = 0x4, FFC_COMBO_SOLID = 0x8000 };
enum { USR_SOLID_IS_LAND = 4, USR_SOLID_IS_SHALLOW = 8 };       // a liquid's flags 3 and 4

struct Cell                     // a combo, as upstream has it
{
    int type, walk, flag;
    dword usrflags;
    const Q30Combo *x;

    explicit Cell(int id)
    {
        if(id < 0 || id >= MAXCOMBOS)
            id = 0;

        x = walk_extra(id);
        type = walk_type(id);
        walk = x ? x->walk : combobuf[id].walk | 0xF0;
        flag = x ? x->flag : walk_flag_number(combobuf[id].flag);
        usrflags = x ? x->usrflags : 0;
    }

    bool liquid() const { return type >= 0 && type < cMAX && combo_class_buf[type].water != 0; }
    bool hurts() const { return type >= 0 && type < cMAX && combo_class_buf[type].modify_hp_amount != 0; }
    bool steps() const { return type == cLADDERONLY || type == cLADDERHOOKSHOT; }
    bool hooks() const { return type == cHOOKSHOTONLY || type == cLADDERHOOKSHOT; }
    bool eff(int i) const { return (walk & (0x10 << i)) != 0; }
    bool sol(int i) const { return (walk & (1 << i)) != 0; }
    // "Solid is Land" and "Solid is Shallow Liquid": a liquid's solid quarters aren't solid then
    bool solid_is_not(int i) const
    {
        return liquid() && sol(i) && (usrflags & (USR_SOLID_IS_LAND | USR_SOLID_IS_SHALLOW));
    }
    bool shallow(int i) const
    {
        return eff(i) && (type == cSHALLOWWATER || (type == cWATER && sol(i) && (usrflags & USR_SOLID_IS_SHALLOW)));
    }
};

// Every second 2x2 dot of a square (the others in color2, -1 for none)
void dots(BITMAP *dest, int x, int y, int size, int color, int color2 = -1)
{
    for(int k = 0; k < size; k += 2)
        for(int j = 0; j < size; j += 2)
        {
            const int c = ((k + j) / 2) % 2 ? color : color2;

            if(c >= 0)
                rectfill(dest, x + k, y + j, x + k + 1, y + j + 1, c);
        }
}

void slope(BITMAP *dest, int x, int y, const Cell &c)
{
    if(c.type != Q30C_SLOPE || !c.x)
        return;

    // (whole pixels, as upstream's lines; its far ends lie 0.9999 on)
    int x1 = c.x->attributes[16] / 10000, y1 = c.x->attributes[17] / 10000;
    int x2 = c.x->attributes[18] / 10000, y2 = c.x->attributes[19] / 10000;

    if(x1 > x2)
    {
        zc_swap(x1, x2);
        zc_swap(y1, y2);
    }

    const int s = x1 == x2 || y1 == y2 ? 0 : y2 > y1 ? 1 : -1;
    line(dest, x + x1, y + y1, x + x2, y + y2, walk_color(WALK_SLOPE));

    if(s)
    {
        line(dest, x + x1 - 1, y + y1, x + x2, y + y2 + s, walk_color(WALK_SLOPE));
        line(dest, x + x1, y + y1 - s, x + x2 + 1, y + y2, walk_color(WALK_SLOPE));
    }
}

void ladder(BITMAP *dest, int x, int y, bool top)
{
    if(top)
        line(dest, x, y, x + 15, y, walk_color(WALK_STEP));

    rectfill(dest, x, y, x + 3, y + 15, walk_color(WALK_STEP));
    rectfill(dest, x + 12, y, x + 15, y + 15, walk_color(WALK_STEP));
    rectfill(dest, x + 4, y + 2, x + 11, y + 5, walk_color(WALK_STEP));
    rectfill(dest, x + 4, y + 10, x + 11, y + 13, walk_color(WALK_STEP));
}

// The screen's layers: 0 the screen itself, 1 to 6 its layers (none: NULL)
struct Layers
{
    const mapscr *s[7];

    int data(int l, int pos) const { return s[l] && pos < (int)s[l]->data.size() ? s[l]->data[pos] : 0; }
    bool flag(int l, int pos, int which) const
    {
        return (s[l] && pos < (int)s[l]->sflag.size() && walk_flag_number(s[l]->sflag[pos]) == which)
               || Cell(data(l, pos)).flag == which;
    }
    // ... on the ground: the screen or its first two layers
    bool ground_flag(int pos, int which) const
    {
        return flag(0, pos, which) || flag(1, pos, which) || flag(2, pos, which);
    }
};

// upstream's ishookshottable: a solid square on a ground layer that isn't a hookshot's stops it
bool hookable(const Layers &m, int pos, int i)
{
    for(int l = 0; l < 3; ++l)
    {
        const Cell c(m.data(l, pos));

        if(!c.hooks() && c.sol(i))
            return false;
    }

    return true;
}

void draw_cell(BITMAP *dest, int x, int y, const Layers &m, int pos, int layer)
{
    const Cell c(m.data(layer, pos)), base(m.data(0, pos));
    const bool old_bridges = walk_rule(RULE_OLD_BRIDGE_COMBOS);

    if(c.type == Q30C_BRIDGE && old_bridges)
        return;

    int bridge[4] = {-1, -1, -1, -1};       // the layer of the topmost bridge over each quarter
    const bool water = walk_rule(qr_DROWN)
                       && (layer == 0 || walk_rule(layer == 1 ? RULE_WATER_ON_LAYER_1 : RULE_WATER_ON_LAYER_2));

    for(int i = 0; i < 4; ++i)
    {
        const int tx = ((i & 2) << 2) + x, ty = ((i & 1) << 3) + y;

        for(int l = walk_rule(RULE_BRIDGES_ABOVE_2) ? 6 : 2; l >= 0; --l)
        {
            const Cell b(m.data(l, pos));

            if(b.type == Q30C_BRIDGE && (old_bridges ? !b.sol(i) : b.eff(i)))
            {
                bridge[i] = l;
                break;
            }
        }

        if(bridge[i] >= (old_bridges ? layer : layer + 1))
            continue;

        if(water && c.eff(i) && c.liquid() && !c.solid_is_not(i))
            rectfill(dest, tx, ty, tx + 7, ty + 7, walk_color(WALK_WATER));

        if(c.shallow(i))
            dots(dest, tx, ty, 8, walk_color(WALK_WATER));

        if(!c.sol(i) || c.solid_is_not(i))
            continue;

        if(c.type == cLADDERHOOKSHOT && base.steps() && hookable(m, pos, i))
        {
            dots(dest, tx, ty, 8, walk_color(WALK_HOOK), walk_color(WALK_STEP));
            continue;
        }

        int color = walk_color(WALK_SOLID);

        if(base.steps() && (!walk_rule(RULE_NO_SOLID_SWIM) || (!base.liquid() && !c.liquid())))
            color = walk_color(WALK_STEP);
        else if(c.hooks() && hookable(m, pos, i))
            color = walk_color(WALK_HOOK);

        rectfill(dest, tx, ty, tx + 7, ty + 7, color);
    }

    int hurt = 0;

    for(int l = 2; l >= 0; --l)
    {
        const Cell d(m.data(l, pos));

        for(int i = 0; i < 4; ++i)
            if(bridge[i] < l && d.hurts() && d.eff(i))
                hurt |= 1 << i;
    }

    for(int i = 0; i < 4; ++i)
        if(hurt & (1 << i))
            dots(dest, ((i & 2) << 2) + x, ((i & 1) << 3) + y, 8, walk_color(WALK_HURT));

    slope(dest, x, y, c);

    if(m.ground_flag(pos, FLAG_SVLADDER))
        ladder(dest, x, y, pos > 15 && !m.ground_flag(pos - 16, FLAG_SVLADDER));
    else if(m.ground_flag(pos, FLAG_SVPLATFORM))
        line(dest, x, y, x + 15, y, walk_color(WALK_STEP));
}

// The screen's FFCs that are walls, and their slopes
void draw_ffcs(BITMAP *dest, int x, int y, const mapscr *scr)
{
    for(int i = scr->ffc_count() - 1; i >= 0; --i)
    {
        if(!scr->ffdata[i] || (scr->ffflags[i] & ffCHANGER))
            continue;

        const Cell c(scr->ffdata[i]);
        const int tx = scr->ffx[i] / 10000 + x, ty = scr->ffy[i] / 10000 + y;

        if((scr->ffflags[i] & FFC_SOLID) || ((scr->ffflags[i] & FFC_COMBO_SOLID) && (c.walk & 0xF)))
            rectfill(dest, tx, ty, tx + (scr->ffwidth[i] & 63), ty + (scr->ffheight[i] & 63), walk_color(WALK_SOLID));

        slope(dest, tx, ty, c);
    }
}
