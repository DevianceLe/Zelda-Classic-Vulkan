//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  zquest_dmaps.cpp
//
//  The DMap, MIDI and music windows.
//  (part of zquest.cpp until X.18)
//
//--------------------------------------------------------

#include "zquest_local.h"

DIALOG dmapmaps_dlg[] =
{

    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc, 4,    18,   313,  217,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Custom DMap Map Styles", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_button_proc,     93,   208,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     168,  208,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { d_ctext_proc,      160,  38,    0,   8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Minimaps", NULL, NULL },
    { d_ctext_proc,      112,  46,     0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Without Map", NULL, NULL },
    { d_ctext_proc,      208,  46,     0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "With Map", NULL, NULL },
    
    { d_ctext_proc,      162,  110,    0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Large Maps", NULL, NULL },
    { d_ctext_proc,      80,   118,    0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Without Map", NULL, NULL },
    { d_ctext_proc,      240,  118,    0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "With Map", NULL, NULL },
    // 5
    { d_maptile_proc,    72,   54,   80,   48,   0,       0,      0,       0,          0,             0,       NULL, NULL, NULL },
    { d_maptile_proc,    168,  54,   80,   48,   0,       0,      0,       0,          0,             0,       NULL, NULL, NULL },
    { d_maptile_proc,    8,    126,  144,  80,   0,       0,      0,       0,          0,             0,       NULL, NULL, NULL },
    { d_maptile_proc,    168,  126,  144,  80,   0,       0,      0,       0,          0,             0,       NULL, NULL, NULL },
    // 11
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int d_hexedit_proc(int msg,DIALOG *d,int c)
{
    return jwin_hexedit_proc(msg,d,c);
}

int xtoi(char *hexstr)
{
    int val=0;
    
    while(isxdigit(*hexstr))
    {
        val<<=4;
        
        if(*hexstr<='9')
            val += *hexstr-'0';
        else val+= ((*hexstr)|0x20)-'a'+10;
        
        ++hexstr;
    }
    
    return val;
}

void drawgrid(BITMAP *dest,int x,int y,int grid,int fg,int bg,int div)
{
    if(div!=-1)
        rectfill(dest,x-1,y-1,x+63,y+3,div);
        
    for(int dx=0; dx<64; dx+=8)
    {
        if(grid&0x80)
            rectfill(dest,x+dx,y,x+dx+6,y+2,fg);
        else if(bg!=-1)
            rectfill(dest,x+dx,y,x+dx+6,y+2,bg);
            
        grid<<=1;
    }
}

void drawovergrid(BITMAP *dest,int x,int y,int grid,int color,int div)
{
    if(div!=-1)
        rectfill(dest,x-1,y-1,x+63,y+3,div);
        
    for(int dx=0; dx<64; dx+=4)
    {
        rectfill(dest,x+dx,y,x+dx+2,y+2,color);
        grid<<=1;
    }
}

void drawgrid(BITMAP *dest,int x,int y,int w, int h, int tw, int th, int *grid,int fg,int bg,int div)
{
    //these are here to bypass compiler warnings about unused arguments
    w=w;
    tw=tw;
    th=th;
    
    rectfill(dest,x,y,x+(8*8),y+(1*4),div);
    
    for(int dy=0; dy<h; dy++)
    {
        for(int dx=0; dx<64; dx+=8)
        {
            if(grid[0]&0x80)
                rectfill(dest,x+dx,y,x+dx+6,y+2,fg);
            else
                rectfill(dest,x+dx,y,x+dx+6,y+2,bg);
                
            grid[0]<<=1;
        }
    }
}

void drawgrid_s(BITMAP *dest,int x,int y,int grid,int fg,int bg,int div)
{
    rectfill(dest,x-1,y-1,x+63,y+3,div);
    
    for(int dx=0; dx<64; dx+=8)
    {
        rectfill(dest,x+dx,y,x+dx+6,y+2,bg);
        
        if(grid&0x80)
            rectfill(dest,x+dx+2,y,x+dx+4,y+2,fg);
            
        grid<<=1;
    }
}

void drawdmap(int dmap)
{
    int c;
    zcolors mc=misc.colors;
    
    switch((DMaps[dmap].type&dmfTYPE))
    {
    case dmDNGN:
    case dmCAVE:
        clear_bitmap(dmapbmp_small);
        
        if(DMaps[dmap].minimap_2_tile)
            ;
        // overworld_map_tile overrides the NES minimap. dungeon_map_tile does not.
        else for(int y=1; y<33; y+=4)
                drawgrid(dmapbmp_small,1,y,DMaps[dmap].grid[y>>2], DMaps[dmap].flags&dmfMINIMAPCOLORFIX ? mc.cave_fg : mc.dngn_fg, -1, -1);
                
        c=DMaps[dmap].compass;
        //  rectfill(dmapbmp,(c&15)*8+3,(c>>4)*4+1,(c&15)*8+5,(c>>4)*4+3,dvc(2*4));
        rectfill(dmapbmp_small,(c&15)*8+3,(c>>4)*4+1,(c&15)*8+5,(c>>4)*4+3,vc(4));
        c=DMaps[dmap].cont;
        rectfill(dmapbmp_small,(c&15)*8+3,(c>>4)*4+1,(c&15)*8+5,(c>>4)*4+3,vc(10));
        break;
        
    case dmOVERW:
        clear_bitmap(dmapbmp_small);
        
        if(DMaps[dmap].minimap_2_tile)
            ;
        else if(!mc.overworld_map_tile)
            for(int y=1; y<33; y+=4)
                drawovergrid(dmapbmp_small,1,y,DMaps[dmap].grid[y>>2],mc.overw_bg,vc(0));
                
        c=DMaps[dmap].cont;
        rectfill(dmapbmp_small,(c&15)*4+1,(c>>4)*4+1,(c&15)*4+3,(c>>4)*4+3,vc(10));
        break;
        
    case dmBSOVERW:
        clear_bitmap(dmapbmp_small);
        
        if(DMaps[dmap].minimap_2_tile)
            ;
        else if(!mc.overworld_map_tile)
            for(int y=1; y<33; y+=4)
                //    drawgrid_s(dmapbmp,1,y,DMaps[dmap].grid[y>>2],dvc(2*4),dvc(2*3),dvc(3+4));
                drawgrid_s(dmapbmp_small,1,y,DMaps[dmap].grid[y>>2],mc.bs_goal,mc.bs_dk,vc(14));
                
        c=DMaps[dmap].cont;
        rectfill(dmapbmp_small,(c&15)*8+3,(c>>4)*4+1,(c&15)*8+5,(c>>4)*4+3,vc(10));
        break;
    }
}

// The same as drawdmap_screen, into a bitmap
static void drawdmap_into(BITMAP *tempbmp, int dmap)
{
    clear_to_color(tempbmp, vc(0));
    zcolors mc=misc.colors;
    
//  rectfill(tempbmp,x,y,x+w-1,y+h-1,vc(0));

    if(DMaps[dmap].minimap_2_tile)
    {
        draw_block(tempbmp,0,0,DMaps[dmap].minimap_2_tile,DMaps[dmap].minimap_2_cset,5,3);
    }
    else if(((DMaps[dmap].type&dmfTYPE)==dmDNGN || (DMaps[dmap].type&dmfTYPE)==dmCAVE) && mc.dungeon_map_tile)
    {
        draw_block(tempbmp,0,0,mc.dungeon_map_tile,mc.dungeon_map_cset,5,3);
    }
    else if(((DMaps[dmap].type&dmfTYPE)==dmOVERW || (DMaps[dmap].type&dmfTYPE)==dmBSOVERW) && mc.overworld_map_tile)
    {
        draw_block(tempbmp,0,0,mc.overworld_map_tile,mc.overworld_map_cset,5,3);
    }
    
    masked_blit(dmapbmp_small,tempbmp,0,0,8,7,65,33);
}

// A DMap's map for its list (zq_lists.cpp): 80x48
void zq_dmap_picture(BITMAP *dest, int dmap)
{
    drawdmap(dmap);
    drawdmap_into(dest,dmap);
}

void drawdmap_screen(int x, int y, int w, int h, int dmap)
{
    BITMAP *tempbmp = create_bitmap_ex(8,w,h);
    drawdmap_into(tempbmp,dmap);
    blit(tempbmp,screen,0,0,x,y,w,h);
    destroy_bitmap(tempbmp);
    
}

int d_dmaplist_proc(int msg,DIALOG *d,int c)
{
    if(msg==MSG_DRAW)
    {
        int dmap = d->d1;
        int *xy = (int*)(d->dp3);
        float temp_scale = 1;
        
        if(is_large)
        {
            temp_scale = 1.5; // Scale up by 1.5
        }
        
        drawdmap(dmap);
        
        if(xy[0]>-1000&&xy[1]>-1000)
        {
            int x = d->x+int((xy[0]-2)*temp_scale);
            int y = d->y+int((xy[1]-2)*temp_scale);
//      int w = is_large ? 84 : 71;
//      int h = is_large ? 52 : 39;
            int w = 84;
            int h = 52;
            jwin_draw_frame(screen,x,y,w,h,FR_DEEP);
            drawdmap_screen(x+2,y+2,w-4,h-4,dmap);
        }
        
        if(xy[2]>-1000&&xy[3]>-1000)
        {
            textprintf_ex(screen,is_large ? lfont_l : font,d->x+int((xy[2])*temp_scale),d->y+int((xy[3])*temp_scale),jwin_pal[jcBOXFG],jwin_pal[jcBOX],"Map: %-3d",DMaps[d->d1].map+1);
        }
        
        if(xy[4]>-1000&&xy[5]>-1000)
        {
            textprintf_ex(screen,is_large ? lfont_l : font,d->x+int((xy[4])*temp_scale),d->y+int((xy[5])*temp_scale),jwin_pal[jcBOXFG],jwin_pal[jcBOX],"Level: %-3d",DMaps[d->d1].level);
        }
    }
    
    return jwin_list_proc(msg,d,c);
}

int d_dropdmaplist_proc(int msg,DIALOG *d,int c)
{
    if(msg==MSG_DRAW)
    {
        int dmap = d->d1;
        int *xy = (int*)(d->dp3);
        float temp_scale = 1;
        
        if(is_large)
        {
            temp_scale = 1.5; // Scale up by 1.5
        }
        
        drawdmap(dmap);
        
        if(xy[0]>-1000&&xy[1]>-1000)
        {
            int x = d->x+int((xy[0]-2)*temp_scale);
            int y = d->y+int((xy[1]-2)*temp_scale);
//      int w = is_large ? 84 : 71;
//      int h = is_large ? 52 : 39;
            int w = 84;
            int h = 52;
            jwin_draw_frame(screen,x,y,w,h,FR_DEEP);
            drawdmap_screen(x+2,y+2,w-4,h-4,dmap);
        }
        
        if(xy[2]>-1000&&xy[3]>-1000)
        {
            textprintf_ex(screen,is_large ? lfont_l : font,d->x+int((xy[2])*temp_scale),d->y+int((xy[3])*temp_scale),jwin_pal[jcBOXFG],jwin_pal[jcBOX],"Map: %-3d",DMaps[d->d1].map+1);
        }
        
        if(xy[4]>-1000&&xy[5]>-1000)
        {
            textprintf_ex(screen,is_large ? lfont_l : font,d->x+int((xy[4])*temp_scale),d->y+int((xy[5])*temp_scale),jwin_pal[jcBOXFG],jwin_pal[jcBOX],"Level: %-3d",DMaps[d->d1].level);
        }
    }
    
    return jwin_droplist_proc(msg,d,c);
}

int d_dropdmaptypelist_proc(int msg,DIALOG *d,int c)
{
    int d1 = d->d1;
    int ret = jwin_droplist_proc(msg,d,c);
    
    if(msg==MSG_DRAW || d->d1!=d1)
    {
        scare_mouse();
        small_dmap=(d->d1!=dmOVERW);
        object_message(d-3, MSG_DRAW, 0);
        (d-2)->flags&=~D_DISABLED;
        (d-2)->flags|=small_dmap?0:D_DISABLED;
        object_message(d-2, MSG_DRAW, 0);
        (d+35)->d1=small_dmap;
        object_message(d+35, MSG_DRAW, 0);
        unscare_mouse();
    }
    
    return ret;
}

int d_grid_proc(int msg,DIALOG *d,int)
{
    int frame_thickness=int(2*(is_large?1.5:1));
    int button_thickness=2;
    int header_width=int(4*(is_large?1.5:1));
    int header_height=int(6*(is_large?1.5:1));
    int cols=d->d1?8:16;
int col_width=(is_large ? d->d1 ? 22:11:(d->d1?14:7));
    int l=(is_large?10:7);
    
    switch(msg)
    {
    case MSG_DRAW:
    {
        BITMAP *tempbmp = create_bitmap_ex(8,SCREEN_W,SCREEN_H);
        clear_bitmap(tempbmp);
        int x=d->x;
        int y=d->y;
        int j=0, k=0;
        rectfill(tempbmp,x,y,x+d->w-1,y+header_height-1,jwin_pal[jcBOX]);
        
        for(j=0; j<8; ++j)
        {
            textprintf_ex(tempbmp,is_large?nfont:spfont,x,y+header_height+frame_thickness+1+(j*l),jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%d",j);
        }
        
        for(j=0; j<cols; ++j)
        {
            textprintf_ex(tempbmp,is_large?nfont:spfont,x+header_width+frame_thickness+((col_width+1)/2)-(header_width/2)+(j*col_width),y,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%X",j);
        }
        
        jwin_draw_frame(tempbmp, x+header_width+is_large, y+header_height+is_large, (is_large?180:116), (is_large?84:60), FR_DEEP);
        
        for(j=0; j<8; ++j)
        {
            for(k=0; k<cols; ++k)
            {
                jwin_draw_frame(tempbmp, x+header_width+(k*col_width)+frame_thickness, y+header_height+(j*l)+frame_thickness, col_width, l, get_bit((byte *)d->dp,8*j+k)||!d->d1?FR_MEDDARK:FR_BOX);
                rectfill(tempbmp, x+header_width+(k*col_width)+frame_thickness+button_thickness, y+header_height+(j*l)+frame_thickness+button_thickness,
                         x+header_width+(k*col_width)+frame_thickness+col_width-button_thickness-1, y+header_height+(j*l)+frame_thickness+l-button_thickness-1, get_bit((byte *)d->dp,8*j+k)&&d->d1?jwin_pal[jcBOXFG]:jwin_pal[jcBOX]);
            }
        }
        
        masked_blit(tempbmp,screen,0,0,0,0,SCREEN_W,SCREEN_H);
        destroy_bitmap(tempbmp);
    }
    break;
    
    case MSG_LPRESS:
    {
        int xx = -1;
        int yy = -1;
        int set = -1; // Set or unset
        
        while(gui_mouse_b())  // Drag across to select multiple
        {
            int x=(gui_mouse_x()-(d->x)-frame_thickness-header_width)/col_width;
            int y=(gui_mouse_y()-(d->y)-frame_thickness-header_height)/l;
            
            if(xx != x || yy != y)
            {
                xx = x;
                yy = y;
                
                if(y>=0 && y<8 && x>=0 && x<cols)
                {
                    if(key[KEY_ALT]||key[KEY_ALTGR])
                    {
                        sprintf((char*)((d+2)->dp),"%d%X",y,x);
                        object_message((d+2), MSG_DRAW, 0);
                    }
                    
                    if(key[KEY_ZC_LCONTROL]||key[KEY_ZC_RCONTROL])
                    {
                        sprintf((char*)((d+4)->dp),"%d%X",y,x);
                        object_message((d+4), MSG_DRAW, 0);
                    }
                    
                    if(!(key[KEY_ALT]||key[KEY_ALTGR]||key[KEY_ZC_LCONTROL]||key[KEY_ZC_RCONTROL]))
                    {
                        if(set==-1)
                            set = !get_bit((byte *)d->dp,8*y+x);
                            
                        set_bit((byte *)d->dp,8*y+x,set);
                    }
                }
            }
            
            scare_mouse();
            object_message(d, MSG_DRAW, 0);
            unscare_mouse();
            custom_vsync();
        }
    }
    break;
    }
    
    return D_O_K;
}

void drawxmap(int themap,int xoff,bool large)
{
    int cols=(large?8:16);
int col_width=(is_large ? large ? 22:11:(large?14:7));
    int dot_width=int((large?4:3)*(is_large?1.5:1));
    int dot_offset=int((large?5:2)*(is_large?1.5:1));
    int l = is_large?10:7;
    clear_to_color(dmapbmp_large,jwin_pal[jcBOX]);
    
    for(int y=0; y<8; y++)
    {
        for(int x=0; x<cols; x++)
        {
            if(!large||(x+xoff>=0 && x+xoff<=15))
            {
                mapscr *scr = &TheMaps[themap*MAPSCRS + y*16+x+(large?xoff:0)];
                rectfill(dmapbmp_large,x*col_width,y*l,x*col_width+col_width-1,(y*l)+l-1,scr->valid&mVALID ? lc1((scr->color)&15) : 0);
                
                if(scr->valid&mVALID && ((scr->color)&15)>0)
                {
                    rectfill(dmapbmp_large,x*col_width+dot_offset,y*l+2+is_large,x*col_width+dot_offset+dot_width-1,y*l+4+is_large*2,lc2((scr->color)&15));
                }
            }
        }
    }
}

int d_xmaplist_proc(int msg,DIALOG *d,int c)
{
    int d1 = d->d1;
    int ret = jwin_droplist_proc(msg,d,c);
    
    if(msg==MSG_DRAW || d->d1!=d1)
    {
        scare_mouse();
        int *xy = (int*)(d->dp3);
        xy[0]=d->d1;
        drawxmap(xy[0],xy[1],small_dmap);
        
        if(xy[2]||xy[3])
        {
            int frame_thickness=int(2*(is_large?1.5:1));
            int header_width=int(4*(is_large?1.5:1));
            int header_height=int(6*(is_large?1.5:1));
            int cols=small_dmap?8:16;
int col_width=(is_large ? small_dmap ? 22:11:(small_dmap?14:7));
            int x=d->x+xy[2];
            int y=d->y+xy[3];
            int j=0;
            rectfill(screen,x,y-header_height-frame_thickness-is_large,int(x+116*(is_large?1.5:1)-1),y-1,jwin_pal[jcBOX]);
            
            for(j=0; j<8; ++j)
            {
                textprintf_ex(screen,is_large?nfont:spfont,x-header_width-frame_thickness,y+1+(j*(is_large?10:7)),jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%d",j);
            }
            
            for(j=0; j<cols; ++j)
            {
                textprintf_ex(screen,is_large?nfont:spfont,x+((col_width+1)/2)-(header_width/2)+(j*col_width),y-header_height-frame_thickness,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%X",j);
            }
            
            jwin_draw_frame(screen, (x-frame_thickness)+is_large, (y-frame_thickness)+is_large, is_large?180:116, is_large?84:60, FR_DEEP);
            blit(dmapbmp_large,screen,0,0,x,y,dmapbmp_large->w,dmapbmp_large->h);
        }
        
        //slider is disabled if
        (d+1)->flags&=~D_DISABLED;
        (d+1)->flags|=small_dmap?0:D_DISABLED;
        object_message(d+1, MSG_DRAW, 0);
        unscare_mouse();
    }
    
    return ret;
}

int xmapspecs[4] = {0,0,2,26};

int onXslider(void *dp3,int d2)
{
    int *x=(int *)dp3;
    int *y=x+1;
    xmapspecs[1]=d2-7;
    bound(xmapspecs[1],-7,15);
    drawxmap(xmapspecs[0],xmapspecs[1],small_dmap);
    scare_mouse();
    blit(dmapbmp_large,screen,0,0,(*x)+xmapspecs[2],(*y)+xmapspecs[3],dmapbmp_large->w,dmapbmp_large->h);
    unscare_mouse();
    return D_O_K;
}

const char *dmaptype_str[dmMAX] = { "NES Dungeon","Overworld","Interior","BS-Overworld" };

const char *typelist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,dmMAX-1);
        return dmaptype_str[index];
    }
    
    *list_size=dmMAX;
    return NULL;
}

bool edit_ins_mode=true;

void put_title_str(char *s,int x,int y,int fg,int bg,int pos,int lines,int cpl)
{
    int i=0;
    
    // text_mode(bg);
    for(int dy=0; dy<lines; dy++)
        for(int dx=0; dx<cpl; dx++)
        {
            if(edit_ins_mode)
            {
                textprintf_ex(screen,zfont,x+(dx<<3),y+(dy<<3),fg,bg,"%c",*(s+i));
            }
            else
            {
                //     text_mode(i==pos?vc(15):bg);
                
                textprintf_ex(screen,zfont,x+(dx<<3),y+(dy<<3),i==pos?bg:fg,i==pos?vc(15):bg,"%c",*(s+i));
            }
            
            ++i;
        }
        
    if(edit_ins_mode&&pos>-1)
    {
        //   text_mode(-1);
        textprintf_ex(screen,zfont,x+((pos%cpl)<<3),y+((pos/cpl)<<3),vc(15),-1,"_");
    }
}

int d_title_edit_proc(int msg,DIALOG *d,int c)
{
    char *s=(char*)(d->dp);
    
    switch(msg)
    {
    case MSG_WANTFOCUS:
        return D_WANTFOCUS;
        
    case MSG_CLICK:
        d->d2=((gui_mouse_x()-d->x)>>3)+((gui_mouse_y()-d->y)>>3)*10;
        bound(d->d2,0,19);
        scare_mouse();
        put_title_str(s,d->x,d->y,jwin_pal[jcTEXTBG],jwin_pal[jcTEXTFG],d->d2,2,10);
        unscare_mouse();
        
        while(gui_mouse_b())
        {
            /* do nothing */
        }
        
        break;
        
    case MSG_DRAW:
        if(!(d->flags & D_GOTFOCUS))
        {
            d->d2=-1;
        }
        
        put_title_str(s,d->x,d->y,jwin_pal[jcTEXTBG],jwin_pal[jcTEXTFG],d->d2,2,10);
        break;
        
    case MSG_CHAR:
        bool used=false;
        int k=c>>8;
        
        switch(k)
        {
        case KEY_INSERT:
            edit_ins_mode=!edit_ins_mode;
            used=true;
            break;
            
        case KEY_HOME:
            d->d2-=d->d2%10;
            used=true;
            break;
            
        case KEY_END:
            d->d2-=d->d2%10;
            d->d2+=9;
            used=true;
            break;
            
        case KEY_UP:
            if(d->d2>=10) d->d2-=10;
            
            used=true;
            break;
            
        case KEY_DOWN:
            if(d->d2<10) d->d2+=10;
            
            used=true;
            break;
            
        case KEY_LEFT:
            if(d->d2>0) --d->d2;
            
            used=true;
            break;
            
        case KEY_RIGHT:
            if(d->d2<19) ++d->d2;
            
            used=true;
            break;
            
        case KEY_BACKSPACE:
            if(d->d2>0)
                --d->d2;
                
        case KEY_DEL:
            strcpy(s+d->d2,s+d->d2+1);
            s[19]=' ';
            s[20]=0;
            used=true;
            break;
            
        default:
            if(isprint(c&255))
            {
                if(edit_ins_mode)
                {
                    for(int i=19; i>d->d2; i--)
                        s[i]=s[i-1];
                }
                
                s[d->d2]=c&255;
                
                if(d->d2<19)
                    ++d->d2;
                    
                used=true;
            }
        }
        
        scare_mouse();
        put_title_str(s,d->x,d->y,jwin_pal[jcTEXTBG],jwin_pal[jcTEXTFG],d->d2,2,10);
        unscare_mouse();
        return used?D_USED_CHAR:D_O_K;
    }
    
    return D_O_K;
}

void put_intro_str(char *s,int x,int y,int fg,int bg,int pos)
{
    int i=0;
    
    // text_mode(bg);
    for(int dy=0; dy<3; dy++)
        for(int dx=0; dx<24; dx++)
        {
            if(edit_ins_mode)
            {
                textprintf_ex(screen,zfont,x+(dx<<3),y+(dy<<3),fg,bg,"%c",*(s+i));
            }
            else
            {
                //     text_mode(i==pos?vc(15):bg);
                textprintf_ex(screen,zfont,x+(dx<<3),y+(dy<<3),i==pos?bg:fg,i==pos?vc(15):bg,"%c",*(s+i));
            }
            
            ++i;
        }
        
    if(edit_ins_mode&&pos>-1)
    {
        //   text_mode(-1);
        textprintf_ex(screen,zfont,x+((pos%24)<<3),y+((pos/24)<<3),vc(15),-1,"_");
    }
}

int d_intro_edit_proc(int msg,DIALOG *d,int c)
{
    char *s=(char*)(d->dp);
    
    switch(msg)
    {
    case MSG_WANTFOCUS:
        return D_WANTFOCUS;
        
    case MSG_CLICK:
        d->d2=((gui_mouse_x()-d->x)>>3)+((gui_mouse_y()-d->y)>>3)*24;
        bound(d->d2,0,71);
        scare_mouse();
        put_intro_str(s,d->x,d->y,jwin_pal[jcTEXTBG],jwin_pal[jcTEXTFG],d->d2);
        unscare_mouse();
        
        while(gui_mouse_b())
        {
            /* do nothing */
        }
        
        break;
        
    case MSG_DRAW:
    
        if(!(d->flags & D_GOTFOCUS))
        {
            d->d2=-1;
            
        }
        
        put_intro_str(s,d->x,d->y,jwin_pal[jcTEXTBG],jwin_pal[jcTEXTFG],d->d2);
        break;
        
    case MSG_CHAR:
        bool used=false;
        int k=c>>8;
        
        switch(k)
        {
        case KEY_INSERT:
            edit_ins_mode=!edit_ins_mode;
            used=true;
            break;
            
        case KEY_HOME:
            d->d2-=d->d2%24;
            used=true;
            break;
            
        case KEY_END:
            d->d2-=d->d2%24;
            d->d2+=23;
            used=true;
            break;
            
        case KEY_UP:
            if(d->d2>=24) d->d2-=24;
            
            used=true;
            break;
            
        case KEY_DOWN:
            if(d->d2<48) d->d2+=24;
            
            used=true;
            break;
            
        case KEY_LEFT:
            if(d->d2>0) --d->d2;
            
            used=true;
            break;
            
        case KEY_RIGHT:
            if(d->d2<71) ++d->d2;
            
            used=true;
            break;
            
        case KEY_BACKSPACE:
            if(d->d2>0)
                --d->d2;
                
        case KEY_DEL:
            strcpy(s+d->d2,s+d->d2+1);
            s[71]=' ';
            s[72]=0;
            used=true;
            break;
            
        default:
            if(isprint(c&255))
            {
                if(edit_ins_mode)
                {
                    for(int i=71; i>d->d2; i--)
                        s[i]=s[i-1];
                }
                
                s[d->d2]=c&255;
                
                if(d->d2<71)
                    ++d->d2;
                    
                used=true;
            }
        }
        
        scare_mouse();
        put_intro_str(s,d->x,d->y,jwin_pal[jcTEXTBG],jwin_pal[jcTEXTFG],d->d2);
        unscare_mouse();
        return used?D_USED_CHAR:D_O_K;
    }
    
    return D_O_K;
}

char dmap_title[21];
char dmap_name[33];
char dmap_intro[73];


static int editdmap_mechanics_list[] =
{
    // dialog control number
    19, 20, 21, 22, 23, 24, 25, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, -1
};

/*
static int editdmap_continue_list[] =
{
  120,-1
};
*/

static int editdmap_appearance_list[] =
{
    // dialog control number
    64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, -1
};

static int editdmap_music_list[] =
{
    // dialog control number
    82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, -1
};

static int editdmap_subscreenmaps_list[] =
{
    // dialog control number
    6, -1
};

static int editdmap_disableitems_list[] =
{
    // dialog control number
    100,101,102,103,104,105,-1
};

static int editdmap_flags_list[] =
{
    110,111,112,113,114,115,116,117,118,119,120,121,122,123,124,125,-1
};

static TABPANEL editdmap_tabs[] =
{
    // (text)
    { (char *)"Mechanics",      D_SELECTED,  editdmap_mechanics_list,      0,  NULL },
    { (char *)"Appearance",     0,           editdmap_appearance_list,     0,  NULL },
    { (char *)"Music",          0,           editdmap_music_list,          0,  NULL },
    { (char *)"Maps",           0,           editdmap_subscreenmaps_list,  0,  NULL },
    { (char *)"Flags",          0,           editdmap_flags_list,          0,  NULL },
    { (char *)"Disable",        0, 		   editdmap_disableitems_list,   0,  NULL },
    { NULL,                     0,           NULL,                         0,  NULL }
};

static int editdmapmap_before_list[] =
{
    // dialog control number
    7, 8, 9, 10, 11, 12, -1
};

static int editdmapmap_after_list[] =
{
    // dialog control number
    13, 14, 15, 16, 17, 18, 26, 27, -1
};

static TABPANEL editdmapmap_tabs[] =
{
    // (text)
    { (char *)"Without Map",  D_SELECTED,  editdmapmap_before_list, 0, NULL },
    { (char *)"With Map",     0,           editdmapmap_after_list, 0, NULL },
    { NULL,                   0,           NULL, 0, NULL }
};

int dmap_tracks=0;
static char dmap_track_number_str_buf[MIDI_TRACK_BUFFER_SIZE];
const char *dmaptracknumlist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,255);
        sprintf(dmap_track_number_str_buf,"%02d",index+1);
        return dmap_track_number_str_buf;
    }
    
    *list_size=dmap_tracks;
    return NULL;
}

extern const char *subscreenlist_a(int index, int *list_size);
extern const char *subscreenlist_b(int index, int *list_size);

static ListData subscreen_list_a(subscreenlist_a, &font);
static ListData subscreen_list_b(subscreenlist_b, &font);
static ListData midi_list(midilist, &font);
static ListData dmaptracknum_list(dmaptracknumlist, &font);
static ListData type_list(typelist, &font);
static ListData gotomap_list(gotomaplist, &font);

DIALOG editdmap_dlg[] =
{
    // (dialog proc)                (x)     (y)     (w)     (h)     (fg)                    (bg)                 (key)     (flags)   (d1)           (d2)   (dp)                                                   (dp2)                 (dp3)
    {  jwin_win_proc,                 0,      0,    312,    221,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    D_EXIT,      0,             0, (void *) "DMap Editor",                                NULL,                 NULL                  },
    {  jwin_button_proc,             89,    196,     61,     21,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],        13,    D_EXIT,      0,             0, (void *) "OK",                                         NULL,                 NULL                  },
    {  jwin_button_proc,            164,    196,     61,     21,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],        27,    D_EXIT,      0,             0, (void *) "Cancel",                                     NULL,                 NULL                  },
    {  jwin_text_proc,               10,     29,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Name: ",                                     NULL,                 NULL                  },
    {  jwin_edit_proc,               40,     25,    168,     16,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,          20,             0,  NULL,                                                  NULL,                 NULL                  },
    //5
    {  jwin_tab_proc,                 6,     45,    300,    144,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) editdmap_tabs,                                NULL, (void *)editdmap_dlg  },
    {  jwin_tab_proc,                10,     65,    292,    116,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) editdmapmap_tabs,                             NULL, (void *)editdmap_dlg  },
    {  jwin_ctext_proc,              67,     87,      0,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Minimap",                                    NULL,                 NULL                  },
    {  jwin_frame_proc,              31,     95,     84,     52,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           FR_DEEP,       0,  NULL,                                                  NULL,                 NULL                  },
    {  d_maptile_proc,               33,     97,     80,     48,    0,                      0,                       0,    0,           0,             0,  NULL, (void*)0,             NULL                  },
    //10
    {  jwin_ctext_proc,             207,     87,      0,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Large",                                      NULL,                 NULL                  },
    {  jwin_frame_proc,             133,     95,    148,     84,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           FR_DEEP,       0,  NULL,                                                  NULL,                 NULL                  },
    {  d_maptile_proc,              135,     97,    144,     80,    0,                      0,                       0,    0,           0,             0,  NULL, (void*)0,             NULL                  },
    {  jwin_ctext_proc,              67,     87,      0,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Minimap",                                    NULL,                 NULL                  },
    {  jwin_frame_proc,              31,     95,     84,     52,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           FR_DEEP,       0,  NULL,                                                  NULL,                 NULL                  },
    //15
    {  d_maptile_proc,               33,     97,     80,     48,    0,                      0,                       0,    0,           0,             0,  NULL, (void*)0,             NULL                  },
    {  jwin_ctext_proc,             207,     87,      0,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Large",                                      NULL,                 NULL                  },
    {  jwin_frame_proc,             133,     95,    148,     84,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           FR_DEEP,       0,  NULL,                                                  NULL,                 NULL                  },
    {  d_maptile_proc,              135,     97,    144,     80,    0,                      0,                       0,    0,           0,             0,  NULL, (void*)0,             NULL                  },
    {  jwin_text_proc,               12,     69,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Map:",                                       NULL,                 NULL                  },
    //20
    {  d_xmaplist_proc,              36,     65,     54,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    0,           1,             0, (void *) &gotomap_list,                                NULL,                 xmapspecs             },
    {  jwin_slider_proc,             38,    151,    111,     10,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,          22,             0,  NULL, (void *) onXslider,   NULL                  },
    {  jwin_text_proc,              103,     69,     64,      8,    vc(14),                 vc(1),                   0,    0,           0,             0, (void *) "Type: ",                                     NULL,                 NULL                  },
    {  d_dropdmaptypelist_proc,     132,     65,     99,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    0,           1,             0, (void *) &type_list,                                   NULL,                 NULL                  },
    {  jwin_text_proc,              243,     69,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Level:",                                     NULL,                 NULL                  },
    //25
    {  jwin_edit_proc,              274,     65,     26,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    0,           3,             0,  NULL,                                                  NULL,                 NULL                  },
    {  jwin_text_proc,              28,    150,     70,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Setting this tile disables",                                NULL,                 NULL                  },
    {  jwin_text_proc,              28,    158,     70,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "the classic NES minimap.",                                NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    //30
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    //35
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    //40
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    //45
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    //50
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    //55
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_grid_proc,                 162,     83,    124,     66,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  jwin_text_proc,              162,    155,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Compass: 0x",                                NULL,                 NULL                  },
    //60
    {  jwin_edit_proc,              218,    151,     21,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    0,           2,             0,  NULL,                                                  NULL,                 NULL                  },
    {  jwin_text_proc,              162,    173,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Continue: 0x",                               NULL,                 NULL                  },
    {  jwin_edit_proc,              218,    169,     21,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    0,           2,             0,  NULL,                                                  NULL,                 NULL                  },
    {  jwin_check_proc,              76,    173,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Continue here",                              NULL,                 NULL                  },
    {  jwin_text_proc,               12,     69,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Color:",                                     NULL,                 NULL                  },
    //65
    {  jwin_droplist_proc,           42,     65,    161,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    0,           1,             0, (void *) &levelnum_list,                               NULL,                 NULL                  },
    {  jwin_ctext_proc,              55,     85,      0,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "DMap Title",                                 NULL,                 NULL                  },
    {  jwin_frame_proc,              13,     93,     84,     20,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           FR_DEEP,       0,  NULL,                                                  NULL,                 NULL                  },
    {  d_title_edit_proc,            15,     95,     80,     16,    jwin_pal[jcTEXTBG],     jwin_pal[jcTEXTFG],      0,    0,           0,             0, (void *) dmap_title,                                   NULL,                 NULL                  },
    {  jwin_ctext_proc,             201,     85,      0,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "DMap Intro",                                 NULL,                 NULL                  },
    //70
    {  jwin_frame_proc,             103,     93,    196,     28,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           FR_DEEP,       0,  NULL,                                                  NULL,                 NULL                  },
    {  d_intro_edit_proc,           105,     95,    192,     24,    jwin_pal[jcTEXTBG],     jwin_pal[jcTEXTFG],      0,    0,           0,             0, (void *) dmap_intro,                                   NULL,                 NULL                  },
    {  jwin_frame_proc,              12,    127,    223,     44,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           FR_ETCHED,     0,  NULL,                                                  NULL,                 NULL                  },
    {  jwin_text_proc,               20,    124,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) " Subscreens ",                               NULL,                 NULL                  },
    {  jwin_text_proc,               16,    137,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Active:",                                    NULL,                 NULL                  },
    //75
    {  jwin_droplist_proc,           57,    133,    174,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    0,           1,             0, (void *) &subscreen_list_a,                            NULL,                 NULL                  },
    {  jwin_text_proc,               16,    155,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Passive:",                                   NULL,                 NULL                  },
    {  jwin_droplist_proc,           57,    151,    174,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    0,           1,             0, (void *) &subscreen_list_b,                            NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    //80
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  jwin_text_proc,               12,     69,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Midi:",                                      NULL,                 NULL                  },
    {  jwin_droplist_proc,           35,     65,    153,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    0,           1,             0, (void *) &midi_list,                                   NULL,                 NULL                  },
    {  jwin_frame_proc,              12,     86,    176,     68,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           FR_ETCHED,     0,  NULL,                                                  NULL,                 NULL                  },
    //85
    {  jwin_text_proc,               20,     83,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) " Enhanced Music ",                           NULL,                 NULL                  },
    {  jwin_frame_proc,              16,     92,    168,     16,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           FR_DEEP,       0,  NULL,                                                  NULL,                 NULL                  },
    {  jwin_text_proc,               19,     96,    162,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  jwin_text_proc,               16,    114,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Track:",                                     NULL,                 NULL                  },
    {  jwin_droplist_proc,           50,    110,    134,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    0,           1,             0, (void *) &dmaptracknum_list,                           NULL,                 NULL                  },
    //90
    {  jwin_button_proc,             31,    129,     61,     21,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],        13,    D_EXIT,      0,             0, (void *) "Load",                                       NULL,                 NULL                  },
    {  jwin_button_proc,            108,    129,     61,     21,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],        13,    D_EXIT,      0,             0, (void *) "Clear",                                      NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    //95
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    //100
    {  jwin_text_proc,               12,     69,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "Disabled Items:",                            NULL,                 NULL                  },
    {  jwin_abclist_proc,            12,     81,    120,    104,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    D_EXIT,      0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  jwin_abclist_proc,           177,     81,    120,    104,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    D_EXIT,      0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  jwin_text_proc,              177,     69,     48,      8,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           0,             0, (void *) "All Items:",                                 NULL,                 NULL                  },
    {  jwin_button_proc,            146,    105,     20,     20,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],        13,    D_EXIT,      0,             0, (void *) "->",                                         NULL,                 NULL                  },
    //105
    {  jwin_button_proc,            146,    145,     20,     20,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],        13,    D_EXIT,      0,             0, (void *) "<-",                                         NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    //110
    {  jwin_check_proc,              12,     65,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Use Caves Instead Of Item Cellars",          NULL,                 NULL                  },
    {  jwin_check_proc,              12,     75,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Allow 3-Stair Warp Rooms",                   NULL,                 NULL                  },
    {  jwin_check_proc,              12,     85,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Allow Whistle Whirlwinds",                   NULL,                 NULL                  },
    {  jwin_check_proc,              12,    105,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Special Rooms And Guys Are In Caves Only",   NULL,                 NULL                  },
    {  jwin_check_proc,              12,    115,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Don't Display Compass Marker In Minimap",    NULL,                 NULL                  },
    {  jwin_check_proc,              12,    125,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Underwater Wave Effect",                     NULL,                 NULL                  },
    {  jwin_check_proc,              12,     95,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Whistle Whirlwind Returns Link To Start",    NULL,                 NULL                  },
    {  jwin_check_proc,              12,    135,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Always Display Intro String",                NULL,                 NULL                  },
    {  jwin_check_proc,              12,    145,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "View Overworld Map By Pressing 'Map'",       NULL,                 NULL                  },
    {  jwin_check_proc,              12,    155,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "...But Only Show Screens Marked In Minimap",      NULL,                 NULL                  },
    {  jwin_check_proc,              12,    165,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Use Minimap Foreground Color 2",      NULL,                 NULL                  },
    //121
    {  jwin_check_proc,             230,     65,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Script 1",        					   NULL,                 NULL                  },
    {  jwin_check_proc,             230,     75,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Script 2",        					   NULL,                 NULL                  },
    {  jwin_check_proc,             230,     85,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Script 3",        					   NULL,                 NULL                  },
    {  jwin_check_proc,             230,     95,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Script 4",        					   NULL,                 NULL                  },
    {  jwin_check_proc,             230,    105,    113,      9,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,    0,           1,             0, (void *) "Script 5",        					   NULL,                 NULL                  },
    {  d_timer_proc,                  0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  },
    {  NULL,                          0,      0,      0,      0,    0,                      0,                       0,    0,           0,             0,  NULL,                                                  NULL,                 NULL                  }
};

bool zq_edit_dmap_newer(int index, bool *shown);    // port/zqeditor/zq_record_editor.cpp
bool zq255_copy_dmap(int dest, int src);
bool zq255_clear_dmap(int i, std::string &why);

void editdmap(int index)
{
    // A 2.55 or 3.0 Nightly quest's DMaps get the editor for their own version.
    if(zq255_quest_is_newer())
    {
        bool shown = false;
        zq_edit_dmap_newer(index, &shown);

        if(shown)
            return;
    }

    char levelstr[4], compassstr[4], contstr[4], tmusicstr[56], dmapnumstr[60];
    char *tmfname;
    byte gridstring[8];
    static int xy[2];
    sprintf(levelstr,"%d",DMaps[index].level);
    sprintf(dmapnumstr,"Edit DMap (%d)",index);
    sprintf(compassstr,"%02X",DMaps[index].compass);
    sprintf(contstr,"%02X",DMaps[index].cont);
    sprintf(dmap_title,"%s",DMaps[index].title);
    sprintf(dmap_name,"%s",DMaps[index].name);
    sprintf(dmap_intro,"%s",DMaps[index].intro);
    sprintf(tmusicstr,"%s",DMaps[index].tmusic);
    editdmap_dlg[0].dp=dmapnumstr;
    editdmap_dlg[0].dp2=lfont;
    editdmap_dlg[4].dp=dmap_name;
    editdmap_dlg[9].d1 = DMaps[index].minimap_1_tile;
    editdmap_dlg[9].fg = DMaps[index].minimap_1_cset;
    editdmap_dlg[12].d1 = DMaps[index].largemap_1_tile;
    editdmap_dlg[12].fg = DMaps[index].largemap_1_cset;
    editdmap_dlg[15].d1 = DMaps[index].minimap_2_tile;
    editdmap_dlg[15].fg = DMaps[index].minimap_2_cset;
    editdmap_dlg[18].d1 = DMaps[index].largemap_2_tile;
    editdmap_dlg[18].fg = DMaps[index].largemap_2_cset;
    editdmap_dlg[20].d1=(DMaps[index].map>(map_count-1))?0:DMaps[index].map;
    xy[0]=editdmap_dlg[20].x;
    xy[1]=editdmap_dlg[20].y;
    editdmap_dlg[21].dp3=xy;
    xmapspecs[1]=DMaps[index].xoff;
    editdmap_dlg[21].d2=DMaps[index].xoff+7;
    editdmap_dlg[23].d1=(DMaps[index].type&dmfTYPE);
    editdmap_dlg[25].dp=levelstr;
    
    for(int i=0; i<32; i++)
    {
        editdmap_dlg[26+i].dp2=is_large?nfont:spfont;
    }
    
    for(int i=0; i<8; i++)
    {
        for(int j=0; j<8; j++)
        {
            set_bit(gridstring,8*i+j,get_bit((byte *)(DMaps[index].grid+i),7-j));
        }
    }
    
    editdmap_dlg[58].dp=gridstring;
    editdmap_dlg[60].dp=compassstr;
    editdmap_dlg[62].dp=contstr;
    editdmap_dlg[63].flags = (DMaps[index].type&dmfCONTINUE) ? D_SELECTED : 0;
    editdmap_dlg[65].d1=DMaps[index].color;
    editdmap_dlg[75].d1=DMaps[index].active_subscreen;
    editdmap_dlg[77].d1=DMaps[index].passive_subscreen;
    editdmap_dlg[83].d1=DMaps[index].midi;
    editdmap_dlg[87].dp=tmusicstr;
    dmap_tracks=0;
    ZCMUSIC *tempdmapzcmusic = (ZCMUSIC*)zcmusic_load_file(tmusicstr);
    
    // Failed to load - try the quest directory
    if(tempdmapzcmusic==NULL)
    {
        char musicpath[256];
        replace_filename(musicpath, filepath, tmusicstr, 256);
        tempdmapzcmusic = (ZCMUSIC*)zcmusic_load_file(musicpath);
    }
    
    if(tempdmapzcmusic!=NULL)
    {
        dmap_tracks=zcmusic_get_tracks(tempdmapzcmusic);
        dmap_tracks=(dmap_tracks<2)?0:dmap_tracks;
    }
    
    zcmusic_unload_file(tempdmapzcmusic);
    editdmap_dlg[89].flags=(dmap_tracks<2)?D_DISABLED:0;
    editdmap_dlg[89].d1=vbound(DMaps[index].tmusictrack,0,dmap_tracks > 0 ? dmap_tracks-1 : 0);
    
    build_bii_list(false);
    initDI(index);
    ListData DI_list(DIlist, &font);
    ListData item_list(itemlist, &font);
    editdmap_dlg[101].dp = (void*)&DI_list;
    editdmap_dlg[101].d1 = 0;
    editdmap_dlg[102].dp = (void*)&item_list;
    editdmap_dlg[102].d1 = 0;
    
    editdmap_dlg[110].flags = (DMaps[index].flags& dmfCAVES)? D_SELECTED : 0;
    editdmap_dlg[111].flags = (DMaps[index].flags& dmf3STAIR)? D_SELECTED : 0;
    editdmap_dlg[112].flags = (DMaps[index].flags& dmfWHIRLWIND)? D_SELECTED : 0;
    editdmap_dlg[113].flags = (DMaps[index].flags& dmfGUYCAVES)? D_SELECTED : 0;
    editdmap_dlg[114].flags = (DMaps[index].flags& dmfNOCOMPASS)? D_SELECTED : 0;
    editdmap_dlg[115].flags = (DMaps[index].flags& dmfWAVY)? D_SELECTED : 0;
    editdmap_dlg[116].flags = (DMaps[index].flags& dmfWHIRLWINDRET)? D_SELECTED : 0;
    editdmap_dlg[117].flags = (DMaps[index].flags& dmfALWAYSMSG) ? D_SELECTED : 0;
    editdmap_dlg[118].flags = (DMaps[index].flags& dmfVIEWMAP) ? D_SELECTED : 0;
    editdmap_dlg[119].flags = (DMaps[index].flags& dmfDMAPMAP) ? D_SELECTED : 0;
    editdmap_dlg[120].flags = (DMaps[index].flags& dmfMINIMAPCOLORFIX) ? D_SELECTED : 0;
    
    editdmap_dlg[121].flags = (DMaps[index].flags& dmfSCRIPT1) ? D_SELECTED : 0;
    editdmap_dlg[122].flags = (DMaps[index].flags& dmfSCRIPT2) ? D_SELECTED : 0;
    editdmap_dlg[123].flags = (DMaps[index].flags& dmfSCRIPT3) ? D_SELECTED : 0;
    editdmap_dlg[124].flags = (DMaps[index].flags& dmfSCRIPT4) ? D_SELECTED : 0;
    editdmap_dlg[125].flags = (DMaps[index].flags& dmfSCRIPT5) ? D_SELECTED : 0;
    
    if(is_large)
    {
        if(!editdmap_dlg[0].d1)
        {
            xmapspecs[2]=int(xmapspecs[2]*1.5);
            xmapspecs[3]=int(xmapspecs[3]*1.5);
            editdmap_dlg[7].x+=4;
            editdmap_dlg[13].x+=4;
            editdmap_dlg[26].y-=12;
            editdmap_dlg[27].y-=12;
            editdmap_dlg[59].x+=10;
            editdmap_dlg[61].x+=10;
        }
        
        large_dialog(editdmap_dlg);
        xy[0]=editdmap_dlg[20].x;
        xy[1]=editdmap_dlg[20].y;
        int dest[6] = { 11, 17, 14, 8, 67, 70 };
        int src[6] = { 12, 12, 9, 9, 68, 71 };
        
        for(int i=0; i<6; i++)
        {
            editdmap_dlg[dest[i]].w = editdmap_dlg[src[i]].w+4;
            editdmap_dlg[dest[i]].h = editdmap_dlg[src[i]].h+4;
            editdmap_dlg[dest[i]].x = editdmap_dlg[src[i]].x-2;
            editdmap_dlg[dest[i]].y = editdmap_dlg[src[i]].y-2;
        }
    }
    
    int ret=-1;
    
    while(ret!=0&&ret!=1&&ret!=2)
    {
        ret=zc_popup_dialog(editdmap_dlg,-1);
        
        switch(ret)
        {
        case 90:                                              //grab a filename for tracker music
        {
            if(getname("Load DMap Music",(char*)zcmusic_types,NULL,tmusicpath,false))
            {
                strcpy(tmusicpath,temppath);
                tmfname=get_filename(tmusicpath);
                
                if(strlen(tmfname)>55)
                {
                    jwin_alert("Error","Filename too long","(>55 characters",NULL,"O&K",NULL,'k',0,lfont);
                    temppath[0]=0;
                }
                else
                {
                    sprintf(tmusicstr,"%s",tmfname);
                    editdmap_dlg[87].dp=tmusicstr;
                    dmap_tracks=0;
                    tempdmapzcmusic = (ZCMUSIC*)zcmusic_load_file(tmusicstr);
                    
                    // Failed to load - try the quest directory
                    if(tempdmapzcmusic==NULL)
                    {
                        char musicpath[256];
                        replace_filename(musicpath, filepath, tmusicstr, 256);
                        tempdmapzcmusic = (ZCMUSIC*)zcmusic_load_file(musicpath);
                    }
                    
                    if(tempdmapzcmusic!=NULL)
                    {
                        dmap_tracks=zcmusic_get_tracks(tempdmapzcmusic);
                        dmap_tracks=(dmap_tracks<2)?0:dmap_tracks;
                    }
                    
                    zcmusic_unload_file(tempdmapzcmusic);
                    editdmap_dlg[89].flags=(dmap_tracks<2)?D_DISABLED:0;
                    editdmap_dlg[89].d1=0;
                }
            }
        }
        break;
        
        case 91:                                              //clear tracker music
            memset(tmusicstr, 0, 56);
            editdmap_dlg[89].flags=D_DISABLED;
            editdmap_dlg[89].d1=0;
            break;
            
        case 104: 											// item disable "->"
            deleteDI(editdmap_dlg[101].d1, index);
            break;
            
        case 105: 											// item disable "<-"
        {
            // 101 is the disabled list, 102 the item list
            insertDI(editdmap_dlg[102].d1, index);
        }
        break;
        }
    }
    
    if(ret==1)
    {
        saved=false;
        sprintf(DMaps[index].name,"%s",dmap_name);
        DMaps[index].minimap_1_tile = editdmap_dlg[9].d1;
        DMaps[index].minimap_1_cset = editdmap_dlg[9].fg;
        DMaps[index].largemap_1_tile = editdmap_dlg[12].d1;
        DMaps[index].largemap_1_cset = editdmap_dlg[12].fg;
        DMaps[index].minimap_2_tile = editdmap_dlg[15].d1;
        DMaps[index].minimap_2_cset = editdmap_dlg[15].fg;
        DMaps[index].largemap_2_tile = editdmap_dlg[18].d1;
        DMaps[index].largemap_2_cset = editdmap_dlg[18].fg;
        DMaps[index].map = (editdmap_dlg[20].d1>(map_count-1))?0:editdmap_dlg[20].d1;
        DMaps[index].xoff = xmapspecs[1];
        DMaps[index].type=editdmap_dlg[23].d1|((editdmap_dlg[63].flags & D_SELECTED)?dmfCONTINUE:0);
        
        if((DMaps[index].type & dmfTYPE) == dmOVERW)
            DMaps[index].xoff = 0;
            
        DMaps[index].level=vbound(atoi(levelstr),0,MAXLEVELS-1);
        
        for(int i=0; i<8; i++)
        {
            for(int j=0; j<8; j++)
            {
                set_bit((byte *)(DMaps[index].grid+i),7-j,get_bit(gridstring,8*i+j));
            }
        }
        
        DMaps[index].compass = xtoi(compassstr);
        DMaps[index].cont = vbound(xtoi(contstr), -DMaps[index].xoff, 0x7F-DMaps[index].xoff);
        DMaps[index].color = editdmap_dlg[65].d1;
        DMaps[index].active_subscreen=editdmap_dlg[75].d1;
        DMaps[index].passive_subscreen=editdmap_dlg[77].d1;
        DMaps[index].midi = editdmap_dlg[83].d1;
        sprintf(DMaps[index].tmusic, "%s", tmusicstr);
        sprintf(DMaps[index].title,"%s",dmap_title);
        sprintf(DMaps[index].intro,"%s",dmap_intro);
        DMaps[index].tmusictrack = editdmap_dlg[89].d1;
        
        int f=0;
        f |= editdmap_dlg[110].flags & D_SELECTED ? dmfCAVES:0;
        f |= editdmap_dlg[111].flags & D_SELECTED ? dmf3STAIR:0;
        f |= editdmap_dlg[112].flags & D_SELECTED ? dmfWHIRLWIND:0;
        f |= editdmap_dlg[113].flags & D_SELECTED ? dmfGUYCAVES:0;
        f |= editdmap_dlg[114].flags & D_SELECTED ? dmfNOCOMPASS:0;
        f |= editdmap_dlg[115].flags & D_SELECTED ? dmfWAVY:0;
        f |= editdmap_dlg[116].flags & D_SELECTED ? dmfWHIRLWINDRET:0;
        f |= editdmap_dlg[117].flags & D_SELECTED ? dmfALWAYSMSG:0;
        f |= editdmap_dlg[118].flags & D_SELECTED ? dmfVIEWMAP:0;
        f |= editdmap_dlg[119].flags & D_SELECTED ? dmfDMAPMAP:0;
        f |= editdmap_dlg[120].flags & D_SELECTED ? dmfMINIMAPCOLORFIX:0;
        
        f |= editdmap_dlg[121].flags & D_SELECTED ? dmfSCRIPT1:0;
        f |= editdmap_dlg[122].flags & D_SELECTED ? dmfSCRIPT2:0;
        f |= editdmap_dlg[123].flags & D_SELECTED ? dmfSCRIPT3:0;
        f |= editdmap_dlg[124].flags & D_SELECTED ? dmfSCRIPT4:0;
        f |= editdmap_dlg[125].flags & D_SELECTED ? dmfSCRIPT5:0;
        DMaps[index].flags = f;
    }
}

//int selectdmapxy[6] = {90,142,164,150,164,160};
int selectdmapxy[6] = {44,92,128,100,128,110};

ListData dmap_list(dmaplist, &font);

DIALOG selectdmap_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,   72-44,   56-30,   176+88+1,  120+74+1,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Select DMap", NULL, NULL },
    { d_timer_proc,        0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { d_dmaplist_proc,    46,   50,   64+72+88+1,   60+24+1+2,   jwin_pal[jcTEXTFG], jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0, (void *) &dmap_list, NULL, selectdmapxy },
    { jwin_button_proc,   90,   152+44,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "Edit", NULL, NULL },
    { jwin_button_proc,  170,  152+44,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Done", NULL, NULL },
    { d_keyboard_proc,     0,    0,    0,    0,    0,       0,      0,       0,          0,             KEY_DEL, (void *) close_dlg, NULL, NULL },
    { d_keyboard_proc,     0,    0,    0,    0,    0,       0,      0,       0,          0,             KEY_C, (void*)close_dlg, NULL, NULL },
    { d_keyboard_proc,     0,    0,    0,    0,    0,       0,      0,       0,          0,             KEY_V, (void*)close_dlg, NULL, NULL },
    { NULL,                0,    0,    0,    0,    0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onDmaps()
{
    if(zq_list_edit(ZQL_DMAPS))
        return D_O_K;
        
    int ret;
    char buf[40];
    dmap_list_size=MAXDMAPS;
    number_list_zero=true;
    selectdmap_dlg[0].dp2=lfont;
    
    if(is_large)
        large_dialog(selectdmap_dlg);
        
    ret=zc_popup_dialog(selectdmap_dlg,2);
    dmap* pSelectedDmap = 0;
    
    while(ret!=4&&ret!=0)
    {
        int d=selectdmap_dlg[2].d1;
        
        if(ret==6) //copy
		{
			pSelectedDmap = &DMaps[d];
		}
		else if(ret==7 && pSelectedDmap != 0 ) //paste
		{
			if( pSelectedDmap != &DMaps[d] )
			{
				// a newer quest's DMap is its whole record, past what 2.53's dmap holds
				if(!zq255_quest_is_newer() || !zq255_copy_dmap(d, (int)(pSelectedDmap - DMaps)))
					::memcpy(&DMaps[d], pSelectedDmap, sizeof(dmap));
				saved=false;
			}
		}
        else if(ret==5)
        {
            sprintf(buf,"Delete DMap %d?",d);
            
            if(jwin_alert("Confirm Delete",buf,NULL,NULL,"&Yes","&No",'y','n',lfont)==1)
            {
                std::string why;
                
                if(!zq255_quest_is_newer() || !zq255_clear_dmap(d, why))
                    reset_dmap(d);
                    
                saved=false;
            }
        }
        else
        {
            editdmap(d);
        }
        
        ret=zc_popup_dialog(selectdmap_dlg,2);
    }
    
    return D_O_K;
}

/*******************************/
/**********  onMidis  **********/
/*******************************/

DIALOG editmidi_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,     24,   20,   273,  189,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "MIDI Specs", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    // 2
    { jwin_text_proc,       56,   94-16,   48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "MIDI:", NULL, NULL },
    { jwin_text_proc,       104,  94-16,   48,   8,    vc(11),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       56,   114,  48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Name:", NULL, NULL },
    { jwin_edit_proc,       104,  114-4,  160,  16,   vc(12),  vc(1),  0,       0,          35,            0,       NULL, NULL, NULL },
    { jwin_text_proc,       56,   124-4+12,  56,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Volume:", NULL, NULL },
    { jwin_edit_proc,       120,  124-4+12-4,  32,   16,   vc(12),  vc(1),  0,       0,          3,             0,       NULL, NULL, NULL },
    // 8
    { jwin_check_proc,      176,  124+12-4,  80+1,   8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Loop", NULL, NULL },
    // 9
    { jwin_button_proc,     50,   72-24,   57,   21,   vc(14),  vc(1),  'l',     D_EXIT,     0,             0, (void *) "&Load", NULL, NULL },
    { jwin_button_proc,     116,  72-24,   33,   21,   vc(14),  vc(1),  0,       D_EXIT,     0,             0, (void *) "\x8D", NULL, NULL },
    { jwin_button_proc,     156,  72-24,   33,   21,   vc(14),  vc(1),  0,       D_EXIT,     0,             0, (void *) "\x8B", NULL, NULL },
    { jwin_button_proc,     196,  72-24,   33,   21,   vc(14),  vc(1),  0,       D_EXIT,     0,             0, (void *) "\x8B\x8B", NULL, NULL },
    { jwin_button_proc,     236,  72-24,   33,   21,   vc(14),  vc(1),  0,       D_EXIT,     0,             0, (void *) "\x8B\x8B\x8B", NULL, NULL },
    // 14
    { jwin_text_proc,       56,   134+4+12,  48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Start:", NULL, NULL },
    { jwin_edit_proc,       112,  134+12,  32,   16,   vc(12),  vc(1),  0,       0,          5,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       176,  134+12+4,  56,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Loop Start:", NULL, NULL },
    { jwin_edit_proc,       240,  134+12,  40,   16,   vc(12),  vc(1),  0,       0,          5,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       176,  144+12+12,  48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Loop End:", NULL, NULL },
    { jwin_edit_proc,       240,  144+12+12-4,  40,   16,   vc(12),  vc(1),  0,       0,          5,             0,       NULL, NULL, NULL },
    // 20
    { jwin_text_proc,       176,  94-16,   48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Position:", NULL, NULL },
    { jwin_text_proc,       217,  94-16,   32,   8,    vc(11),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       176,  104-8,  48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Length:", NULL, NULL },
    { jwin_text_proc,       216,  104-8,  32,   8,    vc(11),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       56,   104-8,  48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Time:", NULL, NULL },
    { jwin_text_proc,       104,  104-8,  32,   8,    vc(11),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    // 26
    { jwin_check_proc,      56,   144+12+12,  80+1,   8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Disable Saving", NULL, NULL },
    { jwin_button_proc,     90,   160+12+12,  61,   21,   vc(14),  vc(1),  'k',     D_EXIT,     0,             0, (void *) "O&K", NULL, NULL },
    { jwin_button_proc,     170,  160+12+12,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F1,   0, (void *) onHelp, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};


void edit_tune(int i)
{
    if(zq_tune_window_shown())
    {
        zq_tune_edit(i+1);
        return;
    }

    // TO DO : adapt for non-midi formats
    int ret,loop,volume;
    byte flags;
    long start,loop_start,loop_end;
    
    char title[36];
    char volume_str[8];
    char start_str[16];
    char loop_start_str[16];
    char loop_end_str[16];
    char len_str[16];
    char pos_str[16];
//  char format_str[8];
//  int format;

    void *data = customtunes[i].data;
    
    if(customtunes[i].format == MFORMAT_MIDI) get_midi_info((MIDI*) data,&Midi_Info);
    
    volume = customtunes[i].volume;
    loop = customtunes[i].loop;
    flags = customtunes[i].flags;
    start = customtunes[i].start;
    loop_start = customtunes[i].loop_start;
    loop_end = customtunes[i].loop_end;
    
    strcpy(title,customtunes[i].title);
    
    editmidi_dlg[0].dp2=lfont;
    
    if(is_large)
    {
        large_dialog(editmidi_dlg);
        editmidi_dlg[13].dp2 = font;
        editmidi_dlg[12].dp2 = font;
        editmidi_dlg[11].dp2 = font;
        editmidi_dlg[10].dp2 = font;
    }
    
    do
    {
        sprintf(volume_str,"%d",volume);
        sprintf(start_str,"%ld",start);
        sprintf(loop_start_str,"%ld",loop_start);
        sprintf(loop_end_str,"%ld",loop_end);
        sprintf(len_str,"%d",Midi_Info.len_beats);
        sprintf(pos_str,"%ld",midi_pos);
        
        editmidi_dlg[3].dp = data?(void *) "Loaded":(void *) "Empty";
        editmidi_dlg[5].dp = title;
        editmidi_dlg[7].dp = volume_str;
        editmidi_dlg[8].flags = loop?D_SELECTED:0;
        editmidi_dlg[10].flags =
            editmidi_dlg[11].flags =
                editmidi_dlg[12].flags =
                    editmidi_dlg[13].flags = (data==NULL)?D_DISABLED:D_EXIT;
        editmidi_dlg[15].dp = start_str;
        editmidi_dlg[17].dp = loop_start_str;
        editmidi_dlg[19].dp = loop_end_str;
        editmidi_dlg[21].dp = pos_str;
        editmidi_dlg[23].dp = len_str;
        editmidi_dlg[25].dp = timestr(Midi_Info.len_sec);
        editmidi_dlg[26].flags = (flags&tfDISABLESAVE)?D_SELECTED:0;
        
        DIALOG_PLAYER *p = init_dialog(editmidi_dlg,-1);
        
        while(update_dialog(p))
        {
            custom_vsync();
            scare_mouse();
            //      text_mode(vc(1));
            textprintf_ex(screen,is_large? lfont_l : font,editmidi_dlg[0].x+int(193*(is_large?1.5:1)),editmidi_dlg[0].y+int(58*(is_large?1.5:1)),jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%-5ld",midi_pos);
            unscare_mouse();
            //if(zqwin_scale > 1)
            {
                //stretch_blit(screen, hw_screen, 0, 0, screen->w, screen->h, 0, 0, hw_screen->w, hw_screen->h);
            }
            // else
            {
                //blit(screen, hw_screen, 0, 0, 0, 0, screen->w, screen->h);
            }
        }
        
        ret = shutdown_dialog(p);
        
        loop = editmidi_dlg[8].flags?1:0;
        volume = vbound(atoi(volume_str),0,255); // Allegro can't play louder than 255.
        
        start = vbound(atol(start_str),0,zc_max(Midi_Info.len_beats-4,0));
        loop_start = vbound(atol(loop_start_str),-1,zc_max(Midi_Info.len_beats-4,-1));
        loop_end = vbound(atol(loop_end_str),-1,Midi_Info.len_beats);
        
        if(loop_end>0)
        {
            loop_end = vbound(loop_end,zc_max(loop_start+4,start+4),Midi_Info.len_beats);
        }
        
        flags = 0;
        flags |= editmidi_dlg[26].flags&D_SELECTED?tfDISABLESAVE:0;
        
        switch(ret)
        {
        case 9:
            if(getname("Load tune","mid;nsf",NULL,temppath,true))
            {
                stop_midi();
                
                if(data!=NULL && data!=customtunes[i].data)
                {
                    destroy_midi((MIDI*)data);
                }

                packfile_password("");

                if((data=load_midi(temppath))==NULL)
                {
                    jwin_alert("Error","Error loading tune:",temppath,NULL,"Dang",NULL,13,27,lfont);
                }
                else
                {
                    char *t = get_filename(temppath);
                    int j;
                    
                    for(j=0; j<35 && t[j]!=0 && t[j]!='.'; j++)
                    {
                        title[j]=t[j];
                    }
                    
                    title[j]=0;
                }
                
                get_midi_info((MIDI*)data,&Midi_Info);
            }
            
            break;
            
        case 10:
            stop_midi();
            break;
            
        case 12:
            if(midi_pos>0)
            {
                int pos=midi_pos;
                stop_midi();
                midi_loop_end = -1;
                midi_loop_start = -1;
                play_midi((MIDI*)data,loop);
                set_volume(-1,volume);
                midi_loop_end = loop_end;
                midi_loop_start = loop_start;
                
                if(midi_loop_end<=0)
                {
                    pos = zc_min(pos+16,Midi_Info.len_beats);
                }
                else
                {
                    pos = zc_min(pos+16,midi_loop_end);
                }
                
                if(pos>0)
                {
                    midi_seek(pos);
                }
                
                break;
            }
            
            // else play it...
            
        case 13:
            if(midi_pos>0)
            {
                int pos=midi_pos;
                stop_midi();
                midi_loop_end = -1;
                midi_loop_start = -1;
                play_midi((MIDI*)data,loop);
                set_volume(-1,volume);
                midi_loop_end = loop_end;
                midi_loop_start = loop_start;
                
                if(midi_loop_end<0)
                {
                    pos = zc_min(pos+64,Midi_Info.len_beats);
                }
                
                else
                {
                    pos = zc_min(pos+64,midi_loop_end);
                }
                
                if(pos>0)
                {
                    midi_seek(pos);
                }
                
                break;
            }
            
            // else play it...
            
        case 11:
        {
            int pos=midi_pos;
            stop_midi();
            midi_loop_end = -1;
            midi_loop_start = -1;
            play_midi((MIDI*)data,loop);
            set_volume(-1,volume);
            midi_seek(pos<0?start:pos);
            midi_loop_end = loop_end;
            midi_loop_start = loop_start;
        }
        break;
        }
    }
    while(ret<26&&ret!=0);
    
    stop_midi();
    
    if(ret==27)
    {
        strcpy(customtunes[i].title,title);
        customtunes[i].volume = volume;
        customtunes[i].loop = loop;
        customtunes[i].start = start;
        customtunes[i].loop_start = loop_start;
        customtunes[i].loop_end = loop_end;
        customtunes[i].format = MFORMAT_MIDI;
        customtunes[i].flags = flags;
        
        if(data!=customtunes[i].data)
        {
            if(customtunes[i].data)
                destroy_midi((MIDI*)customtunes[i].data);
                
            customtunes[i].data = data;
        }
        
        saved=false;
    }
    
    if((ret==28||ret==0) && data!=customtunes[i].data)
    {
        if(data)
        {
            destroy_midi((MIDI*)data);
        }
    }
}

int d_midilist_proc(int msg,DIALOG *d,int c)
{
    if(msg==MSG_DRAW)
    {
        int i = d->d1;
        int x = d->x+d->w+8;
        int y = d->y+4;
        
        textout_right_ex(screen,font,"Volume:",x+51,y+8+5,jwin_pal[jcBOXFG],jwin_pal[jcBOX]);
        textout_right_ex(screen,font,"Loop:",x+51,y+16+5,jwin_pal[jcBOXFG],jwin_pal[jcBOX]);
        textout_right_ex(screen,font,"Start:",x+51,y+24+5,jwin_pal[jcBOXFG],jwin_pal[jcBOX]);
        textout_right_ex(screen,font,"Loop Start:",x+51,y+32+5,jwin_pal[jcBOXFG],jwin_pal[jcBOX]);
        textout_right_ex(screen,font,"Loop End:",x+51,y+40+5,jwin_pal[jcBOXFG],jwin_pal[jcBOX]);
        
        textprintf_ex(screen,font,x+56,y+8+5,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%-3d",customtunes[i].volume);
        textprintf_ex(screen,font,x+56,y+16+5,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%s",customtunes[i].loop?"On ":"Off");
        textprintf_ex(screen,font,x+56,y+24+5,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%-5ld",customtunes[i].start);
        textprintf_ex(screen,font,x+56,y+32+5,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%-5ld",customtunes[i].loop_start);
        textprintf_ex(screen,font,x+56,y+40+5,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%-5ld",customtunes[i].loop_end);
    }
    
    return jwin_list_proc(msg,d,c);
}

//static ListData custommidi_list(custommidilist, is_large ? &sfont3 : &font);
static ListData custommidi_list(custommidilist, is_large ? &lfont_l : &font);

DIALOG selectmidi_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,     24,   20,   273,  189,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Select music", NULL, NULL },
    { d_dummy_proc,      160,  56,     0,  8,    vc(15),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { d_midilist_proc,   31,   44,   164, (1+16)*8,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0, (void *) &custommidi_list, NULL, NULL },
    { jwin_button_proc,     90,   160+12+12,  61,   21,   vc(14),  vc(1),  13,     D_EXIT,     0,             0, (void *) "Edit", NULL, NULL },
    { jwin_button_proc,     170,  160+12+12,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Done", NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,       0,      0,       0,          0,             KEY_DEL, (void *) close_dlg, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onMidis()
{
    stopMusic();
    
    if(zq_list_edit(ZQL_MIDIS))
        return D_O_K;
        
    int ret;
    char buf[MIDI_TRACK_BUFFER_SIZE];
    number_list_size=MAXCUSTOMTUNES;
    number_list_zero=false;
    strcpy(temppath,midipath);
    selectmidi_dlg[0].dp2=lfont;
    
    
    if(is_large)
        large_dialog(selectmidi_dlg);
        
    selectmidi_dlg[2].dp2 = 0;
    
    go();
    ret=zc_do_dialog(selectmidi_dlg,2);
    
    while(ret!=4&&ret!=0)
    {
        int d=selectmidi_dlg[2].d1;
        
        if(ret==5)
        {
            sprintf(buf,"Delete music %d?",d+1);
            
            if(jwin_alert("Confirm Delete",buf,NULL,NULL,"&Yes","&No",'y','n',lfont)==1)
            {
                customtunes[d].reset(); // reset_midi(customMIDIs+d);
                saved=false;
            }
        }
        else
        {
            edit_tune(d);
        }
        
        ret=zc_do_dialog(selectmidi_dlg,2);
    }
    
    comeback();
    return D_O_K;
}

/*******************************/
/******  onEnhancedMusic  ******/
/*******************************/

DIALOG editmusic_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,     24,   20,   273,  189,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Music Specs", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    // 2
    { jwin_text_proc,       56,   94-16,   48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Music:", NULL, NULL },
    { jwin_text_proc,       104,  94-16,   48,   8,    vc(11),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       56,   114,  48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Name:", NULL, NULL },
    { jwin_edit_proc,       104,  114-4,  160,  16,   vc(12),  vc(1),  0,       0,          19,            0,       NULL, NULL, NULL },
    { jwin_text_proc,       56,   124-4+12,  56,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Volume:", NULL, NULL },
    { jwin_edit_proc,       120,  124-4+12-4,  32,   16,   vc(12),  vc(1),  0,       0,          3,             0,       NULL, NULL, NULL },
    // 8
    { jwin_check_proc,      176,  124+12-4,  80+1,   8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Loop", NULL, NULL },
    // 9
    { jwin_button_proc,     50,   72-24,   57,   21,   vc(14),  vc(1),  'l',     D_EXIT,     0,             0, (void *) "&Load", NULL, NULL },
    { jwin_button_proc,     116,  72-24,   33,   21,   vc(14),  vc(1),  0,       D_EXIT,     0,             0, (void *) "\x8D", NULL, NULL },
    { jwin_button_proc,     156,  72-24,   33,   21,   vc(14),  vc(1),  0,       D_EXIT,     0,             0, (void *) "\x8B", NULL, NULL },
    { jwin_button_proc,     196,  72-24,   33,   21,   vc(14),  vc(1),  0,       D_EXIT,     0,             0, (void *) "\x8B\x8B", NULL, NULL },
    { jwin_button_proc,     236,  72-24,   33,   21,   vc(14),  vc(1),  0,       D_EXIT,     0,             0, (void *) "\x8B\x8B\x8B", NULL, NULL },
    // 14
    { jwin_text_proc,       56,   134+4+12,  48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Start:", NULL, NULL },
    { jwin_edit_proc,       112,  134+12,  32,   16,   vc(12),  vc(1),  0,       0,          5,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       176,  134+12+4,  56,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Loop Start:", NULL, NULL },
    { jwin_edit_proc,       240,  134+12,  40,   16,   vc(12),  vc(1),  0,       0,          5,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       176,  144+12+12,  48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Loop End:", NULL, NULL },
    { jwin_edit_proc,       240,  144+12+12-4,  40,   16,   vc(12),  vc(1),  0,       0,          5,             0,       NULL, NULL, NULL },
    // 20
    { jwin_text_proc,       176,  94-16,   48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Position:", NULL, NULL },
    { jwin_text_proc,       217,  94-16,   32,   8,    vc(11),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       176,  104-8,  48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Length:", NULL, NULL },
    { jwin_text_proc,       216,  104-8,  32,   8,    vc(11),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       56,   104-8,  48,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Time:", NULL, NULL },
    { jwin_text_proc,       104,  104-8,  32,   8,    vc(11),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    // 26
    { jwin_button_proc,     90,   160+12+12,  61,   21,   vc(14),  vc(1),  'k',     D_EXIT,     0,             0, (void *) "O&K", NULL, NULL },
    { jwin_button_proc,     170,  160+12+12,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F1,   0, (void *) onHelp, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int d_musiclist_proc(int msg,DIALOG *d,int c)
{
    return jwin_list_proc(msg,d,c);
}

static ListData enhancedmusic_list(enhancedmusiclist, &font);

DIALOG selectmusic_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,     24,   20,   273,  189,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Select Enhanced Music", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { d_musiclist_proc,   31,   44,   164, (1+16)*8,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0, (void *) &enhancedmusic_list, NULL, NULL },
    { jwin_button_proc,     90,   160+12+12,  61,   21,   vc(14),  vc(1),  13,     D_EXIT,     0,             0, (void *) "Edit", NULL, NULL },
    { jwin_button_proc,     170,  160+12+12,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Done", NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,       0,      0,       0,          0,             KEY_DEL, (void *) close_dlg, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onEnhancedMusic()
{
    // to be taken out - the custom music can all be found in one place
    /*stopMusic();
    int ret;
    char buf[40];
    number_list_size=MAXCUSTOMMIDIS;
    number_list_zero=false;
    strcpy(temppath,midipath);
    selectmusic_dlg[0].dp2=lfont;
    go();
    ret=zc_do_dialog(selectmusic_dlg,2);
    while(ret!=4&&ret!=0)
    {
      int d=selectmusic_dlg[2].d1;
      if(ret==5)
      {
        sprintf(buf,"Delete MIDI %d?",d+1);
        if(jwin_alert("Confirm Delete",buf,NULL,NULL,"&Yes","&No",'y','n',lfont)==1)
        {
          reset_midi(customMIDIs+d);
          saved=false;
        }
      }
      else
      {
        edit_midi(d);
      }
      ret=zc_do_dialog(selectmusic_dlg,2);
    }
    comeback();
    */
    return D_O_K;
}
