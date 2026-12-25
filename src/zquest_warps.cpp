//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  zquest_warps.cpp
//
//  Warps, paths, mazes, warp rings, shops, info and item drop sets.
//  (part of zquest.cpp until X.18)
//
//--------------------------------------------------------

#include "zquest_local.h"

/*******************************/
/**********  onWarp  ***********/
/*******************************/

const char *warptypelist(int index, int *list_size)
{
    if(index>=0)
    {
        if(index>=MAXWARPTYPES)
            index=MAXWARPTYPES-1;
            
        return warptype_string[index];
    }
    
    *list_size=MAXWARPTYPES;
    //  *list_size=6;
    return NULL;
}

const char *warpeffectlist(int index, int *list_size)
{
    if(index>=0)
    {
        if(index>=MAXWARPEFFECTS)
            index=MAXWARPEFFECTS-1;
            
        return warpeffect_string[index];
    }
    
    *list_size=MAXWARPEFFECTS;
    return NULL;
}

//int warpdmapxy[6] = {188,131,188,111,188,120};
//int warpdmapxy[6] = {188-68,131-93,188-68,111-93,188-68,120-93};
int warpdmapxy[6] = {150,38,150,18,150,27};
//int warpdmapxy[6] = {2,25,0,17,36,17};

static int warp1_list[] =
{
    2,3,4,5,6,7,8,9,10,11,12,13,53,54,63,67,-1
};

static int warp2_list[] =
{
    17,18,19,20,21,22,23,24,25,26,27,28,55,56,64,68,-1
};

static int warp3_list[] =
{
    29,30,31,32,33,34,35,36,37,38,39,40,57,58,65,69,-1
};

static int warp4_list[] =
{
    41,42,43,44,45,46,47,48,49,50,51,52,59,60,66,70,-1
};

static TABPANEL warp_tabs[] =
{
    // (text)
    { (char *)"A",     D_SELECTED, warp1_list, 0, NULL },
    { (char *)"B",     0,          warp2_list, 0, NULL },
    { (char *)"C",     0,          warp3_list, 0, NULL },
    { (char *)"D",     0,          warp4_list, 0, NULL },
    { NULL,            0,          NULL,       0, NULL }
};

int onTileWarpIndex(int index)
{
    int i=-1;
    
    while(warp_tabs[++i].text != NULL)
        warp_tabs[i].flags = (i==index ? D_SELECTED : 0);
        
    onTileWarp();
    return D_O_K;
}

static char warpr_buf[10];
const char *warprlist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,3);
        sprintf(warpr_buf,"%c",index+0x41);
        return warpr_buf;
    }
    
    *list_size=4;
    return NULL;
}

int d_wflag_proc(int msg,DIALOG *d,int c);

static ListData warp_dlg_list(warptypelist, &font);
static ListData warp_ret_list(warprlist, &font);

int d_warpdestscrsel_proc(int msg,DIALOG *d,int)
{
    DIALOG *td=(DIALOG *)d->dp3;
    
    if(msg==MSG_CLICK)
    {
        bool is_overworld=((DMaps[td[d->d1].d1].type&dmfTYPE)==dmOVERW);
        int x_clip  = is_overworld?0x0F:0x07;
        int x_scale = is_overworld?2:3;
        
        while(gui_mouse_b())
        {
            int x = zc_min(zc_max(gui_mouse_x() - d->x,0)>>x_scale, x_clip);
            int y = zc_min((zc_max(gui_mouse_y() - d->y,0)<<2)&0xF0, 0x70);
//      if(x+y != d->d1)
            {
                custom_vsync();
                scare_mouse();
                sprintf((char *)td[d->d1+1].dp, "%02X", y+x);
                object_message(&td[d->d1+1], MSG_DRAW, 0);
                unscare_mouse();
                //if(zqwin_scale > 1)
                {
                    //stretch_blit(screen, hw_screen, 0, 0, screen->w, screen->h, 0, 0, hw_screen->w, hw_screen->h);
                }
                //else
                {
                    //blit(screen, hw_screen, 0, 0, 0, 0, screen->w, screen->h);
                }
            }
        }
    }
    
    return D_O_K;
}

DIALOG warp_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,             0,      0,    302,    188,    vc(14),                 vc(1),                   0,       D_EXIT,     0,             0,  NULL,                          NULL,   NULL              },
    { jwin_tab_proc,             6,     24,    290,    135,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) warp_tabs,            NULL, (void *)warp_dlg  },
    { jwin_text_proc,           61,     55,     40,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Type:",              NULL,   NULL              },
    { jwin_text_proc,           29,     73,     40,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "DMap:",              NULL,   NULL              },
    { jwin_text_proc,           28,     91,     64,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Screen:",         NULL,   NULL              },
    { jwin_text_proc,          146,     91,     64,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Triggers:",          NULL,   NULL              },
    { jwin_frame_proc,         164,    109,     30,     30,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,       0,          FR_ETCHED,     0,  NULL,                          NULL,   NULL              },
    // 7
    { jwin_droplist_proc,       91,     51,    193,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &warp_dlg_list,       NULL,   NULL              },
    { d_dropdmaplist_proc,      59,     69,    225,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &dmap_list,           NULL,   warpdmapxy        },
    { jwin_hexedit_proc,        77,     87,     24,     16,    vc(12),                 vc(1),                   0,       0,          2,             0,  NULL,                          NULL,   NULL              },
    // 10
    { d_wflag_proc,            170,    106,     18,      8,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { d_wflag_proc,            170,    134,     18,      8,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { d_wflag_proc,            161,    115,      8,     18,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { d_wflag_proc,            189,    115,      8,     18,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    // 14
    { jwin_button_proc,         61,    163,     41,     21,    vc(14),                 vc(1),                   'k',     D_EXIT,     0,             0, (void *) "O&K",                NULL,   NULL              },
    { jwin_button_proc,        121,    163,     41,     21,    vc(14),                 vc(1),                   'g',     D_EXIT,     0,             0, (void *) "&Go",                NULL,   NULL              },
    { jwin_button_proc,        181,    163,     61,     21,    vc(14),                 vc(1),                  27,       D_EXIT,     0,             0, (void *) "Cancel",             NULL,   NULL              },
    // 17
    { jwin_text_proc,           61,     55,     40,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Type:",              NULL,   NULL              },
    { jwin_text_proc,           29,     73,     40,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "DMap:",              NULL,   NULL              },
    { jwin_text_proc,           28,     91,     64,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Screen:",         NULL,   NULL              },
    { jwin_text_proc,          146,     91,     64,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Triggers:",          NULL,   NULL              },
    { jwin_frame_proc,         164,    109,     30,     30,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,       0,          FR_ETCHED,     0,  NULL,                          NULL,   NULL              },
    // 22
    { jwin_droplist_proc,       91,     51,    193,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &warp_dlg_list,       NULL,   NULL              },
    { d_dropdmaplist_proc,      59,     69,    225,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &dmap_list,           NULL,   warpdmapxy        },
    { jwin_hexedit_proc,        77,     87,     24,     16,    vc(12),                 vc(1),                   0,       0,          2,             0,  NULL,                          NULL,   NULL              },
    // 25
    { d_wflag_proc,            170,    106,     18,      8,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { d_wflag_proc,            170,    134,     18,      8,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { d_wflag_proc,            161,    115,      8,     18,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { d_wflag_proc,            189,    115,      8,     18,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    // 29
    { jwin_text_proc,           61,     55,     40,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Type:",              NULL,   NULL              },
    { jwin_text_proc,           29,     73,     40,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "DMap:",              NULL,   NULL              },
    { jwin_text_proc,           28,     91,     64,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Screen:",         NULL,   NULL              },
    { jwin_text_proc,          146,     91,     64,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Triggers:",          NULL,   NULL              },
    { jwin_frame_proc,         164,    109,     30,     30,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,       0,          FR_ETCHED,     0,  NULL,                          NULL,   NULL              },
    // 34
    { jwin_droplist_proc,       91,     51,    193,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &warp_dlg_list,       NULL,   NULL              },
    { d_dropdmaplist_proc,      59,     69,    225,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &dmap_list,           NULL,   warpdmapxy        },
    { jwin_hexedit_proc,        77,     87,     24,     16,    vc(12),                 vc(1),                   0,       0,          2,             0,  NULL,                          NULL,   NULL              },
    // 37
    { d_wflag_proc,            170,    106,     18,      8,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { d_wflag_proc,            170,    134,     18,      8,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { d_wflag_proc,            161,    115,      8,     18,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { d_wflag_proc,            189,    115,      8,     18,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    //41
    { jwin_text_proc,           61,     55,     40,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Type:",              NULL,   NULL              },
    { jwin_text_proc,           29,     73,     40,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "DMap:",              NULL,   NULL              },
    { jwin_text_proc,           28,     91,     64,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Screen:",         NULL,   NULL              },
    { jwin_text_proc,          146,     91,     64,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Triggers:",          NULL,   NULL              },
    { jwin_frame_proc,         164,    109,     30,     30,    jwin_pal[jcBOXFG],      jwin_pal[jcBOX],         0,       0,          FR_ETCHED,     0,  NULL,                          NULL,   NULL              },
    // 46
    { jwin_droplist_proc,       91,     51,    193,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &warp_dlg_list,       NULL,   NULL              },
    { d_dropdmaplist_proc,      59,     69,    225,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &dmap_list,           NULL,   warpdmapxy        },
    { jwin_hexedit_proc,        77,     87,     24,     16,    vc(12),                 vc(1),                   0,       0,          2,             0,  NULL,                          NULL,   NULL              },
    // 49
    { d_wflag_proc,            170,    106,     18,      8,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { d_wflag_proc,            170,    134,     18,      8,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { d_wflag_proc,            161,    115,      8,     18,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { d_wflag_proc,            189,    115,      8,     18,    vc(4),                  vc(0),                   0,       0,          1,             0,  NULL,                          NULL,   NULL              },
    { jwin_text_proc,           29,    123,    100,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Use Warp Return:",   NULL,   NULL              },
    { jwin_droplist_proc,       74,    133,     50,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &warp_ret_list,       NULL,   NULL              },
    { jwin_text_proc,           29,    123,    100,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Use Warp Return:",   NULL,   NULL              },
    { jwin_droplist_proc,       74,    133,     50,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &warp_ret_list,       NULL,   NULL              },
    { jwin_text_proc,           29,    123,    100,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Use Warp Return:",   NULL,   NULL              },
    { jwin_droplist_proc,       74,    133,     50,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &warp_ret_list,       NULL,   NULL              },
    { jwin_text_proc,           29,    123,    100,      8,    vc(14),                 vc(1),                   0,       0,          0,             0, (void *) "Use Warp Return:",   NULL,   NULL              },
    { jwin_droplist_proc,       74,    133,     50,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &warp_ret_list,       NULL,   NULL              },
    { d_keyboard_proc,           0,      0,      0,      0,    0,                      0,                       0,       0,          KEY_F1,        0, (void *) onHelp,               NULL,   NULL              },
    { d_timer_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    // 63
    { jwin_check_proc,        29,   107,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Combos Carry Over",            NULL,   NULL              },
    { jwin_check_proc,        29,   107,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Combos Carry Over",            NULL,   NULL              },
    { jwin_check_proc,        29,   107,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Combos Carry Over",            NULL,   NULL              },
    { jwin_check_proc,        29,   107,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Combos Carry Over",            NULL,   NULL              },
    // 67
    { d_warpdestscrsel_proc,   217,    114,     64,     32,    0,                      0,                       0,       0,          8,             0,  NULL,                          NULL, (void *)warp_dlg  },
    { d_warpdestscrsel_proc,   217,    114,     64,     32,    0,                      0,                       0,       0,         23,             0,  NULL,                          NULL, (void *)warp_dlg  },
    { d_warpdestscrsel_proc,   217,    114,     64,     32,    0,                      0,                       0,       0,         35,             0,  NULL,                          NULL, (void *)warp_dlg  },
    { d_warpdestscrsel_proc,   217,    114,     64,     32,    0,                      0,                       0,       0,         47,             0,  NULL,                          NULL, (void *)warp_dlg  },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { d_dummy_proc,              0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              },
    { NULL,                      0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                          NULL,   NULL              }
};

// Side warp flag procedure
int d_wflag_proc(int msg,DIALOG *d,int c)
{
    //these are here to bypass compiler warnings about unused arguments
    c=c;
    
    switch(msg)
    {
    case MSG_DRAW:
    {
        int c2=(d->flags&D_SELECTED)?d->fg:d->bg;
        
        /*if(!(d->d2&0x80))
          {
          c=d->bg;
          }*/
        if(d->d1==1)
        {
            jwin_draw_frame(screen,d->x,d->y,d->w,d->h, FR_DEEP);
            rectfill(screen,d->x+2, d->y+2, d->x+d->w-3, d->y+d->h-3,c2);
            
            if(d->flags&D_SELECTED)
            {
                int e=d->d2&3;
                
                if(d->w>d->h)
                    textprintf_centre_ex(screen,is_large ? lfont_l : font, d->x+(d->w/2),d->y,jwin_pal[jcBOXFG],-1,"%c",e+0x41);
                else
                    textprintf_centre_ex(screen,is_large ? lfont_l : font, d->x+(d->w/2),d->y+(d->h/2)-4,jwin_pal[jcBOXFG],-1,"%c",e+0x41);
            }
            
        }
        else
        {
            rectfill(screen,d->x, d->y, d->x+d->w-1, d->y+d->h-1,c2);
        }
    }
    break;
    
    case MSG_CLICK:
    {
        if(d->d1==1)
        {
            if(!(d->flags&D_SELECTED))
            {
                d->flags|=D_SELECTED;
                d->d2&=0x80;
                int g;
                
                if(d==&warp_dlg[10]||d==&warp_dlg[25]||d==&warp_dlg[37]||d==&warp_dlg[49]) g=0;
                else if(d==&warp_dlg[11]||d==&warp_dlg[26]||d==&warp_dlg[38]||d==&warp_dlg[50]) g=1;
                else if(d==&warp_dlg[12]||d==&warp_dlg[27]||d==&warp_dlg[39]||d==&warp_dlg[51]) g=2;
                else g=3;
                
                warp_dlg[10+g].flags = d->flags;
                warp_dlg[10+g].d2 = d->d2;
                warp_dlg[25+g].flags = d->flags;
                warp_dlg[25+g].d2 = d->d2;
                warp_dlg[37+g].flags = d->flags;
                warp_dlg[37+g].d2 = d->d2;
                warp_dlg[49+g].flags = d->flags;
                warp_dlg[49+g].d2 = d->d2;
            }
            else
            {
                if((d->d2&3)==3)
                {
                    d->flags^=D_SELECTED;
                    d->d2&=0x80;
                    int g;
                    
                    if(d==&warp_dlg[10]||d==&warp_dlg[25]||d==&warp_dlg[37]||d==&warp_dlg[49]) g=0;
                    else if(d==&warp_dlg[11]||d==&warp_dlg[26]||d==&warp_dlg[38]||d==&warp_dlg[50]) g=1;
                    else if(d==&warp_dlg[12]||d==&warp_dlg[27]||d==&warp_dlg[39]||d==&warp_dlg[51]) g=2;
                    else g=3;
                    
                    warp_dlg[10+g].flags = d->flags;
                    warp_dlg[10+g].d2 = d->d2;
                    warp_dlg[25+g].flags = d->flags;
                    warp_dlg[25+g].d2 = d->d2;
                    warp_dlg[37+g].flags = d->flags;
                    warp_dlg[37+g].d2 = d->d2;
                    warp_dlg[49+g].flags = d->flags;
                    warp_dlg[49+g].d2 = d->d2;
                }
                else
                {
                    int f=d->d2&3;
                    d->d2&=0x80;
                    f++;
                    d->d2|=f;
                    int g;
                    
                    if(d==&warp_dlg[10]||d==&warp_dlg[25]||d==&warp_dlg[37]||d==&warp_dlg[49]) g=0;
                    else if(d==&warp_dlg[11]||d==&warp_dlg[26]||d==&warp_dlg[38]||d==&warp_dlg[50]) g=1;
                    else if(d==&warp_dlg[12]||d==&warp_dlg[27]||d==&warp_dlg[39]||d==&warp_dlg[51]) g=2;
                    else g=3;
                    
                    warp_dlg[10+g].flags = d->flags;
                    warp_dlg[10+g].d2 = d->d2;
                    warp_dlg[25+g].flags = d->flags;
                    warp_dlg[25+g].d2 = d->d2;
                    warp_dlg[37+g].flags = d->flags;
                    warp_dlg[37+g].d2 = d->d2;
                    warp_dlg[49+g].flags = d->flags;
                    warp_dlg[49+g].d2 = d->d2;
                }
            }
        }
        else
        {
            d->flags^=D_SELECTED;
        }
        
        int c2=(d->flags&D_SELECTED)?d->fg:d->bg;
        scare_mouse();
        
        if(d->d1==1)
        {
            jwin_draw_frame(screen,d->x,d->y,d->w,d->h, FR_DEEP);
            rectfill(screen,d->x+2, d->y+2, d->x+d->w-3, d->y+d->h-3,c2);
            
            if(d->flags&D_SELECTED)
            {
                int e=d->d2&3;
                
                if(d->w>d->h)
                    textprintf_centre_ex(screen,is_large? lfont_l: font,d->x+(d->w/2),d->y,jwin_pal[jcBOXFG],-1,"%c",e+0x41);
                else
                    textprintf_centre_ex(screen,is_large? lfont_l: font,d->x+(d->w/2),d->y+(d->h/2)-4,jwin_pal[jcBOXFG],-1,"%c",e+0x41);
            }
        }
        else
        {
            rectfill(screen,d->x, d->y, d->x+d->w-1, d->y+d->h-1,c2);
        }
        
        unscare_mouse();
        
        while(gui_mouse_b())
        {
            /* do nothing */
        }
    }
    break;
    }
    
    return D_O_K;
}

#if 0
static int north_side_warp_list[] =
{
    // dialog control number
    15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, -1
};

static int south_side_warp_list[] =
{
    // dialog control number
    80, -1
};

static int west_side_warp_list[] =
{
    // dialog control number
    80, -1
};

static int east_side_warp_list[] =
{
    // dialog control number
    80, -1
};

static int wind_warp_1_list[] =
{
    // dialog control number
    80, -1
};

static int wind_warp_2_list[] =
{
    // dialog control number
    80, -1
};

static int wind_warp_3_list[] =
{
    // dialog control number
    80, -1
};

static int wind_warp_4_list[] =
{
    // dialog control number
    80, -1
};

static int wind_warp_5_list[] =
{
    // dialog control number
    80, -1
};

static int wind_warp_6_list[] =
{
    // dialog control number
    80, -1
};

static int wind_warp_7_list[] =
{
    // dialog control number
    80, -1
};

static int wind_warp_8_list[] =
{
    // dialog control number
    80, -1
};

static int wind_warp_9_list[] =
{
    // dialog control number
    80, -1
};


static int tile_warp_list[] =
{
    // dialog control number
    80, -1
};

static int side_warp_list[] =
{
    // dialog control number
    6, -1
};

static int item_warp_list[] =
{
    // dialog control number
    80, -1
};

static int wind_warp_list[] =
{
    // dialog control number
    7, -1
};

static int special_warp_list[] =
{
    // dialog control number
    80, -1
};

static int timed_warp_list[] =
{
    // dialog control number
    80, -1
};


#endif

int d_dmapscrsel_proc(int msg,DIALOG *d,int c)
{
    //these are here to bypass compiler warnings about unused arguments
    c=c;
    
    int ret = D_O_K;
    
    switch(msg)
    {
    case MSG_CLICK:
        sprintf((char*)((d+2)->dp),"%X%X",vbound((gui_mouse_y()-d->y)/4,0,7),vbound((gui_mouse_x()-d->x)/(((DMaps[(d-1)->d1].type&dmfTYPE)==1)?4:8),0,(((DMaps[(d-1)->d1].type&dmfTYPE)==1)?15:7)));
        object_message(d+2, MSG_DRAW, 0);
        break;
    }
    
    return ret;
}

int warpdestsel_x=-1;
int warpdestsel_y=-1;
int warpdestmap=-1;
int warpdestscr=-1;

int d_warpdestsel_proc(int msg,DIALOG *d,int c)
{
    //these are here to bypass compiler warnings about unused arguments
    c=c;
    
    int ret=D_O_K;
    static BITMAP *bmp=create_bitmap_ex(8,256,176);
    static bool inrect=false;
    static bool mousedown=false;
    
    switch(msg)
    {
    case MSG_START:
        loadlvlpal(Map.AbsoluteScr(warpdestmap,warpdestscr)->color);
        rebuild_trans_table();
        break;
        
    case MSG_DRAW:
    {
        scare_mouse();
        jwin_draw_frame(screen, d->x, d->y, d->w, d->h, FR_DEEP);
        
        if(AnimationOn||CycleOn)
        {
            if(AnimationOn)
            {
                animate_combos();
            }
            
            if(CycleOn)
            {
                cycle_palette();
            }
        }
        
        animate_coords();
        Map.draw(bmp, 0, 0, 0, warpdestmap, warpdestscr);
        blit(icon_bmp[ICON_BMP_WARPDEST][coord_frame], bmp, 0, 0, Map.AbsoluteScr(warpdestmap,warpdestscr)->warparrivalx, Map.AbsoluteScr(warpdestmap,warpdestscr)->warparrivaly, 16, 16);
        int px2=((gui_mouse_x()-d->x-2)&0xF8);
        int py2=((gui_mouse_y()-d->y-2)&0xF8);
        
        if(isinRect(gui_mouse_x(), gui_mouse_y(), d->x+2,d->y+2,d->x+256+1,d->y+176+1))
        {
            if(gui_mouse_b())
            {
                if(!mousedown||!inrect)
                {
                    set_mouse_sprite(mouse_bmp[MOUSE_BMP_BLANK][0]);
                    zq_set_mouse_range(d->x+2, d->y+2, d->x+256+1, d->y+176+1);
                }
                
                rect(bmp, px2, py2, px2+15, py2+15, vc(15));
                warpdestsel_x=px2;
                warpdestsel_y=py2;
                mousedown=true;
            }
            else
            {
                if(mousedown||!inrect)
                {
                    zq_set_mouse_range(0,0,zq_screen_w-1,zq_screen_h-1);
                    set_mouse_sprite(mouse_bmp[MOUSE_BMP_POINT_BOX][0]);
                }
                
                mousedown=false;
            }
            
            inrect=true;
        }
        else
        {
            set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
            inrect=false;
        }
        
        blit(bmp, screen, 0, 0, d->x+2, d->y+2, 256, 176);
        unscare_mouse();
    }
    break;
    
    case MSG_VSYNC:
        d->flags|=D_DIRTY;
        break;
        
    case MSG_END:
        loadlvlpal(Map.CurrScr()->color);
        rebuild_trans_table();
        break;
    }
    
    return ret;
}

int d_vsync_proc(int msg,DIALOG *d,int c)
{
    //these are here to bypass compiler warnings about unused arguments
    d=d;
    
    static clock_t tics;
    
    switch(msg)
    {
    case MSG_START:
        tics=clock()+(CLOCKS_PER_SEC/60);
        break;
        
    case MSG_IDLE:
        if(clock()>tics)
        {
            tics=clock()+(CLOCKS_PER_SEC/60);
            broadcast_dialog_message(MSG_VSYNC, c);
        }
        
        break;
    }
    
    return D_O_K;
}

#if 0
static DIALOG warpdestsel_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,                 0,      0,    297,    234,    vc(14),                 vc(1),                   0,       D_EXIT,      0,             0, (void *) "Select Warp Destination",    NULL,    NULL       },
    { jwin_button_proc,              6,    207,     61,     21,    vc(0),                  vc(11),                 13,       D_EXIT,      0,             0, (void *) "OK",                         NULL,    NULL       },
    { jwin_button_proc,             70,    207,     93,     21,    vc(0),                  vc(11),                  0,       D_EXIT,      0,             0, (void *) "Use Warp Square",            NULL,    NULL       },
    { jwin_button_proc,            166,    207,     61,     21,    vc(0),                  vc(11),                  0,       D_EXIT,      0,             0, (void *) "Use Origin",                 NULL,    NULL       },
    { jwin_button_proc,            230,    207,     61,     21,    vc(0),                  vc(11),                 27,       D_EXIT,      0,             0, (void *) "Cancel",                     NULL,    NULL       },
    { d_keyboard_proc,               0,      0,      0,      0,    0,                      0,                       0,       0,           KEY_F1,        0, (void *) onHelp,                       NULL,    NULL       },
    { d_warpdestsel_proc,           19,     23,    260,    180,    0,                      0,                       0,       0,           0,             0,   NULL,                                  NULL,    NULL       },
    { d_vsync_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,           0,             0,   NULL,                                  NULL,    NULL       },
    { d_timer_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,           0,             0,   NULL,                                  NULL,    NULL       },
    { NULL,                          0,      0,      0,      0,    0,                      0,                       0,       0,           0,             0,   NULL,                                  NULL,    NULL       }
};

int d_warpbutton_proc(int msg,DIALOG *d,int c)
{
    int ret=jwin_button_proc(msg,d,c);
    
    if(ret==D_EXIT)
    {
        warpdestsel_dlg[0].dp2=lfont;
        warpdestmap=DMaps[(d-4)->d1].map;
        warpdestscr=DMaps[(d-4)->d1].xoff+xtoi((char*)((d-1)->dp));
        ret=zc_popup_dialog(warpdestsel_dlg,-1);
        
        switch(ret)
        {
        case 1:
            d->d1=warpdestsel_x;
            d->d2=warpdestsel_y;
            sprintf((char *)d->dp, "at: %dx%d", warpdestsel_x, warpdestsel_y);
            break;
            
        case 2:
            d->d1=-1;
            d->d2=-1;
            sprintf((char *)d->dp, "at: warp square");
            break;
            
        case 3:
            d->d1=-2;
            d->d2=-2;
            sprintf((char *)d->dp, "at: origin");
            break;
            
        default:
            break;
        }
        
        d->flags|=D_DIRTY;
    }
    
    return ret?D_O_K:D_O_K;
}
#endif

int jwin_minibutton_proc(int msg,DIALOG *d,int c)
{
    switch(msg)
    {
    case MSG_DRAW:
        jwin_draw_text_button(screen, d->x, d->y, d->w, d->h, (char*)d->dp, d->flags, false);
        return D_O_K;
        break;
    }
    
    return jwin_button_proc(msg,d,c);
}

int d_triggerbutton_proc(int msg,DIALOG *d,int c)
{
    static BITMAP *dummy=create_bitmap_ex(8, 1, 1);
    
    switch(msg)
    {
    case MSG_START:
        d->w=gui_textout_ln(dummy, font, (unsigned char *)d->dp, 0, 0, jwin_pal[jcMEDDARK], -1, 0)+4;
        d->h=text_height(font)+5;
        break;
        
    case MSG_GOTFOCUS:
        d->flags&=~D_GOTFOCUS;
        break;
        
    }
    
    return jwin_minibutton_proc(msg,d,c);
}

int d_alltriggerbutton_proc(int msg,DIALOG *d,int c)
{
    DIALOG *temp_d;
    int ret=d_triggerbutton_proc(msg,d,c);
    
    switch(msg)
    {
    case MSG_CLICK:
        temp_d=d-1;
        
        while(temp_d->proc==d_triggerbutton_proc)
        {
            temp_d->flags&=~D_SELECTED;
            temp_d->flags|=D_DIRTY;
            
            if(d->flags&D_SELECTED)
            {
                temp_d->flags|=D_SELECTED;
            }
            
            --temp_d;
        }
        
        break;
    }
    
    return ret;
}

int d_ticsedit_proc(int msg,DIALOG *d,int c)
{
    int ret = jwin_edit_proc(msg,d,c);
    
    if(msg==MSG_DRAW)
    {
        scare_mouse();
        int tics=vbound(atoi((char*)d->dp),0,65535);
        sprintf((char*)(d+1)->dp,"%s %s",ticksstr(tics),tics==0?"(No Timed Warp)":"               ");
        object_message(d+1,MSG_DRAW,c);
        unscare_mouse();
    }
    
    return ret;
}

static ListData warp_effect_list(warpeffectlist,&font);

#if 0
static DIALOG warp_dlg2[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,                 0,      0,    320,    240,    vc(14),                 vc(1),                   0,       D_EXIT,     0,             0, (void *) "Edit Warps",        NULL,   NULL              },
    { jwin_button_proc,             70,    215,     41,     21,    vc(14),                 vc(1),                   'k',     D_EXIT,     0,             0, (void *) "O&K",               NULL,   NULL              },
    { jwin_button_proc,            130,    215,     41,     21,    vc(14),                 vc(1),                   'g',     D_EXIT,     0,             0, (void *) "&Go",               NULL,   NULL              },
    { jwin_button_proc,            190,    215,     61,     21,    vc(14),                 vc(1),                  27,       D_EXIT,     0,             0, (void *) "Cancel",            NULL,   NULL              },
    { d_keyboard_proc,               0,      0,      0,      0,    0,                      0,                       0,       0,          KEY_F1,        0, (void *) onHelp,              NULL,   NULL              },
    //5
    { jwin_tab_proc,                 6,     25,    308,    184,    0,                      0,                       0,       0,          0,             0, (void *) warp_tabs,           NULL, (void *)warp_dlg  },
    { jwin_tab_proc,                10,     45,    300,    159,    0,                      0,                       0,       0,          0,             0, (void *) side_warp_tabs,      NULL, (void *)warp_dlg  },
    { jwin_tab_proc,                10,     45,    300,    159,    0,                      0,                       0,       0,          0,             0, (void *) wind_warp_tabs,      NULL, (void *)warp_dlg  },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    //10
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    //15
    { jwin_text_proc,               14,     69,      0,      8,    vc(11),                 vc(1),                   0,       0,          0,             0, (void *) "Type:",             NULL,   NULL              },
    { jwin_text_proc,               14,     87,      0,      8,    vc(11),                 vc(1),                   0,       0,          0,             0, (void *) "DMap:",             NULL,   NULL              },
    { jwin_droplist_proc,           43,     65,    111,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &warp_dlg_list,      NULL,   NULL              },
    { d_dropdmaplist_proc,          43,     83,    222,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &dmap_list,          NULL,   warpdmapxy        },
    { d_dmapscrsel_proc,            45,    108,     65,     33,    vc(14),                 vc(5),                   0,       0,          1,             0,  NULL,                         NULL,   NULL              },
    //20
    { jwin_text_proc,              116,    110,      0,      8,    vc(11),                 vc(1),                   0,       0,          0,             0, (void *) "Screen:",        NULL,   NULL              },
    { jwin_edit_proc,              166,    106,     21,     16,    vc(11),                 vc(1),                   0,       0,          2,             0,  NULL,                         NULL,   NULL              },
    { d_warpbutton_proc,           191,    104,     90,     21,    vc(14),                 vc(1),                   0,       D_EXIT,    -1,            -1,  NULL,                         NULL,   NULL              },
    { jwin_check_proc,             116,    121,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Enabled",           NULL,   NULL              },
    { jwin_check_proc,             116,    132,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Full Screen",       NULL,   NULL              },
    //25
    { jwin_text_proc,               14,    149,      0,      8,    vc(11),                 vc(1),                   0,       0,          0,             0, (void *) "Out Effect:",       NULL,   NULL              },
    { jwin_text_proc,               14,    167,      0,      8,    vc(11),                 vc(1),                   0,       0,          0,             0, (void *) "In Effect:",        NULL,   NULL              },
    { jwin_droplist_proc,           68,    145,    137,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &warp_effect_list,   NULL,   NULL              },
    { jwin_droplist_proc,           68,    163,    137,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       0,          0,             0, (void *) &warp_effect_list,   NULL,   NULL              },
    { jwin_text_proc,               14,    185,      0,      8,    vc(11),                 vc(1),                   0,       0,          0,             0, (void *) "Tics:",             NULL,   NULL              },
    //30
    { d_ticsedit_proc,              40,    181,     36,     16,    vc(11),                 vc(1),                   0,       0,          5,             0,  NULL,                         NULL,   NULL              },
    { jwin_text_proc,               77,    185,      0,      8,    vc(11),                 vc(1),                   0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { jwin_frame_proc,             211,    132,     95,     64,    0,                      0,                       0,       0,          FR_ETCHED,     0,  NULL,                         NULL,   NULL              },
    { jwin_text_proc,              215,    129,     40,      8,    vc(0),                  vc(11),                  0,       0,          0,             0, (void *) " Triggers ",        NULL,   NULL              },
    { d_triggerbutton_proc,        215,    139,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Up",                NULL,   NULL              },
    //35
    { d_triggerbutton_proc,        229,    139,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Down",              NULL,   NULL              },
    { d_triggerbutton_proc,        254,    139,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Left",              NULL,   NULL              },
    { d_triggerbutton_proc,        277,    139,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Right",             NULL,   NULL              },
    { d_triggerbutton_proc,        221,    152,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "A",                 NULL,   NULL              },
    { d_triggerbutton_proc,        230,    152,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "B",                 NULL,   NULL              },
    //40
    { d_triggerbutton_proc,        239,    152,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "X",                 NULL,   NULL              },
    { d_triggerbutton_proc,        249,    152,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Y",                 NULL,   NULL              },
    { d_triggerbutton_proc,        259,    152,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "L",                 NULL,   NULL              },
    { d_triggerbutton_proc,        268,    152,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "R",                 NULL,   NULL              },
    { d_triggerbutton_proc,        277,    152,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Map",               NULL,   NULL              },
    //45
    { d_triggerbutton_proc,        230,    165,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Select",            NULL,   NULL              },
    { d_triggerbutton_proc,        260,    165,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "Start",             NULL,   NULL              },
    { d_alltriggerbutton_proc,     252,    179,    129,      9,    vc(14),                 vc(1),                   0,       0,          1,             0, (void *) "All",               NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { d_dummy_proc,                  0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              },
    { NULL,                          0,      0,      0,      0,    0,                      0,                       0,       0,          0,             0,  NULL,                         NULL,   NULL              }
};
#endif

int onTileWarp()
{
    int tempx5=warp_dlg[5].x;
    int tempx6=warp_dlg[6].x;
    int tempx10=warp_dlg[10].x;
    int tempx11=warp_dlg[11].x;
    int tempx12=warp_dlg[12].x;
    int tempx13=warp_dlg[13].x;
    
    int tempx20=warp_dlg[20].x;
    int tempx21=warp_dlg[21].x;
    int tempx25=warp_dlg[25].x;
    int tempx26=warp_dlg[26].x;
    int tempx27=warp_dlg[27].x;
    int tempx28=warp_dlg[28].x;
    
    int tempx32=warp_dlg[32].x;
    int tempx33=warp_dlg[33].x;
    int tempx37=warp_dlg[37].x;
    int tempx38=warp_dlg[38].x;
    int tempx39=warp_dlg[39].x;
    int tempx40=warp_dlg[40].x;
    
    int tempx44=warp_dlg[44].x;
    int tempx45=warp_dlg[45].x;
    int tempx49=warp_dlg[49].x;
    int tempx50=warp_dlg[50].x;
    int tempx51=warp_dlg[51].x;
    int tempx52=warp_dlg[52].x;
    restore_mouse();
    warp_dlg[0].dp=(void *) "Tile Warp";
    warp_dlg[0].dp2=lfont;
    warp_dlg[5].x = SCREEN_W+10;
    warp_dlg[6].x = SCREEN_W+10;
    warp_dlg[10].x = SCREEN_W+10;
    warp_dlg[11].x = SCREEN_W+10;
    warp_dlg[12].x = SCREEN_W+10;
    warp_dlg[13].x = SCREEN_W+10;
    warp_dlg[20].x = SCREEN_W+10;
    warp_dlg[21].x = SCREEN_W+10;
    warp_dlg[25].x = SCREEN_W+10;
    warp_dlg[26].x = SCREEN_W+10;
    warp_dlg[27].x = SCREEN_W+10;
    warp_dlg[28].x = SCREEN_W+10;
    warp_dlg[32].x = SCREEN_W+10;
    warp_dlg[33].x = SCREEN_W+10;
    warp_dlg[37].x = SCREEN_W+10;
    warp_dlg[38].x = SCREEN_W+10;
    warp_dlg[39].x = SCREEN_W+10;
    warp_dlg[40].x = SCREEN_W+10;
    warp_dlg[44].x = SCREEN_W+10;
    warp_dlg[45].x = SCREEN_W+10;
    warp_dlg[49].x = SCREEN_W+10;
    warp_dlg[50].x = SCREEN_W+10;
    warp_dlg[51].x = SCREEN_W+10;
    warp_dlg[52].x = SCREEN_W+10;
    
    for(int i=0; i<4; i++)
    {
        warp_dlg[10+i].d2 = 0;
        warp_dlg[25+i].d2 = 0;
        warp_dlg[37+i].d2 = 0;
        warp_dlg[49+i].d2 = 0;
    }
    
    char buf[10];
    char buf2[10];
    char buf3[10];
    char buf4[10];
    sprintf(buf,"%02X",Map.CurrScr()->tilewarpscr[0]);
    warp_dlg[7].d1=Map.CurrScr()->tilewarptype[0];
    warp_dlg[8].d1=Map.CurrScr()->tilewarpdmap[0];
    warp_dlg[9].dp=buf;
    
    sprintf(buf2,"%02X",Map.CurrScr()->tilewarpscr[1]);
    warp_dlg[22].d1=Map.CurrScr()->tilewarptype[1];
    warp_dlg[23].d1=Map.CurrScr()->tilewarpdmap[1];
    warp_dlg[24].dp=buf2;
    
    sprintf(buf3,"%02X",Map.CurrScr()->tilewarpscr[2]);
    warp_dlg[34].d1=Map.CurrScr()->tilewarptype[2];
    warp_dlg[35].d1=Map.CurrScr()->tilewarpdmap[2];
    warp_dlg[36].dp=buf3;
    
    sprintf(buf4,"%02X",Map.CurrScr()->tilewarpscr[3]);
    warp_dlg[46].d1=Map.CurrScr()->tilewarptype[3];
    warp_dlg[47].d1=Map.CurrScr()->tilewarpdmap[3];
    warp_dlg[48].dp=buf4;
    
    warp_dlg[63].flags = get_bit(&Map.CurrScr()->tilewarpoverlayflags,0)?D_SELECTED:0;
    warp_dlg[64].flags = get_bit(&Map.CurrScr()->tilewarpoverlayflags,1)?D_SELECTED:0;
    warp_dlg[65].flags = get_bit(&Map.CurrScr()->tilewarpoverlayflags,2)?D_SELECTED:0;
    warp_dlg[66].flags = get_bit(&Map.CurrScr()->tilewarpoverlayflags,3)?D_SELECTED:0;
    
    word j=Map.CurrScr()->warpreturnc;
    warp_dlg[54].d1=(j&3);
    warp_dlg[56].d1=((j>>2)&3);
    warp_dlg[58].d1=((j>>4)&3);
    warp_dlg[60].d1=((j>>6)&3);
    warp_dlg[2].fg=vc(14);
    warp_dlg[17].fg=vc(14);
    warp_dlg[29].fg=vc(14);
    warp_dlg[41].fg=vc(14);
    //warp_dlg[5].fg=vc(7);
    //for(int i=0; i<4; i++)
    //warp_dlg[10+i].d2 = 0;
    dmap_list_size=MAXDMAPS;
    dmap_list_zero=true;
    
    if(is_large)
    {
        large_dialog(warp_dlg);
        
        if(warp_dlg[0].d1<2)
        {
            warp_dlg[0].d1=2;
            warp_dlg[6].x += 2;
            warp_dlg[10].w -= 8;
            warp_dlg[10].y -= 4;
            warp_dlg[11].w -= 8;
            warp_dlg[11].y -= 2;
            warp_dlg[12].h -= 8;
            warp_dlg[12].x -= 2;
            warp_dlg[12].y -= 2;
            warp_dlg[13].h -= 8;
            warp_dlg[13].x += 1;
            warp_dlg[13].y -= 2;
            
            warp_dlg[21].x += 2;
            warp_dlg[25].w -= 8;
            warp_dlg[25].y -= 4;
            warp_dlg[26].w -= 8;
            warp_dlg[26].y -= 2;
            warp_dlg[27].h -= 8;
            warp_dlg[27].x -= 2;
            warp_dlg[27].y -= 2;
            warp_dlg[28].h -= 8;
            warp_dlg[28].x += 1;
            warp_dlg[28].y -= 2;
            
            warp_dlg[33].x += 2;
            warp_dlg[37].w -= 8;
            warp_dlg[37].y -= 4;
            warp_dlg[38].w -= 8;
            warp_dlg[38].y -= 2;
            warp_dlg[39].h -= 8;
            warp_dlg[39].x -= 2;
            warp_dlg[39].y -= 2;
            warp_dlg[40].h -= 8;
            warp_dlg[40].x += 1;
            warp_dlg[40].y -= 2;
            
            warp_dlg[45].x += 2;
            warp_dlg[49].w -= 8;
            warp_dlg[49].y -= 4;
            warp_dlg[50].w -= 8;
            warp_dlg[50].y -= 2;
            warp_dlg[51].h -= 8;
            warp_dlg[51].x -= 2;
            warp_dlg[51].y -= 2;
            warp_dlg[52].h -= 8;
            warp_dlg[52].x += 1;
            warp_dlg[52].y -= 2;
        }
        
        for(int i=0; i<4; i++)
        {
            warp_dlg[i+67].x=493;
            warp_dlg[i+67].y=329;
            warp_dlg[i+67].w=64;
            warp_dlg[i+67].h=32;
        }
    }
    
    int ret=zc_popup_dialog(warp_dlg,-1);
    
    if(ret==14 || ret==15)
    {
        saved=false;
        Map.CurrScr()->tilewarpscr[0] = xtoi(buf);
        Map.CurrScr()->tilewarptype[0] = warp_dlg[7].d1;
        Map.CurrScr()->tilewarpdmap[0] = warp_dlg[8].d1;
        Map.CurrScr()->tilewarpscr[1] = xtoi(buf2);
        Map.CurrScr()->tilewarptype[1] = warp_dlg[22].d1;
        Map.CurrScr()->tilewarpdmap[1] = warp_dlg[23].d1;
        Map.CurrScr()->tilewarpscr[2] = xtoi(buf3);
        Map.CurrScr()->tilewarptype[2] = warp_dlg[34].d1;
        Map.CurrScr()->tilewarpdmap[2] = warp_dlg[35].d1;
        Map.CurrScr()->tilewarpscr[3] = xtoi(buf4);
        Map.CurrScr()->tilewarptype[3] = warp_dlg[46].d1;
        Map.CurrScr()->tilewarpdmap[3] = warp_dlg[47].d1;
        
        Map.CurrScr()->tilewarpoverlayflags=0;
        set_bit(&Map.CurrScr()->tilewarpoverlayflags,0,(warp_dlg[63].flags & D_SELECTED)?1:0);
        set_bit(&Map.CurrScr()->tilewarpoverlayflags,1,(warp_dlg[64].flags & D_SELECTED)?1:0);
        set_bit(&Map.CurrScr()->tilewarpoverlayflags,2,(warp_dlg[65].flags & D_SELECTED)?1:0);
        set_bit(&Map.CurrScr()->tilewarpoverlayflags,3,(warp_dlg[66].flags & D_SELECTED)?1:0);
        
        j=Map.CurrScr()->warpreturnc&0xFF00;
        word newWarpReturns=0;
        newWarpReturns|=warp_dlg[60].d1;
        newWarpReturns<<=2;
        newWarpReturns|=warp_dlg[58].d1;
        newWarpReturns<<=2;
        newWarpReturns|=warp_dlg[56].d1;
        newWarpReturns<<=2;
        newWarpReturns|=warp_dlg[54].d1;
        j|=newWarpReturns;
        Map.CurrScr()->warpreturnc = j;
        refresh(rMENU);
        
    }
    
    if(ret==15)
    {
        int index=0;
        
        if(warp_tabs[0].flags & D_SELECTED) index = 0;
        
        if(warp_tabs[1].flags & D_SELECTED) index = 1;
        
        if(warp_tabs[2].flags & D_SELECTED) index = 2;
        
        if(warp_tabs[3].flags & D_SELECTED) index = 3;
        
        FlashWarpSquare = -1;
        int tm = Map.getCurrMap();
        int ts = Map.getCurrScr();
        int thistype = Map.CurrScr()->tilewarptype[index];
        Map.dowarp(0,index);
        
        if((ts!=Map.getCurrScr() || tm!=Map.getCurrMap()) && thistype != wtCAVE && thistype != wtSCROLL)
        {
            FlashWarpSquare = (TheMaps[tm*MAPSCRS+ts].warpreturnc>>(index*2))&3;
            FlashWarpClk = 32;
        }
        
        refresh(rALL);
    }
    
    warp_dlg[5].x = tempx5;
    warp_dlg[6].x = tempx6;
    warp_dlg[10].x = tempx10;
    warp_dlg[11].x = tempx11;
    warp_dlg[12].x = tempx12;
    warp_dlg[13].x = tempx13;
    
    warp_dlg[20].x = tempx20;
    warp_dlg[21].x = tempx21;
    warp_dlg[25].x = tempx25;
    warp_dlg[26].x = tempx26;
    warp_dlg[27].x = tempx27;
    warp_dlg[28].x = tempx28;
    
    warp_dlg[32].x = tempx32;
    warp_dlg[33].x = tempx33;
    warp_dlg[37].x = tempx37;
    warp_dlg[38].x = tempx38;
    warp_dlg[39].x = tempx39;
    warp_dlg[40].x = tempx40;
    
    warp_dlg[44].x = tempx44;
    warp_dlg[45].x = tempx45;
    warp_dlg[49].x = tempx49;
    warp_dlg[50].x = tempx50;
    warp_dlg[51].x = tempx51;
    warp_dlg[52].x = tempx52;
    
    for(int i=0; i<4; i++)
    {
        warp_dlg[10+i].d2 = 0x80;
        warp_dlg[25+i].d2 = 0x80;
        warp_dlg[37+i].d2 = 0x80;
        warp_dlg[49+i].d2 = 0x80;
    }
    
    return D_O_K;
}

int onSideWarp()
{
    restore_mouse();
    warp_dlg[0].dp=(void *) "Side Warp";
    warp_dlg[0].dp2=lfont;
    warp_dlg[7].flags = 0;
    warp_dlg[22].flags = 0;
    warp_dlg[34].flags = 0;
    warp_dlg[46].flags = 0;
    
    char buf[10];
    char buf2[10];
    char buf3[10];
    char buf4[10];
    sprintf(buf,"%02X",Map.CurrScr()->sidewarpscr[0]);
    warp_dlg[7].d1=Map.CurrScr()->sidewarptype[0];
    warp_dlg[8].d1=Map.CurrScr()->sidewarpdmap[0];
    warp_dlg[9].dp=buf;
    
    sprintf(buf2,"%02X",Map.CurrScr()->sidewarpscr[1]);
    warp_dlg[22].d1=Map.CurrScr()->sidewarptype[1];
    warp_dlg[23].d1=Map.CurrScr()->sidewarpdmap[1];
    warp_dlg[24].dp=buf2;
    
    sprintf(buf3,"%02X",Map.CurrScr()->sidewarpscr[2]);
    warp_dlg[34].d1=Map.CurrScr()->sidewarptype[2];
    warp_dlg[35].d1=Map.CurrScr()->sidewarpdmap[2];
    warp_dlg[36].dp=buf3;
    
    sprintf(buf4,"%02X",Map.CurrScr()->sidewarpscr[3]);
    warp_dlg[46].d1=Map.CurrScr()->sidewarptype[3];
    warp_dlg[47].d1=Map.CurrScr()->sidewarpdmap[3];
    warp_dlg[48].dp=buf4;
    
    warp_dlg[63].flags = get_bit(&Map.CurrScr()->sidewarpoverlayflags,0)?D_SELECTED:0;
    warp_dlg[64].flags = get_bit(&Map.CurrScr()->sidewarpoverlayflags,1)?D_SELECTED:0;
    warp_dlg[65].flags = get_bit(&Map.CurrScr()->sidewarpoverlayflags,2)?D_SELECTED:0;
    warp_dlg[66].flags = get_bit(&Map.CurrScr()->sidewarpoverlayflags,3)?D_SELECTED:0;
    
    word j=Map.CurrScr()->warpreturnc>>8;
    warp_dlg[54].d1=(j&3);
    warp_dlg[56].d1=((j>>2)&3);
    warp_dlg[58].d1=((j>>4)&3);
    warp_dlg[60].d1=((j>>6)&3);
    
    warp_dlg[2].fg=warp_dlg[5].fg=vc(14);
    warp_dlg[17].fg=warp_dlg[20].fg=vc(14);
    warp_dlg[29].fg=warp_dlg[32].fg=vc(14);
    warp_dlg[41].fg=warp_dlg[44].fg=vc(14);
    byte f=Map.CurrScr()->flags2;
    byte h=Map.CurrScr()->sidewarpindex;
    byte g=f&240;
    
    for(int i=0; i<4; i++)
    {
        warp_dlg[10+i].d2 = 0x80;
        warp_dlg[25+i].d2 = 0x80;
        warp_dlg[37+i].d2 = 0x80;
        warp_dlg[49+i].d2 = 0x80;
        
        if(f&1)
        {
            warp_dlg[10+i].flags = D_SELECTED ;
            warp_dlg[10+i].d2 |= h&3;
            warp_dlg[25+i].flags = D_SELECTED ;
            warp_dlg[25+i].d2 |= h&3;
            warp_dlg[37+i].flags = D_SELECTED ;
            warp_dlg[37+i].d2 |= h&3;
            warp_dlg[49+i].flags = D_SELECTED ;
            warp_dlg[49+i].d2 |= h&3;
        }
        else
        {
            warp_dlg[10+i].flags = 0;
            warp_dlg[25+i].flags = 0;
            warp_dlg[37+i].flags = 0;
            warp_dlg[49+i].flags = 0;
        }
        
        f>>=1;
        h>>=2;
    }
    
    dmap_list_size=MAXDMAPS;
    dmap_list_zero=true;
    
    if(is_large)
    {
        large_dialog(warp_dlg);
        
        if(warp_dlg[0].d1<2)
        {
            warp_dlg[0].d1=2;
            warp_dlg[6].x += 2;
            warp_dlg[10].w -= 8;
            warp_dlg[10].y -= 4;
            warp_dlg[11].w -= 8;
            warp_dlg[11].y -= 2;
            warp_dlg[12].h -= 8;
            warp_dlg[12].x -= 2;
            warp_dlg[12].y -= 2;
            warp_dlg[13].h -= 8;
            warp_dlg[13].x += 1;
            warp_dlg[13].y -= 2;
            
            warp_dlg[21].x += 2;
            warp_dlg[25].w -= 8;
            warp_dlg[25].y -= 4;
            warp_dlg[26].w -= 8;
            warp_dlg[26].y -= 2;
            warp_dlg[27].h -= 8;
            warp_dlg[27].x -= 2;
            warp_dlg[27].y -= 2;
            warp_dlg[28].h -= 8;
            warp_dlg[28].x += 1;
            warp_dlg[28].y -= 2;
            
            warp_dlg[33].x += 2;
            warp_dlg[37].w -= 8;
            warp_dlg[37].y -= 4;
            warp_dlg[38].w -= 8;
            warp_dlg[38].y -= 2;
            warp_dlg[39].h -= 8;
            warp_dlg[39].x -= 2;
            warp_dlg[39].y -= 2;
            warp_dlg[40].h -= 8;
            warp_dlg[40].x += 1;
            warp_dlg[40].y -= 2;
            
            warp_dlg[45].x += 2;
            warp_dlg[49].w -= 8;
            warp_dlg[49].y -= 4;
            warp_dlg[50].w -= 8;
            warp_dlg[50].y -= 2;
            warp_dlg[51].h -= 8;
            warp_dlg[51].x -= 2;
            warp_dlg[51].y -= 2;
            warp_dlg[52].h -= 8;
            warp_dlg[52].x += 1;
            warp_dlg[52].y -= 2;
        }
    }
    
    int ret=zc_popup_dialog(warp_dlg,-1);
    
    if(ret==14 || ret==15)
    {
        saved=false;
        Map.CurrScr()->sidewarpscr[0] = xtoi(buf);
        Map.CurrScr()->sidewarptype[0] = warp_dlg[7].d1;
        Map.CurrScr()->sidewarpdmap[0] = warp_dlg[8].d1;
        Map.CurrScr()->sidewarpscr[1] = xtoi(buf2);
        Map.CurrScr()->sidewarptype[1] = warp_dlg[22].d1;
        Map.CurrScr()->sidewarpdmap[1] = warp_dlg[23].d1;
        Map.CurrScr()->sidewarpscr[2] = xtoi(buf3);
        Map.CurrScr()->sidewarptype[2] = warp_dlg[34].d1;
        Map.CurrScr()->sidewarpdmap[2] = warp_dlg[35].d1;
        Map.CurrScr()->sidewarpscr[3] = xtoi(buf4);
        Map.CurrScr()->sidewarptype[3] = warp_dlg[46].d1;
        Map.CurrScr()->sidewarpdmap[3] = warp_dlg[47].d1;
        
        Map.CurrScr()->sidewarpoverlayflags=0;
        set_bit(&Map.CurrScr()->sidewarpoverlayflags,0,(warp_dlg[63].flags & D_SELECTED)?1:0);
        set_bit(&Map.CurrScr()->sidewarpoverlayflags,1,(warp_dlg[64].flags & D_SELECTED)?1:0);
        set_bit(&Map.CurrScr()->sidewarpoverlayflags,2,(warp_dlg[65].flags & D_SELECTED)?1:0);
        set_bit(&Map.CurrScr()->sidewarpoverlayflags,3,(warp_dlg[66].flags & D_SELECTED)?1:0);
        
        f=0;
        h=0;
        
        for(int i=3; i>=0; i--)
        {
            f<<=1;
            h<<=2;
            //f |= warp_dlg[49+i].flags&D_SELECTED ? 1 : 0;
            //f |= warp_dlg[37+i].flags&D_SELECTED ? 1 : 0;
            //f |= warp_dlg[25+i].flags&D_SELECTED ? 1 : 0;
            f |= warp_dlg[10+i].flags&D_SELECTED ? 1 : 0;
            int t=0;
            /*if(warp_dlg[10+i].flags&D_SELECTED) t=0;
              else if(warp_dlg[25+i].flags&D_SELECTED) t=1;
              else if(warp_dlg[37+i].flags&D_SELECTED) t=2;
              else if(warp_dlg[49+i].flags&D_SELECTED) t=3;*/
            t=warp_dlg[10+i].d2&3;
            h|=t;
        }
        
        f+=g;
        Map.CurrScr()->flags2 = f;
        Map.CurrScr()->sidewarpindex = h;
        
        j=Map.CurrScr()->warpreturnc&0x00FF;
        word newWarpReturns=0;
        newWarpReturns|=warp_dlg[60].d1;
        newWarpReturns<<=2;
        newWarpReturns|=warp_dlg[58].d1;
        newWarpReturns<<=2;
        newWarpReturns|=warp_dlg[56].d1;
        newWarpReturns<<=2;
        newWarpReturns|=warp_dlg[54].d1;
        newWarpReturns<<=8;
        j|=newWarpReturns;
        Map.CurrScr()->warpreturnc = j;
        refresh(rMENU);
    }
    
    if(ret==15)
    {
        int index=0;
        
        if(warp_tabs[0].flags & D_SELECTED) index = 0;
        
        if(warp_tabs[1].flags & D_SELECTED) index = 1;
        
        if(warp_tabs[2].flags & D_SELECTED) index = 2;
        
        if(warp_tabs[3].flags & D_SELECTED) index = 3;
        
        FlashWarpSquare = -1;
        int tm = Map.getCurrMap();
        int ts = Map.getCurrScr();
        int thistype = Map.CurrScr()->sidewarptype[index];
        Map.dowarp(1,index);
        
        if((ts!=Map.getCurrScr() || tm!=Map.getCurrMap()) && thistype != wtSCROLL)
        {
            FlashWarpSquare = (TheMaps[tm*MAPSCRS+ts].warpreturnc>>(8+index*2))&3;
            FlashWarpClk = 0x20;
        }
        
        refresh(rALL);
    }
    
    return D_O_K;
}

/*******************************/
/*********** onPath ************/
/*******************************/

const char *dirlist(int index, int *list_size)
{
    if(index>=0)
    {
        if(index>3)
            index=3;
            
        return dirstr[index];
    }
    
    *list_size=4;
    return NULL;
}

static ListData path_dlg_list(dirlist, &font);

DIALOG path_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,      80,   57,   161,  164,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Maze Path", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_text_proc,       94,   106,   192,  8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "1st", NULL, NULL },
    { jwin_text_proc,       94,   124,  192,  8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "2nd", NULL, NULL },
    { jwin_text_proc,       94,   142,  192,  8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "3rd", NULL, NULL },
    { jwin_text_proc,       94,   160,  192,  8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "4th", NULL, NULL },
    { jwin_text_proc,       94,   178,  192,  8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Exit", NULL, NULL },
    { jwin_droplist_proc,   140,  102,   80+1,   16,   jwin_pal[jcTEXTFG], jwin_pal[jcTEXTBG],  0,       0,          0,             0, (void *) &path_dlg_list, NULL, NULL },
    { jwin_droplist_proc,   140,  120,   80+1,   16,   jwin_pal[jcTEXTFG], jwin_pal[jcTEXTBG],  0,       0,          0,             0, (void *) &path_dlg_list, NULL, NULL },
    { jwin_droplist_proc,   140,  138,  80+1,   16,   jwin_pal[jcTEXTFG], jwin_pal[jcTEXTBG],  0,       0,          0,             0, (void *) &path_dlg_list, NULL, NULL },
    { jwin_droplist_proc,   140,  156,  80+1,   16,   jwin_pal[jcTEXTFG], jwin_pal[jcTEXTBG],  0,       0,          0,             0, (void *) &path_dlg_list, NULL, NULL },
    { jwin_droplist_proc,   140,  174,  80+1,   16,   jwin_pal[jcTEXTFG], jwin_pal[jcTEXTBG],  0,       0,          0,             0, (void *) &path_dlg_list, NULL, NULL },
    { jwin_button_proc,     90,   194,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     170,  194,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F1,   0, (void *) onHelp, NULL, NULL },
    { jwin_text_proc,       87,   82,   192,  8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "A Lost Woods-style maze screen", NULL, NULL },
    { jwin_text_proc,       87,   92,   192,  8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "with a normal and secret exit.", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

// 3.0 quests: upstream's "Can Get Lost In Maze" and "Loopy Maze" screen flags and the maze's wipe,
// asked for after the path (the interface's own Maze Path dialog stays as each build has it)

const char *mazewipelist(int index, int *list_size)
{
    static const char *wipestr[] = { "None", "Circle", "Oval", "Triangle", "SMAS", "Fade Black" };

    if(index>=0)
    {
        if(index>5)
            index=5;

        return wipestr[index];
    }

    *list_size=6;
    return NULL;
}

static ListData mazewipe_dlg_list(mazewipelist, &font);

static DIALOG mazeopt_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,      60,   70,   201,  112,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "3.0 Maze Options", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_check_proc,      70,   95,   180,    9,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Can Get Lost In Maze", NULL, NULL },
    { jwin_check_proc,      70,  108,   180,    9,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Loopy Maze", NULL, NULL },
    { jwin_text_proc,       70,  127,    70,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Wipe:", NULL, NULL },
    { jwin_droplist_proc,  120,  123,   110,   16,   jwin_pal[jcTEXTFG], jwin_pal[jcTEXTBG],  0,       0,          0,             0, (void *) &mazewipe_dlg_list, NULL, NULL },
    { jwin_button_proc,     90,  150,   61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,    170,  150,   61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

static void onMazeOptions()
{
    const int index = Map.getCurrMap()*MAPSCRS+Map.getCurrScr();
    const int wipe = zq255_quest_is_newer() ? zq255_screen_maze_wipe(index, -1) : -1;

    if(wipe<0)
        return;

    mazeopt_dlg[0].dp2=lfont;
    mazeopt_dlg[2].flags = (Map.CurrScr()->flags10&1) ? D_SELECTED : 0;
    mazeopt_dlg[3].flags = (Map.CurrScr()->flags10&2) ? D_SELECTED : 0;
    mazeopt_dlg[5].d1 = wipe;

    if(is_large)
        large_dialog(mazeopt_dlg);

    if(zc_popup_dialog(mazeopt_dlg,2)!=6)
        return;

    const int bits = ((mazeopt_dlg[2].flags&D_SELECTED) ? 1 : 0) | ((mazeopt_dlg[3].flags&D_SELECTED) ? 2 : 0);
    Map.CurrScr()->flags10 = (Map.CurrScr()->flags10&~3) | bits;

    if(mazeopt_dlg[5].d1!=wipe)
        zq255_screen_maze_wipe(index, mazeopt_dlg[5].d1);

    saved=false;
}

int onPath()
{
    restore_mouse();
    path_dlg[0].dp2=lfont;
    
    for(int i=0; i<4; i++)
        path_dlg[i+7].d1 = Map.CurrScr()->path[i];
        
    path_dlg[11].d1 = Map.CurrScr()->exitdir;
    
    if(is_large)
        large_dialog(path_dlg);
        
    int ret;
    
    do
    {
        ret=zc_popup_dialog(path_dlg,7);
        
        if(ret==12) for(int i=0; i<4; i++)
            {
                if(path_dlg[i+7].d1 == path_dlg[11].d1)
                {
                    if(jwin_alert("Exit Problem","One of the path's directions is","also the normal Exit direction! Continue?",NULL,"Yes","No",'y','n',lfont)==2)
                        ret = -1;
                        
                    break;
                }
            }
    }
    while(ret == -1);
    
    if(ret==12)
    {
        saved=false;
        
        for(int i=0; i<4; i++)
            Map.CurrScr()->path[i] = path_dlg[i+7].d1;
            
        Map.CurrScr()->exitdir = path_dlg[11].d1;
        
        if(!(Map.CurrScr()->flags&fMAZE))
            if(jwin_alert("Screen Flag","Turn on the 'Use Maze Path' Screen Flag?","(Go to 'Screen Data' to turn it off.)",NULL,"Yes","No",'y','n',lfont)==1)
                Map.CurrScr()->flags |= fMAZE;

        onMazeOptions();
    }
    
    refresh(rMAP+rMENU);
    return D_O_K;
}

/********************************/
/********* onInfoTypes **********/
/********************************/

DIALOG editinfo_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)                 (bg)                  (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,       0,   10,  208,  204,  vc(14),              vc(1),                  0,      D_EXIT,     0,             0,       NULL, NULL, NULL },
    { d_timer_proc,        0,    0,    0,    0,  0,                   0,                      0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,     24,   60,   48,    8,  vc(7),               vc(1),                  0,           0,     0,             0, (void *) "1st", NULL, NULL },
    { jwin_text_proc,     24,  106,   48,    8,  vc(7),               vc(1),                  0,           0,     0,             0, (void *) "2nd", NULL, NULL },
    { jwin_text_proc,     24,  152,   48,    8,  vc(7),               vc(1),                  0,           0,     0,             0, (void *) "3rd", NULL, NULL },
    { jwin_text_proc,     56,   60,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Price:", NULL, NULL },
    { jwin_text_proc,     56,  106,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Price:", NULL, NULL },
    { jwin_text_proc,     56,  152,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Price:", NULL, NULL },
    // 8
    { jwin_edit_proc,     86,   56,   32,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_ndroplist_proc,   56,   74,  137,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,     86,  102,   32,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_ndroplist_proc,   56,  120,  137,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,     86,  148,   32,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_ndroplist_proc,   56,  166,  137,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,     24,   42,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Name:", NULL, NULL },
    { jwin_edit_proc,     56,   38,  137,   16,  vc(12),              vc(1),                  0,           0,    31,             0,       NULL, NULL, NULL },
    // 16
    { jwin_button_proc,   34,  188,   61,   21,  vc(14),              vc(1),                 13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,  114,  188,   61,   21,  vc(14),              vc(1),                 27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { NULL,                0,    0,    0,    0,  0,                   0,                      0,           0,     0,             0,       NULL,                           NULL,  NULL }
};

void EditInfoType(int index)
{
    char ps1[6],ps2[6],ps3[6];
    char infoname[32];
    char caption[40];
    
    int str1, str2, str3;
    
    sprintf(caption,"Info Data %d",index);
    editinfo_dlg[0].dp = caption;
    editinfo_dlg[0].dp2 = lfont;
    
    sprintf(ps1,"%d",misc.info[index].price[0]);
    sprintf(ps2,"%d",misc.info[index].price[1]);
    sprintf(ps3,"%d",misc.info[index].price[2]);
    snprintf(infoname,32,"%s",misc.info[index].name);
    editinfo_dlg[8].dp  = ps1;
    editinfo_dlg[10].dp = ps2;
    editinfo_dlg[12].dp = ps3;
    editinfo_dlg[15].dp = infoname;
    str1 = misc.info[index].str[0];
    str2 = misc.info[index].str[1];
    str3 = misc.info[index].str[2];
    editinfo_dlg[9].d1  = MsgStrings[str1].listpos;
    editinfo_dlg[11].d1 = MsgStrings[str2].listpos;
    editinfo_dlg[13].d1 = MsgStrings[str3].listpos;
//  ListData msgs_list(msgslist, is_large ? &sfont3 : &font);
    ListData msgs_list(msgslist2, is_large ? &lfont_l : &font);
    editinfo_dlg[9].dp  =
        editinfo_dlg[11].dp =
            editinfo_dlg[13].dp = (void *) &msgs_list;
            
    if(is_large)
        large_dialog(editinfo_dlg);
        
    int ret = zc_popup_dialog(editinfo_dlg,-1);
    
    if(ret==16)
    {
        saved=false;
        misc.info[index].price[0] = vbound(atoi(ps1), 0, 65535);
        misc.info[index].price[1] = vbound(atoi(ps2), 0, 65535);
        misc.info[index].price[2] = vbound(atoi(ps3), 0, 65535);
        snprintf(misc.info[index].name,32,"%s",infoname);
        str1 = editinfo_dlg[9].d1;
        str2 = editinfo_dlg[11].d1;
        str3 = editinfo_dlg[13].d1;
        misc.info[index].str[0] = msg_at_pos(str1);
        misc.info[index].str[1] = msg_at_pos(str2);
        misc.info[index].str[2] = msg_at_pos(str3);
        
        //move 0s to the end
        word swaptmp;
        
        if(misc.info[index].str[0] == 0)
        {
            //possibly permute the infos
            if(misc.info[index].str[1] != 0)
            {
                //swap
                swaptmp = misc.info[index].str[0];
                misc.info[index].str[0] = misc.info[index].str[1];
                misc.info[index].str[1] = swaptmp;
                swaptmp = misc.info[index].price[0];
                misc.info[index].price[0] = misc.info[index].price[1];
                misc.info[index].price[1] = swaptmp;
            }
            else if(misc.info[index].str[2] != 0)
            {
                //move info 0 to 1, 1 to 2, and 2 to 0
                swaptmp = misc.info[index].str[0];
                misc.info[index].str[0] = misc.info[index].str[2];
                misc.info[index].str[2] = misc.info[index].str[1];
                misc.info[index].str[1] = swaptmp;
                swaptmp = misc.info[index].price[0];
                misc.info[index].price[0] = misc.info[index].price[2];
                misc.info[index].price[2] = misc.info[index].price[1];
                misc.info[index].price[1] = swaptmp;
            }
        }
        
        if(misc.info[index].str[1] == 0 && misc.info[index].str[2] != 0)
            //swap
        {
            swaptmp = misc.info[index].str[1];
            misc.info[index].str[1] = misc.info[index].str[2];
            misc.info[index].str[2] = swaptmp;
            swaptmp = misc.info[index].price[1];
            misc.info[index].price[1] = misc.info[index].price[2];
            misc.info[index].price[2] = swaptmp;
        }
    }
}

int onInfoTypes()
{
    info_list_size = 256;
    
    int index = select_data("Info Types",0,infolist,"Edit","Done",lfont);
    
    while(index!=-1)
    {
        EditInfoType(index);
        
        index = select_data("Info Types",index,infolist,"Edit","Done",lfont);
    }
    
    return D_O_K;
}

/********************************/
/********* onShopTypes **********/
/********************************/

DIALOG editshop_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)                 (bg)                  (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,       0,   10,  221,  204,  vc(14),              vc(1),                  0,      D_EXIT,     0,             0,       NULL, NULL, NULL },
    { d_timer_proc,        0,    0,    0,    0,  0,                   0,                      0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,     24,   60,   48,    8,  vc(7),               vc(1),                  0,           0,     0,             0, (void *) "1st", NULL, NULL },
    { jwin_text_proc,     24,  106,   48,    8,  vc(7),               vc(1),                  0,           0,     0,             0, (void *) "2nd", NULL, NULL },
    { jwin_text_proc,     24,  152,   48,    8,  vc(7),               vc(1),                  0,           0,     0,             0, (void *) "3rd", NULL, NULL },
    { jwin_text_proc,     56,   60,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Price:", NULL, NULL },
    { jwin_text_proc,     56,  106,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Price:", NULL, NULL },
    { jwin_text_proc,     56,  152,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Price:", NULL, NULL },
    // 8
    { jwin_edit_proc,     86,   56,   32,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_nidroplist_proc,  56,   74,  137,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,     86,  102,   32,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_nidroplist_proc,  56,  120,  137,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,     86,  148,   32,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_nidroplist_proc,  56,  166,  137,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,     24,   42,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Name:", NULL, NULL },
    { jwin_edit_proc,     56,   38,  137,   16,  vc(12),              vc(1),                  0,           0,    31,             0,       NULL, NULL, NULL },
    
    // 16
    { jwin_button_proc,   40,  188,   61,   21,  vc(14),              vc(1),                 13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,  121,  188,   61,   21,  vc(14),              vc(1),                 27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { NULL,                0,    0,    0,    0,  0,                   0,                      0,      0,          0,             0,       NULL,                           NULL,  NULL }
};

void EditShopType(int index)
{

    build_bii_list(true);
    char ps1[6],ps2[6],ps3[6];
    char shopname[32];
    char caption[40];
    
    sprintf(caption,"Shop Data %d",index);
    editshop_dlg[0].dp = caption;
    editshop_dlg[0].dp2=lfont;
    
    sprintf(ps1,"%d",misc.shop[index].price[0]);
    sprintf(ps2,"%d",misc.shop[index].price[1]);
    sprintf(ps3,"%d",misc.shop[index].price[2]);
    sprintf(shopname,"%s",misc.shop[index].name);
    editshop_dlg[8].dp  = ps1;
    editshop_dlg[10].dp = ps2;
    editshop_dlg[12].dp = ps3;
    editshop_dlg[15].dp = shopname;
    
//  ListData item_list(itemlist, is_large ? &sfont3 : &font);
    ListData item_list(itemlist, is_large ? &lfont_l : &font);
    
    editshop_dlg[9].dp  = (void *) &item_list;
    editshop_dlg[11].dp  = (void *) &item_list;
    editshop_dlg[13].dp  = (void *) &item_list;
    
    for(int i=0; i<3; ++i)
    {
        if(misc.shop[index].hasitem[i])
        {
            for(int j=0; j<bii_cnt; j++)
            {
                if(bii[j].i == misc.shop[index].item[i])
                {
                    editshop_dlg[9+(i<<1)].d1  = j;
                }
            }
        }
        else
        {
            editshop_dlg[9+(i<<1)].d1 = -2;
        }
    }
    
    if(is_large)
        large_dialog(editshop_dlg);
        
    int ret = zc_popup_dialog(editshop_dlg,-1);
    
    if(ret==16)
    {
        saved=false;
        misc.shop[index].price[0] = vbound(atoi(ps1), 0, 65535);
        misc.shop[index].price[1] = vbound(atoi(ps2), 0, 65535);
        misc.shop[index].price[2] = vbound(atoi(ps3), 0, 65535);
        snprintf(misc.shop[index].name, 32, "%s",shopname);
        
        for(int i=0; i<3; ++i)
        {
            if(bii[editshop_dlg[9+(i<<1)].d1].i == -2)
            {
                misc.shop[index].hasitem[i] = 0;
                misc.shop[index].item[i] = 0;
                misc.shop[index].price[i] = 0;
            }
            else
            {
                misc.shop[index].hasitem[i] = 1;
                misc.shop[index].item[i] = bii[editshop_dlg[9+(i<<1)].d1].i;
            }
        }
        
        //filter all the 0 items to the end (yeah, bubble sort; sue me)
        word swaptmp;
        
        for(int j=0; j<3-1; j++)
        {
            for(int k=0; k<2-j; k++)
            {
                if(misc.shop[index].hasitem[k]==0)
                {
                    swaptmp = misc.shop[index].item[k];
                    misc.shop[index].item[k] = misc.shop[index].item[k+1];
                    misc.shop[index].item[k+1] = swaptmp;
                    swaptmp = misc.shop[index].price[k];
                    misc.shop[index].price[k] = misc.shop[index].price[k+1];
                    misc.shop[index].price[k+1] = swaptmp;
                    swaptmp = misc.shop[index].hasitem[k];
                    misc.shop[index].hasitem[k] = misc.shop[index].item[k+1];
                    misc.shop[index].hasitem[k+1] = swaptmp;
                }
            }
        }
    }
}

int onShopTypes()
{
    shop_list_size = 256;
    
    int index = select_data("Shop Types",0,shoplist,"Edit","Done",lfont);
    
    while(index!=-1)
    {
        EditShopType(index);
        index = select_data("Shop Types",index,shoplist,"Edit","Done",lfont);
    }
    
    return D_O_K;
}

/***********************************/
/********* onItemDropSets **********/
/***********************************/

static char item_drop_set_str_buf[40];
int item_drop_set_list_size=MAXITEMDROPSETS;

const char *itemdropsetlist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,item_drop_set_list_size-1);
        sprintf(item_drop_set_str_buf,"%3d:  %s",index,item_drop_sets[index].name);
        return item_drop_set_str_buf;
    }
    
    *list_size=item_drop_set_list_size;
    return NULL;
}

int d_itemdropedit_proc(int msg,DIALOG *d,int c);

static int edititemdropset_1_list[] =
{
    // dialog control number
    10, 11, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23,24,25,26,27,28, -1
};

static int edititemdropset_2_list[] =
{
    // dialog control number
    12, 13, 29, 30, 31, 32, 33,34,35,36,37,38,39,40,41,42,43, -1
};

static TABPANEL edititemdropset_tabs[] =
{
    // (text)
    { (char *)" Page 1 ",       D_SELECTED,   edititemdropset_1_list,  0, NULL },
    { (char *)" Page 2 ",       0,            edititemdropset_2_list,  0, NULL },
    { NULL,                     0,            NULL,                    0, NULL }
};

static DIALOG edititemdropset_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)                 (bg)                  (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,       0,    0,  320,  240,  vc(14),              vc(1),                  0,      D_EXIT,     0,             0,       NULL, NULL, NULL },
    { d_timer_proc,        0,    0,    0,    0,  0,                   0,                      0,           0,     0,             0,       NULL, NULL, NULL },
    
    // 2
    { jwin_button_proc,   89,  213,   61,   21,  vc(14),              vc(1),                 13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,  169,  213,   61,   21,  vc(14),              vc(1),                 27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    
    // 4
    { jwin_text_proc,      9,   29,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Name:", NULL, NULL },
    { jwin_edit_proc,     39,   25,  275,   16,  vc(12),              vc(1),                  0,           0,    32,             0,       NULL, NULL, NULL },
    { jwin_text_proc,      9,   47,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Nothing Chance:", NULL, NULL },
    { d_itemdropedit_proc,     84,   43,   26,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    
    { jwin_tab_proc,       4,   65,  312,   143, vc(0),               vc(15),                 0,           0,     0,             0, (void *) edititemdropset_tabs,                    NULL, (void *)edititemdropset_dlg },
    { jwin_text_proc,     114,   43+4,   26,   16,   vc(14),              vc(1),                  0,           0,     0,             0,       NULL, NULL, NULL },
    // 10
    { jwin_text_proc,     10,   87,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Chance:", NULL, NULL },
    { jwin_text_proc,     56,   87,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Item:", NULL, NULL },
    { jwin_text_proc,     10,   87,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Chance:", NULL, NULL },
    { jwin_text_proc,     56,   87,   88,    8,  vc(14),              vc(1),                  0,           0,     0,             0, (void *) "Item:", NULL, NULL },
    
    // 14
    { d_itemdropedit_proc,      9,   96,   26,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_idroplist_proc,   55,   96,  233,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,     37,   96+4,   26,   16,  vc(14),              vc(1),                  0,           0,     0,             0,       NULL, NULL, NULL },
    { d_itemdropedit_proc,      9,  118,   26,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_idroplist_proc,   55,  118,  233,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,     37,  118+4,   26,   16,  vc(14),              vc(1),                  0,           0,     0,             0,       NULL, NULL, NULL },
    { d_itemdropedit_proc,      9,  140,   26,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_idroplist_proc,   55,  140,  233,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,     37,  140+4,   26,   16,  vc(14),              vc(1),                  0,           0,     0,             0,       NULL, NULL, NULL },
    { d_itemdropedit_proc,      9,  162,   26,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_idroplist_proc,   55,  162,  233,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       37,  162+4,   26,   16,  vc(14),              vc(1),                  0,           0,     0,             0,       NULL, NULL, NULL },
    { d_itemdropedit_proc,      9,  184,   26,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_idroplist_proc,   55,  184,  233,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       37,  184+4,   26,   16,  vc(14),              vc(1),                  0,           0,     0,             0,       NULL, NULL, NULL },
// 29
    { d_itemdropedit_proc,      9,   96,   26,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_idroplist_proc,   55,   96,  233,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,     37,   96+4,   26,   16,  vc(14),              vc(1),                  0,           0,     0,             0,       NULL, NULL, NULL },
    { d_itemdropedit_proc,      9,  118,   26,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_idroplist_proc,   55,  118,  233,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,      37,  118+4,   26,   16,  vc(14),              vc(1),                  0,           0,     0,             0,       NULL, NULL, NULL },
    { d_itemdropedit_proc,      9,  140,   26,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_idroplist_proc,   55,  140,  233,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,      37,  140+4,   26,   16,  vc(14),              vc(1),                  0,           0,     0,             0,       NULL, NULL, NULL },
    { d_itemdropedit_proc,      9,  162,   26,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_idroplist_proc,   55,  162,  233,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,      37,  162+4,   26,   16,  vc(14),              vc(1),                  0,           0,     0,             0,       NULL, NULL, NULL },
    { d_itemdropedit_proc,      9,  184,   26,   16,  vc(12),              vc(1),                  0,           0,     5,             0,       NULL, NULL, NULL },
    { d_idroplist_proc,   55,  184,  233,   16,  jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],     0,           0,     0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,      39,  184+4,   26,   16,  vc(14),              vc(1),                  0,           0,     0,             0,       NULL, NULL, NULL },
    { NULL,                0,    0,    0,    0,  0,                   0,                      0,      0,          0,             0,       NULL, NULL,  NULL }
};

int d_itemdropedit_proc(int msg,DIALOG *d,int c)
{
    int ret = jwin_edit_proc(msg,d,c);
    
    if(msg==MSG_DRAW)
    {
        int t = atoi((char*)edititemdropset_dlg[7].dp);
        
        for(int i=0; i<10; ++i)
        {
            t += atoi((char*)edititemdropset_dlg[14+(i*3)].dp);
        }
        
        scare_mouse();
        {
            int t2 = (int)(100*atoi((char*)edititemdropset_dlg[7].dp) / zc_max(t,1));
            sprintf((char*)edititemdropset_dlg[9].dp,"%d%%%s",t2, is_large && t2 <= 11 ? " ":"");
            object_message(&edititemdropset_dlg[9],MSG_DRAW,c);
        }
        
        for(int i=0; i<10; ++i)
        {
            int t2 = (int)(100*atoi((char*)edititemdropset_dlg[14+(i*3)].dp) / zc_max(t,1));
            sprintf((char*)edititemdropset_dlg[16+(i*3)].dp,"%d%%%s",t2, is_large && t2 <= 11 ? " ":"");
            object_message(&edititemdropset_dlg[16+(i*3)],MSG_DRAW,c);
        }
        
        unscare_mouse();
    }
    
    return ret;
}

void EditItemDropSet(int index)
{
    build_bii_list(true);
    char chance[11][10];
    char itemdropsetname[64];
    char caption[40];
    char percent_str[11][5];
    
    sprintf(caption,"Item Drop Set Data %d",index);
    edititemdropset_dlg[0].dp = caption;
    edititemdropset_dlg[0].dp2=lfont;
    
    sprintf(itemdropsetname,"%s",item_drop_sets[index].name);
    edititemdropset_dlg[5].dp = itemdropsetname;
    
    sprintf(chance[0],"%d",item_drop_sets[index].chance[0]);
    edititemdropset_dlg[7].dp = chance[0];
    
    ListData item_list(itemlist, is_large ? &lfont_l : &font);
    sprintf(percent_str[0],"    ");
    edititemdropset_dlg[9].dp  = percent_str[0];
    
    for(int i=0; i<10; ++i)
    {
        sprintf(chance[i+1],"%d",item_drop_sets[index].chance[i+1]);
        edititemdropset_dlg[14+(i*3)].dp  = chance[i+1];
        edititemdropset_dlg[15+(i*3)].dp  = (void *) &item_list;
        sprintf(percent_str[i+1],"    ");
        edititemdropset_dlg[16+(i*3)].dp  = percent_str[i+1];
        
        if(item_drop_sets[index].chance[i+1]==0)
        {
            edititemdropset_dlg[15+(i*3)].d1  = -2;
        }
        else
        {
            for(int j=0; j<bii_cnt; j++)
            {
                if(bii[j].i == item_drop_sets[index].item[i])
                {
                    edititemdropset_dlg[15+(i*3)].d1  = j;
                }
            }
        }
    }
    
    if(is_large)
        large_dialog(edititemdropset_dlg);
        
    int ret = zc_popup_dialog(edititemdropset_dlg,-1);
    
    if(ret==2)
    {
        saved=false;
        
        sprintf(item_drop_sets[index].name,"%s",itemdropsetname);
        
        item_drop_sets[index].chance[0]=atoi(chance[0]);
        
        for(int i=0; i<10; ++i)
        {
            item_drop_sets[index].chance[i+1]=atoi(chance[i+1]);
            
            if(bii[edititemdropset_dlg[15+(i*3)].d1].i == -2)
            {
                item_drop_sets[index].chance[i+1]=0;
            }
            else
            {
                item_drop_sets[index].item[i] = bii[edititemdropset_dlg[15+(i*3)].d1].i;
            }
            
            if(item_drop_sets[index].chance[i+1]==0)
            {
                item_drop_sets[index].item[i] = 0;
            }
        }
    }
}

int count_item_drop_sets()
{
    int count=0;
    bool found=false;
    
    for(count=255; (count>0); --count)
    {
        for(int i=0; (i<11); ++i)
        {
            if(item_drop_sets[count].chance[i]!=0)
            {
                found=true;
                break;
            }
        }
        
        if(found)
        {
            break;
        }
    }
    
    return count+1;
}

int onItemDropSets()
{
    item_drop_set_list_size = MAXITEMDROPSETS;
    
    int index = select_data("Item Drop Sets",0,itemdropsetlist,"Edit","Done",lfont);
    
    while(index!=-1)
    {
        EditItemDropSet(index);
        index = select_data("Item Drop Sets",index,itemdropsetlist,"Edit","Done",lfont);
    }
    
    return D_O_K;
}

/********************************/
/********* onWarpRings **********/
/********************************/

int curr_ring;

void EditWarpRingScr(int ring,int index)
{
    char caption[40],buf[10];
    restore_mouse();
    int tempx5=warp_dlg[5].x;
    int tempx6=warp_dlg[6].x;
    int tempx10=warp_dlg[10].x;
    int tempx11=warp_dlg[11].x;
    int tempx12=warp_dlg[12].x;
    int tempx13=warp_dlg[13].x;
    
    int tempx[100];
    
    for(int m=17; m<100; m++)
    {
        tempx[m-17]=warp_dlg[m].x;
        
        if(m!=67)
        {
            warp_dlg[m].x = SCREEN_W+10;
        }
    }
    
    /*int tempx20=warp_dlg[20].x;
      int tempx21=warp_dlg[21].x;
      int tempx25=warp_dlg[25].x;
      int tempx26=warp_dlg[26].x;
      int tempx27=warp_dlg[27].x;
      int tempx28=warp_dlg[28].x;
    
      int tempx32=warp_dlg[32].x;
      int tempx33=warp_dlg[33].x;
      int tempx37=warp_dlg[37].x;
      int tempx38=warp_dlg[38].x;
      int tempx39=warp_dlg[39].x;
      int tempx40=warp_dlg[40].x;
    
      int tempx44=warp_dlg[44].x;
      int tempx45=warp_dlg[45].x;
      int tempx49=warp_dlg[49].x;
      int tempx50=warp_dlg[50].x;
      int tempx51=warp_dlg[51].x;
      int tempx52=warp_dlg[52].x;*/
    
    warp_dlg[5].x = SCREEN_W+10;
    warp_dlg[6].x = SCREEN_W+10;
    warp_dlg[10].x = SCREEN_W+10;
    warp_dlg[11].x = SCREEN_W+10;
    warp_dlg[12].x = SCREEN_W+10;
    warp_dlg[13].x = SCREEN_W+10;
    
    /*warp_dlg[20].x = SCREEN_W+10;
      warp_dlg[21].x = SCREEN_W+10;
      warp_dlg[25].x = SCREEN_W+10;
      warp_dlg[26].x = SCREEN_W+10;
      warp_dlg[27].x = SCREEN_W+10;
      warp_dlg[28].x = SCREEN_W+10;
      warp_dlg[32].x = SCREEN_W+10;
      warp_dlg[33].x = SCREEN_W+10;
      warp_dlg[37].x = SCREEN_W+10;
      warp_dlg[38].x = SCREEN_W+10;
      warp_dlg[39].x = SCREEN_W+10;
      warp_dlg[40].x = SCREEN_W+10;
      warp_dlg[44].x = SCREEN_W+10;
      warp_dlg[45].x = SCREEN_W+10;
      warp_dlg[49].x = SCREEN_W+10;
      warp_dlg[50].x = SCREEN_W+10;
      warp_dlg[51].x = SCREEN_W+10;
      warp_dlg[52].x = SCREEN_W+10;*/
    for(int i=0; i<4; i++)
    {
        warp_dlg[10+i].d2 = 0;
        warp_dlg[25+i].d2 = 0;
        warp_dlg[37+i].d2 = 0;
        warp_dlg[49+i].d2 = 0;
    }
    
    sprintf(caption,"Ring %d  Warp %d",ring,index+1);
    warp_dlg[0].dp = (void *)caption;
    warp_dlg[0].dp2=lfont;
    
    warp_dlg[1].dp = NULL;
    warp_dlg[1].dp3 = NULL;
    
    sprintf(buf,"%02X",misc.warp[ring].scr[index]);
    warp_dlg[8].d1=misc.warp[ring].dmap[index];
    warp_dlg[9].dp=buf;
    warp_dlg[24].dp=buf;
    warp_dlg[36].dp=buf;
    warp_dlg[48].dp=buf;
    warp_dlg[2].fg=warp_dlg[5].fg=vc(7);
    
    for(int i=0; i<4; i++)
        warp_dlg[10+i].d2 = 0;
        
    dmap_list_size=MAXDMAPS;
    dmap_list_zero=true;
    
    if(is_large)
        large_dialog(warp_dlg);
        
    int ret=zc_popup_dialog(warp_dlg,-1);
    
    if(ret==14 || ret==15)
    {
        saved=false;
        misc.warp[ring].dmap[index] = warp_dlg[8].d1;
        misc.warp[ring].scr[index] = xtoi(buf);
    }
    
    if(ret==15)
    {
        Map.dowarp2(ring,index);
        refresh(rALL);
    }
    
    warp_dlg[5].x = tempx5;
    warp_dlg[6].x = tempx6;
    warp_dlg[10].x = tempx10;
    warp_dlg[11].x = tempx11;
    warp_dlg[12].x = tempx12;
    warp_dlg[13].x = tempx13;
    
    for(int m=17; m<100; m++)
    {
        warp_dlg[m].x=tempx[m-17];
    }
    
    /*warp_dlg[20].x = tempx20;
      warp_dlg[21].x = tempx21;
      warp_dlg[25].x = tempx25;
      warp_dlg[26].x = tempx26;
      warp_dlg[27].x = tempx27;
      warp_dlg[28].x = tempx28;
    
      warp_dlg[32].x = tempx32;
      warp_dlg[33].x = tempx33;
      warp_dlg[37].x = tempx37;
      warp_dlg[38].x = tempx38;
      warp_dlg[39].x = tempx39;
      warp_dlg[40].x = tempx40;
    
      warp_dlg[44].x = tempx44;
      warp_dlg[45].x = tempx45;
      warp_dlg[49].x = tempx49;
      warp_dlg[50].x = tempx50;
      warp_dlg[51].x = tempx51;
      warp_dlg[52].x = tempx52;*/
    for(int i=0; i<4; i++)
    {
        warp_dlg[10+i].d2 = 0x80;
        warp_dlg[25+i].d2 = 0x80;
        warp_dlg[37+i].d2 = 0x80;
        warp_dlg[49+i].d2 = 0x80;
    }
    
    warp_dlg[1].dp = (void *) warp_tabs;
    warp_dlg[1].dp3 = (void *)warp_dlg;
    
}

int d_warplist_proc(int msg,DIALOG *d,int c)
{
    if(msg==MSG_DRAW)
    {
        int *xy = (int*)(d->dp3);
        int ring = curr_ring;
        int dmap = misc.warp[ring].dmap[d->d1];
        float temp_scale = 1;
        
        if(is_large)
        {
            temp_scale = 1.5; // Scale up by 1.5
        }
        
        drawdmap(dmap);
        
        if(xy[0]||xy[1])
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
        
        if(xy[2]||xy[3])
        {
            textprintf_ex(screen,font,d->x+int(xy[2]*temp_scale),d->y+int(xy[3]*temp_scale),jwin_pal[jcBOXFG],jwin_pal[jcBOX],"Map: %d ",DMaps[dmap].map+1);
        }
        
        if(xy[4]||xy[5])
        {
            textprintf_ex(screen,font,d->x+int(xy[4]*temp_scale),d->y+int(xy[5]*temp_scale),jwin_pal[jcBOXFG],jwin_pal[jcBOX],"Level:%2d ",DMaps[dmap].level);
        }
        
        if(xy[6]||xy[7])
        {
            textprintf_ex(screen,font,d->x+int(xy[6]*temp_scale),d->y+int(xy[7]*temp_scale),jwin_pal[jcBOXFG],jwin_pal[jcBOX],"Scr: 0x%02X ",misc.warp[ring].scr[d->d1]);
        }
    }
    
    return jwin_list_proc(msg,d,c);
}

int d_wclist_proc(int msg,DIALOG *d,int c)
{
    int d1 = d->d1;
    int ret = jwin_droplist_proc(msg,d,c);
    misc.warp[curr_ring].size=d->d1+3;
    
    if(d->d1 != d1)
        return D_CLOSE;
        
    return ret;
}

const char *wclist(int index, int *list_size)
{
    static char buf[2];
    
    if(index>=0)
    {
        if(index>6)
            index=6;
            
        sprintf(buf,"%d",index+3);
        return buf;
    }
    
    *list_size=7;
    return NULL;
}

//int warpringdmapxy[8] = {160,116,160,90,160,102,160,154};
int warpringdmapxy[8] = {80,26,80,0,80,12,80,78};

static ListData number_list(numberlist, &font);
static ListData wc_list(wclist, &font);

DIALOG warpring_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,          0,      0,    193,    166,    vc(14),                 vc(1),                   0,    D_EXIT,     0,          0,  NULL,                    NULL,   NULL            },
    { d_timer_proc,           0,      0,      0,      0,    0,                      0,                       0,    0,          0,          0,  NULL,                    NULL,   NULL            },
    { jwin_text_proc,        16,     33,     48,      8,    vc(14),                 vc(1),                   0,    0,          0,          0, (void *) "Count:",       NULL,   NULL            },
    { d_wclist_proc,         72,     29,     48,     16,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    0,          1,          0, (void *) &wc_list,       NULL,   NULL            },
    // 4
    { d_warplist_proc,       16,     50,     65,     71,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,    D_EXIT,     0,          0, (void *) &number_list,   NULL,   warpringdmapxy  },
    { jwin_button_proc,      26,    140,     61,     21,    vc(14),                 vc(1),                  13,    D_EXIT,     0,          0, (void *) "Edit",         NULL,   NULL            },
    { jwin_button_proc,     106,    140,     61,     21,    vc(14),                 vc(1),                  27,    D_EXIT,     0,          0, (void *) "Done",         NULL,   NULL            },
    { d_keyboard_proc,        0,      0,      0,      0,    0,                      0,                       0,    0,          KEY_F1,     0, (void *) onHelp,         NULL,   NULL            },
    { NULL,                   0,      0,      0,      0,    0,                      0,                       0,    0,          0,          0,  NULL,                    NULL,   NULL            }
};

int select_warp()
{
    misc.warp[curr_ring].size = vbound(misc.warp[curr_ring].size,3,9);
    number_list_zero = false;
    
    int ret=4;
    
    if(is_large)
        large_dialog(warpring_dlg);
        
    do
    {
        number_list_size = misc.warp[curr_ring].size;
        warpring_dlg[3].d1 = misc.warp[curr_ring].size-3;
        ret = zc_popup_dialog(warpring_dlg,ret);
    }
    while(ret==3);
    
    if(ret==6 || ret==0)
    {
        return -1;
    }
    
    return warpring_dlg[4].d1;
}

void EditWarpRing(int ring)
{
    char buf[40];
    sprintf(buf,"Ring %d Warps",ring);
    warpring_dlg[0].dp = buf;
    warpring_dlg[0].dp2 = lfont;
    curr_ring = ring;
    
    int index = select_warp();
    
    while(index!=-1)
    {
        EditWarpRingScr(ring,index);
        index = select_warp();
    }
}

int onWarpRings()
{
    number_list_size = 9;
    number_list_zero = true;
    
    int index = select_data("Warp Rings",0,numberlist,"Edit","Done",lfont);
    
    while(index!=-1)
    {
        EditWarpRing(index);
        number_list_size = 9;
        number_list_zero = true;
        index = select_data("Warp Rings",index,numberlist,"Edit","Done",lfont);
    }
    
    return D_O_K;
}

/********************************/
/********** onEnemies ***********/
/********************************/


const char *pattern_list(int index, int *list_size)
{

    if(index<0)
    {
        *list_size = zq255_quest_is_newer() ? MAXPATTERNS : MAXPATTERNS-1;    // "Spawn No Enemies" is 2.55's
        return NULL;
    }
    
    return pattern_string[index];
}

static ListData pattern_dlg_list(pattern_list, &font);

DIALOG pattern_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc, 72,   56,   176+1,  164+1,   vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Enemy Pattern", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_list_proc,       80,   124,   160+1,  58,   jwin_pal[jcTEXTFG],jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0, (void *) &pattern_dlg_list, NULL, NULL },
    // 3
    { jwin_button_proc,     90,   190,  61,   21,   vc(14),  vc(1),  'k',     D_EXIT,     0,             0, (void *) "O&K", NULL, NULL },
    { jwin_button_proc,     170,  190,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { jwin_text_proc,     90,  78,  61,   10,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Classic: pseudorandom locations near", NULL, NULL },
    { jwin_text_proc,     90,  88,  61,   10,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "the middle of the screen.", NULL, NULL },
    { jwin_text_proc,     90,  102,  61,   10,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Random: any available location", NULL, NULL },
    { jwin_text_proc,     90,  112,  61,   10,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "at a sufficient distance from Link.", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onPattern()
{
    byte p=Map.CurrScr()->pattern;
    pattern_dlg[0].dp2 = lfont;
    pattern_dlg[2].d1  = p;
    
    if(is_large)
        large_dialog(pattern_dlg);
        
    if(zc_popup_dialog(pattern_dlg,2) < 4)
    {
        saved=false;
        Map.CurrScr()->pattern = pattern_dlg[2].d1;
    }
    
    refresh(rMENU);
    return D_O_K;
}
