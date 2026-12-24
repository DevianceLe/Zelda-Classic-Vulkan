// The tile editor of 2.55's and 3.0's ZQuest (both have the same one): a part of zq_tiles.cpp, used only while
// such an interface is shown in its 912 x 684 window. 2.53's stays edit_tile() there.
//
// What it has and 2.53's doesn't: a selection that is moved or shifted floats above the tile until it is let go,
// mirrored drawing over a quarter grid, a hidden grid, see-through pixels without their X or on the window's
// color, the names of the tile's colors, the color under the mouse shown large in the palette, the tools on
// 1 to 7, Ctrl (fill) and Ctrl + Alt (replace) beside Alt (grab), and CSets 12 and 13.
//
// The tile is worked on in a copy: the quest's tiles change with OK, or when another tile is gone to.
//
// Written for the port (behavior from upstream ZQuest Classic 2.55/3.0, GPL; no jwin or Allegro code).

#ifndef ZQ_TILE_EDITOR_H
#define ZQ_TILE_EDITOR_H

#include "zq_color_names.h"

int zq_last_cset();                     // zq_ui_profile.cpp: 11, or 13 in 2.55's and 3.0's interfaces

namespace tile_ed
{

// ---- where things are: 3.0's places --------------------------------------------------------------------------

struct Box
{
    int x, y, cols, rows, w, h;         // cols x rows squares of w x h
    
    int right() const { return x+cols*w; }
    int bottom() const { return y+rows*h; }
    int left(int i) const { return x+i%cols*w; }
    int top(int i) const { return y+i/cols*h; }
    
    int at(int mx, int my) const        // the square there, -1: none
    {
        return mx<x || my<y || mx>=right() || my>=bottom() ? -1 : (my-y)/h*cols+(mx-x)/w;
    }
};

const Box kOk =         { 302, 562, 1, 1, 71, 21 };
const Box kCancel =     { 376, 562, 1, 1, 71, 21 };
const Box kEditPal =    { 550, 562, 1, 1, 86, 21 };
const Box kZoom =       { 124, 32, 16, 16, 32, 32 };
const Box kOldTile =    { 648, 31, 1, 1, 96, 96 };
const Box kOldClear =   { 752, 31, 1, 1, 96, 96 };
const Box kNewTile =    { 648, 135, 1, 1, 96, 96 };
const Box kNewClear =   { 752, 135, 1, 1, 96, 96 };
const Box kReference =  { 14, 189, 1, 1, 96, 96 };
const Box kFore =       { 648, 316, 1, 1, 50, 50 };
const Box kBack =       { 678, 346, 1, 1, 50, 50 };
const Box kHover =      { 742, 338, 1, 1, 50, 50 };
const Box kPal4 =       { 648, 416, 4, 4, 64, 64 };
const Box kPal8 =       { 648, 416, 16, 14, 16, 18 };
const Box kTools =      { 22, 29, 2, 4, 39, 39 };
const Box kHighlight =  { 742, 392, 1, 1, 16, 16 };
const Box kHideGrid =   { 124, 552, 1, 1, 16, 16 };
const Box kQuarters =   { 124, 572, 1, 1, 16, 16 };
const Box kMirrors =    { 124, 610, 3, 3, 75, 21 };
const Box kMarks =      { 357, 610, 1, 2, 75, 21 };
const Box kGround =     { 432, 610, 1, 2, 75, 21 };
const Box kNamesShow =  { 24, 294, 1, 1, 96, 21 };
const int kNamesRight = 120, kNamesTop = 294, kNamesWidth = 116;
const int kStatusBottom = 308, kHoverBottom = 334;

enum { TURN_RIGHT, FLIP_H, FLIP_V, TURN_LEFT, DIAG_UP, DIAG_DOWN, TURN_HALF, REPEAT, MIRRORS };

const char *const kMirrorNames[MIRRORS] =
{
    "90 CW", "HFlip", "VFlip", "90 CCW", "+Diag Flip", "-Diag Flip", "180 Rot", "Translate"
};
const char *const kMarkNames[2] = { "X", "No X" };
const char *const kGroundNames[2] = { "BG Color 0", "BG Trans." };
const char *const kToolNames[t_max] =
{
    "Pen\nDraw single pixels", "Fill\nCtrl", "Replace color\nCtrl + Alt", "Grab color\nAlt", "Move\nMoves a selection, or the tile",
    "Select pixels\nShift adds, Alt takes away, both keep what is in both", "Select a color\nShift adds, Alt takes away, both keep what is in both"
};

// ---- what is worked on ---------------------------------------------------------------------------------------

struct Picture
{
    byte under[256];                    // the tile
    byte over[256];                     // the selection that floats above it (0: nothing there)
    byte grid[18][18];                  // selection_grid
    bool floating;
};

static Picture now, before;             // before: U and Ctrl + Z go back to it, and forth again
static bool quarters=false, hide_grid=false, no_marks=false, clear_ground=false;
static int mirrors=0;
static int highlight=1, names=1;

static int shown(int i)
{
    return now.floating && now.over[i] ? now.over[i] : now.under[i];
}

// Selected, or nothing is.
static bool chosen(int i)
{
    return is_in_selection(i&15,i>>4);
}

static void remember()
{
    before=now;
    memcpy(before.grid,selection_grid,sizeof(before.grid));
}

static void undo()
{
    Picture p=before;
    remember();
    now=p;
    memcpy(selection_grid,p.grid,sizeof(p.grid));
}

static void settle()                    // what floats comes down
{
    if(now.floating)
        for(int i=0; i<256; ++i)
            if(now.over[i])
                now.under[i]=now.over[i];
                
    now.floating=false;
    memset(now.over,0,256);
}

// The selected pixels float; what they leave gets the right button's color, or nothing.
static void lift(bool clear)
{
    if(now.floating)
        return;
        
    now.floating=true;
    
    for(int i=0; i<256; ++i)
    {
        now.over[i]=chosen(i) ? now.under[i] : 0;
        
        if(chosen(i))
            now.under[i]=clear ? 0 : c2;
    }
}

static int moved(int i, int dx, int dy)
{
    return ((i+dx)&15) | ((i+dy*16)&0xF0);
}

// What floats, and the selection with it. It comes in again on the other side.
static void slide_selection(int dx, int dy, bool clear)
{
    byte pix[256], grid[256];
    lift(clear);
    
    for(int i=0; i<256; ++i)
    {
        pix[moved(i,dx,dy)]=now.over[i];
        grid[moved(i,dx,dy)]=selection_grid[(i&15)+1][(i>>4)+1];
    }
    
    memcpy(now.over,pix,256);
    
    for(int i=0; i<256; ++i)
        selection_grid[(i&15)+1][(i>>4)+1]=grid[i];
}

// The whole tile, from how it was; clear: what comes in on the other side is empty.
static void slide_tile(int dx, int dy, bool clear)
{
    for(int i=0; i<256; ++i)
        now.under[moved(i,dx,dy)]=before.under[i];
        
    if(clear)
        for(int i=0; i<256; ++i)
        {
            const int x=i&15, y=i>>4;
            
            if((dx>0 ? x<dx : x>15+dx) || (dy>0 ? y<dy : y>15+dy))
                now.under[i]=0;
        }
}

static void select_none()
{
    settle();
    clear_selection_grid();
}

// to: 0 left to right, 1 top to bottom, 2 a quarter right, 3 a quarter left
static void turn_tile(int to)
{
    byte p[256];
    settle();
    
    for(int y=0; y<16; ++y)
        for(int x=0; x<16; ++x)
        {
            const int from=to==0 ? y*16+15-x : to==1 ? (15-y)*16+x : to==2 ? (15-x)*16+y : x*16+15-y;
            p[y*16+x]=now.under[from];
        }
        
    memcpy(now.under,p,256);
}

static void shift_colors(int by, bool keep_clear, bool eight_bit)
{
    const int last=eight_bit ? 0xDF : 0xF;
    byte *p=now.floating ? now.over : now.under;
    
    for(int i=0; i<256; ++i)
    {
        if(!chosen(i) || (!p[i] && (keep_clear || now.floating)))
            continue;
            
        p[i]=wrap(p[i]+by,keep_clear ? 1 : 0,last);
    }
}

static void swap_colors()
{
    for(int i=0; i<256; ++i)
        if(chosen(i))
        {
            byte *const p[2]={ &now.under[i], &now.over[i] };
            
            for(int k=0; k<(now.floating ? 2 : 1); ++k)
                *p[k]=*p[k]==c1 ? c2 : *p[k]==c2 ? c1 : *p[k];
        }
}

// Del: the selection, what floats, or (all) the tile. false: there was nothing.
static bool erase(bool all)
{
    Picture was=now;
    const bool floating=now.floating;
    
    for(int i=0; i<256; ++i)
    {
        if(all || (!floating && chosen(i)))
            now.under[i]=0;
            
        if(all || floating)
            now.over[i]=0;
    }
    
    if(!memcmp(was.under,now.under,256) && !memcmp(was.over,now.over,256))
        return false;
        
    const Picture is=now;
    now=was;
    remember();
    now=is;
    return true;
}

// ---- the tools -----------------------------------------------------------------------------------------------

static bool mirrored_tool()
{
    return tool==t_pen || tool==t_fill || tool==t_recolor || tool==t_wand;
}

static int from_x=-1, from_y=-1, last_x=-1, last_y=-1;          // where Move began, and where it is

// One use of the tool. true: once is enough for this press of the button.
static bool use_tool(int x, int y)
{
    const int i=y*16+x, c=drawing==1 ? c1 : c2;
    byte *const p=now.floating ? now.over : now.under;
    
    switch(tool)
    {
    case t_pen:
        if(chosen(i))
            p[i]=c;
            
        break;
        
    case t_fill:
        if(!chosen(i))
            break;
            
        if(p[i]!=c)
        {
            memcpy(unpackbuf,p,256);    // tile_floodfill_rec()'s
            tf_c=c;
            tf_u=p[i];
            tile_floodfill_rec(x,y);
            memcpy(p,unpackbuf,256);
        }
        
        return true;
        
    case t_recolor:
        if(chosen(i))
        {
            const int old=p[i];
            
            for(int k=0; k<256; ++k)
                if(p[k]==old && chosen(k))
                    p[k]=c;
                    
            return true;
        }
        
        break;
        
    case t_eyedropper:
        if(gui_mouse_b()&1)
            c1=shown(i);
            
        if(gui_mouse_b()&2)
            c2=shown(i);
            
        break;
        
    case t_move:
        if(x==last_x && y==last_y)
            break;
            
        if(has_selection())
            slide_selection(x-last_x,y-last_y,page_shift());
        else
            slide_tile(x-from_x,y-from_y,drawing==2);
            
        last_x=x;
        last_y=y;
        break;
        
    case t_select:
        settle();
        
        if(selecting_x1==-1 || selecting_y1==-1)
        {
            selecting_x1=x;
            selecting_y1=y;
        }
        
        selecting_x2=x;
        selecting_y2=y;
        break;
        
    case t_wand:
    {
        settle();
        const int c0=now.under[i];
        
        if(select_mode==0)
            clear_selection_grid();
            
        for(int k=0; k<256; ++k)
        {
            byte &s=selection_grid[(k&15)+1][(k>>4)+1];
            const bool same=now.under[k]==c0;
            s=select_mode==2 ? s && !same : select_mode==3 ? s && same : s || same;
        }
        
        return true;
    }
    }
    
    return false;
}

// The tool, and with the quarter grid also where the mirrors say.
static bool use_tools(int x, int y)
{
    bool once=use_tool(x,y);
    
    if(!quarters || !mirrored_tool())
        return once;
        
    const int mode=select_mode;
    
    if(tool==t_wand && select_mode==0)
        select_mode=1;                  // the others add to the first
        
    const int at[7][2]=
    {
        { 15-y, x }, { 15-x, y }, { x, 15-y }, { y, 15-x }, { 15-y, 15-x }, { y, x }, { 15-x, 15-y }
    };
    
    for(int m=0; m<REPEAT; ++m)
        if(mirrors&(1<<m))
            once|=use_tool(at[m][0],at[m][1]);
            
    if(mirrors&(1<<REPEAT))
        for(int k=0; k<4; ++k)
            once|=use_tool(x%8+k%2*8,y%8+k/2*8);
            
    select_mode=mode;
    return once;
}

// The dragged rectangle becomes the selection, is added, taken away, or keeps what is in both.
static void finish_selecting()
{
    if(is_selecting())
    {
        const int x1=zc_min(selecting_x1,selecting_x2), x2=zc_max(selecting_x1,selecting_x2);
        const int y1=zc_min(selecting_y1,selecting_y2), y2=zc_max(selecting_y1,selecting_y2);
        settle();
        
        for(int i=0; i<256; ++i)
        {
            const int x=i&15, y=i>>4;
            byte &s=selection_grid[x+1][y+1];
            const bool in=x>=x1 && x<=x2 && y>=y1 && y<=y2;
            s=select_mode==0 ? in : select_mode==1 ? s || in : select_mode==2 ? s && !in : s && in;
        }
    }
    
    selecting_x1=selecting_x2=selecting_y1=selecting_y2=-1;
}

// ---- the picture ---------------------------------------------------------------------------------------------

static void tool_pointer(int held)
{
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_SWORD+tool][held]);
    set_mouse_sprite_focus(tool==t_move ? 8 : 1,tool==t_move ? 8 : tool==t_fill ? 14 : 1);
}

static void pointer()
{
    if(kZoom.at(gui_mouse_x(),gui_mouse_y())>=0)
    {
        if(tool_cur!=tool)
            tool_pointer(has_selection() && (tool==t_select || tool==t_wand) ? select_mode : 0);
            
        tool_cur=tool;
    }
    else if(tool_cur!=-1)
    {
        set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
        tool_cur=-1;
    }
}

// The mark on see-through pixels: the opposite of the color under it, as one of the window's own colors.
static int mark_color(int index)
{
    PALETTE p;
    get_palette(p);
    const int r=63-p[index].r, g=63-p[index].g, b=63-p[index].b;
    int best=1<<30, c=vc(0);
    
    for(int i=0; i<16; ++i)
    {
        const RGB &q=p[vc(i)];
        const int off=(q.r-r)*(q.r-r)+(q.g-g)*(q.g-g)+(q.b-b)*(q.b-b);
        
        if(off<best)
        {
            best=off;
            c=vc(i);
        }
    }
    
    return c;
}

static void cross(int x, int y, int w, int h)
{
    line(screen2,x,y,x+w-1,y+h-1,invcol);
    line(screen2,x+w-1,y,x,y+h-1,invcol);
}

static void frame(const Box &b)
{
    jwin_draw_win(screen2,b.x-2,b.y-2,b.cols*b.w+4,b.rows*b.h+4,FR_DEEP);
}

static void small_tile(const Box &b, const byte *pix, int base, int flip, bool see_through)
{
    const int m=b.w/16;
    frame(b);
    
    for(int i=0; i<256; ++i)
        if(pix[i] || !see_through)
        {
            const int x=b.x+(flip&1 ? 15-i%16 : i%16)*m, y=b.y+(flip&2 ? 15-i/16 : i/16)*m;
            rectfill(screen2,x,y,x+m-1,y+m-1,base+pix[i]);
        }
}

static void large_tile(int base, int flip)
{
    const int x0=kZoom.x, y0=kZoom.y, m=kZoom.w, line_color=gridmode==gm_light ? vc(7) : vc(8);
    jwin_draw_win(screen2,x0-3,y0-3,16*m+5,16*m+5,FR_DEEP);
    
    for(int i=0; i<256; ++i)
    {
        const int c=shown(i), x=kZoom.left(flip&1 ? i^15 : i), y=kZoom.top(flip&2 ? i^0xF0 : i);
        rectfill(screen2,x,y,x+m-1,y+m-1,c || !clear_ground ? base+c : jwin_pal[jcBOX]);
        
        if(!c && !no_marks)
            little_x(screen2,x+m/4,y+m/4,invcol,m/2);
    }
    
    if(!hide_grid)
        for(int i=0; i<=16; ++i)
        {
            vline(screen2,x0-1+i*m,y0-1,y0+16*m-1,line_color);
            hline(screen2,x0-1,y0-1+i*m,x0+16*m-1,line_color);
        }
        
    if(quarters)
    {
        rectfill(screen2,x0+8*m-4,y0-1,x0+8*m+2,y0+16*m-1,line_color);
        rectfill(screen2,x0-1,y0+8*m-4,x0+16*m-1,y0+8*m+2,line_color);
    }
    
    if(has_selection() || is_selecting())
    {
        selection_anchor=(selection_anchor+1)%64;
        draw_selection_outline(screen2,x0-1,y0-1,m);
        
        if(is_selecting())
            draw_selecting_outline(screen2,x0-1,y0-1,m);
    }
}

static void label(int x, int y, const char *text, bool on=true)
{
    if(!on)
        textout_ex(screen2,font,text,x+1,y+1,jwin_pal[jcLIGHT],-1);
        
    textout_ex(screen2,font,text,x,y,jwin_pal[on ? jcBOXFG : jcMEDDARK],-1);
}

static void check(const Box &b, const char *text, bool on)
{
    jwin_draw_frame(screen2,b.x,b.y,b.w,b.h,FR_DEEP);
    rectfill(screen2,b.x+2,b.y+2,b.x+b.w-3,b.y+b.h-3,jwin_pal[jcTEXTBG]);
    
    if(on)
    {
        line(screen2,b.x+2,b.y+2,b.x+b.w-3,b.y+b.h-3,jwin_pal[jcTEXTFG]);
        line(screen2,b.x+2,b.y+b.h-3,b.x+b.w-3,b.y+2,jwin_pal[jcTEXTFG]);
    }
    
    label(b.x+b.w+4,b.y+b.h/2-text_height(font)/2,text);
}

static void button(const Box &b, int i, const char *text, int flags)
{
    draw_text_button(screen2,b.left(i),b.top(i),b.w,b.h,text,vc(1),vc(14),flags,true);
}

static void color_box(const Box &b, int color, bool clear)
{
    rect(screen2,b.x,b.y,b.right()-1,b.bottom()-1,jwin_pal[jcTEXTFG]);
    rectfill(screen2,b.x+1,b.y+1,b.right()-2,b.bottom()-2,jwin_pal[jcTEXTBG]);
    rectfill(screen2,b.x+3,b.y+3,b.right()-4,b.bottom()-4,color);
    
    if(clear)
        cross(b.x+3,b.y+3,b.w-6,b.h-6);
}

static int names_up()                   // the list moves up where no reference tile is
{
    return zq_reference_tile>0 && zq_reference_tile<zq_tile_limit() ? 0 : kReference.h+8;
}

static int names_bottom=0;

static void color_names(int base, bool eight_bit)
{
    byte pix[256];
    
    for(int i=0; i<256; ++i)
        pix[i]=shown(i);
        
    const std::string s="Colors:\n"+zq_pixels_color_names(pix,base,eight_bit);
    const int fh=text_height(font), top=kNamesTop-names_up();
    int y=top;
    size_t at=0;
    
    // the list's own length first: its frame is under it
    for(size_t k=0; k<=s.size() && y+fh<=zq_screen_h-6; ++k)
        if(k==s.size() || s[k]=='\n')
            y+=fh;
            
    names_bottom=y;
    jwin_draw_frame(screen2,kNamesRight-kNamesWidth-2,top-2,kNamesWidth+4,y-top+4,FR_DEEP);
    
    for(y=top; at<=s.size() && y<names_bottom; y+=fh)
    {
        const size_t end=zc_min(s.find('\n',at),s.size());
        std::string l=s.substr(at,end-at), n;
        const size_t colon=l.rfind(':');
        at=end+1;
        
        if(text_length(font,l.c_str())>kNamesWidth-4 && colon!=std::string::npos)
        {
            n=".."+l.substr(colon);
            l.erase(colon);
            
            while(!l.empty() && text_length(font,(l+n).c_str())>kNamesWidth-4)
                l.erase(l.size()-1);
                
            l+=n;
        }
        
        textout_right_ex(screen2,font,l.c_str(),kNamesRight-2,y,jwin_pal[jcBOXFG],-1);
    }
}

static void ring(int color, int x, int y, int w, int h, int thick)
{
    for(int i=0; i<thick; ++i)
        rect(screen2,x+i,y+i,x+w-1-i,y+h-1-i,color);
}

// The palette's square of the color under the mouse, larger; in 8-bit palettes with its row and column.
static void highlight_color(const Box &b, int i, int color, bool eight_bit, const RGB &c)
{
    const int grow=eight_bit ? 8 : 0, x=b.left(i), y=b.top(i), yellow=vc(13);
    const double light=pow(c.r/64.0,2.2)*0.2126+pow(c.g/64.0,2.2)*0.7152+pow(c.b/64.0,2.2)*0.0722;
    
    if(eight_bit)
    {
        ring(yellow,x,b.y,b.w,b.rows*b.h,4);
        ring(yellow,b.x,y,b.cols*b.w,b.h,4);
    }
    
    ring(yellow,x-grow-4,y-grow-4,b.w+2*grow+8,b.h+2*grow+8,4);
    rectfill(screen2,x-grow,y-grow,x+b.w+grow-1,y+b.h+grow-1,color);
    
    if(i==0)
        cross(x-grow+4,y-grow+4,b.w+2*grow-8,b.h+2*grow-8);
        
    ring(light<0.4 ? vc(15) : vc(0),x-grow,y-grow,b.w+2*grow,b.h+2*grow,1);
}

static void draw(int tile, int cs, int flip, const byte *old)
{
    const bool eight_bit=newtilebuf[tile].format>tf4Bit;
    const int base=eight_bit ? 0 : CSET(cs), fh=text_height(font), mx=gui_mouse_x(), my=gui_mouse_y();
    const Box &pal=eight_bit ? kPal8 : kPal4;
    byte pix[256];
    
    jwin_draw_win(screen2,0,0,zq_screen_w,zq_screen_h,FR_WIN);
    jwin_draw_titlebar(screen2,3,3,zq_screen_w-6,18,"",true);
    textprintf_ex(screen2,lfont,5,5,jwin_pal[jcTITLEFG],-1,"Tile Editor (%d)",tile);
    draw_text_button(screen2,zq_screen_w-39,5,16,14,"?",jwin_pal[jcBOXFG],jwin_pal[jcBOX],0,true);
    
    for(int i=0; i<256; ++i)
        pix[i]=shown(i);
        
    small_tile(kOldTile,old,base,flip,false);
    small_tile(kOldClear,old,base,flip,true);
    small_tile(kNewTile,pix,base,flip,false);
    small_tile(kNewClear,pix,base,flip,true);
    
    if(!names_up())
    {
        unpack_tile(newtilebuf,zq_reference_tile,0,true);
        small_tile(kReference,unpackbuf,newtilebuf[zq_reference_tile].format>tf4Bit ? 0 : CSET(cs),flip,true);
    }
    
    if(names)
        color_names(base,eight_bit);
    else
        draw_text_button(screen2,kNamesShow.x,kNamesShow.y-names_up(),kNamesShow.w,kNamesShow.h,"Show Colors",vc(1),vc(14),0,true);
        
    large_tile(base,flip);
    
    // the palette, and the buttons' two colors
    frame(pal);
    
    for(int i=0; i<pal.cols*pal.rows; ++i)
        rectfill(screen2,pal.left(i),pal.top(i),pal.left(i)+pal.w-1,pal.top(i)+pal.h-1,base+i);
        
    cross(pal.x+2,pal.y+2,pal.w-4,pal.h-4);
    color_box(kBack,base+c2,c2==0);
    color_box(kFore,base+c1,c1==0);
    
    // buttons and boxes
    button(kOk,0,"OK",0);
    button(kCancel,0,"Cancel",0);
    button(kEditPal,0,"Edit Pal",0);
    check(kHighlight,"Highlight Hover",highlight!=0);
    check(kQuarters,"Quarter Grid",quarters);
    check(kHideGrid,"Hide Grid",hide_grid);
    
    const bool mirroring=quarters && mirrored_tool();
    label(kMirrors.x,kMirrors.y-fh-4,"Quarter-Grid Draw Modes",mirroring);
    label(kMarks.x,kMarks.y-fh-4,"Transparent Mode");
    
    for(int i=0; i<MIRRORS; ++i)
        button(kMirrors,i,kMirrorNames[i],!mirroring ? D_DISABLED : mirrors&(1<<i) ? D_SELECTED : 0);
        
    for(int i=0; i<2; ++i)
    {
        button(kMarks,i,kMarkNames[i],(i!=0)==no_marks ? D_SELECTED : 0);
        button(kGround,i,kGroundNames[i],(i!=0)==clear_ground ? D_SELECTED : 0);
    }
    
    for(int i=0; i<t_max; ++i)
    {
        const int x=kTools.left(i), y=kTools.top(i), in=tool==i ? 1 : 0;
        jwin_draw_button(screen2,x,y,kTools.w,kTools.h,in ? 2 : 0,0);
        masked_stretch_blit(mouse_bmp[MOUSE_BMP_SWORD+i][0],screen2,0,0,16,16,x+3+in,y+3+in,kTools.w-7,kTools.h-7);
    }
    
    // what is what
    const int sx=kOldTile.x, sy=kStatusBottom-4*fh, at=kZoom.at(mx,my);
    const int here=at<0 ? -1 : (flip&1 ? at^15 : at)^(flip&2 ? 0xF0 : 0);
    
    if(now.floating)
        label(sx,sy,"Floating selection");
        
    textprintf_ex(screen2,font,sx,sy+fh,jwin_pal[jcBOXFG],-1,"tile: %d",tile);
    
    if(eight_bit)
        label(sx,sy+2*fh,"8-bit");
    else
        textprintf_ex(screen2,font,sx,sy+2*fh,jwin_pal[jcBOXFG],-1,"cset: %d",cs);
        
    if(at>=0)
        textprintf_ex(screen2,font,sx,sy+3*fh,jwin_pal[jcBOXFG],-1,"x: %d  y: %d",here&15,here>>4);
        
    const int c=here>=0 ? shown(here) : kFore.at(mx,my)>=0 ? c1 : kBack.at(mx,my)>=0 ? c2 : pal.at(mx,my);
    
    if(c>=0)
    {
        PALETTE p;
        get_palette(p);
        const int color=(base+c)&255, hx=kHover.x, hy=kHoverBottom-3*fh;
        const RGB &q=p[color];
        
        if(highlight && c<pal.cols*pal.rows)
            highlight_color(pal,c,color,eight_bit,q);
            
        textprintf_ex(screen2,font,hx,hy,jwin_pal[jcBOXFG],-1,"#%02X%02X%02X",(q.r&63)*255/63,(q.g&63)*255/63,(q.b&63)*255/63);
        label(hx,hy+fh,zq_color_name(color,eight_bit).c_str());
        textprintf_ex(screen2,font,hx,hy+2*fh,jwin_pal[jcBOXFG],-1,"%02d %02d %02d  (0x%02X %d)",q.r,q.g,q.b,color,c);
        color_box(kHover,color,c==0);
    }
}

static void show()
{
    custom_vsync();
    scare_mouse();
    blit(screen2,screen,0,0,0,0,zq_screen_w,zq_screen_h);
    
    if(tooltip_timer>=tooltip_maxtimer && tooltip_box.x>=0 && tooltip_box.y>=0)
    {
        zq_tooltip_frame(screen);
        masked_blit(tooltipbmp,screen,0,0,tooltip_box.x,tooltip_box.y,tooltip_box.w,tooltip_box.h);
    }
    
    pointer();
    unscare_mouse();
    SCRFIX();
}

// ---- into the quest and out of it ----------------------------------------------------------------------------

static bool kept=false;                 // the tiles were put by for the pages' undo already

static void take_tile(int tile, byte *old)
{
    unpack_tile(newtilebuf,tile,0,true);
    memcpy(now.under,unpackbuf,256);
    memcpy(old,unpackbuf,256);
    memset(now.over,0,256);
    now.floating=false;
    remember();
    
    if(newtilebuf[tile].format<=tf4Bit)
    {
        c1&=15;
        c2&=15;
    }
}

static void put_tile(int tile)
{
    byte data[256];
    const int size=tilesize(newtilebuf[tile].format);
    settle();
    memcpy(data,newtilebuf[tile].data,size);
    pack_tiledata(data,now.under,newtilebuf[tile].format);
    
    if(memcmp(data,newtilebuf[tile].data,size))
    {
        if(!kept)
            go_tiles();
            
        kept=true;
        memcpy(newtilebuf[tile].data,data,size);
        saved=false;
    }
    
    unpack_tile(newtilebuf,tile,0,true);
}

static bool pressed(const Box &b, int i, const char *text)
{
    return do_text_button(b.left(i),b.top(i),b.w,b.h,text,vc(1),vc(14),true);
}

static void set_option(int &value, const char *name)
{
    value=!value;
    set_config_int("zquest",name,value);
}

static BITMAP *pattern(int kind)        // 0: a selection's outline, 1: the one being dragged, 2: where both are
{
    static const byte rows[3][8]=
    {
        { 0xF0, 0xE1, 0xC3, 0x87, 0x0F, 0x1E, 0x3C, 0x78 }, { 0xC3, 0x87, 0x0F, 0x1E, 0x3C, 0x78, 0xF0, 0xE1 },
        { 0x33, 0x66, 0xCC, 0x99, 0x33, 0x66, 0xCC, 0x99 }
    };
    BITMAP *b=create_bitmap_ex(8,8,8);
    
    for(int i=0; i<64; ++i)
        b->line[i%8][i/8]=rows[kind][i/8]&(0x80>>i%8) ? vc(0) : vc(15);
        
    return b;
}

} // namespace tile_ed

static bool newer_tile_editor()
{
    return is_large && zq_opt_on() && zq_screen_w>=912 && zq_screen_h>=684;
}

static void edit_tile_newer(int tile, int flip, int &cs)
{
    using namespace tile_ed;
    
    ZQ_PAGE_SCOPE();
    go();
    FONT *const old_font=font;
    font=lfont_l;
    byte old[256];
    bool held=false;
    int done=0;
    
    highlight=get_config_int("zquest","tile_edit_highlight",1);
    names=get_config_int("zquest","tile_edit_names",1);
    kept=false;
    clear_selection_grid();
    selecting_x1=selecting_x2=selecting_y1=selecting_y2=-1;
    selection_pattern=pattern(0);
    selecting_pattern=pattern(1);
    intersection_pattern=pattern(2);
    drawing=0;
    tool_cur=-1;
    old_tool=-1;
    take_tile(tile,old);
    invcol=mark_color(newtilebuf[tile].format>tf4Bit ? 0 : CSET(cs));
    draw(tile,cs,flip,old);
    show();
    
    while(gui_mouse_b())
        rest(1);
        
    clear_keybuf();
    
    do
    {
        rest(4);
        const int mx=gui_mouse_x(), my=gui_mouse_y();
        
        if(tooltip_trigger.x>-1 && tooltip_trigger.y>-1
           && !isinRect(mx,my,tooltip_trigger.x,tooltip_trigger.y,tooltip_trigger.x+tooltip_trigger.w-1,tooltip_trigger.y+tooltip_trigger.h-1))
            clear_tooltip();
            
        if(keypressed())
        {
            const int k=readkey()>>8;
            const bool shift=page_shift(), ctrl=page_ctrl(), alt=page_alt();
            
            switch(k)
            {
            case KEY_F1:
                zq_page_keys(ZQ_KEYS_TILE_EDITOR);
                break;
                
            case KEY_F12:
                onSnapshot();
                break;
                
            case KEY_ENTER:
            case KEY_ENTER_PAD:
                if(now.floating)
                    settle();
                else
                    done=2;
                    
                break;
                
            case KEY_ESC:
                if(now.floating)
                    settle();
                else if(has_selection())
                    select_none();
                else
                    done=1;
                    
                break;
                
            case KEY_DEL:
                erase(ctrl || !has_selection());
                break;
                
            case KEY_A:
                select_none();
                invert_selection_grid();
                break;
                
            case KEY_D:
                select_none();
                break;
                
            case KEY_I:
                settle();
                invert_selection_grid();
                break;
                
            case KEY_H:
            case KEY_V:
                remember();
                turn_tile(k==KEY_H ? 0 : 1);
                break;
                
            case KEY_R:
                remember();
                turn_tile(shift ? 3 : 2);
                break;
                
            case KEY_EQUALS:
            case KEY_PLUS_PAD:
            case KEY_MINUS:
            case KEY_MINUS_PAD:
            {
                const int by=k==KEY_EQUALS || k==KEY_PLUS_PAD ? 1 : -1;
                
                if(ctrl || alt)
                {
                    remember();
                    shift_colors(alt ? by*16 : by,shift && !alt,newtilebuf[tile].format>tf4Bit);
                }
                else
                {
                    cs=wrap(cs+by,0,zq_last_cset());
                    invcol=mark_color(newtilebuf[tile].format>tf4Bit ? 0 : CSET(cs));
                }
                
                break;
            }
            
            case KEY_SPACE:
                gridmode=(gridmode+1)%gm_max;
                break;
                
            case KEY_Z:
                if(ctrl)
                    undo();
                    
                break;
                
            case KEY_U:
                undo();
                break;
                
            case KEY_S:
                if(ctrl)
                {
                    remember();
                    swap_colors();
                }
                
                zc_swap(c1,c2);
                break;
                
            case KEY_UP:
            case KEY_DOWN:
            case KEY_LEFT:
            case KEY_RIGHT:
            {
                const int dx=k==KEY_LEFT ? -1 : k==KEY_RIGHT ? 1 : 0, dy=k==KEY_UP ? -1 : k==KEY_DOWN ? 1 : 0;
                
                if(ctrl)
                {
                    put_tile(tile);
                    tile=vbound(tile+dx+dy*TILES_PER_ROW,0,zq_tile_limit()-1);
                    take_tile(tile,old);
                    invcol=mark_color(newtilebuf[tile].format>tf4Bit ? 0 : CSET(cs));
                    break;
                }
                
                remember();
                
                if(has_selection())
                    slide_selection(dx,dy,shift);
                else
                    slide_tile(dx,dy,false);
                    
                break;
            }
            
            case KEY_TAB:
                if(ctrl)
                {
                    no_marks=!no_marks;
                    
                    if(!no_marks)
                        clear_ground=!clear_ground;
                }
                else if(shift)
                    hide_grid=!hide_grid;
                else
                    quarters=!quarters;
                    
                break;
                
            default:
            {
                const int t=k>=KEY_1 && k<=KEY_9 ? k-KEY_1 : k>=KEY_1_PAD && k<=KEY_9_PAD ? k-KEY_1_PAD : -1;
                
                if(t>=0 && t<t_max)
                    (old_tool!=-1 ? old_tool : tool)=t;
                    
                break;
            }
            }
            
            clear_keybuf();
        }
        
        if(!gui_mouse_b())
        {
            finish_selecting();
            
            if(held && tool_cur==t_move)
                tool_pointer(0);
                
            held=false;
            drawing=0;
        }
        
        // the held keys: how the selecting tools work, or another tool for that long
        const bool shift=page_shift(), ctrl=page_ctrl(), alt=page_alt();
        
        if(tool==t_select || tool==t_wand)
        {
            const int mode=has_selection() ? (shift ? 1 : 0)+(alt ? 2 : 0) : 0;
            
            if(!drawing && mode!=select_mode)
            {
                select_mode=mode;
                tool_cur=tool_cur==-1 ? -1 : -2;        // its pointer shows it
            }
        }
        else if(!drawing)
        {
            if(ctrl || alt)
            {
                if(old_tool==-1)
                    old_tool=tool;
                    
                tool=ctrl && alt ? t_recolor : alt ? t_eyedropper : t_fill;
            }
            else if(old_tool!=-1)
            {
                tool=old_tool;
                old_tool=-1;
            }
        }
        
        const int b=gui_mouse_b(), zoomed=kZoom.at(mx,my);
        const int at=zoomed<0 ? -1 : (flip&1 ? zoomed^15 : zoomed)^(flip&2 ? 0xF0 : 0);
        
        if(!held && (b==1 || b&2))
        {
            const bool left=b==1;
            const Box &pal=newtilebuf[tile].format>tf4Bit ? kPal8 : kPal4;
            held=true;
            
            if(at>=0)
            {
                remember();
                drawing=left ? 1 : 2;
                from_x=last_x=at&15;
                from_y=last_y=at>>4;
                
                if(tool==t_move)
                    tool_pointer(1);
            }
            
            if(pal.at(mx,my)>=0)
                (left ? c1 : c2)=pal.at(mx,my);
                
            if(left)
            {
                if(kOk.at(mx,my)>=0 && pressed(kOk,0,"OK"))
                    done=2;
                    
                if(kCancel.at(mx,my)>=0 && pressed(kCancel,0,"Cancel"))
                    done=1;
                    
                if(kEditPal.at(mx,my)>=0 && pressed(kEditPal,0,"Edit Pal"))
                {
                    font=old_font;
                    popup_menu(colors_menu,kEditPal.x+2,kEditPal.y-40);
                    font=lfont_l;
                    invcol=mark_color(newtilebuf[tile].format>tf4Bit ? 0 : CSET(cs));
                }
                
                const int m=kMirrors.at(mx,my), x=kMarks.at(mx,my), g=kGround.at(mx,my), t=kTools.at(mx,my);
                
                if(m>=0 && m<MIRRORS && quarters && mirrored_tool() && pressed(kMirrors,m,kMirrorNames[m]))
                    mirrors^=1<<m;
                    
                if(x>=0 && pressed(kMarks,x,kMarkNames[x]))
                    no_marks=x!=0;
                    
                if(g>=0 && pressed(kGround,g,kGroundNames[g]))
                    clear_ground=g!=0;
                    
                if(t>=0 && t<t_max)
                    tool=t;
                    
                if(kHighlight.at(mx,my)>=0)
                    set_option(highlight,"tile_edit_highlight");
                    
                if(kQuarters.at(mx,my)>=0)
                    quarters=!quarters;
                    
                if(kHideGrid.at(mx,my)>=0)
                    hide_grid=!hide_grid;
                    
                Box show_names=kNamesShow;
                show_names.y-=names_up();
                
                if(names ? isinRect(mx,my,kNamesRight-kNamesWidth,kNamesTop-names_up(),kNamesRight,names_bottom)
                   : show_names.at(mx,my)>=0 && pressed(show_names,0,"Show Colors"))
                    set_option(names,"tile_edit_names");
                    
                if(isinRect(mx,my,zq_screen_w-21,5,zq_screen_w-21+15,5+13) && do_x_button(screen,zq_screen_w-21,5))
                    done=1;
                    
                if(isinRect(mx,my,zq_screen_w-39,5,zq_screen_w-39+15,5+13)
                   && do_text_button(zq_screen_w-39,5,16,14,"?",jwin_pal[jcBOXFG],jwin_pal[jcBOX],true))
                {
                    zq_page_keys(ZQ_KEYS_TILE_EDITOR);
                    clear_keybuf();
                }
            }
        }
        
        if(drawing && at>=0 && use_tools(at&15,at>>4))
            drawing=0;
            
        const int t=kTools.at(mx,my);
        
        if(t>=0 && t<t_max)
        {
            char tip[160];
            strcpy(tip,kToolNames[t]);
            update_tooltip(mx,my,kTools.left(t),kTools.top(t),kTools.w,kTools.h,tip);
        }
        
        draw(tile,cs,flip,old);
        show();
    }
    while(!done);
    
    if(done==2)
        put_tile(tile);
        
    if(old_tool!=-1)
        tool=old_tool;
        
    old_tool=-1;
    settle();
    clear_selection_grid();
    
    while(gui_mouse_b())
        rest(1);
        
    unpack_tile(newtilebuf,tile,0,true);
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
    register_blank_tiles();
    register_used_tiles();
    clear_tooltip();
    font=old_font;
    comeback();
    destroy_bitmap(selection_pattern);
    destroy_bitmap(selecting_pattern);
    destroy_bitmap(intersection_pattern);
}

#endif
