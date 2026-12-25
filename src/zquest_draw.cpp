//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  zquest_draw.cpp
//
//  Drawing the main window: the screen, the panels and lists, and the map pictures.
//  (part of zquest.cpp until X.18)
//
//--------------------------------------------------------

#include "zquest_local.h"

int launchPicViewer(BITMAP **pictoview, PALETTE pal,
                    int *px2, int *py2, double *scale, bool isviewingmap);

//INLINE int pal_sum(RGB p) { return p.r + p.g + p.b; }

void get_bw(RGB *pal,int &black,int &white)
{
    black=white=1;
    
    for(int i=1; i<256; i++)
    {
        if(pal_sum(pal[i])<pal_sum(pal[black]))
            black=i;
            
        if(pal_sum(pal[i])>pal_sum(pal[white]))
            white=i;
    }
}

void draw_bw_mouse(int white, int old_mouse, int new_mouse)
{
    blit(mouse_bmp[old_mouse][0],mouse_bmp[new_mouse][0],0,0,0,0,16,16);
    
    for(int y=0; y<16; y++)
    {
        for(int x=0; x<16; x++)
        {
            if(getpixel(mouse_bmp[new_mouse][0],x,y)!=0)
            {
                putpixel(mouse_bmp[new_mouse][0],x,y,white);
            }
        }
    }
}

int load_the_pic(BITMAP **dst, PALETTE dstpal)
{
    PALETTE temppal;
    
    for(int i=0; i<256; i++)
    {
        temppal[i]=dstpal[i];
        dstpal[i]=RAMpal[i];
    }
    
    // set up the new palette
    for(int i=0; i<64; i++)
    {
        dstpal[i].r = i;
        dstpal[i].g = i;
        dstpal[i].b = i;
    }
    
    set_palette(dstpal);
    
    BITMAP *graypic = create_bitmap_ex(8,SCREEN_W,SCREEN_H);
    int _w = screen->w-1;
    int _h = screen->h-1;
    
    // gray scale the current frame
    for(int y=0; y<_h; y++)
    {
        for(int x=0; x<_w; x++)
        {
            int c = screen->line[y][x];
            int gray = zc_min((temppal[c].r*42 + temppal[c].g*75 + temppal[c].b*14) >> 7, 63);
            graypic->line[y][x] = gray;
        }
    }
    
    blit(graypic,screen,0,0,0,0,SCREEN_W,SCREEN_H);
    destroy_bitmap(graypic);
    char extbuf[2][80];
    memset(extbuf[0],0,80);
    memset(extbuf[1],0,80);
    sprintf(extbuf[0], "View Image (%s", snapshotformat_str[0][1]);
    strcpy(extbuf[1], snapshotformat_str[0][1]);
    
    for(int i=1; i<ssfmtMAX; ++i)
    {
        sprintf(extbuf[0], "%s, %s", extbuf[0], snapshotformat_str[i][1]);
        sprintf(extbuf[1], "%s;%s", extbuf[1], snapshotformat_str[i][1]);
    }
    
    sprintf(extbuf[0], "%s)", extbuf[0]);
    
    int gotit = getname(extbuf[0],extbuf[1],NULL,imagepath,true);
    
    if(!gotit)
    {
        set_palette(temppal);
        get_palette(dstpal);
        return 1;
    }
    
    strcpy(imagepath,temppath);
    
    if(*dst)
    {
        destroy_bitmap(*dst);
    }
    
    for(int i=0; i<256; i++)
    {
        dstpal[i].r = 0;
        dstpal[i].g = 0;
        dstpal[i].b = 0;
    }
    
    *dst = load_bitmap(imagepath,picpal);
    
    if(!*dst)
    {
        jwin_alert("Error","Error loading image:",imagepath,NULL,"OK",NULL,13,27,lfont);
        return 2;
    }
    
    //  get_bw(picpal,pblack,pwhite);
    //  draw_bw_mouse(pwhite);
    //  gui_bg_color = pblack;
    //  gui_fg_color = pwhite;
    
    if(vp_center)
    {
        picx=picy=0;
    }
    else
    {
        picx=(*dst)->w-zq_screen_w;
        picy=(*dst)->h-zq_screen_h;
    }
    
    return 0;
}

int mapMaker(BITMAP * _map, PALETTE _mappal)
{
    char buf[200];
    int num=0;
    
    do
    {
#ifdef ALLEGRO_MACOSX
        snprintf(buf, 200, "../../../zquest_map%05d.%s", ++num, snapshotformat_str[SnapshotFormat][1]);
#else
        snprintf(buf, 200, "zquest_map%05d.%s", ++num, snapshotformat_str[SnapshotFormat][1]);
#endif
        buf[199]='\0';
    }
    while(num<99999 && exists(buf));
    
    save_bitmap(buf,_map,_mappal);
    
    return D_O_K;
}

int onViewPic()
{
    return launchPicViewer(&pic,picpal,&picx,&picy,&picscale,false);
}

int launchPicViewer(BITMAP **pictoview, PALETTE pal, int *px2, int *py2, double *scale2, bool isviewingmap)
{
    ZQ_PAGE_SCOPE();
    restore_mouse();
    BITMAP *buf;
    bool done=false, redraw=true;
    
    go();
    scare_mouse();
    clear_bitmap(screen);
    
    // Always call load_the_map() when viewing the map.
    if((!*pictoview || isviewingmap) && (isviewingmap ? load_the_map() : load_the_pic(pictoview,pal)))
    {
        set_palette(RAMpal);
        unscare_mouse();
        comeback();
        return D_O_K;
    }
    
    get_bw(pal,pblack,pwhite);
    
    int oldfgcolor = gui_fg_color;
    int oldbgcolor = gui_bg_color;
    
    buf = create_bitmap_ex(8,zq_screen_w,zq_screen_h);
    
    if(!buf)
    {
        jwin_alert("Error","Error creating temp bitmap",NULL,NULL,"OK",NULL,13,27,lfont);
        return D_O_K;
    }
    
    //  go();
    //  scare_mouse();
    //  clear_bitmap(screen);
    set_palette(pal);
    
    do
    {
        if(redraw)
        {
            clear_to_color(buf,pblack);
            stretch_blit(*pictoview,buf,0,0,(*pictoview)->w,(*pictoview)->h,
                         int(zq_screen_w+(*px2-(*pictoview)->w)* *scale2)/2,int(zq_screen_h+(*py2-(*pictoview)->h)* *scale2)/2,
                         int((*pictoview)->w* *scale2),int((*pictoview)->h* *scale2));
                         
            if(vp_showpal)
                for(int i=0; i<256; i++)
                    rectfill(buf,((i&15)<<2)+zq_screen_w-64,((i>>4)<<2)+zq_screen_h-64,((i&15)<<2)+zq_screen_w-64+3,((i>>4)<<2)+zq_screen_h-64+3,i);
                    
            if(vp_showsize)
            {
                //        text_mode(pblack);
                textprintf_ex(buf,font,0,zq_screen_h-8,pwhite,pblack,"%dx%d %.2f%%",(*pictoview)->w,(*pictoview)->h,*scale2*100.0);
            }
            
            blit(buf,screen,0,0,0,0,zq_screen_w,zq_screen_h);
            //if(zqwin_scale > 1)
            {
                //stretch_blit(screen, hw_screen, 0, 0, screen->w, screen->h, 0, 0, hw_screen->w, hw_screen->h);
            }
            //else
            {
                //blit(screen, hw_screen, 0, 0, 0, 0, screen->w, screen->h);
            }
            redraw=false;
        }
        
        custom_vsync();
        
        int step = 4;
        
        if(*scale2 < 1.0)
            step = int(4.0/ *scale2);
            
        if(key[KEY_LSHIFT] || key[KEY_RSHIFT])
            step <<= 2;
            
        if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
            step = 1;
            
        if(key[KEY_UP])
        {
            *py2+=step;
            redraw=true;
        }
        
        if(key[KEY_DOWN])
        {
            *py2-=step;
            redraw=true;
        }
        
        if(key[KEY_LEFT])
        {
            *px2+=step;
            redraw=true;
        }
        
        if(key[KEY_RIGHT])
        {
            *px2-=step;
            redraw=true;
        }
        
        if(keypressed() && !redraw)
            switch(readkey()>>8)
            {
            case KEY_PGUP:
                *scale2*=0.95;
                
                if(*scale2<0.1) *scale2=0.1;
                
                redraw=true;
                break;
                
            case KEY_PGDN:
                *scale2/=0.95;
                
                if(*scale2>5.0) *scale2=5.0;
                
                redraw=true;
                break;
                
            case KEY_HOME:
                *scale2/=2.0;
                
                if(*scale2<0.1) *scale2=0.1;
                
                redraw=true;
                break;
                
            case KEY_END:
                *scale2*=2.0;
                
                if(*scale2>5.0) *scale2=5.0;
                
                redraw=true;
                break;
                
            case KEY_TILDE:
                *scale2=0.5;
                redraw=true;
                break;
                
            case KEY_Z:
                *px2=(*pictoview)->w-zq_screen_w;
                *py2=(*pictoview)->h-zq_screen_h;
                vp_center=false;
                redraw=true;
                break;
                
            case KEY_1:
                *scale2=1.0;
                redraw=true;
                break;
                
            case KEY_2:
                *scale2=2.0;
                redraw=true;
                break;
                
            case KEY_3:
                *scale2=3.0;
                redraw=true;
                break;
                
            case KEY_4:
                *scale2=4.0;
                redraw=true;
                break;
                
            case KEY_5:
                *scale2=5.0;
                redraw=true;
                break;
                
            case KEY_C:
                *px2=*py2=0;
                redraw=vp_center=true;
                break;
                
            case KEY_S:
                vp_showsize = !vp_showsize;
                redraw=true;
                break;
                
            case KEY_D:
                vp_showpal = !vp_showpal;
                redraw=true;
                break;
                
            case KEY_P:
                if(isviewingmap) break;
                
            case KEY_ESC:
                done=true;
                break;
                
            case KEY_SPACE:
                if(isviewingmap ? load_the_map() : load_the_pic(pictoview,pal)==2)
                {
                    done=true;
                }
                else
                {
                    redraw=true;
                    gui_bg_color = pblack;
                    gui_fg_color = pwhite;
                    *scale2=1.0;
                    set_palette(pal);
                }
                
                get_bw(pal,pblack,pwhite);
                break;
            }
    }
    while(!done);
    
    destroy_bitmap(buf);
    set_palette(RAMpal);
    unscare_mouse();
    gui_fg_color = oldfgcolor;
    gui_bg_color = oldbgcolor;
    
    comeback();
    position_mouse_z(0);
    return D_O_K;
}

DIALOG loadmap_dlg[] =
{
    // (dialog proc)         (x)    (y)     (w)     (h)     (fg)        (bg)    (key)     (flags)  (d1)  (d2)   (dp)                                 (dp2)   (dp3)
    {  jwin_win_proc,          0,     0,    225,    113,    vc(14),     vc(1),      0,    D_EXIT,     0,    0, (void *) "View Map",                 NULL,   NULL  },
    {  d_timer_proc,           0,     0,      0,      0,    0,          0,          0,    0,          0,    0,  NULL,                                NULL,   NULL  },
    {  jwin_text_proc,        32,    26,     96,      8,    vc(11),     vc(1),      0,    0,          0,    0, (void *) "Resolution",               NULL,   NULL  },
    // 3
    {  jwin_radio_proc,       16,    36,     97,      9,    vc(14),     vc(1),      0,    0,          0,    0, (void *) "1/4 - 1024x352",		   NULL,   NULL  },
    {  jwin_radio_proc,       16,    46,     97,      9,    vc(14),     vc(1),      0,    0,          0,    0, (void *) "1/2 - 2048x704",		   NULL,   NULL  },
    {  jwin_radio_proc,       16,    56,     97,      9,    vc(14),     vc(1),      0,    0,          0,    0, (void *) "Full - 4096x1408",		   NULL,   NULL  },
    {  jwin_text_proc,       144,    26,     97,      9,    vc(11),     vc(1),      0,    0,          0,    0, (void *) "Options",                  NULL,   NULL  },
    // 7
    {  jwin_check_proc,      144,    36,     97,      9,    vc(14),     vc(1),      0,    0,          1,    0, (void *) "Walk",                     NULL,   NULL  },
    {  jwin_check_proc,      144,    46,     97,      9,    vc(14),     vc(1),      0,    0,          1,    0, (void *) "Flags",                    NULL,   NULL  },
    {  jwin_check_proc,      144,    56,     97,      9,    vc(14),     vc(1),      0,    0,          1,    0, (void *) "Dark",                     NULL,   NULL  },
    {  jwin_check_proc,      144,    66,     97,      9,    vc(14),     vc(1),      0,    0,          1,    0, (void *) "Items",                    NULL,   NULL  },
    // 11
    {  jwin_button_proc,      42,    80,     61,     21,    vc(14),     vc(1),     13,    D_EXIT,     0,    0, (void *) "OK",                       NULL,   NULL  },
    {  jwin_button_proc,     122,    80,     61,     21,    vc(14),     vc(1),     27,    D_EXIT,     0,    0, (void *) "Cancel",                   NULL,   NULL  },
    {  jwin_check_proc,       16,    68,     97,      9,    vc(14),     vc(1),      0,    0,          1,    0, (void *) "Save to File (Mapmaker)",  NULL,   NULL  },
    {  NULL,                   0,     0,      0,      0,    0,          0,          0,    0,          0,    0,  NULL,                                NULL,   NULL  }
};

int load_the_map()
{
    static int res = 1;
    static int flags = cDEBUG;
    
    loadmap_dlg[0].dp2    = lfont;
    loadmap_dlg[3].flags  = (res==2) ? D_SELECTED : 0;
    loadmap_dlg[4].flags  = (res==1) ? D_SELECTED : 0;
    loadmap_dlg[5].flags  = (res==0) ? D_SELECTED : 0;
    loadmap_dlg[7].flags  = (flags&cWALK)   ? D_SELECTED : 0;
    loadmap_dlg[8].flags  = (flags&cFLAGS)  ? D_SELECTED : 0;
    loadmap_dlg[9].flags  = (flags&cNODARK) ? 0 : D_SELECTED;
    loadmap_dlg[10].flags = (flags&cNOITEM) ? 0 : D_SELECTED;
    loadmap_dlg[13].flags = 0;
    
    if(is_large)
        large_dialog(loadmap_dlg);
        
    if(zc_popup_dialog(loadmap_dlg,11) != 11)
    {
        return 1;
    }
    
    flags = cDEBUG;
    
    if(loadmap_dlg[3].flags&D_SELECTED)  res=2;
    
    if(loadmap_dlg[4].flags&D_SELECTED)  res=1;
    
    if(loadmap_dlg[5].flags&D_SELECTED)  res=0;
    
    if(loadmap_dlg[7].flags&D_SELECTED)  flags|=cWALK;
    
    if(loadmap_dlg[8].flags&D_SELECTED)  flags|=cFLAGS;
    
    if(!(loadmap_dlg[9].flags&D_SELECTED))  flags|=cNODARK;
    
    if(!(loadmap_dlg[10].flags&D_SELECTED)) flags|=cNOITEM;
    
    if(bmap)
    {
        destroy_bitmap(bmap);
    }
    
    
    bmap = create_bitmap_ex(8,(256*16)>>res,(176*8)>>res);
    
    if(!bmap)
    {
        jwin_alert("Error","Error creating bitmap.",NULL,NULL,"OK",NULL,13,27,lfont);
        return 2;
    }
    
    for(int y=0; y<8; y++)
    {
        for(int x=0; x<16; x++)
        {
            Map.draw(screen2, 0, 0, flags, -1, y*16+x);
            stretch_blit(screen2, bmap, 0, 0, 256, 176, x<<(8-res), (y*176)>>res, 256>>res,176>>res);
        }
    }
    
    memcpy(mappal,RAMpal,sizeof(RAMpal));
    vp_showpal = false;
    get_bw(picpal,pblack,pwhite);
    mapx = mapy = 0;
    mapscale = 1;
    imagepath[0] = 0;
    
    if(loadmap_dlg[13].flags & D_SELECTED) mapMaker(bmap, mappal);
    
    return 0;
}

int onViewMap()
{
    int temp_aligns=ShowMisalignments;
    ShowMisalignments=0;
    /*if(load_the_map()==0)
    {*/
    launchPicViewer(&bmap,mappal,&mapx, &mapy, &mapscale,true);
    //}
    ShowMisalignments=temp_aligns;
    return D_O_K;
}

const char *dirstr[4] = {"North","South","West","East"};
char _pathstr[40]="North,North,North,North";

char *pathstr(byte path[])
{
    sprintf(_pathstr,"%s,%s,%s,%s",dirstr[path[0]],dirstr[path[1]],
            dirstr[path[2]],dirstr[path[3]]);
    return _pathstr;
}

char _ticksstr[32]="99.99 seconds";

char *ticksstr(int tics)
{
    int mins=tics/(60*60);
    tics=tics-(mins*60*60);
    int secs=tics/60;
    tics=tics-(secs*60);
    tics=tics*100/60;
    
    if(mins>0)
    {
        sprintf(_ticksstr,"%d:%02d.%02d",mins, secs, tics);
    }
    else
    {
        sprintf(_ticksstr,"%d.%02d seconds",secs, tics);
    }
    
    return _ticksstr;
}
void textprintf_disabled(BITMAP *bmp, AL_CONST FONT *f, int x, int y, int color_hl, int color_sh, AL_CONST char *format, ...)
{
    char buf[512];
    va_list ap;
    ASSERT(bmp);
    ASSERT(f);
    ASSERT(format);
    
    va_start(ap, format);
    uvszprintf(buf, sizeof(buf), format, ap);
    va_end(ap);
    
    
    textout_ex(bmp, f, buf, x+1, y+1, color_hl, -1);
    
    textout_ex(bmp, f, buf, x, y, color_sh, -1);
}

void textprintf_centre_disabled(BITMAP *bmp, AL_CONST FONT *f, int x, int y, int color_hl, int color_sh, AL_CONST char *format, ...)
{
    char buf[512];
    va_list ap;
    ASSERT(bmp);
    ASSERT(f);
    ASSERT(format);
    
    va_start(ap, format);
    uvszprintf(buf, sizeof(buf), format, ap);
    va_end(ap);
    
    textout_centre_ex(bmp, f, buf, x+1, y+1, color_hl, -1);
    textout_centre_ex(bmp, f, buf, x, y, color_sh, -1);
}

#include "port/zqeditor/zq_square_panel.h"

void drawpanel(int pnl)
{
    mapscr *scr=Map.CurrScr();
    int NextCombo=combobuf[Combo].nextcombo;
    int NextCSet=combobuf[Combo].nextcset;
    
    if(prv_mode)
    {
        jwin_draw_frame(menu1,0,panel[8].y,panel[8].x+panel[0].w, panel[0].h, FR_WIN);
        rectfill(menu1,panel[8].x,panel[8].y+2,panel[8].x+panel[0].w-3,panel[8].y+panel[0].h-3,jwin_pal[jcBOX]);
    }
    else
    {
        jwin_draw_frame(menu1,0,panel[0].y,panel[0].x+panel[0].w,panel[0].h, FR_WIN);
        rectfill(menu1,panel[0].x,panel[0].y+2,panel[0].x+panel[0].w-3,panel[0].y+panel[0].h-3,jwin_pal[jcBOX]);
        
        if(!is_large)
        {
            jwin_draw_frame(menu1,combolistscrollers[0].x,combolistscrollers[0].y,combolistscrollers[0].w,combolistscrollers[0].h,FR_ETCHED);
            
            for(int i=0; i<3; i++)
            {
                _allegro_hline(menu1,combolistscrollers[0].x+5-i,combolistscrollers[0].y+4+i, combolistscrollers[0].x+5+i, vc(0));
            }
            
            jwin_draw_frame(menu1,combolistscrollers[0].x,combolistscrollers[0].y+combolistscrollers[0].h-2,combolistscrollers[0].w,combolistscrollers[0].h,FR_ETCHED);
            
            for(int i=0; i<3; i++)
            {
                _allegro_hline(menu1,combolistscrollers[0].x+5-i,combolistscrollers[0].y+combolistscrollers[0].h+4-i, combolistscrollers[0].x+5+i, vc(0));
            }
        }
        
        textprintf_disabled(menu1,spfont,panel[0].x+panel[0].w-7,panel[0].y+3,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"%d",menutype+1);
        
        switch(pnl)
        {
            // New Large Mode single panel
        case -1:
        {
            draw_squares(scr);
        }
        break;
        
        case m_block:
        {
            char name[256], shortname[256];
            strncpy(name,get_filename(filepath),255);
            
            if(name[0]==0)
            {
                sprintf(name, "[Untitled]");
            }
            
            strip_extra_spaces(name);
            shorten_string(shortname, name, pfont, 255, (panel[0].x+panel[0].w-86)-(panel[0].x+1)-4);
            set_clip_rect(menu1,panel[0].x,panel[0].y,panel[0].x+panel[0].w-5,panel[0].y+46);
            extract_name(filepath,name,FILENAME8__);
            textprintf_disabled(menu1,pfont,panel[0].x+1,panel[0].y+3,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"File:");
            textprintf_ex(menu1,pfont,panel[0].x+1,panel[0].y+13,jwin_pal[jcTEXTFG],-1,"%s",shortname);
            textprintf_disabled(menu1,pfont,panel[0].x+1,panel[0].y+24,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Combo:");
            textprintf_ex(menu1,pfont,panel[0].x+1+text_length(pfont, "Combo: "),panel[0].y+24,jwin_pal[jcTEXTFG],-1,"%d",Combo);
            textprintf_disabled(menu1,pfont,panel[0].x+1,panel[0].y+34,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Type:");
//        textprintf_ex(menu1,pfont,panel[0].x+1+text_length(pfont, "Type: "),panel[0].y+34,jwin_pal[jcTEXTFG],-1,"%s",combotype_string[combobuf[Combo].type]);
            textprintf_ex(menu1,pfont,panel[0].x+1+text_length(pfont, "Type: "),panel[0].y+34,jwin_pal[jcTEXTFG],-1,"%s",zq_combo_type_name(Combo));
            textprintf_centre_disabled(menu1,spfont,panel[0].x+panel[0].w-76,panel[0].y+3,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Combo");
            jwin_draw_frame(menu1,panel[0].x+panel[0].w-86,panel[0].y+9,20, 20, FR_DEEP);
            put_combo(menu1,panel[0].x+panel[0].w-84,panel[0].y+11,Combo,CSet,0,0);
            
            textprintf_centre_disabled(menu1,spfont,panel[0].x+panel[0].w-52,panel[0].y+3,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Walk");
            jwin_draw_frame(menu1,panel[0].x+panel[0].w-62,panel[0].y+9,20, 20, FR_DEEP);
            put_combo(menu1,panel[0].x+panel[0].w-60,panel[0].y+11,Combo,CSet,0,0);
            put_walkflags(menu1,panel[0].x+panel[0].w-60,panel[0].y+11,Combo,0);
            
            textprintf_centre_disabled(menu1,spfont,panel[0].x+panel[0].w-28,panel[0].y+3,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Cycle");
            jwin_draw_frame(menu1,panel[0].x+panel[0].w-38,panel[0].y+9,20, 20, FR_DEEP);
            
            if(NextCombo>0)
            {
                put_combo(menu1,panel[0].x+panel[0].w-36,panel[0].y+11,NextCombo,NextCSet,0,0);
            }
            else
            {
                if(zq_checkers(menu1,panel[0].x+panel[0].w-36,panel[0].y+11,16,16,16))
                {
                }
                else if(InvalidStatic)
                {
                    for(int dy=0; dy<16; dy++)
                    {
                        for(int dx=0; dx<16; dx++)
                        {
                            menu1->line[dy+panel[0].y+11][dx+panel[0].x+panel[0].w-36]=vc((((rand()%100)/50)?0:8)+(((rand()%100)/50)?0:7));
                        }
                    }
                }
                else
                {
                    rectfill(menu1, panel[0].x+panel[0].w-36,panel[0].y+11, panel[0].x+panel[0].w-36+15,panel[0].y+11+15,vc(0));
                    rect(menu1, panel[0].x+panel[0].w-36,panel[0].y+11, panel[0].x+panel[0].w-36+15,panel[0].y+11+15,vc(15));
                    line(menu1, panel[0].x+panel[0].w-36,panel[0].y+11, panel[0].x+panel[0].w-36+15,panel[0].y+11+15,vc(15));
                    line(menu1, panel[0].x+panel[0].w-36,panel[0].y+11+15, panel[0].x+panel[0].w-36+15,panel[0].y+11,vc(15));
                }
            }
            
            textprintf_disabled(menu1,spfont,panel[0].x+panel[0].w-28,panel[0].y+32,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"CSet");
            textprintf_ex(menu1,spfont,panel[0].x+panel[0].w-10,panel[0].y+32,jwin_pal[jcBOXFG],-1,"%d", CSet);
            
            textprintf_disabled(menu1,spfont,panel[0].x+panel[0].w-32,panel[0].y+39,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Layer");
            textprintf_ex(menu1,spfont,panel[0].x+panel[0].w-10,panel[0].y+39,jwin_pal[jcBOXFG],-1,"%d", CurrentLayer);
        }
        break;
        
        case m_coords:
            set_clip_rect(menu1,panel[1].x,panel[1].y,panel[1].x+panel[1].w-5,panel[1].y+46);
            
            for(int i=0; i<4; i++)
            {
                jwin_draw_frame(menu1,panel[1].x+14+(32*i),panel[1].y+4,20,20,FR_DEEP);
                
                if(i==0 && scr->hasitem && mapscr_item(scr) > 0)
                {
                    rectfill(menu1,panel[8].x+16+(32*i),panel[1].y+6,panel[1].x+31+(32*i),panel[1].y+21,0);
                    overtile16(menu1, itemsbuf[mapscr_item(scr)].tile,panel[1].x+16+(32*i),panel[1].y+6,itemsbuf[mapscr_item(scr)].csets&15,0);
                }
                else
                    blit(icon_bmp[i][coord_frame], menu1, 0, 0, panel[1].x+16+(32*i),panel[1].y+6, 16, 16);
            }
            
            textprintf_centre_ex(menu1,font,panel[1].x+24+0*32,panel[1].y+26,jwin_pal[jcBOXFG],-1,"%d",scr->itemx);
            textprintf_centre_ex(menu1,font,panel[1].x+24+1*32,panel[1].y+26,jwin_pal[jcBOXFG],-1,"%d",scr->stairx);
            //textprintf_centre_ex(menu1,font,panel[1].x+24+2*32,panel[1].y+26,jwin_pal[jcBOXFG],-1,"%d",scr->warpreturnx);
            textprintf_centre_ex(menu1,font,panel[1].x+24+2*32,panel[1].y+26,jwin_pal[jcBOXFG],-1,"%d",scr->warparrivalx);
            textprintf_centre_ex(menu1,font,panel[1].x+24+3*32,panel[1].y+26,jwin_pal[jcBOXFG],-1,"%d",zq_flag_number(Flag));
            
            textprintf_centre_ex(menu1,font,panel[1].x+24+0*32,panel[1].y+34,jwin_pal[jcBOXFG],-1,"%d",scr->itemy);
            textprintf_centre_ex(menu1,font,panel[1].x+24+1*32,panel[1].y+34,jwin_pal[jcBOXFG],-1,"%d",scr->stairy);
            //textprintf_centre_ex(menu1,font,panel[1].x+24+2*32,panel[1].y+34,jwin_pal[jcBOXFG],-1,"%d",scr->warpreturny);
            textprintf_centre_ex(menu1,font,panel[1].x+24+2*32,panel[1].y+34,jwin_pal[jcBOXFG],-1,"%d",scr->warparrivaly);
            
            break;
            
        case m_coords2:
            set_clip_rect(menu1,panel[7].x,panel[7].y,panel[7].x+panel[7].w-5,panel[7].y+46);
            
            for(int i=0; i<4; i++)
            {
                jwin_draw_frame(menu1,panel[7].x+14+(32*i),panel[7].y+4,20,20,FR_DEEP);
                blit(icon_bmp[ICON_BMP_RETURN_A+i][coord_frame], menu1, 0, 0, panel[7].x+16+(32*i),panel[7].y+6, 16, 16);
            }
            
            textprintf_centre_ex(menu1,font,panel[7].x+24+0*32,panel[7].y+26,jwin_pal[jcBOXFG],-1,"%d",scr->warpreturnx[0]);
            textprintf_centre_ex(menu1,font,panel[7].x+24+1*32,panel[7].y+26,jwin_pal[jcBOXFG],-1,"%d",scr->warpreturnx[1]);
            textprintf_centre_ex(menu1,font,panel[7].x+24+2*32,panel[7].y+26,jwin_pal[jcBOXFG],-1,"%d",scr->warpreturnx[2]);
            textprintf_centre_ex(menu1,font,panel[7].x+24+3*32,panel[7].y+26,jwin_pal[jcBOXFG],-1,"%d",scr->warpreturnx[3]);
            //textprintf_centre_ex(menu1,font,panel[7].x+24+4*32,panel[7].y+26,jwin_pal[jcBOXFG],-1,"%d",Flag);
            
            textprintf_centre_ex(menu1,font,panel[7].x+24+0*32,panel[7].y+34,jwin_pal[jcBOXFG],-1,"%d",scr->warpreturny[0]);
            textprintf_centre_ex(menu1,font,panel[7].x+24+1*32,panel[7].y+34,jwin_pal[jcBOXFG],-1,"%d",scr->warpreturny[1]);
            textprintf_centre_ex(menu1,font,panel[7].x+24+2*32,panel[7].y+34,jwin_pal[jcBOXFG],-1,"%d",scr->warpreturny[2]);
            textprintf_centre_ex(menu1,font,panel[7].x+24+3*32,panel[7].y+34,jwin_pal[jcBOXFG],-1,"%d",scr->warpreturny[3]);
            
            break;
            
        case m_flags:
        {
            set_clip_rect(menu1,panel[2].x,panel[2].y,panel[2].x+panel[2].w-5,panel[2].y+46);
            
            byte f=scr->flags;
            byte wf=scr->flags2;
            byte f3=scr->flags3;
            char *flagheader=(char *)"E_WSLE_HET_S_MLW_DIB";
            char flagdata[30];
            
            for(byte i=0; i<strlen(flagheader); ++i)
            {
                textprintf_centre_disabled(menu1,font,panel[2].x+37+(i*6),panel[2].y+6,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"%c",flagheader[i]);
            }
            
            textprintf_disabled(menu1,font,panel[2].x+5,panel[2].y+14,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Flags:");
            
            sprintf(flagdata,"%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d%d",bit(f3,7),bit(f3,6),bit(f3,5),bit(f3,4),bit(f3,3),bit(f3,2),bit(f3,1),bit(f3,0),bit(wf,7),bit(wf,6),bit(wf,5),bit(wf,4),bit(f,7),bit(f,6),bit(f,5),bit(f,4),bit(f,3),bit(f,2),bit(f,1),bit(f,0));
            
            for(byte i=0; i<strlen(flagheader); ++i)
            {
                textprintf_centre_ex(menu1,font,panel[2].x+37+(i*6),panel[2].y+14,jwin_pal[jcBOXFG],-1,"%c",flagdata[i]);
            }
            
            f=scr->enemyflags;
            char *enemyflagheader=(char *)"BILFR24Z";
            char enemyflagdata[30];
            
            for(byte i=0; i<strlen(enemyflagheader); ++i)
            {
                textprintf_centre_disabled(menu1,font,panel[2].x+43+(i*6),panel[2].y+26,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"%c",enemyflagheader[i]);
            }
            
            textprintf_disabled(menu1,font,panel[2].x+5,panel[2].y+34,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Enemy:");
            sprintf(enemyflagdata,"%d%d%d%d%d%d%d%d",bit(f,7),bit(f,6),bit(f,5),bit(f,4),bit(f,3),bit(f,2),bit(f,1),bit(f,0));
            
            for(byte i=0; i<strlen(enemyflagheader); ++i)
            {
                textprintf_centre_ex(menu1,font,panel[2].x+43+(i*6),panel[2].y+34,jwin_pal[jcBOXFG],-1,"%c",enemyflagdata[i]);
            }
            
            textprintf_disabled(menu1,font,panel[2].x+101,panel[2].y+26,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Pattern:");
            textprintf_ex(menu1,font,panel[2].x+101,panel[2].y+34,jwin_pal[jcBOXFG],-1,"%s",short_pattern_string[(Map.CurrScr()->pattern)]);
        }
        break;
        
        case m_guy:
        {
            set_clip_rect(menu1,panel[3].x,panel[3].y,panel[3].x+panel[3].w-5,panel[3].y+46);
            char buf[MSGSIZE+1], shortbuf[MSGSIZE+1];
            strncpy(buf,MsgString(scr->str, true, false),72);
            buf[MSGSIZE] = '\0';
            
            if((scr->str)==0)
            {
                sprintf(buf, "(None)");
            }
            
            strip_extra_spaces(buf);
            shorten_string(shortbuf, buf, pfont, 72, 140);
            textprintf_disabled(menu1,pfont,panel[3].x+6,panel[0].y+8,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Guy:");
            textprintf_disabled(menu1,pfont,panel[3].x+6,panel[0].y+16,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"String:");
            textprintf_disabled(menu1,pfont,panel[3].x+6,panel[0].y+24,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Room:");
            textprintf_ex(menu1,pfont,panel[3].x+40-16,panel[3].y+8,jwin_pal[jcBOXFG],-1,"%s",guy_string[scr->guy]);
            textprintf_ex(menu1,pfont,panel[3].x+40-6,panel[3].y+16,jwin_pal[jcBOXFG],-1,"%s",shortbuf);
            textprintf_ex(menu1,pfont,panel[3].x+40-10,panel[3].y+24,jwin_pal[jcBOXFG],-1,"%s",roomtype_string[scr->room]);
            int rtype=scr->room;
            
            if(strcmp(catchall_string[rtype]," "))
            {
                textprintf_disabled(menu1,pfont,panel[3].x+6,panel[0].y+32,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"%s:",catchall_string[rtype]);
                int xofs=text_length(pfont,catchall_string[rtype])+5;
                
                switch(rtype)
                {
                case rSP_ITEM:
                    textprintf_ex(menu1,pfont,panel[3].x+7+xofs,panel[3].y+32,jwin_pal[jcBOXFG],-1,"%s",zq_item_name(scr->catchall).c_str());
                    break;
                    
                case rINFO:
                    textprintf_ex(menu1,pfont,panel[3].x+7+xofs,panel[3].y+32,jwin_pal[jcBOXFG],-1,"(%d) %s",scr->catchall,misc.info[scr->catchall].name);
                    break;
                    
                case rP_SHOP:
                case rSHOP:
                    textprintf_ex(menu1,pfont,panel[3].x+7+xofs,panel[3].y+32,jwin_pal[jcBOXFG],-1,"(%d) %s",scr->catchall,misc.shop[scr->catchall].name);
                    break;
                    
                default:
                    textprintf_ex(menu1,pfont,panel[3].x+7+xofs,panel[3].y+32,jwin_pal[jcBOXFG],-1,"%d",scr->catchall);
                    break;
                }
            }
        }
        break;
        
        case m_warp:
            set_clip_rect(menu1,panel[4].x,panel[4].y,panel[4].x+panel[4].w-5,panel[4].y+46);
            
            textprintf_disabled(menu1,font,panel[4].x+7,panel[4].y+6,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Tile Warp:");
            textprintf_disabled(menu1,font,panel[4].x+7,panel[4].y+14,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Type:");
            textprintf_disabled(menu1,font,panel[4].x+7,panel[4].y+26,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Side Warp:");
            textprintf_disabled(menu1,font,panel[4].x+7,panel[4].y+34,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Type:");
            textprintf_ex(menu1,font,panel[4].x+59,panel[4].y+6,jwin_pal[jcBOXFG],-1,"%d:%02X",Map.CurrScr()->tilewarpdmap[0],scr->tilewarpscr[0]);
            textprintf_ex(menu1,font,panel[4].x+59,panel[4].y+14,jwin_pal[jcBOXFG],-1,"%s",warptype_string[scr->tilewarptype[0]]);
            
            textprintf_ex(menu1,font,panel[4].x+59,panel[4].y+26,jwin_pal[jcBOXFG],-1,"%d:%02X",Map.CurrScr()->sidewarpdmap[0],scr->sidewarpscr[0]);
            textprintf_ex(menu1,font,panel[4].x+59,panel[4].y+34,jwin_pal[jcBOXFG],-1,"%s",warptype_string[scr->sidewarptype[0]]);
            break;
            
        case m_misc:
        {
            set_clip_rect(menu1,panel[5].x,panel[5].y,panel[5].x+panel[5].w-5,panel[5].y+46);
            
            textprintf_disabled(menu1,font,panel[5].x+7,panel[5].y+14,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Triggers:");
            byte wf=scr->flags2;
            char *triggerheader=(char *)"TBLR";
            char triggerdata[30];
            
            for(byte i=0; i<strlen(triggerheader); ++i)
            {
                textprintf_centre_disabled(menu1,font,panel[5].x+57+(i*6),panel[5].y+6,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"%c",triggerheader[i]);
            }
            
            sprintf(triggerdata,"%d%d%d%d",bit(wf,0),bit(wf,1),bit(wf,2),bit(wf,3));
            
            for(byte i=0; i<strlen(triggerheader); ++i)
            {
                textprintf_centre_ex(menu1,font,panel[5].x+57+(i*6),panel[5].y+14,jwin_pal[jcBOXFG],-1,"%c",triggerdata[i]);
            }
            
            textprintf_disabled(menu1,font,panel[5].x+7,panel[5].y+26,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Path:");
            textprintf_disabled(menu1,font,panel[5].x+7,panel[5].y+34,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Exit dir:");
            textprintf_ex(menu1,font,panel[5].x+54,panel[5].y+26,jwin_pal[jcBOXFG],-1,"%s",scr->flags&64?pathstr(scr->path):"(None)");
            textprintf_ex(menu1,font,panel[5].x+54,panel[5].y+34,jwin_pal[jcBOXFG],-1,"%s",scr->flags&64?dirstr[scr->exitdir]:"(None)");
        }
        break;
        
        case m_layers:
            if(!is_large)
            {
                set_clip_rect(menu1,panel[6].x,panel[6].y,panel[6].x+panel[6].w-5,panel[6].y+46);
                
                textprintf_centre_disabled(menu1,font,panel[6].x+88,panel[6].y+2,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Layers");
                textprintf_centre_disabled(menu1,font,panel[6].x+13,panel[6].y+11,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"0");
                draw_checkbox(menu1,panel[6].x+9,panel[6].y+20,vc(1),vc(14), LayerMaskInt[0]!=0);
                textprintf_centre_disabled(menu1,font,panel[6].x+38,panel[6].y+11,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"1");
                draw_checkbox(menu1,panel[6].x+34,panel[6].y+20,vc(1),vc(14), LayerMaskInt[1]!=0);
                textprintf_centre_disabled(menu1,font,panel[6].x+63,panel[6].y+11,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"2");
                draw_checkbox(menu1,panel[6].x+59,panel[6].y+20,vc(1),vc(14), LayerMaskInt[2]!=0);
                textprintf_centre_disabled(menu1,font,panel[6].x+88,panel[6].y+11,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"3");
                draw_checkbox(menu1,panel[6].x+84,panel[6].y+20,vc(1),vc(14), LayerMaskInt[3]!=0);
                textprintf_centre_disabled(menu1,font,panel[6].x+113,panel[6].y+11,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"4");
                draw_checkbox(menu1,panel[6].x+109,panel[6].y+20,vc(1),vc(14), LayerMaskInt[4]!=0);
                textprintf_centre_disabled(menu1,font,panel[6].x+138,panel[6].y+11,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"5");
                draw_checkbox(menu1,panel[6].x+134,panel[6].y+20,vc(1),vc(14), LayerMaskInt[5]!=0);
                textprintf_centre_disabled(menu1,font,panel[6].x+163,panel[6].y+11,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"6");
                draw_checkbox(menu1,panel[6].x+159,panel[6].y+20,vc(1),vc(14), LayerMaskInt[6]!=0);
                draw_layerradio(menu1,panel[6].x+9,panel[6].y+30,vc(1),vc(14), CurrentLayer);
                
                textprintf_disabled(menu1,spfont,panel[6].x+panel[6].w-28,panel[6].y+36,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"CSet");
                textprintf_ex(menu1,spfont,panel[6].x+panel[6].w-10,panel[6].y+36,jwin_pal[jcBOXFG],-1,"%d", CSet);
            }
            
            break;
        }                                                         //switch(menutype)
    }
}

void show_screen_error(const char *str, int i, int c)
{
    // (Compact's map is bigger: the messages stay in its corner)
    const bool corner=zq_ui_has_modes() && zq_ui_compact();
    const int right=corner ? combolist_window.x-3 : 575, bottom=corner ? map_page_bar[0].y-16 : 388;
    rectfill(menu1, right-text_length(lfont_l,str),bottom-(i*16),right,bottom-((i-1)*16)-4,vc(0));
    textout_shadowed_ex(menu1,lfont_l, str,right-text_length(lfont_l,str),bottom-(i*16),c,vc(0),-1);
}

void tile_warp_notification(int which, char *buf)
{
    char letter = 'A'+which;
    
    switch(Map.CurrScr()->tilewarptype[which])
    {
    case wtCAVE:
        sprintf(buf,"Tile Warp %c: Cave/Item Cellar",letter);
        break;
        
    default:
    {
        char buf2[25];
        
        if(strlen(DMaps[Map.CurrScr()->tilewarpdmap[which]].name)==0)
        {
            sprintf(buf2,"%d",Map.CurrScr()->tilewarpdmap[which]);
        }
        else
            sprintf(buf2,"%d-%s",Map.CurrScr()->tilewarpdmap[which],DMaps[Map.CurrScr()->tilewarpdmap[which]].name);
            
        sprintf(buf,"Tile Warp %c: %s, %02X", letter, buf2, Map.CurrScr()->tilewarpscr[which]);
        break;
    }
    
    case wtNOWARP:
        sprintf(buf,"Tile Warp %c: Cancel Warp", letter);
        break;
    }
}

void side_warp_notification(int which, int dir, char *buf)
{
    char letter = 'A'+which;
    char buf3[16];
    
    if(dir==0 && Map.CurrScr()->timedwarptics)
        sprintf(buf3,"%s, Timed",dirstr[dir]);
    else if(dir==4)
        sprintf(buf3,"Timed");
    else
        strcpy(buf3, dirstr[dir]);
        
    switch(Map.CurrScr()->sidewarptype[which])
    {
    case wtCAVE:
        sprintf(buf,"Side Warp %c (%s): Cave/Item Cellar",letter, buf3);
        break;
        
    default:
    {
        // Destination DMap name
        if(strlen(DMaps[Map.CurrScr()->sidewarpdmap[which]].name)==0)
        {
            sprintf(buf,"Side Warp %c (%s): %d, %02X", letter, buf3, Map.CurrScr()->sidewarpdmap[which], Map.CurrScr()->sidewarpscr[which]);
        }
        else
            sprintf(buf,"Side Warp %c (%s): %d-%s, %02X", letter, buf3, Map.CurrScr()->sidewarpdmap[which],DMaps[Map.CurrScr()->sidewarpdmap[which]].name, Map.CurrScr()->sidewarpscr[which]);
            
        break;
    }
    
    case wtNOWARP:
        sprintf(buf,"Side Warp %c (%s): Cancel Warp", letter, buf3);
        break;
    }
}

static bool arrowcursor = true; // Used by combo aliases and Combo Brush cursors. -L

bool autocombo_brush_dirty=false;

#include "port/zqeditor/zq_view_many.h"     // 3.0's view of several screens
#include "port/zqeditor/zq_flag_mode.h"     // placing flags in 2.55's and 3.0's interfaces
#include "port/zqeditor/zq_minimap_zoom.h"  // 2.55's and 3.0's enlarged minimap

// Favourite command number cmd's name and state (D_DISABLED, D_SELECTED): one of the hotkeys' commands
// under a 2.55 or 3.0 interface once one was chosen, else 2.53's.
const char *favorite_look(int cmd, int *flags)
{
    const char *name="";
    
    if(zq_favorite_look(cmd,&name,flags))
        return name;
        
    *flags=commands[favorite_commands[cmd]].flags;
    
    if(favorite_commands[cmd]==cmdCatchall && strcmp(catchall_string[Map.CurrScr()->room]," "))
        return catchall_string[Map.CurrScr()->room];
        
    return commands[favorite_commands[cmd]].name;
}

// whether a click on it is the hotkeys' (changing: to choose, clear or explain it)
bool favorite_is_hotkey(int cmd, bool changing)
{
    const char *name;
    int flags;
    return zq_hotkeys_on() && (changing || favorite_commands[cmd]==0 || zq_favorite_look(cmd,&name,&flags));
}

// The frame around the picked combo of a column: 2.53's, or 2.55's and 3.0's with a color of its own
// (Etc > Options), two dots wide.
static void column_selection(BITMAP *dest, int x, int y, int columns=1, int rows=1)
{
    const int lastx=columns*zq_combo_cell-1, lasty=rows*zq_combo_cell-1;
    
    if(!zq_opt_on())
        safe_rect(dest,x,y,x+lastx,y+lasty,255);
    else
    {
        safe_rect(dest,x,y,x+lastx,y+lasty,vc(zq_opt.combo_cursor));
        safe_rect(dest,x+1,y+1,x+lastx-1,y+lasty-1,vc(zq_opt.combo_cursor));
    }
}

// The frame of a list or an alias preview (its places in cells of this size), and the bars above and
// below that scroll the list with the mouse over them.
static void draw_list_frame(const size_and_pos &at, int cell, bool above, bool below)
{
    const int w=at.w*cell, h=at.h*cell;
    jwin_draw_frame(menu1,at.x-2,at.y-2,w+4,h+4,FR_DEEP);
    
    if(above)
    {
        jwin_draw_frame(menu1,at.x-2,at.y-10,w+4,6,FR_DEEP);
        rectfill(menu1,at.x,at.y-8,at.x+w-1,at.y-7,jwin_pal[jcBOXFG]);
    }
    
    if(below)
    {
        jwin_draw_frame(menu1,at.x-2,at.y+h+4,w+4,6,FR_DEEP);
        rectfill(menu1,at.x,at.y+h+6,at.x+w-1,at.y+h+7,jwin_pal[jcBOXFG]);
    }
}

// Where a list's cell is drawn: on the panels, or for larger cells on a picture of its own that
// end_cell() then puts there.
static BITMAP *begin_cell(int &x, int &y)
{
    static BITMAP *cell=NULL;
    
    if(zq_combo_cell==16)
        return menu1;
        
    if(!cell)
        cell=create_bitmap_ex(8,16,16);
        
    clear_to_color(cell,vc(0));
    x=y=0;
    return cell;
}

static void end_cell(BITMAP *cell, int x, int y)
{
    if(cell!=menu1)
        stretch_blit(cell,menu1,0,0,16,16,x,y,zq_combo_cell,zq_combo_cell);
}

static int info_bg()
{
    return zq_opt_on() && zq_opt.info_bg ? vc(0) : -1;
}

static int clock_ms()
{
    return int(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()&0x3FFFFFFF);
}

// Around what the tooltip shown is about (Etc > Options, "Tooltips Highlight Target").
void zq_tooltip_frame(BITMAP *dest)
{
    if(zq_opt_on() && zq_opt.tip_frame && tooltip_trigger.x>=0 && tooltip_trigger.w>1 && tooltip_trigger.h>1)
        safe_rect(dest,tooltip_trigger.x,tooltip_trigger.y,tooltip_trigger.x+tooltip_trigger.w-1,tooltip_trigger.y+tooltip_trigger.h-1,vc(zq_opt.tip_color));
}

void refresh(int flags)
{
    // CPage = Map.CurrScr()->cpage;
    int curscr;
    
    if(flags&rCLEAR)
        clear_to_color(menu1,vc(0));
        
    if(flags&rMAP)
        zq_view_highlight = ActiveLayerHighlight && zq_newer_view() && !(NoHighlightLayer0 && CurrentLayer==0) ? CurrentLayer : -1;
        
    if((flags&rMAP) && zq_view_many())
        view_refresh(flags);
    else if(flags&rMAP)
    {
        if(!layers_valid(Map.CurrScr()))
            fix_layers(Map.CurrScr(), true);
            
        curscr=Map.getCurrScr();
        Map.setCurrScr(curscr);                                 // to update palette
        clear_to_color(mapscreenbmp,vc(0));
        Map.draw(mapscreenbmp, showedges?16:0, showedges?16:0, Flags, -1, -1);
        
        if(showedges)
        {
            const bool edges = !(zq_opt_on() && zq_opt.no_edges);
            
            if(Map.getCurrScr()<128)
            {
                //not the first row of screens
                if(edges && (Map.getCurrScr()>15))
                {
                    Map.drawrow(mapscreenbmp, 16, 0, Flags, 160, -1, Map.getCurrScr()-16);
                }
                else
                {
                    Map.drawstaticrow(mapscreenbmp, 16, 0);
                }
                
                //not the last row of screens
                if(edges && (Map.getCurrScr()<112))
                {
                    Map.drawrow(mapscreenbmp, 16, 192, Flags, 0, -1, Map.getCurrScr()+16);
                }
                else
                {
                    Map.drawstaticrow(mapscreenbmp, 16, 192);
                }
                
                //not the first column of screens
                if(edges && (Map.getCurrScr()&0x0F))
                {
                    Map.drawcolumn(mapscreenbmp, 0, 16, Flags, 15, -1, Map.getCurrScr()-1);
                }
                else
                {
                    Map.drawstaticcolumn(mapscreenbmp, 0, 16);
                }
                
                //not the last column of screens
                if(edges && (Map.getCurrScr()&0x0F)<15)
                {
                    Map.drawcolumn(mapscreenbmp, 272, 16, Flags, 0, -1, Map.getCurrScr()+1);
                }
                else
                {
                    Map.drawstaticcolumn(mapscreenbmp, 272, 16);
                }
                
                //not the first row or first column of screens
                if(edges && (Map.getCurrScr()>15)&&(Map.getCurrScr()&0x0F))
                {
                    Map.drawblock(mapscreenbmp, 0, 0, Flags, 175, -1, Map.getCurrScr()-17);
                }
                else
                {
                    Map.drawstaticblock(mapscreenbmp, 0, 0);
                }
                
                //not the first row or last column of screens
                if(edges && (Map.getCurrScr()>15)&&((Map.getCurrScr()&0x0F)<15))
                {
                    Map.drawblock(mapscreenbmp, 272, 0, Flags, 160, -1, Map.getCurrScr()-15);
                }
                else
                {
                    Map.drawstaticblock(mapscreenbmp, 272, 0);
                }
                
                //not the last row or first column of screens
                if(edges && (Map.getCurrScr()<112)&&(Map.getCurrScr()&0x0F))
                {
                    Map.drawblock(mapscreenbmp, 0, 192, Flags, 15, -1, Map.getCurrScr()+15);
                }
                else
                {
                    Map.drawstaticblock(mapscreenbmp, 0, 192);
                }
                
                //not the last row or last column of screens
                if(edges && (Map.getCurrScr()<112)&&((Map.getCurrScr()&0x0F)<15))
                {
                    Map.drawblock(mapscreenbmp, 272, 192, Flags, 0, -1, Map.getCurrScr()+17);
                }
                else
                {
                    Map.drawstaticblock(mapscreenbmp, 272, 192);
                }
            }
        }
        
        zq_view_highlight = -1;
        
        if(zq_opt_on() && zq_opt.bottom8==1 && !(Flags&cDEBUG))
        {
            const int e = showedges ? 16 : 0;
            
            for(int j=168; j<176; j++)
                for(int i=0; i<256; i++)
                    if(((i^j)&1)==0)
                        putpixel(mapscreenbmp,e+i,e+j,vc(blackout_color));
        }
        
        if(showxypos_icon)
        {
            if(showxypos_color==vc(15))
                safe_rect(mapscreenbmp,showxypos_x+(showedges?16:0),showxypos_y+(showedges?16:0),showxypos_x+(showedges?16:0)+showxypos_w-1,showxypos_y+(showedges?16:0)+showxypos_h-1,showxypos_color);
            else
                rectfill(mapscreenbmp,showxypos_x+(showedges?16:0),showxypos_y+(showedges?16:0),showxypos_x+(showedges?16:0)+showxypos_w-1,showxypos_y+(showedges?16:0)+showxypos_h-1,showxypos_color);
        }
        
        if(showxypos_cursor_icon)
        {
            safe_rect(mapscreenbmp,showxypos_cursor_x+(showedges?16:0),showxypos_cursor_y+(showedges?16:0),showxypos_cursor_x+(showedges?16:0)+showxypos_w-1,showxypos_cursor_y+(showedges?16:0)+showxypos_h-1,vc(15));
        }
        
        if(ShowSquares)
        {
            if(Map.CurrScr()->stairx || Map.CurrScr()->stairy)
            {
                int x1 = Map.CurrScr()->stairx+(showedges?16:0);
                int y1 = Map.CurrScr()->stairy+(showedges?16:0);
                safe_rect(mapscreenbmp,x1,y1,x1+15,y1+15,vc(14));
            }
            
            if(Map.CurrScr()->warparrivalx || Map.CurrScr()->warparrivaly)
            {
                int x1 = Map.CurrScr()->warparrivalx +(showedges?16:0);
                int y1 = Map.CurrScr()->warparrivaly +(showedges?16:0);
                safe_rect(mapscreenbmp,x1,y1,x1+15,y1+15,vc(10));
            }
            
            for(int i=0; i<4; i++) if(Map.CurrScr()->warpreturnx[i] || Map.CurrScr()->warpreturny[i])
                {
                    int x1 = Map.CurrScr()->warpreturnx[i]+(showedges?16:0);
                    int y1 = Map.CurrScr()->warpreturny[i]+(showedges?16:0);
                    int clr = vc(9);
                    
                    if(FlashWarpSquare==i)
                    {
                        if(!FlashWarpClk)
                            FlashWarpSquare=-1;
                        else if(!(--FlashWarpClk%3))
                            clr = vc(15);
                    }
                    
                    safe_rect(mapscreenbmp,x1,y1,x1+15,y1+15,clr);
                }
                
            /*
                  for (int i=0; i<4; i++) for (int j=0; j<9; i++)
                  {
                    int x1 = stx[i][j]+(showedges?16:0);
                    int y1 = sty[i][j]+(showedges?16:0);
                    rect(mapscreenbmp,x1,y1,x1+15,y1+15,vc(15));
                  }
            */
            
        }
        
        // (upstream: the FFCs on the current layer and above, and overlay ones)
        if(ShowFFCs && zq_newer_view())
        {
            const mapscr &fs = prv_mode ? *Map.get_prvscr() : *Map.CurrScr();
            
            for(int i=fs.ffc_count()-1; i>=0; i--)
            {
                if(fs.ffdata[i] && (CurrentLayer<=1 || (fs.ffflags[i]&ffOVERLAY)))
                {
                    const int x1 = fs.ffx[i]/10000+(showedges?16:0), y1 = fs.ffy[i]/10000+(showedges?16:0);
                    safe_rect(mapscreenbmp,x1,y1,x1+16*(1+(fs.ffwidth[i]>>6))-1,y1+16*(1+(fs.ffheight[i]>>6))-1,vc(12));
                }
            }
        }
        
        if(mapscreensize==1)
        {
            blit(mapscreenbmp,menu1,0,0,mapscreen_x,mapscreen_y,mapscreenbmp->w,mapscreenbmp->h);
        }
        else
        {
            stretch_blit(mapscreenbmp,menu1,0,0,mapscreenbmp->w,mapscreenbmp->h,mapscreen_x,mapscreen_y,int(mapscreensize*mapscreenbmp->w),int(mapscreensize*mapscreenbmp->h));
        }
        
        if(showedges)
        {
            //top preview
            for(int j=0; j<int(16*mapscreensize); j++)
            {
                for(int i=0; i<288*mapscreensize; i++)
                {
                    if(((i^j)&1)==0)
                    {
                        putpixel(menu1,mapscreen_x+i,mapscreen_y+j,vc(0));
                    }
                }
            }
            
            //bottom preview
            for(int j=int(192*mapscreensize); j<int(208*mapscreensize); j++)
            {
                for(int i=0; i<288*mapscreensize; i++)
                {
                    if(((i^j)&1)==0)
                    {
                        putpixel(menu1,mapscreen_x+i,mapscreen_y+j,vc(0));
                    }
                }
            }
            
            //left preview
            for(int j=int(16*mapscreensize); j<int(192*mapscreensize); j++)
            {
                for(int i=0; i<16*mapscreensize; i++)
                {
                    if(((i^j)&1)==0)
                    {
                        putpixel(menu1,mapscreen_x+i,mapscreen_y+j,vc(0));
                    }
                }
                
            }
            
            //right preview
            for(int j=int(16*mapscreensize); j<int(192*mapscreensize); j++)
            {
                for(int i=int(272*mapscreensize); i<int(288*mapscreensize); i++)
                {
                    if(((i^j)&1)==0)
                    {
                        putpixel(menu1,mapscreen_x+i,mapscreen_y+j,vc(0));
                    }
                }
            }
        }
        
        if(!(Flags&cDEBUG) && (!zq_opt_on() || zq_opt.bottom8==2))
        {
            for(int j=int(168*mapscreensize); j<int(176*mapscreensize); j++)
            {
                for(int i=0; i<int(256*mapscreensize); i++)
                {
                
                    if(((i^j)&1)==0)
                    {
                        putpixel(menu1,int(mapscreen_x+(showedges?(16*mapscreensize):0)+i),
                                 int(mapscreen_y+(showedges?(16*mapscreensize):0)+j),vc(blackout_color));
                    }
                }
            }
        }
        
        if((Map.isDark()) && !(Flags&cNODARK))
        {
            for(int j=0; j<80*mapscreensize; j++)
            {
                for(int i=0; i<(80*mapscreensize)-j; i++)
                {
                    if(((i^j)&1)==0)
                    {
                        putpixel(menu1,int(mapscreen_x+(showedges?(16*mapscreensize):0))+i,
                                 int(mapscreen_y+(showedges?(16*mapscreensize):0)+j),vc(blackout_color));
                    }
                }
            }
        }
        
        double startx=mapscreen_x+(showedges?(16*mapscreensize):0);
        double starty=mapscreen_y+(showedges?(16*mapscreensize):0);
        int startxint=mapscreen_x+(showedges?int(16*mapscreensize):0);
        int startyint=mapscreen_y+(showedges?int(16*mapscreensize):0);
        bool inrect = isinRect(gui_mouse_x(),gui_mouse_y(),startxint,startyint,int(startx+(256*mapscreensize)-1),int(starty+(176*mapscreensize)-1));
        
        if(!(flags&rNOCURSOR) && ((ComboBrush && !ComboBrushPause)||draw_mode==dm_alias) && inrect)
        {
            arrowcursor = false;
            int mgridscale=16*mapscreensize;
            set_mouse_sprite(mouse_bmp[zq_opt_on() && !zq_opt.hide_mouse ? MOUSE_BMP_NORMAL : MOUSE_BMP_BLANK][0]);
            int mx=(gui_mouse_x()-(showedges?mgridscale:0))/mgridscale*mgridscale;
            int my=(gui_mouse_y()-16-(showedges?mgridscale:0))/mgridscale*mgridscale;
            clear_bitmap(brushscreen);
            int tempbw=BrushWidth;
            int tempbh=BrushHeight;
            
            if(draw_mode==dm_alias)
            {
                BrushWidth = combo_aliases[combo_apos].width+1;
                BrushHeight = combo_aliases[combo_apos].height+1;
            }
            else if(draw_mode==dm_cpool || draw_mode==dm_auto)
            {
                // a pool or an autocombo places one combo at a time
                BrushWidth = BrushHeight = 1;
            }
            
            if((FloatBrush)&&(draw_mode!=dm_alias))
            {
                if(is_large)
                {
                    stretch_blit(brushbmp, brushscreen, 0, 0, BrushWidth*16, BrushHeight*16, mx+(showedges?mgridscale:0)-(SHADOW_DEPTH*mapscreensize), my+(showedges?mgridscale:0)-(SHADOW_DEPTH*mapscreensize), BrushWidth*mgridscale, BrushHeight*mgridscale);
                }
                else
                {
                    blit(brushbmp, brushscreen, 0, 0, mx+(showedges?mgridscale:0)-SHADOW_DEPTH, my+(showedges?mgridscale:0)-SHADOW_DEPTH, BrushWidth*mgridscale, BrushHeight*mgridscale);
                }
                
                //shadow
                for(int i=0; i<SHADOW_DEPTH*mapscreensize; i++)
                {
                    for(int j=0; j<BrushHeight*mgridscale; j++)
                    {
                        if((((i^j)&1)==1) && (my+j)<12*mgridscale)
                        {
                            putpixel(brushscreen,mx+(showedges?mgridscale:0)+i+(BrushWidth*mgridscale)-(SHADOW_DEPTH*mapscreensize),my+(showedges?mgridscale:0)+j,vc(0));
                        }
                    }
                }
                
                for(int i=0; i<BrushWidth*mgridscale; i++)
                {
                    for(int j=0; j<SHADOW_DEPTH*mapscreensize; j++)
                    {
                        if((((i^j)&1)==1) && (mx+i)<16*mgridscale)
                        {
                            putpixel(brushscreen,mx+(showedges?mgridscale:0)+i,my+(showedges?mgridscale:0)+j+(BrushHeight*mgridscale)-(SHADOW_DEPTH*mapscreensize),vc(0));
                        }
                    }
                }
            }
            else
            {
                if(draw_mode!=dm_alias)
                {
                    if(is_large)
                    {
                        stretch_blit(brushbmp, brushscreen, 0, 0, BrushWidth*16, BrushHeight*16, mx+(showedges?mgridscale:0), my+(showedges?mgridscale:0), BrushWidth*mgridscale, BrushHeight*mgridscale);
                    }
                    else
                    {
                        blit(brushbmp, brushscreen, 0, 0, mx+(showedges?mgridscale:0), my+(showedges?mgridscale:0), BrushWidth*mgridscale, BrushHeight*mgridscale);
                    }
                }
                else
                {
                    combo_alias *combo = &combo_aliases[combo_apos];
                    
                    if(is_large)
                    {
                        switch(alias_origin)
                        {
                        case 0:
                            stretch_blit(brushbmp, brushscreen, 0,                                                                   0,                                                                     BrushWidth*16, BrushHeight*16, mx+(showedges?mgridscale:0),                                       my+(showedges?mgridscale:0),                                        BrushWidth*mgridscale, BrushHeight*mgridscale);
                            break;
                            
                        case 1:
                            stretch_blit(brushbmp, brushscreen, (mx<combo->width*mgridscale)?((combo->width)*16)-mx/mapscreensize:0, 0,                                                                     BrushWidth*16, BrushHeight*16, zc_max((mx-(combo->width)*mgridscale),0)+(showedges?mgridscale:0), my+(showedges?mgridscale:0),                                        BrushWidth*mgridscale, BrushHeight*mgridscale);
                            break;
                            
                        case 2:
                            stretch_blit(brushbmp, brushscreen, 0, (my<combo->height*mgridscale)?((combo->height)*16)-my/mapscreensize:0, BrushWidth*16, BrushHeight*16, mx+(showedges?mgridscale:0),                                       zc_max((my-(combo->height)*mgridscale),0)+(showedges?mgridscale:0), BrushWidth*mgridscale, BrushHeight*mgridscale);
                            break;
                            
                        case 3:
                            stretch_blit(brushbmp, brushscreen, (mx<combo->width*mgridscale)?((combo->width)*16)-mx/mapscreensize:0, (my<combo->height*mgridscale)?((combo->height)*16)-my/mapscreensize:0, BrushWidth*16, BrushHeight*16, zc_max((mx-(combo->width)*mgridscale),0)+(showedges?mgridscale:0), zc_max((my-(combo->height)*mgridscale),0)+(showedges?mgridscale:0), BrushWidth*mgridscale, BrushHeight*mgridscale);
                            break;
                        }
                    }
                    else
                    {
                        switch(alias_origin)
                        {
                        case 0:
                            blit(brushbmp, brushscreen, 0,                                             0,                                               mx+(showedges?mgridscale:0),                               my+(showedges?mgridscale:0),                                BrushWidth*mgridscale, BrushHeight*mgridscale);
                            break;
                            
                        case 1:
                            blit(brushbmp, brushscreen, (mx<combo->width*16)?((combo->width)*16)-mx:0, 0,                                               zc_max((mx-(combo->width)*16),0)+(showedges?mgridscale:0), my+(showedges?mgridscale:0),                                BrushWidth*mgridscale, BrushHeight*mgridscale);
                            break;
                            
                        case 2:
                            blit(brushbmp, brushscreen, 0, (my<combo->height*16)?((combo->height)*16)-my:0, mx+(showedges?mgridscale:0),                               zc_max((my-(combo->height)*16),0)+(showedges?mgridscale:0), BrushWidth*mgridscale, BrushHeight*mgridscale);
                            break;
                            
                        case 3:
                            blit(brushbmp, brushscreen, (mx<combo->width*16)?((combo->width)*16)-mx:0, (my<combo->height*16)?((combo->height)*16)-my:0, zc_max((mx-(combo->width)*16),0)+(showedges?mgridscale:0), zc_max((my-(combo->height)*16),0)+(showedges?mgridscale:0), BrushWidth*mgridscale, BrushHeight*mgridscale);
                            break;
                        }
                    }
                }
            }
            
            masked_blit(brushscreen, menu1, 0, 0, 0, 16, (16+(showedges?2:0))*mgridscale, (11+(showedges?2:0))*mgridscale);
            BrushWidth=tempbw;
            BrushHeight=tempbh;
        }
        else
        {
            if(!arrowcursor)
            {
                set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
                arrowcursor = true;
            }
        }
        
        if(ShowGrid)
        {
            int w=16;
            int h=11;
            
            if(showedges)
            {
                w=18;
                h=13;
            }
            
            for(int x=16; x<w*16; x+=16)
            {
                _allegro_vline(menu1, (x*mapscreensize)+mapscreen_x, mapscreen_y, mapscreen_y+(h*16*mapscreensize)-1, vc(GridColor));
            }
            
            for(int y=16; y<h*16; y+=16)
            {
                _allegro_hline(menu1, mapscreen_x, (y*mapscreensize)+mapscreen_y, mapscreen_x+(w*16*mapscreensize)-1, vc(GridColor));
            }
        }
        
    }
    
    if(flags&rMAP)
    {
        // Map tabs
        if(is_large)
        {
            map_page[current_mappage].map=Map.getCurrMap();
            map_page[current_mappage].screen=Map.getCurrScr();
            
            for(int btn=0; btn<(showedges?9:8); ++btn)
            {
                char tbuf[10];
                sprintf(tbuf, "%d:%02X", map_page[btn].map+1, map_page[btn].screen);
                draw_text_button(menu1,map_page_bar[btn].x, map_page_bar[btn].y, map_page_bar[btn].w, map_page_bar[btn].h,tbuf,vc(1),vc(14),(btn==current_mappage?2:0),true);
            }
            
            draw_text_button(menu1,combolist_window.x-64,0,64,16,dm_names[draw_mode],vc(1),vc(14),0,true);
            draw_layout_button(lbCOMPACT);
            draw_layout_button(lbZOOM_IN);
            draw_layout_button(lbZOOM_OUT);
        }
    }
    
    if(flags&rSCRMAP)
    {
        //  text_mode(vc(0));
        rectfill(menu1, minimap.x-1, minimap.y-2,minimap.x+minimap.w-1,minimap.y+minimap.h+(is_large?4:-1),jwin_pal[jcBOX]);
        
        if(zq_ui_has_modes())       // (the expanded screen has room under it)
            rectfill(menu1,0,minimap.y+minimap.h+5,panel[0].x-1,zq_screen_h-1,jwin_pal[jcBOX]);
            
        // The frame.
        jwin_draw_frame(menu1,minimap.x,minimap.y+9,minimap.w-1, minimap.h-10, FR_DEEP);
        // The black bar covering screens 88-8F.
        rectfill(menu1, minimap.x+2+24*BMM, minimap.y+12+24*BMM,minimap.x+(27+22)*BMM,minimap.y+11+27*BMM,vc(0));
        // Some lines.
        /*
            _allegro_hline(menu1, minimap.x+2,    minimap.y+11,    minimap.x+3+48*BMM,  vc(0));
            _allegro_hline(menu1, minimap.x+2,    minimap.y+12+27*BMM, minimap.x+3+48*BMM,  vc(0));
            _allegro_vline(menu1, minimap.x+2,    minimap.y+12,    minimap.y+12+26*BMM, vc(0));
            _allegro_vline(menu1, minimap.x+3+48*BMM, minimap.y+12,    minimap.y+12+26*BMM, vc(0));
        */
        safe_rect(menu1, minimap.x+2,minimap.y+11,minimap.x+3+48*BMM,minimap.y+12+27*BMM,vc(0));
        
        if(Map.getCurrMap()<Map.getMapCount())
        {
            for(int i=0; i<MAPSCRS; i++)
            {
                if(Map.Scr(i)->valid&mVALID)
                {
                   
		    /* Level palettes ending in 0 can display in screen grid as pure black*/
			
		    if(((Map.Scr(i)->color)&15)>0)
                    {
                    rectfill(menu1,(i&15)*3*BMM+minimap.x+3,(i/16)*3*BMM+minimap.y+12,
                             (i&15)*3*BMM+(is_large?8:2)+minimap.x+3,(i/16)*3*BMM+minimap.y+12+(is_large?8:2), lc1((Map.Scr(i)->color)&15));
		    }
		    else
		    {
			
			rectfill(menu1,(i&15)*3*BMM+minimap.x+3,(i/16)*3*BMM+minimap.y+12,
                             (i&15)*3*BMM+(is_large?8:2)+minimap.x+3,(i/16)*3*BMM+minimap.y+12+(is_large?8:2), lc1((Map.Scr(i)->color)&15));
//                             (i&15)*3*BMM+(is_large?8:2)+minimap.x+3,(i/16)*3*BMM+minimap.y+12+(is_large?8:2), (int)(&(misc.colors.text)));
		        safe_rect(menu1,(i&15)*3*BMM+minimap.x+3,(i/16)*3*BMM+minimap.y+12,(i&15)*3*BMM+(is_large?8:2)+minimap.x+3,(i/16)*3*BMM+minimap.y+12+(is_large?8:2),vc(15));
			    
		    }
			
		    //vc(0)
			
		/*
                    rectfill(menu1,(i&15)*3*BMM+minimap.x+3,(i/16)*3*BMM+minimap.y+12,
                             (i&15)*3*BMM+(is_large?8:2)+minimap.x+3,(i/16)*3*BMM+minimap.y+12+(is_large?8:2), lc1((Map.Scr(i)->color)&15));
                       */      
                    if(((Map.Scr(i)->color)&15)>0)
                    {
                        if(!is_large)
                            putpixel(menu1,(i&15)*3*BMM+1+minimap.x+3,(i/16)*3*BMM+minimap.y+12+1,lc2((Map.Scr(i)->color)&15));
                        else
                            rectfill(menu1,(i&15)*3*BMM+2+minimap.x+4,(i/16)*3*BMM+minimap.y+11+4,(i&15)*3*BMM+2+minimap.x+6,(i/16)*3* BMM+minimap.y+11+6, lc2((Map.Scr(i)->color)&15));
                    }
                }
                else
                {
                    if(zq_checkers(menu1,(i&15)*3*BMM+minimap.x+3,(i/16)*3*BMM+minimap.y+12,3*BMM,3*BMM,3*BMM))
                    {
                    }
                    else if(InvalidStatic)
                    {
                        for(int dy=0; dy<3*BMM; dy++)
                        {
                            for(int dx=0; dx<3*BMM; dx++)
                            {
                                menu1->line[dy+(i/16)*3*BMM+minimap.y+12][dx+(i&15)*3*BMM+minimap.x+3]=vc((((rand()%100)/50)?0:8)+(((rand()%100)/50)?0:7));
                            }
                        }
                    }
                    else
                    {
                        rectfill(menu1, (i&15)*3*BMM+minimap.x+3, (i/16)*3*BMM+minimap.y+12,
                                 (i&15)*3*BMM+minimap.x+3+(1+BMM*BMM), (i/16)*3*BMM+minimap.y+12+(1+BMM*BMM), vc(0));
                    }
                }
            }
            
            const bool second_color=(clock_ms()/333)&1;      // (20 frames each)
            const int marker=!zq_opt_on() || zq_opt.minimap_cursor==0 ? vc(15) : zq_opt.minimap_cursor==1 ? vc(second_color ? 0 : 15) : vc(second_color ? 12 : 9);
            
            // (3.0: the screens shown, when they are several)
            if(zq_view_many())
            {
                view_follow();
                safe_rect(menu1,(ViewScr&15)*3*BMM+minimap.x+3,(ViewScr/16)*3*BMM+minimap.y+12,((ViewScr&15)+view_cols()/16-1)*3*BMM+(is_large?8:2)+minimap.x+3,(ViewScr/16+view_rows()/11-1)*3*BMM+minimap.y+12+(is_large?8:2),marker);
            }
            
            int s=Map.getCurrScr();
            // The white marker rect
	    if(zq_opt_on())
	    {
		safe_rect(menu1,(s&15)*3*BMM+minimap.x+3,(s/16)*3*BMM+minimap.y+12,(s&15)*3*BMM+(is_large?8:2)+minimap.x+3,(s/16)*3*BMM+minimap.y+12+(is_large?8:2),marker);
	    }
	    else if(((Map.Scr(s)->color)&15)>0)
	    {
		safe_rect(menu1,(s&15)*3*BMM+minimap.x+3,(s/16)*3*BMM+minimap.y+12,(s&15)*3*BMM+(is_large?8:2)+minimap.x+3,(s/16)*3*BMM+minimap.y+12+(is_large?8:2),vc(15));
            }
	    else
	    {
		safe_rect(menu1,(s&15)*3*BMM+minimap.x+3,(s/16)*3*BMM+minimap.y+12,(s&15)*3*BMM+(is_large?8:2)+minimap.x+3,(s/16)*3*BMM+minimap.y+12+(is_large?8:2),vc(8));
            }
	    
	    
            textprintf_disabled(menu1,font,minimap.x,minimap.y,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"M");
            textprintf_ex(menu1,font,minimap.x+8,minimap.y,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%-3d",Map.getCurrMap()+1);
            
            textprintf_disabled(menu1,font,minimap.x+36,minimap.y,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"S");
            textprintf_ex(menu1,font,minimap.x+36+8,minimap.y,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%02X",s);
        }
    }
    
    if(flags&rCOMBOS)
    {
        if(is_large)
        {
            jwin_draw_frame(menu1,combolist_window.x,combolist_window.y,combolist_window.w,combolist_window.h, FR_WIN);
            rectfill(menu1,combolist_window.x+2,combolist_window.y+2,combolist_window.x+combolist_window.w-3,combolist_window.y+combolist_window.h-3,jwin_pal[jcBOX]);
            
            for(int j=0; j<zq_combo_columns; ++j)
            {
                const size_and_pos &at=combolistscrollers[j];
                jwin_draw_frame(menu1,at.x,at.y,at.w,at.h,FR_ETCHED);
                
                for(int i=0; i<3; i++)
                    _allegro_hline(menu1,at.x+5-i,at.y+4+i, at.x+5+i, vc(0));
                    
                jwin_draw_frame(menu1,at.x+at.w,at.y,at.w,at.h,FR_ETCHED);
                
                for(int i=0; i<3; i++)
                    _allegro_hline(menu1,at.x+at.w+5-i,at.y+6-i, at.x+at.w+5+i, vc(0));
            }
            
            draw_layout_button(lbMERGE);
        }
        
        if(!alias_list_mode())
        {
            if(is_large)
            {
                for(int j=0; j<zq_combo_columns; ++j)
                    draw_list_frame(combolist[j],zq_combo_cell,MouseScroll!=0,MouseScroll!=0);
            }
            
            int drawmap, drawscr;
            drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
            drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
            
            link_lists(First,combolist,current_combolist,Combo);
            
            for(int j=0; j<4; ++j)
            {
                if(combo_list_shown(j))
                {
                    // (a 2.55 or 3.0 quest brings its places in the lists, maybe from larger ones)
                    First[j]=vbound(First[j],0,zc_max(int(MAXCOMBOS)-combolist[j].w*combolist[j].h,0));
                    
                    for(int i=0; i<(combolist[j].w*combolist[j].h); i++)
                    {
                        const int cx=(i%combolist[j].w)*zq_combo_cell+combolist[j].x, cy=(i/combolist[j].w)*zq_combo_cell+combolist[j].y;
                        int px=cx, py=cy;
                        BITMAP *cell=begin_cell(px,py);
                        put_combo(cell,px,py,i+First[j],CSet,Flags&(cFLAGS|cWALK),0);
                        end_cell(cell,cx,cy);
                    }
                }
            }
            
            int rect_pos=Combo-First[current_combolist];
            
            if((rect_pos>=0)&&(rect_pos<(First[current_combolist]+(combolist[current_combolist].w*combolist[current_combolist].h))))
            {
                const bool area=zq_opt_on() && zq_opt.auto_brush;
                column_selection(menu1, (rect_pos&(combolist[current_combolist].w-1))*zq_combo_cell+combolist[current_combolist].x, (rect_pos/combolist[current_combolist].w)*zq_combo_cell+combolist[current_combolist].y,
                                 area ? BrushWidth : 1, area ? BrushHeight : 1);
            }
        }
        else
        {
            if(is_large)
            {
                for(int j=0; j<zq_combo_columns; ++j)
                {
                    draw_list_frame(comboaliaslist[j],zq_combo_cell,MouseScroll!=0,false);
                    draw_list_frame(comboalias_preview[j],1,false,MouseScroll!=0);
                }
            }
            
            BITMAP *prv = create_bitmap_ex(8,64,64);
            clear_bitmap(prv);
            int scalefactor = 1;
            
            link_lists(alias_listpos(),comboaliaslist,current_comboalist,alias_sel());
            
            for(int j=0; j<4; ++j)
            {
                if(combo_list_shown(j))
                {
                    alias_listpos()[j]=vbound(alias_listpos()[j],0,zc_max(alias_list_max()-comboaliaslist[j].w*comboaliaslist[j].h,0));
                    
                    for(int i=0; i<(comboaliaslist[j].w*comboaliaslist[j].h); i++)
                    {
                        const int cx=(i%comboaliaslist[j].w)*zq_combo_cell+comboaliaslist[j].x, cy=(i/comboaliaslist[j].w)*zq_combo_cell+comboaliaslist[j].y;
                        int px=cx, py=cy;
                        BITMAP *cell=begin_cell(px,py);
                        
                        if(draw_mode==dm_alias)
                            draw_combo_alias_thumbnail(cell, &combo_aliases[combo_alistpos[j]+i], px,py,1);
                        else
                            draw_cpool_list_cell(cell, alias_listpos()[j]+i, px,py);
                            
                        end_cell(cell,cx,cy);
                    }
                    
                    if(draw_mode!=dm_alias)
                        scalefactor=1;
                    else if((combo_aliases[combo_apos].width>7)||(combo_aliases[combo_apos].height>7))
                    {
                        scalefactor=4;
                    }
                    else if((combo_aliases[combo_apos].width>3)||(combo_aliases[combo_apos].height>3))
                    {
                        scalefactor=2;
                    }
                    
                    stretch_blit(brushbmp, prv, 0,0,scalefactor*64,zc_min(scalefactor*64,176),0,0,64,scalefactor==4?44:64);
                    blit(prv,menu1,0,0,comboalias_preview[j].x,comboalias_preview[j].y,comboalias_preview[j].w,comboalias_preview[j].h);
                }
                
                int rect_pos=alias_sel()-alias_listpos()[current_comboalist];
                
                if(draw_mode!=dm_alias)
                {
                    // the picked pool or autocombo, only while it is in the list's view, at the
                    // list's own cells (the alias test below, kept for 2.53, also boxes positions
                    // past the list's end)
                    const int lw=comboaliaslist[current_comboalist].w, lh=comboaliaslist[current_comboalist].h;
                    
                    if(lw>0 && rect_pos>=0 && rect_pos<lw*lh)
                    {
                        const int lx=comboaliaslist[current_comboalist].x+(rect_pos%lw)*zq_combo_cell;
                        const int ly=comboaliaslist[current_comboalist].y+(rect_pos/lw)*zq_combo_cell;
                        column_selection(menu1,lx,ly);
                    }
                }
                else if((rect_pos>=0)&&(rect_pos<(alias_listpos()[current_comboalist]+(comboaliaslist[current_comboalist].w*comboaliaslist[current_comboalist].h))))
                    column_selection(menu1,(rect_pos&(combolist[current_comboalist].w-1))*zq_combo_cell+combolist[current_comboalist].x,(rect_pos/combolist[current_comboalist].w)*zq_combo_cell+combolist[current_comboalist].y);
            }
            
            destroy_bitmap(prv);
        }
    }
    
    if(flags&rCOMBO)
    {
        int drawmap, drawscr;
        drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
        drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
        
        // Combo preview
        if(is_large)
        {
            static BITMAP *combo_preview_bmp=create_bitmap_ex(8,32,32);
            static BITMAP *cycle_preview_bmp=create_bitmap_ex(8,32,32);
            // Combo
            put_combo(combo_preview_bmp,0,0,(draw_mode==dm_alias)?combo_aliases[combo_apos].combos[0]:(draw_mode==dm_cpool||draw_mode==dm_auto)?cpool_preview_combo(NULL):Combo,(draw_mode==dm_alias)?wrap(combo_aliases[combo_apos].csets[0]+alias_cset_mod, 0, zq_last_cset()):(draw_mode==dm_cpool||draw_mode==dm_auto)?cpool_preview_cset():CSet,Flags&(cFLAGS|cWALK),0);
            jwin_draw_frame(menu1,combo_preview.x-2,combo_preview.y-2,combo_preview.w+4,combo_preview.h+4, FR_DEEP);
            stretch_blit(combo_preview_bmp, menu1, 0, 0, 16, 16, combo_preview.x, combo_preview.y, combo_preview.w, combo_preview.h);
            
            if(draw_mode==dm_cpool||draw_mode==dm_auto)
            {
                // the pool or autocombo drawn with (upstream's "Pool: n" / "Auto: n" lines)
                char buf[3][40];
                cpool_preview_text(buf[0],buf[1],buf[2],40);
                
                for(int l=0; l<3; ++l)
                    textprintf_ex(menu1,pfont,combo_preview.x-text_length(pfont,buf[l])-8,combo_preview.y+2+9*l,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%s",buf[l]);
            }
            else if(draw_mode!=dm_alias)
            {
                char buf[17];
                sprintf(buf,"Combo: %d",Combo);
                textprintf_ex(menu1,pfont,combo_preview.x-text_length(pfont,buf)-8,combo_preview.y+2,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%s",buf);
                sprintf(buf,"CSet: %d",CSet);
                int offs = 8;
                textprintf_ex(menu1,pfont,combo_preview.x-text_length(pfont,buf)-8,combo_preview.y+11,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%s",buf);
                strncpy(buf,zq_combo_type_name(Combo),16);
                
                if(strlen(zq_combo_type_name(Combo)) > 16)
                {
                    buf[15]='.';
                    buf[14]='.';
                    offs = 5;
                }
                
                buf[16]='\0';
                //if (combobuf[Combo].type != 0)
                textprintf_ex(menu1,pfont,combo_preview.x-text_length(pfont,buf)-offs,combo_preview.y+20,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%s",buf);
            }
            
            // Cycle
            int NextCombo=combobuf[Combo].nextcombo;
            int NextCSet=combobuf[Combo].nextcset;
            jwin_draw_frame(menu1,combo_preview.x+int(combo_preview.w*1.5)-2,combo_preview.y-2,combo_preview.w+4,combo_preview.h+4, FR_DEEP);
            
            if(NextCombo>0 && !alias_list_mode())
            {
                put_combo(cycle_preview_bmp,0,0,NextCombo,NextCSet,Flags&(cFLAGS|cWALK),0);
                
                if(Flags&cWALK) put_walkflags(cycle_preview_bmp,0,0,NextCombo,0);
                
                if(Flags&cFLAGS) put_flags(cycle_preview_bmp,0,0,NextCombo,0,cFLAGS,0);
                
                stretch_blit(cycle_preview_bmp, menu1, 0, 0, 16, 16, combo_preview.x+int(combo_preview.w*1.5), combo_preview.y, combo_preview.w, combo_preview.h);
            }
            else
            {
                if(zq_checkers(menu1,combo_preview.x+int(combo_preview.w*1.5),combo_preview.y,combo_preview.w,combo_preview.h,16))
                {
                }
                else if(InvalidStatic)
                {
                    for(int dy=0; dy<32; dy++)
                    {
                        for(int dx=0; dx<32; dx++)
                        {
                            const int px=dx+combo_preview.x+int(combo_preview.w*1.5);
                            const int c=vc((((rand()%100)/50)?0:8)+(((rand()%100)/50)?0:7));
                            
                            if(px<menu1->w)     // (the Compact screen's narrow column has no room for it)
                                menu1->line[dy+combo_preview.y][px]=c;
                        }
                    }
                }
                else
                {
                    rectfill(menu1, combo_preview.x+int(combo_preview.w*1.5),combo_preview.y, combo_preview.x+int(combo_preview.w*2.5),combo_preview.y+combo_preview.h,vc(0));
                    safe_rect(menu1, combo_preview.x+int(combo_preview.w*1.5),combo_preview.y, combo_preview.x+int(combo_preview.w*2.5),combo_preview.y+combo_preview.h,vc(15));
                    line(menu1, combo_preview.x+int(combo_preview.w*1.5),combo_preview.y, combo_preview.x+int(combo_preview.w*2.5),combo_preview.y+combo_preview.h,vc(15));
                    line(menu1, combo_preview.x+int(combo_preview.w*1.5),combo_preview.y+combo_preview.h, combo_preview.x+int(combo_preview.w*2.5),combo_preview.y,vc(15));
                }
            }
            
            if(!alias_list_mode())
            {
            
                textprintf_ex(menu1,pfont,combo_preview.x+int(combo_preview.w*2.5)+6,combo_preview.y+2,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"Cycle: %d",NextCombo);
                textprintf_ex(menu1,pfont,combo_preview.x+int(combo_preview.w*2.5)+6,combo_preview.y+11,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"CSet: %d",NextCSet);
                char buf[17];
                int offs = 8;
                strncpy(buf,zq_combo_type_name(NextCombo),16);
                
                if(strlen(zq_combo_type_name(NextCombo)) > 15)
                {
                    buf[15]='.';
                    buf[14]='.';
                    offs = 5;
                }
                
                buf[16]='\0';
                textprintf_ex(menu1,pfont,combo_preview.x+int(combo_preview.w*2.5)+6,combo_preview.y+20,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%s",buf);
            }
            
        }
        else
        {
            put_combo(menu1,combo_preview.x,combo_preview.y,(draw_mode==dm_alias)?combo_aliases[combo_apos].combos[0]:(draw_mode==dm_cpool||draw_mode==dm_auto)?cpool_preview_combo(NULL):Combo,(draw_mode==dm_alias)?wrap(combo_aliases[combo_apos].csets[0]+alias_cset_mod, 0, zq_last_cset()):(draw_mode==dm_cpool||draw_mode==dm_auto)?cpool_preview_cset():CSet,Flags&(cFLAGS|cWALK),0);
        }
    }
    
    if(flags&rMENU)
    {
        drawpanel(is_large?-1:menutype);
        set_clip_rect(menu1,0,0,zq_screen_w-1,zq_screen_h-1);
    }
    
    if(flags&rFAVORITES)
    {
        if(is_large && favorites_newer_panel())
            draw_favorites();
        else if(is_large)
        {
            jwin_draw_frame(menu1,favorites_window.x,favorites_window.y,favorites_window.w,favorites_window.h, FR_WIN);
            rectfill(menu1,favorites_window.x+2,favorites_window.y+2,favorites_window.x+favorites_window.w-3,favorites_window.y+favorites_window.h-3,jwin_pal[jcBOX]);
            jwin_draw_frame(menu1,favorites_list.x-2,favorites_list.y-2,(favorites_list.w<<4)+4,(favorites_list.h<<4)+4, FR_DEEP);
            rectfill(menu1,favorites_list.x,favorites_list.y,favorites_list.x+(favorites_list.w<<4)-1,favorites_list.y+(favorites_list.h<<4)-1,jwin_pal[jcBOXFG]);
            textprintf_ex(menu1,font,favorites_list.x-2,favorites_list.y-11,jwin_pal[jcBOXFG],-1,"Favorite Combos");
            
            if(draw_mode!=dm_alias)
            {
                for(int i=0; i<(favorites_list.w*favorites_list.h); i++)
                {
                    if(favorite_combos[i]==-1)
                    {
                        if(InvalidStatic)
                        {
                            for(int dy=0; dy<16; dy++)
                            {
                                for(int dx=0; dx<16; dx++)
                                {
                                    menu1->line[(i/favorites_list.w)*16+favorites_list.y+dy][(i%favorites_list.w)*16+favorites_list.x+dx]=vc((((rand()%100)/50)?0:8)+(((rand()%100)/50)?0:7));
                                }
                            }
                        }
                        else
                        {
                            rectfill(menu1, (i%favorites_list.w)*16+favorites_list.x, (i/favorites_list.w)*16+favorites_list.y, (i%favorites_list.w)*16+favorites_list.x+15, (i/favorites_list.w)*16+favorites_list.y+15, vc(0));
                            safe_rect(menu1, (i%favorites_list.w)*16+favorites_list.x, (i/favorites_list.w)*16+favorites_list.y, (i%favorites_list.w)*16+favorites_list.x+15, (i/favorites_list.w)*16+favorites_list.y+15, vc(15));
                            line(menu1, (i%favorites_list.w)*16+favorites_list.x, (i/favorites_list.w)*16+favorites_list.y, (i%favorites_list.w)*16+favorites_list.x+15, (i/favorites_list.w)*16+favorites_list.y+15, vc(15));
                            line(menu1, (i%favorites_list.w)*16+favorites_list.x, (i/favorites_list.w)*16+favorites_list.y+15, (i%favorites_list.w)*16+favorites_list.x+15, (i/favorites_list.w)*16+favorites_list.y, vc(15));
                        }
                    }
                    else
                    {
                        put_combo(menu1,(i%favorites_list.w)*16+favorites_list.x,(i/favorites_list.w)*16+favorites_list.y,favorite_combos[i],CSet,Flags&(cFLAGS|cWALK),0);
                    }
                }
            }
            else
            {
                for(int i=0; i<(favorites_list.w*favorites_list.h); i++)
                {
                    if(favorite_comboaliases[i]==-1)
                    {
                        if(InvalidStatic)
                        {
                            for(int dy=0; dy<16; dy++)
                            {
                                for(int dx=0; dx<16; dx++)
                                {
                                    menu1->line[(i/favorites_list.w)*16+favorites_list.y+dy][(i%favorites_list.w)*16+favorites_list.x+dx]=vc((((rand()%100)/50)?0:8)+(((rand()%100)/50)?0:7));
                                }
                            }
                        }
                        else
                        {
                            rectfill(menu1, (i%favorites_list.w)*16+favorites_list.x, (i/favorites_list.w)*16+favorites_list.y, (i%favorites_list.w)*16+favorites_list.x+15, (i/favorites_list.w)*16+favorites_list.y+15, vc(0));
                            safe_rect(menu1, (i%favorites_list.w)*16+favorites_list.x, (i/favorites_list.w)*16+favorites_list.y, (i%favorites_list.w)*16+favorites_list.x+15, (i/favorites_list.w)*16+favorites_list.y+15, vc(15));
                            line(menu1, (i%favorites_list.w)*16+favorites_list.x, (i/favorites_list.w)*16+favorites_list.y, (i%favorites_list.w)*16+favorites_list.x+15, (i/favorites_list.w)*16+favorites_list.y+15, vc(15));
                            line(menu1, (i%favorites_list.w)*16+favorites_list.x, (i/favorites_list.w)*16+favorites_list.y+15, (i%favorites_list.w)*16+favorites_list.x+15, (i/favorites_list.w)*16+favorites_list.y, vc(15));
                        }
                    }
                    else
                    {
                        draw_combo_alias_thumbnail(menu1, &combo_aliases[favorite_comboaliases[i]], (i%favorites_list.w)*16+favorites_list.x,(i/favorites_list.w)*16+favorites_list.y,1);
                    }
                }
            }
        }
    }
    
    if(flags&rCOMMANDS)
    {
        if(is_large)
        {
            jwin_draw_frame(menu1,commands_window.x,commands_window.y,commands_window.w,commands_window.h, FR_WIN);
            rectfill(menu1,commands_window.x+2,commands_window.y+2,commands_window.x+commands_window.w-3,commands_window.y+commands_window.h-3,jwin_pal[jcBOX]);
            jwin_draw_frame(menu1,commands_list.x-2,commands_list.y-2,(commands_list.w*command_buttonwidth)+4,(commands_list.h*command_buttonheight)+4, FR_DEEP);
            rectfill(menu1,commands_list.x,commands_list.y,commands_list.x+(commands_list.w*command_buttonwidth)-1,commands_list.y+(commands_list.h*command_buttonheight)-1,jwin_pal[jcBOXFG]);
            
            if(!zq_ui_has_modes() || !zq_ui_compact())
                textprintf_ex(menu1,font,commands_list.x-2,commands_list.y-14,jwin_pal[jcBOXFG],-1,"Favorite Commands");
                
            draw_command_buttons();
            const CommandPlaces cp=command_places();
            FONT *tfont=font;
            font=pfont;
            
            for(int cmd=0; cmd<cp.columns*cp.rows && cmd<MAXFAVORITECOMMANDS; ++cmd)
            {
                int fav_flags=0;
                const char *fav_name=favorite_look(cmd,&fav_flags);
                draw_text_button(menu1,
                                 cmd%cp.columns*cp.w+cp.x,
                                 cmd/cp.columns*cp.h+cp.y,
                                 cp.w,
                                 cp.h,
                                 fav_name,
                                 vc(1),
                                 vc(14),
                                 fav_flags,
                                 true);
            }
            
            font=tfont;
        }
    }
    
    if(is_large) // Layer panels
    {
        jwin_draw_frame(menu1,layer_panel.x-2,layer_panel.y,layer_panel.w+2,layer_panel.h,FR_DEEP);
        rectfill(menu1,layer_panel.x+2,layer_panel.y+2,layer_panel.x+layer_panel.w-3,layer_panel.y+layer_panel.h-3,jwin_pal[jcBOX]);
        
        bool groundlayers = false;
        bool overheadlayers = false;
        bool flyinglayers = false;
        
        for(int i=0; i<=6; ++i)
        {
            char tbuf[15];
            
            if(i>0 && Map.CurrScr()->layermap[i-1])
            {
                if(i<3) groundlayers = true;
                else if(i<5) overheadlayers = true;
                else if(i<7) flyinglayers = true;
                
                sprintf(tbuf, "%s%d (%d:%02X)", (i==2 && Map.CurrScr()->flags7&fLAYER2BG) || (i==3 && Map.CurrScr()->flags7&fLAYER3BG) ? "-":"", i, Map.CurrScr()->layermap[i-1], Map.CurrScr()->layerscreen[i-1]);
            }
            else
            {
                sprintf(tbuf, "%s%d", (i==2 && Map.CurrScr()->flags7&fLAYER2BG) || (i==3 && Map.CurrScr()->flags7&fLAYER3BG) ? "-":"", i);
            }
            
            int rx = (i * (layerpanel_buttonwidth+23)) + layer_panel.x+6;
            int ry = layer_panel_button_y();
            draw_text_button(menu1, rx,ry, layerpanel_buttonwidth, layerpanel_buttonheight, tbuf,vc(1),vc(14), CurrentLayer==i? D_SELECTED : (!Map.CurrScr()->layermap[i-1] && i>0) ? D_DISABLED : 0,true);
            draw_checkbox(menu1,rx+layerpanel_buttonwidth+4,ry+2,vc(1),vc(14), LayerMaskInt[i]!=0);
            
            // Draw the group divider
            if(i==3 || i==5)
            {
                _allegro_vline(menu1, rx-4, layer_panel.y+3, layer_panel.y+layer_panel.h-4, jwin_pal[jcLIGHT]);
                _allegro_vline(menu1, rx-5, layer_panel.y+3, layer_panel.y+layer_panel.h-4, jwin_pal[jcMEDDARK]);
            }
        }
        
        // (a panel too low for the group names shows only the buttons)
        if(layer_panel.h < 40)
            ;
        else if(groundlayers)
            textprintf_ex(menu1,font,layer_panel.x+60,layer_panel.y+4,jwin_pal[jcBOXFG],-1,"Ground (Walkable) Layers");
        else
            textprintf_disabled(menu1,font,layer_panel.x+60,layer_panel.y+4,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Ground (Walkable) Layers");
            
        if(layer_panel.h < 40)
            ;
        else if(overheadlayers)
            textprintf_ex(menu1,font,layer_panel.x+268,layer_panel.y+4,jwin_pal[jcBOXFG],-1,"Overhead Layers (Ground)");
        else
            textprintf_disabled(menu1,font,layer_panel.x+268,layer_panel.y+4,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Overhead Layers (Ground)");
            
        if(layer_panel.h < 40)
            ;
        else if(flyinglayers)
            textprintf_ex(menu1,font,layer_panel.x+434,layer_panel.y+4,jwin_pal[jcBOXFG],-1,"Overhead Layers (Flying)");
        else
            textprintf_disabled(menu1,font,layer_panel.x+434,layer_panel.y+4,jwin_pal[jcLIGHT],jwin_pal[jcMEDDARK],"Overhead Layers (Flying)");
            
        //font=tfont;
    }
    
    //} //if(true)
    if(zq_showpal)
    {
        for(int i=0; i<256; i++)
        {
            rectfill(menu1,((i&15)<<2)+256,((i>>4)<<2)+176,((i&15)<<2)+259,((i>>4)<<2)+179,i);
        }
    }
    
    if(ShowFPS)
    {
        textprintf_shadowed_ex(menu1,is_large?lfont:sfont,0,prv_mode?32:16,vc(15),vc(0),info_bg(),"FPS:%-3d",lastfps);
    }
    
    if(prv_mode)
    {
        textout_shadowed_ex(menu1,sfont,"Preview Mode",0,16,vc(15),vc(0),info_bg());
        
        if(prv_twon)
        {
            textprintf_shadowed_ex(menu1,sfont,0,24,vc(15),vc(0),info_bg(),"T Warp=%d tics", Map.get_prvtime());
        }
        
        do_previewtext();
        
    }
    
    if(ShowFFScripts && !prv_mode)
    {
        int ypos = ShowFPS ? 28 : 18;
        
        for(int i=0; i< Map.CurrScr()->ffc_count(); i++)
            if(Map.CurrScr()->ffscript[i] && Map.CurrScr()->ffdata[i])
            {
                textout_shadowed_ex(menu1,is_large ? lfont_l : font, ffcmap[Map.CurrScr()->ffscript[i]-1].second.c_str(),2,ypos,vc(showxypos_ffc==i ? 14 : 15),vc(0),info_bg());
                ypos+=16;
            }
    }
    
    // Show Errors & Details
    //This includes the presence of: Screen State Carryover, Timed Warp, Maze Path, the 'Sideview Gravity', 'Invisible Link',
    //'Save Screen', 'Continue Here' and 'Treat As..' Screen Flags,
    // the String, every Room Type and Catch All, and all four Tile and Side Warps.
    if(is_large && !prv_mode && ShowInfo)
    {
        int i=0;
        char buf[2048];
        
        // Start with general information
        if(Map.CurrScr()->flags3&fINVISLINK)
        {
            sprintf(buf,"Invisible Link");
            show_screen_error(buf,i++,vc(15));
        }
        
        if(Map.getLayerTargetMap() > 0)
        {
		Map.setlayertarget(); //Now the text does not carry over when changing maps, but shifting back, it does not **re-appear** until you change screens.
                //It was also required to set some updates in onDecMap and onIncMap. #
		//This fixes Screen Info not displaying properly when changing maps. -Z 
		//Needed to refresh the screen info. -Z ( 26th March, 2019 )
		int m = Map.getLayerTargetMultiple();
            sprintf(buf,"Used as a layer by screen %d:%02X",Map.getLayerTargetMap(),Map.getLayerTargetScr());
            char buf2[16];
            
            if(m>0)
            {
                sprintf(buf2," and %d other%s",m,m>1?"s":"");
                strcat(buf,buf2);
            }
            
            show_screen_error(buf,i++,vc(15));
        }
        
        if(Map.CurrScr()->nextmap)
        {
            sprintf(buf,"Screen State carries over to %d:%02X",Map.CurrScr()->nextmap,Map.CurrScr()->nextscr);
            show_screen_error(buf,i++,vc(15));
        }
        
        if(Map.CurrScr()->timedwarptics)
        {
            sprintf(buf,"%s%sTimed Warp: %s",(Map.CurrScr()->flags4&fTIMEDDIRECT)?"Direct ":"",(Map.CurrScr()->flags5&fRANDOMTIMEDWARP)?"Random ":"",ticksstr(Map.CurrScr()->timedwarptics));
            show_screen_error(buf,i++,vc(15));
        }
        
        if(Map.CurrScr()->flags&fMAZE)
        {
            sprintf(buf,"Maze Path: %s (Exit %s)",pathstr(Map.CurrScr()->path),dirstr[Map.CurrScr()->exitdir]);
            show_screen_error(buf,i++,vc(15));
        }
        
        bool continuescreen = false, savecombo = false;
        
        if(Map.CurrScr()->flags4&fAUTOSAVE)
        {
            sprintf(buf,"Automatic Save%s Screen", (Map.CurrScr()->flags6&fCONTINUEHERE) ? "-Continue":"");
            show_screen_error(buf,i++,vc(15));
            continuescreen = ((Map.CurrScr()->flags6&fCONTINUEHERE)!=0);
            savecombo = true;
        }
        else if(Map.CurrScr()->flags6&fCONTINUEHERE)
        {
            sprintf(buf,"Continue Screen");
            show_screen_error(buf,i++,vc(15));
            continuescreen = true;
        }
        
        if(Map.CurrScr()->flags7&fSIDEVIEW)
        {
            sprintf(buf,"Sideview Gravity");
            show_screen_error(buf,i++,vc(15));
        }
        
        if(Map.CurrScr()->flags6 & (fCAVEROOM|fDUNGEONROOM))
        {
            sprintf(buf,"Treat As %s%s Screen", (Map.CurrScr()->flags6&fCAVEROOM) ? "Interior":"NES Dungeon",
                    (Map.CurrScr()->flags6 & (fCAVEROOM|fDUNGEONROOM)) == (fCAVEROOM|fDUNGEONROOM) ? " or NES Dungeon":"");
            show_screen_error(buf,i++,vc(15));
        }
        
        if(Map.CurrScr()->oceansfx != 0)
        {
            sprintf(buf,"Ambient Sound: %s",sfx_string[Map.CurrScr()->oceansfx]);
            show_screen_error(buf,i++,vc(15));
        }
        
        if(Map.CurrScr()->bosssfx != 0)
        {
            sprintf(buf,"Boss Roar Sound: %s",sfx_string[Map.CurrScr()->bosssfx]);
            show_screen_error(buf,i++,vc(15));
        }
        
        if(Map.CurrScr()->str)
        {
            strncpy(buf,MsgString(Map.CurrScr()->str, true, false),72);
            buf[72] = '\0';
            char shortbuf[72];
            strip_extra_spaces(buf);
            shorten_string(shortbuf, buf, lfont_l, 72, 280);
            sprintf(buf,"String %s",shortbuf);
            show_screen_error(buf,i++,vc(15));
        }
        
        if((Map.CurrScr()->flags&fWHISTLE) || (Map.CurrScr()->flags7&fWHISTLEWATER))
        {
            sprintf(buf,"Whistle ->%s%s%s",(Map.CurrScr()->flags&fWHISTLE)?" Stairs":"",
                    (Map.CurrScr()->flags&fWHISTLE && Map.CurrScr()->flags7&fWHISTLEWATER)?", ":"",
                    (Map.CurrScr()->flags7&fWHISTLEWATER)?"Dry Lake":"");
            show_screen_error(buf,i++,vc(15));
        }
        
        switch(Map.CurrScr()->room)
        {
        case rSP_ITEM:
            sprintf(buf,"Special Item is %s",zq_item_name(Map.CurrScr()->catchall).c_str());
            show_screen_error(buf,i++, vc(15));
            break;
            
        case rINFO:
        {
            int shop = Map.CurrScr()->catchall;
            sprintf(buf,"Pay For Info: -%d, -%d, -%d",
                    misc.info[shop].price[0],misc.info[shop].price[1],misc.info[shop].price[2]);
            show_screen_error(buf,i++, vc(15));
        }
        break;
        
        case rMONEY:
            sprintf(buf,"Secret Money: %d Rupees",Map.CurrScr()->catchall);
            show_screen_error(buf,i++, vc(15));
            break;
            
        case rGAMBLE:
            show_screen_error("Gamble Room",i++, vc(15));
            break;
            
        case rREPAIR:
            sprintf(buf,"Door Repair: -%d Rupees",Map.CurrScr()->catchall);
            show_screen_error(buf,i++, vc(15));
            break;
            
        case rRP_HC:
            sprintf(buf,"Take %s or %s", item_string[iRPotion], item_string[iHeartC]);
            show_screen_error(buf,i++, vc(15));
            break;
            
        case rGRUMBLE:
            show_screen_error("Feed the Goriya",i++, vc(15));
            break;
            
        case rTRIFORCE:
            show_screen_error("Level 9 Entrance",i++, vc(15));
            break;
            
        case rP_SHOP:
        case rSHOP:
        {
            int shop = Map.CurrScr()->catchall;
            sprintf(buf,"%sShop: ",
                    Map.CurrScr()->room==rP_SHOP ? "Potion ":"");
                    
            for(int j=0; j<3; j++) if(misc.shop[shop].item[j]>0)  // Print the 3 items and prices
                {
                    strcat(buf,item_string[misc.shop[shop].item[j]]);
                    strcat(buf,":");
                    char pricebuf[4];
                    sprintf(pricebuf,"%d",misc.shop[shop].price[j]);
                    strcat(buf,pricebuf);
                    
                    if(j<2 && misc.shop[shop].item[j+1]>0) strcat(buf,", ");
                }
                
            show_screen_error(buf,i++, vc(15));
        }
        break;
        
        case rTAKEONE:
        {
            int shop = Map.CurrScr()->catchall;
            sprintf(buf,"Take Only One: %s%s%s%s%s",
                    misc.shop[shop].item[0]<1?"":item_string[misc.shop[shop].item[0]],misc.shop[shop].item[0]>0?", ":"",
                    misc.shop[shop].item[1]<1?"":item_string[misc.shop[shop].item[1]],(misc.shop[shop].item[1]>0&&misc.shop[shop].item[2]>0)?", ":"",
                    misc.shop[shop].item[2]<1?"":item_string[misc.shop[shop].item[2]]);
            show_screen_error(buf,i++, vc(15));
        }
        break;
        
        case rBOMBS:
            sprintf(buf,"More Bombs: -%d Rupees",Map.CurrScr()->catchall);
            show_screen_error(buf,i++, vc(15));
            break;
            
        case rARROWS:
            sprintf(buf,"More Arrows: -%d Rupees",Map.CurrScr()->catchall);
            show_screen_error(buf,i++, vc(15));
            break;
            
        case rSWINDLE:
            sprintf(buf,"Leave Life or %d Rupees",Map.CurrScr()->catchall);
            show_screen_error(buf,i++, vc(15));
            break;
            
        case r10RUPIES:
            show_screen_error("10 Rupees",i++, vc(15));
            break;
            
        case rGANON:
            show_screen_error("Ganon Room",i++, vc(15));
            break;
            
        case rZELDA:
            show_screen_error("Zelda Room",i++, vc(15));
            break;
            
        case rMUPGRADE:
            show_screen_error("1/2 Magic Upgrade",i++, vc(15));
            break;
            
        case rLEARNSLASH:
            show_screen_error("Learn Slash",i++, vc(15));
            break;
            
        case rWARP:
            sprintf(buf,"3-Stair Warp: Warp Ring %d",Map.CurrScr()->catchall);
            show_screen_error(buf,i++, vc(15));
            break;
        }
        
        bool undercombo = false, warpa = false, warpb = false, warpc = false, warpd = false, warpr = false;
        
        for(int c=0; c<176+128+1+Map.CurrScr()->ffc_count(); ++c)
        {
            // Checks both combos, secret combos, undercombos and FFCs
//Fixme:
            int ctype =
                combobuf[vbound(
                             (c>=305 ? Map.CurrScr()->ffdata[c-305] :
                              c>=304 ? Map.CurrScr()->undercombo :
                              c>=176 ? Map.CurrScr()->secretcombo[c-176] :
                              Map.CurrScr()->data.empty() ? 0 : // Sanity check: does room combo data exist?
                              Map.CurrScr()->data[c]
                             ), 0, MAXCOMBOS-1)].type;
                             
            if(!undercombo && integrityBoolUnderCombo(Map.CurrScr(),ctype))
            {
                undercombo = true;
                show_screen_error("Under Combo is combo 0",i++, vc(7));
            }
            
            // Tile Warp types
            switch(ctype)
            {
            case cSAVE:
            case cSAVE2:
                if(!savecombo)
                {
                    savecombo = true;
                    
                    if(integrityBoolSaveCombo(Map.CurrScr(),ctype))
                        show_screen_error("Save Screen",i++, vc(15));
                    else
                        show_screen_error("Save-Continue Screen",i++, vc(15));
                }
                
                break;
                
            case cSTAIRR:
            case cPITR:
            case cSWARPR:
                if(!warpr && (Map.CurrScr()->tilewarptype[0]==wtCAVE || Map.CurrScr()->tilewarptype[1]==wtCAVE ||
                              Map.CurrScr()->tilewarptype[2]==wtCAVE || Map.CurrScr()->tilewarptype[3]==wtCAVE))
                {
                    warpr = true;
                    show_screen_error("Random Tile Warp contains Cave/Item Cellar",i++, vc(7));
                }
                
                break;
                
            case cCAVED:
            case cPITD:
            case cSTAIRD:
            case cCAVE2D:
            case cSWIMWARPD:
            case cDIVEWARPD:
            case cSWARPD:
                if(!warpd)
                {
                    warpd = true;
                    tile_warp_notification(3,buf);
                    show_screen_error(buf,i++, vc(15));
                }
                
                break;
                
            case cCAVEC:
            case cPITC:
            case cSTAIRC:
            case cCAVE2C:
            case cSWIMWARPC:
            case cDIVEWARPC:
            case cSWARPC:
                if(!warpc)
                {
                    warpc = true;
                    tile_warp_notification(2,buf);
                    show_screen_error(buf,i++, vc(15));
                }
                
                break;
                
            case cCAVEB:
            case cPITB:
            case cSTAIRB:
            case cCAVE2B:
            case cSWIMWARPB:
            case cDIVEWARPB:
            case cSWARPB:
                if(!warpb)
                {
                    warpb = true;
                    tile_warp_notification(1,buf);
                    show_screen_error(buf,i++, vc(15));
                }
                
                break;
                
            case cCAVE:
            case cPIT:
            case cSTAIR:
            case cCAVE2:
            case cSWIMWARP:
            case cDIVEWARP:
            case cSWARPA:
                if(!warpa)
                {
                    warpa = true;
                    tile_warp_notification(0,buf);
                    show_screen_error(buf,i++, vc(15));
                }
                
                break;
            }
        }
        
        int sidewarpnotify = 0;
        
        if(Map.CurrScr()->flags2&wfUP)
        {
            side_warp_notification(Map.CurrScr()->sidewarpindex&3,0,buf);
            show_screen_error(buf,i++, vc(15));
            sidewarpnotify|=(1<<(Map.CurrScr()->sidewarpindex&3));
        }
        
        if(Map.CurrScr()->flags2&wfDOWN)
        {
            side_warp_notification((Map.CurrScr()->sidewarpindex>>2)&3,1,buf);
            show_screen_error(buf,i++, vc(15));
            sidewarpnotify|=(1<<((Map.CurrScr()->sidewarpindex>>2)&3));
        }
        
        if(Map.CurrScr()->flags2&wfLEFT)
        {
            side_warp_notification((Map.CurrScr()->sidewarpindex>>4)&3,2,buf);
            show_screen_error(buf,i++, vc(15));
            sidewarpnotify|=(1<<((Map.CurrScr()->sidewarpindex>>4)&3));
        }
        
        if(Map.CurrScr()->flags2&wfRIGHT)
        {
            side_warp_notification((Map.CurrScr()->sidewarpindex>>6)&3,3,buf);
            show_screen_error(buf,i++, vc(15));
            sidewarpnotify|=(1<<((Map.CurrScr()->sidewarpindex>>6)&3));
        }
        
        if(!(sidewarpnotify&1) && Map.CurrScr()->timedwarptics)
        {
            side_warp_notification(0,4,buf); // Timed Warp
            show_screen_error(buf,i++, vc(15));
        }
        
        // Now for errors
        if((Map.CurrScr()->flags4&fSAVEROOM) && !savecombo) show_screen_error("Save Point->Continue Here, but no Save Point combo?",i++, vc(14));
        
        if(integrityBoolEnemiesItem(Map.CurrScr())) show_screen_error("Enemies->Item, but no enemies",i++, vc(7));
        
        if(integrityBoolEnemiesSecret(Map.CurrScr())) show_screen_error("Enemies->Secret, but no enemies",i++, vc(7));
        
        if(integrityBoolStringNoGuy(Map.CurrScr())) show_screen_error("String, but Guy is (none)",i++, vc(14));
        
        if(integrityBoolGuyNoString(Map.CurrScr())) show_screen_error("Non-Fairy Guy, but String is (none)",i++, vc(14));
        
        if(integrityBoolRoomNoGuy(Map.CurrScr())) show_screen_error("Guy is (none)",i++, vc(14));
        
        if(integrityBoolRoomNoString(Map.CurrScr())) show_screen_error("String is (none)",i++, vc(14));
        
        if(integrityBoolRoomNoGuyNoString(Map.CurrScr())) show_screen_error("Guy and String are (none)",i++, vc(14));
    }
    
    if(!is_large)
    {
        if(draw_mode!=dm_normal)
        {
            textout_shadowed_right_ex(menu1,sfont,dm_names[draw_mode],mapscreen_x+((16+(showedges?1:0))*16*mapscreensize)-1,mapscreen_y+((showedges?1:0)*16*mapscreensize),vc(15),vc(0),-1);
        }
    }
    
    draw_large_minimap(menu1);
    
    if((tooltip_timer>=tooltip_maxtimer)&&(tooltip_box.x>=0&&tooltip_box.y>=0))
    {
        zq_tooltip_frame(menu1);
        masked_blit(tooltipbmp, menu1, 0, 0, tooltip_box.x, tooltip_box.y, tooltip_box.w, tooltip_box.h);
    }
    
//  textprintf_ex(menu1,font,16, 200,vc(15),-1,"%d %d %d %d %d",tooltip_timer,tooltip_box.x,tooltip_box.y,tooltip_box.w,tooltip_box.h);

    scare_mouse();
    
    if(flags&rCLEAR)
    {
        blit(menu1,screen,0,0,0,0,zq_screen_w,zq_screen_h);
    }
    else
    {
        blit(menu1,screen,0,16,0,16,zq_screen_w,zq_screen_h-16);
        size_and_pos left;
        const char *text;
        left.x=combolist_window.x-64;
        
        for(int b=lbCOMPACT; b<=lbZOOM_OUT; ++b)
            layout_button(b,left,text);
            
        blit(menu1,screen,left.x,0,left.x,0,zq_screen_w-left.x,16);
        
        if(flags&rCOMBO)
        {
            blit(menu1,screen,combo_preview.x,combo_preview.y,combo_preview.x,combo_preview.y,combo_preview.w,combo_preview.h);
        }
    }
    
    ComboBrushPause=0;
    
    unscare_mouse();
    SCRFIX();
}
