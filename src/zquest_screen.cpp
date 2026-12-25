//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  zquest_screen.cpp
//
//  A screen's own windows: palette, flags, secrets, data, items, enemies and layers.
//  (part of zquest.cpp until X.18)
//
//--------------------------------------------------------

#include "zquest_local.h"

DIALOG showpal_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,     24,   68,   272,  119,   vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "View Palette", NULL, NULL },
    { jwin_frame_proc,   30,   76+16,   260,  68,   0,       0,      0,       0,             FR_DEEP,       0,       NULL, NULL, NULL },
    { d_bitmap_proc,     32,   76+18,   256,  64,   0,       0,      0,       0,          0,             0,       NULL, NULL, NULL },
    { jwin_button_proc,     130,  144+18,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onShowPal()
{
    float palscale = is_large ? 1.5 : 1;
    
    BITMAP *palbmp = create_bitmap_ex(8,(int)(256*palscale),(int)(64*palscale));
    
    if(!palbmp)
        return D_O_K;
        
    showpal_dlg[0].dp2=lfont;
    
    for(int i=0; i<256; i++)
        rectfill(palbmp,(int)(((i&31)<<3)*palscale),(int)(((i&0xE0)>>2)*palscale), (int)((((i&31)<<3)+7)*palscale),(int)((((i&0xE0)>>2)+7)*palscale),i);
    showpal_dlg[2].dp=(void *)palbmp;
    
    if(is_large)
        large_dialog(showpal_dlg);
    zc_popup_dialog(showpal_dlg,2);
    destroy_bitmap(palbmp);
    return D_O_K;
}

DIALOG csetfix_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,        72,   80,   176+1,  96+1,   vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "CSet Fix", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_radio_proc,      104+22,  108,  80+1,   8+1,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Full Screen", NULL, NULL },
    { jwin_radio_proc,      104+22,  118+2,  80+1,   8+1,    vc(14),  vc(1),  0,       D_SELECTED, 0,             0, (void *) "Dungeon Floor", NULL, NULL },
    { d_dummy_proc,         120,  128,  80+1,   8+1,    vc(14),  vc(1),  0,       0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      104+22,  128+4,  80+1,   8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "All Layers", NULL, NULL },
    { jwin_button_proc,     90,   152,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     170,  152,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onCSetFix()
{
    restore_mouse();
    csetfix_dlg[0].dp2=lfont;
    int s=2,x2=14,y2=9;
    
    if(is_large)
        large_dialog(csetfix_dlg);
        
    if(zc_popup_dialog(csetfix_dlg,-1)==6)
    {
        Map.Ugo();
        
        if(csetfix_dlg[2].flags&D_SELECTED)
        {
            s=0;
            x2=16;
            y2=11;
        }
        
        if(csetfix_dlg[5].flags&D_SELECTED)
        {
            /*
              int drawmap, drawscr;
              if (CurrentLayer==0)
              {
              drawmap=Map.getCurrMap();
              drawscr=Map.getCurrScr();
              }
              else
              {
              drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
              drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
              if (drawmap<0)
              {
              return;
              }
              }
            
              saved=false;
              Map.Ugo();
            
              if(!(Map.AbsoluteScr(drawmap, drawscr)->valid&mVALID))
              {
              Map.CurrScr()->valid|=mVALID;
              Map.AbsoluteScr(drawmap, drawscr)->valid|=mVALID;
              Map.setcolor(Color);
              }
              for(int i=0; i<176; i++)
              {
              Map.AbsoluteScr(drawmap, drawscr)->data[i]=Combo;
              Map.AbsoluteScr(drawmap, drawscr)->cset[i]=CSet;
              }
              refresh(rMAP+rSCRMAP);
              */
        }
        
        for(int y=s; y<y2; y++)
        {
            for(int x=s; x<x2; x++)
            {
                Map.CurrScr()->cset[(y<<4)+x] = CSet;
            }
        }
        
        refresh(rMAP);
        saved = false;
    }
    
    return D_O_K;
}

DIALOG template_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc, 72,   80,   176+1,  116+1,   vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "NES Dungeon Template", NULL, NULL },
    { d_comboframe_proc,   178,  122+3,  20,  20,   0,       0,      0,       0,             FR_DEEP,       0,       NULL, NULL, NULL },
    { d_combo_proc,      180,  124+3,  16,   16,   0,       0,      0,       0,          0,             0,       NULL, NULL, NULL },
    //  { d_bitmap_proc,     180,  104,  16,   16,   0,       0,      0,       0,          0,             0,       NULL, NULL, NULL },
    { jwin_radio_proc,      104+33,  128+3,  64+1,   8+1,    vc(14),  vc(1),  0,       D_SELECTED, 0,             0, (void *) "Floor:", NULL, NULL },
    { jwin_radio_proc,      104+33,  148+3,  64+1,   8+1,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "No Floor", NULL, NULL },
    { jwin_button_proc,     90,   172,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     170,  172,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_text_proc,       104,  102,    16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "This copies the contents of",        NULL,   NULL },
    { jwin_text_proc,       104,  112,    16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "screen 83 of the current map.",    NULL,   NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onTemplate()
{
    static bool donethis=false;
    
    if(!donethis||!(key[KEY_LSHIFT]||key[KEY_RSHIFT]))
    {
        template_dlg[2].d1=Combo;
        template_dlg[2].fg=CSet;
        donethis=true;
    }
    
    restore_mouse();
    
    if(Map.getCurrScr()==TEMPLATE)
        return D_O_K;
        
    //  BITMAP *floor_bmp = create_bitmap_ex(8,16,16);
    //  if(!floor_bmp) return D_O_K;
    template_dlg[0].dp2=lfont;
    //  put_combo(floor_bmp,0,0,Combo,CSet,0,0);
    //  template_dlg[2].dp=floor_bmp;
    
    if(is_large)
        large_dialog(template_dlg);
        
    if(zc_popup_dialog(template_dlg,-1)==5)
    {
        saved=false;
        Map.Ugo();
        Map.Template((template_dlg[3].flags==D_SELECTED) ? template_dlg[2].d1 : -1, template_dlg[2].fg);
        refresh(rMAP+rSCRMAP);
    }
    
    //  destroy_bitmap(floor_bmp);
    return D_O_K;
}

DIALOG cpage_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc, 72,   20,   176+1,  212+1,  vc(14),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { d_ctext_proc,      160,  28,     0,  8,    vc(15),  vc(1),  0,       0,          0,             0, (void *) "Combo Page", NULL, NULL },
    { jwin_button_proc,     90,   182,  61,   21,   vc(14),  vc(1),  's',     D_EXIT,     0,             0, (void *) "&Set", NULL, NULL },
    { jwin_button_proc,     170,  182,  61,   21,   vc(14),  vc(1),  'c',     D_EXIT,     0,             0, (void *) "&Cancel", NULL, NULL },
    { jwin_button_proc,     90,   210,  61,   21,   vc(14),  vc(1),  'a',     D_EXIT,     0,             0, (void *) "Set &All", NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,       0,      0,       0,          KEY_F1,        0, (void *) onHelp, NULL, NULL },
    // 6
    { jwin_radio_proc,       76,  44,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "0"  , NULL, NULL },
    { jwin_radio_proc,       76,  52,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "1"  , NULL, NULL },
    { jwin_radio_proc,       76,  60,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "2"  , NULL, NULL },
    { jwin_radio_proc,       76,  68,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "3"  , NULL, NULL },
    { jwin_radio_proc,       76,  76,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "4"  , NULL, NULL },
    { jwin_radio_proc,       76,  84,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "5"  , NULL, NULL },
    { jwin_radio_proc,       76,  92,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "6"  , NULL, NULL },
    { jwin_radio_proc,       76, 100,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "7"  , NULL, NULL },
    { jwin_radio_proc,       76, 108,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "8"  , NULL, NULL },
    { jwin_radio_proc,       76, 116,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "9"  , NULL, NULL },
    { jwin_radio_proc,       76, 124,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "10" , NULL, NULL },
    { jwin_radio_proc,       76, 132,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "11" , NULL, NULL },
    { jwin_radio_proc,       76, 140,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "12" , NULL, NULL },
    { jwin_radio_proc,       76, 148,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "13" , NULL, NULL },
    { jwin_radio_proc,       76, 156,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "14" , NULL, NULL },
    { jwin_radio_proc,       76, 164,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "15" , NULL, NULL },
    { jwin_radio_proc,      120,  44,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "16" , NULL, NULL },
    { jwin_radio_proc,      120,  52,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "17" , NULL, NULL },
    { jwin_radio_proc,      120,  60,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "18" , NULL, NULL },
    { jwin_radio_proc,      120,  68,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "19" , NULL, NULL },
    { jwin_radio_proc,      120,  76,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "20" , NULL, NULL },
    { jwin_radio_proc,      120,  84,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "21" , NULL, NULL },
    { jwin_radio_proc,      120,  92,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "22" , NULL, NULL },
    { jwin_radio_proc,      120, 100,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "23" , NULL, NULL },
    { jwin_radio_proc,      120, 108,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "24" , NULL, NULL },
    { jwin_radio_proc,      120, 116,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "25" , NULL, NULL },
    { jwin_radio_proc,      120, 124,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "26" , NULL, NULL },
    { jwin_radio_proc,      120, 132,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "27" , NULL, NULL },
    { jwin_radio_proc,      120, 140,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "28" , NULL, NULL },
    { jwin_radio_proc,      120, 148,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "29" , NULL, NULL },
    { jwin_radio_proc,      120, 156,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "30" , NULL, NULL },
    { jwin_radio_proc,      120, 164,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "31" , NULL, NULL },
    { jwin_radio_proc,      164,  44,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "32" , NULL, NULL },
    { jwin_radio_proc,      164,  52,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "33" , NULL, NULL },
    { jwin_radio_proc,      164,  60,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "34" , NULL, NULL },
    { jwin_radio_proc,      164,  68,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "35" , NULL, NULL },
    { jwin_radio_proc,      164,  76,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "36" , NULL, NULL },
    { jwin_radio_proc,      164,  84,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "37" , NULL, NULL },
    { jwin_radio_proc,      164,  92,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "38" , NULL, NULL },
    { jwin_radio_proc,      164, 100,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "39" , NULL, NULL },
    { jwin_radio_proc,      164, 108,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "40" , NULL, NULL },
    { jwin_radio_proc,      164, 116,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "41" , NULL, NULL },
    { jwin_radio_proc,      164, 124,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "42" , NULL, NULL },
    { jwin_radio_proc,      164, 132,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "43" , NULL, NULL },
    { jwin_radio_proc,      164, 140,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "44" , NULL, NULL },
    { jwin_radio_proc,      164, 148,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "45" , NULL, NULL },
    { jwin_radio_proc,      164, 156,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "46" , NULL, NULL },
    { jwin_radio_proc,      164, 164,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "47" , NULL, NULL },
    { jwin_radio_proc,      208,  44,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "48" , NULL, NULL },
    { jwin_radio_proc,      208,  52,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "49" , NULL, NULL },
    { jwin_radio_proc,      208,  60,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "50" , NULL, NULL },
    { jwin_radio_proc,      208,  68,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "51" , NULL, NULL },
    { jwin_radio_proc,      208,  76,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "52" , NULL, NULL },
    { jwin_radio_proc,      208,  84,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "53" , NULL, NULL },
    { jwin_radio_proc,      208,  92,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "54" , NULL, NULL },
    { jwin_radio_proc,      208, 100,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "55" , NULL, NULL },
    { jwin_radio_proc,      208, 108,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "56" , NULL, NULL },
    { jwin_radio_proc,      208, 116,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "57" , NULL, NULL },
    { jwin_radio_proc,      208, 124,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "58" , NULL, NULL },
    { jwin_radio_proc,      208, 132,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "59" , NULL, NULL },
    { jwin_radio_proc,      208, 140,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "60" , NULL, NULL },
    { jwin_radio_proc,      208, 148,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "61" , NULL, NULL },
    { jwin_radio_proc,      208, 156,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "62" , NULL, NULL },
    { jwin_radio_proc,      208, 164,   33,   9,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "63" , NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onComboPage()
{
    for(int i=0; i<64; i++)
        cpage_dlg[i+6].flags = Map.CurrScr()->old_cpage==i?D_SELECTED:0;
        
    int ret = zc_popup_dialog(cpage_dlg,3);
    
    int p = 0;
    
    for(int i=0; i<64; i++)
    
        if(cpage_dlg[i+6].flags==D_SELECTED)
            p=i;
            
    if(ret==2)
    {
        saved=false;
        Map.CurrScr()->old_cpage = p;
    }
    
    if(ret==4 && jwin_alert("Confirm Overwrite","Set all combo pages","on this map?",NULL,"&Yes","&No",'y','n',lfont)==1)
    {
        saved=false;
        
        for(int i=0; i<=TEMPLATE; i++)
            Map.Scr(i)->old_cpage = p;
    }
    
    refresh(rALL);
    return D_O_K;
}

int d_sel_scombo_proc(int msg, DIALOG *d, int c)
{
    //these are here to bypass compiler warnings about unused arguments
    c=c;
    
    switch(msg)
    {
    case MSG_CLICK:
        while(gui_mouse_b())
        {
            int x = zc_min(zc_max(gui_mouse_x() - d->x,0)>>4, 15);
            int y = zc_min(zc_max(gui_mouse_y() - d->y,0)&0xF0, 160);
            
            if(x+y != d->d1)
            {
                d->d1 = x+y;
                custom_vsync();
                scare_mouse();
                d_sel_scombo_proc(MSG_DRAW,d,0);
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
        
        break;
        
    case MSG_DRAW:
    {
        blit((BITMAP*)(d->dp),screen,0,0,d->x,d->y,d->w,d->h);
        int x = d->x + (((d->d1)&15)<<4);
        int y = d->y + ((d->d1)&0xF0);
        rect(screen,x,y,x+15,y+15,vc(15));
    }
    break;
    }
    
    return D_O_K;
}

/*
static DIALOG sel_scombo_dlg[] =
{
  // (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
  { jwin_win_proc, 24,   16,   272+1,  216+1,  vc(14),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
  { d_sel_scombo_proc, 32,   24,   256,  176,  0,       0,      0,       0,          0,             0,       NULL, NULL, NULL },
  { jwin_button_proc,     90,   208,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0,       (void *) "OK", NULL, NULL },
  { jwin_button_proc,     170,  208,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0,       (void *) "Cancel", NULL, NULL },
  { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
  { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

void select_scombo(int &pos)
{
  go();
  Map.draw_template2(screen2,0,0);
  sel_scombo_dlg[1].dp = screen2;
  sel_scombo_dlg[1].d1 = pos;

  while (gui_mouse_b()) {
    //nothing
  }

  if(zc_do_dialog(sel_scombo_dlg,3)==2)
    pos = sel_scombo_dlg[1].d1;

  comeback();
}
*/

static DIALOG cflag_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,     60-12,   40,   200+24,  148,  vc(14),  vc(1),  0,       D_EXIT,          0,             0,       NULL, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_abclist_proc,       72-12-4,   60+4,   176+24+8,  92+3,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0,       NULL, NULL, NULL },
    { jwin_button_proc,     70,   163,  51,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     190,  163,  51,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { jwin_button_proc,     130,  163,  51,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Help", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

void questrev_help()
{
	jwin_alert("Help","The revision number of your quest.",NULL,NULL,"O&K",NULL,'k',16,lfont);
}

void questminrev_help()
{
	jwin_alert("Help","If a player's saved game was from a revision less than the minimum", "revision, they have to restart from the beginning.", "This is useful if you make major changes to your quest.","O&K",NULL,'k',16,lfont);
}

void ctype_help(int id)
{
    if(id < 0 || id >= cMAX) return;  // Sanity check
    
    if(id==0)
    {
        jwin_alert("Help","Select a Type, then click","this button to find out what it does.",NULL,"O&K",NULL,'k',0,lfont);
    }
    else if(id >= cCVUP && id <= cCVRIGHT)
    {
        char buf1[80];
        sprintf(buf1,"be moved %sward at 1/4 of his normal walking",id==cCVUP ? "up" : id==cCVDOWN ? "down" : id==cCVLEFT ? "left" : "right");
        jwin_alert(combo_class_buf[id].name,"While Link is standing on top of this, he will",buf1,"speed, until he collides with a solid combo.","O&K",NULL,'k',0,lfont);
    }
    else if((id >= cDAMAGE1 && id <= cDAMAGE4) || (id >= cDAMAGE5 && id <= cDAMAGE7))
    {
        char buf1[80];
        int lvl = (id < cDAMAGE5 ? (id - cDAMAGE1 + 1) : (id - cDAMAGE5 + 1));
        sprintf(buf1,"that protect against Damage Combo Level %d,",lvl);
        char buf2[80];
        int d = -combo_class_buf[id].modify_hp_amount/8;
        
        if(d==1)
            sprintf(buf2,"he is damaged for 1/2 of a heart.");
        else
            sprintf(buf2,"he is damaged for %d heart%s.", d/2, d == 2 ? "" : "s");
            
        jwin_alert(combo_class_buf[id].name,"If Link touches this combo without Boots",buf1,buf2, "O&K",NULL,'k',0,lfont);
    }
    else if(id >= cSLASHTOUCHY && id <= cBUSHNEXTTOUCHY)
    {
        char buf1[80];
        sprintf(buf1,"Identical to %s, but if slashing this combo",combotype_help_string[id*3]);
        jwin_alert(combo_class_buf[id].name,buf1,"changes it to another slash-affected combo,","then that combo will also change.","O&K",NULL,'k',0,lfont);
    }
    else if(id >= cSCRIPT1 && id <= cSCRIPT5)
    {
        jwin_alert(combo_class_buf[id].name,"This type has no built-in effect, but can be","given special significance with ZASM or ZScript.",NULL,"O&K",NULL,'k',0,lfont);
    }
    else
        jwin_alert(combo_class_buf[id].name,combotype_help_string[id*3],combotype_help_string[1+(id*3)],combotype_help_string[2+(id*3)],"O&K",NULL,'k',0,lfont);
}

void cflag_help(int id)
{
    if(id < 0 || id >= mfMAX) return;  // Sanity check
    
    if(id==0)
    {
        jwin_alert("Help","Select a Flag, then click","this button to find out what it does.",NULL,"O&K",NULL,'k',0,lfont);
    }
    else  if(id>=mfSECRETS01 && id <=mfSECRETS16)
    {
        char buf1[80];
        sprintf(buf1,"with Secret Combo %d. (Also, flagged Destructible Combos",id);
        jwin_alert(flag_string[id],"When Screen Secrets are triggered, this is replaced",buf1,"will use that Secret Combo instead of the Under Combo.)","O&K",NULL,'k',0,lfont);
    }
    else if(id >=37 && id <= 46)
    {
        char buf1[80];
        sprintf(buf1,"When the %d%s enemy in the Enemy List is spawned, it appears",(id-37)+1,((id-37)+1)==1?"st":((id-37)+1)==2?"nd":((id-37)+1)==3?"rd":"th");
        jwin_alert(flag_string[id],buf1,"on this flag instead of using the Enemy Pattern.","The uppermost, then leftmost, instance of this flag is used.","O&K",NULL,'k',0,lfont);
    }
    else if(id >= mfPUSHUDNS && id <= mfPUSHRINS)
    {
        char buf1[80];
        int t = ((id-mfPUSHUDNS) % 7);
        sprintf(buf1,"Allows Link to push the combo %s %s,",
                (t == 0) ? "up and down" : (t == 1) ? "left and right" : (t == 2) ? "in any direction" : (t == 3) ? "up" : (t == 4) ? "down" : (t == 5) ? "left" : "right",
                (id>=mfPUSHUDINS) ? "many times":"once");
        jwin_alert(flag_string[id],buf1,"triggering Block->Shutters but not Screen Secrets.","","O&K",NULL,'k',0,lfont);
    }
    else if(id >= mfSCRIPT1 && id <= mfSCRIPT5)
        jwin_alert(flag_string[id],"These flags have no built-in effect, but can be","given special significance with ZASM or ZScript.",NULL,"O&K",NULL,'k',0,lfont);
    else
        jwin_alert(flag_string[id],flag_help_string[id*3],flag_help_string[1+(id*3)],flag_help_string[2+(id*3)],"O&K",NULL,'k',0,lfont);
}

int select_cflag(const char *prompt,int index)
{
    const bool newer=zq_flags_listed();         // the names and numbers of 2.55 and 3.0
    
    if(newer)
    {
        zq_flags_make_list();
        index=zq_flags_index(index);
    }
    
    cflag_dlg[0].dp=(void *)prompt;
    cflag_dlg[0].dp2=lfont;
    cflag_dlg[2].d1=index;
    ListData select_cflag_list(newer ? zq_flags_list : flaglist, &font);
    cflag_dlg[2].dp=(void *) &select_cflag_list;
    
    if(is_large)
        large_dialog(cflag_dlg);
        
    int ret;
    
    do
    {
        ret=zc_popup_dialog(cflag_dlg,2);
        
        if(ret==5)
        {
            int id = cflag_dlg[2].d1;
            
            if(newer)
                zq_flag_help(zq_flags_at(id));
            else
                cflag_help(id);
        }
    }
    while(ret==5);
    
    if(ret==0||ret==4)
    {
        position_mouse_z(0);
        return -1;
    }
    
    return newer ? zq_flags_at(cflag_dlg[2].d1) : cflag_dlg[2].d1;
}

int select_flag(int &f)
{
    int ret=select_cflag("Flag Type",f);
    
    if(ret>=0)
    {
        f=ret;
        return true;
    }
    
    return false;
}

int d_scombo_proc(int msg,DIALOG *d,int c)
{
    //these are here to bypass compiler warnings about unused arguments
    c=c;
    
    switch(msg)
    {
    case MSG_CLICK:
    {
        int c2=d->d1;
        int cs=d->fg;
        int f=d->d2;
        
        if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
        {
            while(gui_mouse_b())
            {
                /* do nothing */
            }
            
            if(select_flag(f))
            {
                d->d2=f;
                
            }
        }
        else if(key[KEY_LSHIFT])
        {
            if(gui_mouse_b()&1)
            {
                d->d1++;
                
                if(d->d1>=MAXCOMBOS) d->d1=0;
            }
            else if(gui_mouse_b()&2)
            {
                d->d1--;
                
                if(d->d1<0) d->d1=MAXCOMBOS-1;
            }
        }
        else if(key[KEY_RSHIFT])
        {
            if(gui_mouse_b()&1)
            {
                d->fg++;
                
                if(d->fg>11) d->fg=0;
            }
            else if(gui_mouse_b()&2)
            {
                d->fg--;
                
                if(d->fg<0) d->fg=11;
            }
        }
        else if(key[KEY_ALT])
        {
            if(gui_mouse_b()&1)
            {
                d->d1 = Combo;
                d->fg = CSet;
            }
        }
        else
        {
            if(select_combo_2(c2, cs))
            {
                d->d1=c2;
                d->fg=cs;
            }
        }
        
        return D_REDRAW;
    }
    break;
    
    case MSG_DRAW:
        if(is_large)
        {
            d->w = 32;
            d->h = 32;
        }
        
        BITMAP *buf = create_bitmap_ex(8,16,16);
        BITMAP *bigbmp = create_bitmap_ex(8,d->w,d->h);
        
        if(buf && bigbmp)
        {
            clear_bitmap(buf);
            
            if(d->d1)
            {
                putcombo(buf,0,0,d->d1,d->fg);
                
                if(Flags&cFLAGS)
                    put_flags(buf,0,0,d->d1,d->fg,cFLAGS,d->d2);
            }
            
            stretch_blit(buf, bigbmp, 0,0, 16, 16, 0, 0, d->w, d->h);
            destroy_bitmap(buf);
            blit(bigbmp,screen,0,0,d->x-is_large,d->y-is_large,d->w,d->h);
            destroy_bitmap(bigbmp);
        }
        
        
        /*BITMAP *buf = create_bitmap_ex(8,16,16);
        if(buf)
        {
          clear_bitmap(buf);
          if(d->d1)
            putcombo(buf,0,0,d->d1,d->fg);
        
          blit(buf,screen,0,0,d->x,d->y,d->w,d->h);
          destroy_bitmap(buf);
        }*/
        break;
    }
    
    return D_O_K;
}

/*int d_scombo2_proc(int msg, DIALOG *d, int c)
{
  //these are here to bypass compiler warnings about unused arguments
  c=c;

  switch(msg)
  {
    case MSG_CLICK:
    if (key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
    {
      select_scombo(d->d1);
    }
    else
    {
      select_scombo(d->d1);
    }
    scare_mouse();
    d_scombo_proc(MSG_DRAW,d,0);
    unscare_mouse();
    break;


    case MSG_DRAW:
    BITMAP *buf = create_bitmap_ex(8,16,16);
    if(buf)
    {
      clear_bitmap(buf);
      Map.draw_secret2(buf,d->d1);
      blit(buf,screen,0,0,d->x,d->y,16,16);
      destroy_bitmap(buf);
    }
    break;
  }

  return D_O_K;
}*/

int onSecretF();

static int secret_burn_list[] =
{
    // dialog control number
    4, 5, 6, 7, 48, 49, 50, 51, 92, 93, 94, 95, -1
};

static int secret_arrow_list[] =
{
    // dialog control number
    8, 9, 10, 52, 53, 54, 96, 97, 98, -1
};

static int secret_bomb_list[] =
{
    // dialog control number
    11, 12, 55, 56, 99, 100, -1
};

static int secret_boomerang_list[] =
{
    // dialog control number
    13, 14, 15, 57, 58, 59, 101, 102, 103, -1
};

static int secret_magic_list[] =
{
    // dialog control number
    16, 17, 60, 61, 104, 105, -1
};

static int secret_sword_list[] =
{
    // dialog control number
    18, 19, 20, 21, 22, 23, 24, 25, 62, 63, 64, 65, 66, 67, 68, 69, 106, 107, 108, 109, 110, 111, 112, 113, -1
};

static int secret_misc_list[] =
{
    // dialog control number
    26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135, -1
};

static TABPANEL secret_tabs[] =
{
    // (text)
    { (char *)"Burn",       D_SELECTED,   secret_burn_list, 0, NULL },
    { (char *)"Arrow",       0,           secret_arrow_list, 0, NULL },
    { (char *)"Bomb",        0,           secret_bomb_list, 0, NULL },
    { (char *)"Boomerang",   0,           secret_boomerang_list, 0, NULL },
    { (char *)"Magic",       0,           secret_magic_list, 0, NULL },
    { (char *)"Sword",       0,           secret_sword_list, 0, NULL },
    { (char *)"Misc",        0,           secret_misc_list, 0, NULL },
    { NULL,                  0,           NULL, 0, NULL }
};

DIALOG secret_dlg[] =
{
    // (dialog proc)            (x)     (y)     (w)     (h)     (fg)        (bg)    (key)        (flags)  (d1)         (d2)   (dp)                             (dp2)   (dp3)
    {  jwin_win_proc,             0,      0,    301,    212,    vc(14),     vc(1),      0,       D_EXIT,     0,           0,  NULL,        NULL,   NULL                },
    {  jwin_tab_proc,             6,     25,    289,    156,    0,          0,          0,       0,          0,           0, (void *) secret_tabs,            NULL, (void *)secret_dlg  },
    {  jwin_button_proc,         80,    187,     61,     21,    vc(14),     vc(1),     13,       D_EXIT,     0,           0, (void *) "OK",                   NULL,   NULL                },
    {  jwin_button_proc,        160,    187,     61,     21,    vc(14),     vc(1),     27,       D_EXIT,     0,           0, (void *) "Cancel",               NULL,   NULL                },
    // 4
    {  jwin_text_proc,           12,     53,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Blue Candle",          NULL,   NULL                },
    {  jwin_text_proc,           12,     75,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Red Candle",           NULL,   NULL                },
    {  jwin_text_proc,           12,     97,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Wand Fire",            NULL,   NULL                },
    {  jwin_text_proc,           12,    119,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Din's Fire",           NULL,   NULL                },
    //8
    {  jwin_text_proc,           12,     53,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Wooden Arrow",         NULL,   NULL                },
    {  jwin_text_proc,           12,     75,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Silver Arrow",         NULL,   NULL                },
    {  jwin_text_proc,           12,     97,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Golden Arrow",         NULL,   NULL                },
    //11
    {  jwin_text_proc,           12,     53,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Bomb",                 NULL,   NULL                },
    {  jwin_text_proc,           12,     75,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Super Bomb",           NULL,   NULL                },
    //13
    {  jwin_text_proc,           12,     53,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Wooden Boomerang",     NULL,   NULL                },
    {  jwin_text_proc,           12,     75,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Magic Boomerang",      NULL,   NULL                },
    {  jwin_text_proc,           12,     97,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Fire Boomerang",       NULL,   NULL                },
    //16
    {  jwin_text_proc,           12,     53,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Wand Magic",           NULL,   NULL                },
    {  jwin_text_proc,           12,     75,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Reflected Magic",      NULL,   NULL                },
    //18
    {  jwin_text_proc,           12,     53,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Sword",                NULL,   NULL                },
    {  jwin_text_proc,           12,     75,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "White Sword",          NULL,   NULL                },
    {  jwin_text_proc,           12,     97,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Magic Sword",          NULL,   NULL                },
    {  jwin_text_proc,           12,    119,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Master Sword",         NULL,   NULL                },
    {  jwin_text_proc,          160,     53,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Sword Beam",           NULL,   NULL                },
    {  jwin_text_proc,          160,     75,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "White Sword Beam",     NULL,   NULL                },
    {  jwin_text_proc,          160,     97,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Magic Sword Beam",     NULL,   NULL                },
    {  jwin_text_proc,          160,    119,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Master Sword Beam",    NULL,   NULL                },
    //26
    {  jwin_text_proc,           12,     53,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Stairs",               NULL,   NULL                },
    {  jwin_text_proc,           12,     75,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Reflected Fireball",   NULL,   NULL                },
    {  jwin_text_proc,           12,     97,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Hookshot",             NULL,   NULL                },
    {  jwin_text_proc,           12,    119,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Wand",                 NULL,   NULL                },
    {  jwin_text_proc,           12,    141,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Hammer",               NULL,   NULL                },
    {  jwin_text_proc,           12,    163,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Any Weapon",           NULL,   NULL                },
    //32
    {  jwin_ctext_proc,         211,     53,     16,     16,    vc(11),     vc(1),      0,       0,          0,           0, (void *) "Flags 16-31",          NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 02",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 03",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 04",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 05",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 06",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 07",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 08",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 09",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 10",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 11",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 12",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 13",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 14",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 15",      NULL,   NULL                },
    {  d_dummy_proc,              0,      0,      0,      0,    0,          0,          0,       0,          FR_DEEP,     0, (void *) "Secret Combo 16",      NULL,   NULL                },
    //48 (burn)
    {  jwin_frame_proc,         108,     47,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,     69,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,     91,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,    113,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    //52 (arrow)
    {  jwin_frame_proc,         108,     47,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,     69,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,     91,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    //55 (bomb)
    {  jwin_frame_proc,         108,     47,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,     69,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    //57 (boomerang)
    {  jwin_frame_proc,         108,     47,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,     69,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,     91,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    //60 (magic)
    {  jwin_frame_proc,         108,     47,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,     69,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    //62 (sword)
    {  jwin_frame_proc,         108,     47,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,     69,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,     91,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,    113,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         256,     47,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         256,     69,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         256,     91,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         256,    113,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    //70 (misc)
    {  jwin_frame_proc,         108,     47,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,     69,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,     91,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,    113,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,    135,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         108,    157,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    //76
    {  jwin_frame_proc,         168,     69,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         190,     69,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         212,     69,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         234,     69,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         168,     91,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         190,     91,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         212,     91,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         234,     91,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         168,    113,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         190,    113,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         212,    113,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         234,    113,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         168,    135,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         190,    135,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         212,    135,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    {  jwin_frame_proc,         234,    135,     20,     20,    0,          0,          0,       0,          FR_DEEP,     0,  NULL,                            NULL,   NULL                },
    
    //92 (burn)
    {  d_scombo_proc,           110,     49,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,     71,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,     93,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,    115,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    //96 (arrow)
    {  d_scombo_proc,           110,     49,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,     71,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,     93,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    //99 (bomb)
    {  d_scombo_proc,           110,     49,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,     71,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    //101 (boomerang)
    {  d_scombo_proc,           110,     49,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,     71,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,     93,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    //104 (magic)
    {  d_scombo_proc,           110,     49,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,     71,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    //106 (sword)
    {  d_scombo_proc,           110,     49,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,     71,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,     93,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,    115,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           258,     49,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           258,     71,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           258,     93,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           258,    115,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    //114 (misc)
    {  d_scombo_proc,           110,     49,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,     71,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,     93,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,    115,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,    137,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           110,    159,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    //120
    {  d_scombo_proc,           170,     71,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           192,     71,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           214,     71,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           236,     71,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           170,     93,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           192,     93,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           214,     93,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           236,     93,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           170,    115,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           192,    115,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           214,    115,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           236,    115,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           170,    137,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           192,    137,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           214,    137,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  d_scombo_proc,           236,    137,     16,     16,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    //136
    {  d_keyboard_proc,           0,      0,      0,      0,    0,          0,          0,       0,          KEY_F1,      0, (void *) onHelp,                 NULL,   NULL                },
    {  d_keyboard_proc,           0,      0,      0,      0,    0,          0,          'f',     0,          0,           0, (void *) onSecretF,              NULL,   NULL                },
    {  d_timer_proc,              0,      0,      0,      0,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                },
    {  NULL,                      0,      0,      0,      0,    0,          0,          0,       0,          0,           0,  NULL,                            NULL,   NULL                }
};

int onSecretF()
{
    Flags^=cFLAGS;
    object_message(secret_dlg+1, MSG_DRAW, 0);
    return D_O_K;
}


int onSecretCombo()
{
    secret_dlg[0].dp2=lfont;
    
    
    mapscr *s;
    
    if(CurrentLayer==0)
    {
        s=Map.CurrScr();
    }
    else
    {
        //   s=TheMaps[(Map.CurrScr()->layermap[CurrentLayer-1]-1)*MAPSCRS+(Map.CurrScr()->layerscreen[CurrentLayer-1])];
        s=Map.AbsoluteScr((Map.CurrScr()->layermap[CurrentLayer-1]-1), (Map.CurrScr()->layerscreen[CurrentLayer-1]));
    }
    
    char secretcombonumstr[27];
    sprintf(secretcombonumstr,"Secret Combos for Layer %d", CurrentLayer);
    secret_dlg[0].dp = secretcombonumstr;
    
    secret_dlg[92].d1 = s->secretcombo[sBCANDLE];
    secret_dlg[92].fg = s->secretcset[sBCANDLE];
    secret_dlg[92].d2 = s->secretflag[sBCANDLE];
    
    secret_dlg[93].d1 = s->secretcombo[sRCANDLE];
    secret_dlg[93].fg = s->secretcset[sRCANDLE];
    secret_dlg[93].d2 = s->secretflag[sRCANDLE];
    
    secret_dlg[94].d1 = s->secretcombo[sWANDFIRE];
    secret_dlg[94].fg = s->secretcset[sWANDFIRE];
    secret_dlg[94].d2 = s->secretflag[sWANDFIRE];
    
    secret_dlg[95].d1 = s->secretcombo[sDINSFIRE];
    secret_dlg[95].fg = s->secretcset[sDINSFIRE];
    secret_dlg[95].d2 = s->secretflag[sDINSFIRE];
    
    secret_dlg[96].d1 = s->secretcombo[sARROW];
    secret_dlg[96].fg = s->secretcset[sARROW];
    secret_dlg[96].d2 = s->secretflag[sARROW];
    
    secret_dlg[97].d1 = s->secretcombo[sSARROW];
    secret_dlg[97].fg = s->secretcset[sSARROW];
    secret_dlg[97].d2 = s->secretflag[sSARROW];
    
    secret_dlg[98].d1 = s->secretcombo[sGARROW];
    secret_dlg[98].fg = s->secretcset[sGARROW];
    secret_dlg[98].d2 = s->secretflag[sGARROW];
    
    secret_dlg[99].d1 = s->secretcombo[sBOMB];
    secret_dlg[99].fg = s->secretcset[sBOMB];
    secret_dlg[99].d2 = s->secretflag[sBOMB];
    
    secret_dlg[100].d1 = s->secretcombo[sSBOMB];
    secret_dlg[100].fg = s->secretcset[sSBOMB];
    secret_dlg[100].d2 = s->secretflag[sSBOMB];
    
    for(int i=0; i<3; i++)
    {
        secret_dlg[101+i].d1 = s->secretcombo[sBRANG+i];
        secret_dlg[101+i].fg = s->secretcset[sBRANG+i];
        secret_dlg[101+i].d2 = s->secretflag[sBRANG+i];
    }
    
    for(int i=0; i<2; i++)
    {
        secret_dlg[104+i].d1 = s->secretcombo[sWANDMAGIC+i];
        secret_dlg[104+i].fg = s->secretcset[sWANDMAGIC+i];
        secret_dlg[104+i].d2 = s->secretflag[sWANDMAGIC+i];
    }
    
    for(int i=0; i<8; i++)
    {
        secret_dlg[106+i].d1 = s->secretcombo[sSWORD+i];
        secret_dlg[106+i].fg = s->secretcset[sSWORD+i];
        secret_dlg[106+i].d2 = s->secretflag[sSWORD+i];
    }
    
    secret_dlg[114].d1 = s->secretcombo[sSTAIRS];
    secret_dlg[114].fg = s->secretcset[sSTAIRS];
    secret_dlg[114].d2 = s->secretflag[sSTAIRS];
    
    secret_dlg[115].d1 = s->secretcombo[sREFFIREBALL];
    secret_dlg[115].fg = s->secretcset[sREFFIREBALL];
    secret_dlg[115].d2 = s->secretflag[sREFFIREBALL];
    
    for(int i=0; i<4; i++)
    {
        secret_dlg[116+i].d1 = s->secretcombo[sHOOKSHOT+i];
        secret_dlg[116+i].fg = s->secretcset[sHOOKSHOT+i];
        secret_dlg[116+i].d2 = s->secretflag[sHOOKSHOT+i];
    }
    
    for(int i=0; i<16; i++)
    {
        secret_dlg[120+i].d1 = s->secretcombo[sSECRET01+i];
        secret_dlg[120+i].fg = s->secretcset[sSECRET01+i];
        secret_dlg[120+i].d2 = s->secretflag[sSECRET01+i];
    }
    
    if(is_large)
    {
        large_dialog(secret_dlg,1.75);
        
        for(int i=48; i<92; i++)
        {
            secret_dlg[i].w = secret_dlg[i].h = 36;
        }
    }
    
    go();
    
    if(zc_do_dialog(secret_dlg,3) == 2)
    {
        saved = false;
        s->secretcombo[sBCANDLE] = secret_dlg[92].d1;
        s->secretcset[sBCANDLE] = secret_dlg[92].fg;
        s->secretflag[sBCANDLE] = secret_dlg[92].d2;
        
        s->secretcombo[sRCANDLE] = secret_dlg[93].d1;
        s->secretcset[sRCANDLE] = secret_dlg[93].fg;
        s->secretflag[sRCANDLE] = secret_dlg[93].d2;
        
        s->secretcombo[sWANDFIRE] = secret_dlg[94].d1;
        s->secretcset[sWANDFIRE] = secret_dlg[94].fg;
        s->secretflag[sWANDFIRE] = secret_dlg[94].d2;
        
        s->secretcombo[sDINSFIRE] = secret_dlg[95].d1;
        s->secretcset[sDINSFIRE] = secret_dlg[95].fg;
        s->secretflag[sDINSFIRE] = secret_dlg[95].d2;
        
        s->secretcombo[sARROW] = secret_dlg[96].d1;
        s->secretcset[sARROW] = secret_dlg[96].fg;
        s->secretflag[sARROW] = secret_dlg[96].d2;
        
        s->secretcombo[sSARROW] = secret_dlg[97].d1;
        s->secretcset[sSARROW] = secret_dlg[97].fg;
        s->secretflag[sSARROW] = secret_dlg[97].d2;
        
        s->secretcombo[sGARROW] = secret_dlg[98].d1;
        s->secretcset[sGARROW] = secret_dlg[98].fg;
        s->secretflag[sGARROW] = secret_dlg[98].d2;
        
        s->secretcombo[sBOMB] = secret_dlg[99].d1;
        s->secretcset[sBOMB] = secret_dlg[99].fg;
        s->secretflag[sBOMB] = secret_dlg[99].d2;
        
        s->secretcombo[sSBOMB] = secret_dlg[100].d1;
        s->secretcset[sSBOMB] = secret_dlg[100].fg;
        s->secretflag[sSBOMB] = secret_dlg[100].d2;
        
        for(int i=0; i<3; i++)
        {
            s->secretcombo[sBRANG+i] = secret_dlg[101+i].d1;
            s->secretcset[sBRANG+i] = secret_dlg[101+i].fg;
            s->secretflag[sBRANG+i] = secret_dlg[101+i].d2;
        }
        
        for(int i=0; i<2; i++)
        {
            s->secretcombo[sWANDMAGIC+i] = secret_dlg[104+i].d1;
            s->secretcset[sWANDMAGIC+i] = secret_dlg[104+i].fg;
            s->secretflag[sWANDMAGIC+i] = secret_dlg[104+i].d2;
        }
        
        for(int i=0; i<8; i++)
        {
            s->secretcombo[sSWORD+i] = secret_dlg[106+i].d1;
            s->secretcset[sSWORD+i] = secret_dlg[106+i].fg;
            s->secretflag[sSWORD+i] = secret_dlg[106+i].d2;
        }
        
        s->secretcombo[sSTAIRS] = secret_dlg[114].d1;
        s->secretcset[sSTAIRS] = secret_dlg[114].fg;
        s->secretflag[sSTAIRS] = secret_dlg[114].d2;
        
        s->secretcombo[sREFFIREBALL] = secret_dlg[115].d1;
        s->secretcset[sREFFIREBALL] = secret_dlg[115].fg;
        s->secretflag[sREFFIREBALL] = secret_dlg[115].d2;
        
        for(int i=0; i<4; i++)
        {
            s->secretcombo[sHOOKSHOT+i] = secret_dlg[116+i].d1;
            s->secretcset[sHOOKSHOT+i] = secret_dlg[116+i].fg;
            s->secretflag[sHOOKSHOT+i] = secret_dlg[116+i].d2;
        }
        
        for(int i=0; i<16; i++)
        {
            s->secretcombo[sSECRET01+i] = secret_dlg[120+i].d1;
            s->secretcset[sSECRET01+i] = secret_dlg[120+i].fg;
            s->secretflag[sSECRET01+i] = secret_dlg[120+i].d2;
        }
        
    }
    
    comeback();
    return D_O_K;
}

DIALOG under_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,     72,   60,   176+1,120+1,vc(14),  vc(1),  0,       D_EXIT,     0,             0, (void *) "Under Combo", NULL, NULL },
    { jwin_text_proc,    115,  83,   20,   20,   vc(14),  vc(1),  0,       0,          0,             0, (void *) "Current", NULL, NULL },
    { d_comboframe_proc, 122,  92,   20,   20,   0,       0,      0,       0,          FR_DEEP,       0,       NULL, NULL, NULL },
    { d_combo_proc,      124,  94,   16,   16,   0,       0,      0,       D_NOCLICK,  0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,    184,  83,   20,   20,   vc(14),  vc(1),  0,       0,          0,             0, (void *) "New", NULL, NULL },
    { d_comboframe_proc, 182,  92,   20,   20,   0,       0,      0,       0,          FR_DEEP,       0,       NULL, NULL, NULL },
    { d_combo_proc,      184,  94,   16,   16,   0,       0,      0,       0,          0,             0,       NULL, NULL, NULL },
    { jwin_button_proc,  90,   124,  61,   21,   vc(14),  vc(1),  's',     D_EXIT,     0,             0, (void *) "&Set", NULL, NULL },
    { jwin_button_proc,  170,  124,  61,   21,   vc(14),  vc(1),  'c',     D_EXIT,     0,             0, (void *) "&Cancel", NULL, NULL },
    { jwin_button_proc,  90,   152,  61,   21,   vc(14),  vc(1),  'a',     D_EXIT,     0,             0, (void *) "Set &All", NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,       0,      0,       0,          KEY_F1,        0, (void *) onHelp, NULL, NULL },
    { d_timer_proc,      0,    0,    0,    0,    0,       0,      0,       0,          0,             0,         NULL, NULL, NULL },
    { NULL,              0,    0,    0,    0,    0,       0,      0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onUnderCombo()
{
    if(zq255_quest_is_newer())
    {
        restore_mouse();
        zq_edit_undercombos(Map.getCurrMap(),Map.getCurrScr());
        refresh(rALL);
        return D_O_K;
    }

    under_dlg[0].dp2 = lfont;
    
    under_dlg[3].d1=Map.CurrScr()->undercombo;
    under_dlg[3].fg=Map.CurrScr()->undercset;
    
    under_dlg[6].d1=Combo;
    under_dlg[6].fg=CSet;
    
    if(is_large)
    {
        large_dialog(under_dlg);
        // Doesn't place "New" and "Current" text too well
        under_dlg[1].x=342;
        under_dlg[4].x=438;
    }
    
    int ret = zc_popup_dialog(under_dlg,-1);
    
    if(ret==7)
    {
        saved=false;
        Map.CurrScr()->undercombo = under_dlg[6].d1;
        Map.CurrScr()->undercset = under_dlg[6].fg;
    }
    
    if(ret==9 && jwin_alert("Confirm Overwrite","Set all Under Combos","on this map?",NULL,"&Yes","&No",'y','n',lfont)==1)
    {
        saved=false;
        
        for(int i=0; i<128; i++)
        {
            Map.Scr(i)->undercombo = under_dlg[6].d1;
            Map.Scr(i)->undercset = under_dlg[6].fg;
        }
    }
    
    return D_O_K;
}

DIALOG list_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,     60-12,   40,   200+24,  148,  vc(14),  vc(1),  0,       D_EXIT,          0,             0,       NULL, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_list_proc,       72-12-4,   60+4,   176+24+8,  92+3,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0,       NULL, NULL, NULL },
    { jwin_button_proc,     90,   163,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     170,  163,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

void ilist_rclick_func(int index, int x, int y);
DIALOG ilist_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,     60-12,   40,   200+24+24,  148,  vc(14),  vc(1),  0,       D_EXIT,          0,   0,       NULL, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,            0,       NULL, NULL, NULL },
    { d_ilist_proc,       72-12-4,   60+4,   176+24+8,  92+3,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG], 0, D_EXIT, 0,  0,  NULL, NULL, NULL },
    { jwin_button_proc,     90,   163,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "Edit", NULL, NULL },
    { jwin_button_proc,     170,  163,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Done", NULL, NULL },
    { jwin_button_proc,     220,   163,  61,   21,   vc(14),  vc(1),  13,     D_EXIT,     0,             0, (void *) "Edit", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL, NULL,  NULL }
};

DIALOG wlist_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,     60-12,   40,   200+24+24,  148,  vc(14),  vc(1),  0,       D_EXIT,          0,             0,       NULL, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { d_wlist_proc,       72-12-4,   60+4,   176+24+8,  92+3,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0,       NULL, NULL, NULL },
    { jwin_button_proc,     90,   163,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "Edit", NULL, NULL },
    { jwin_button_proc,     170,  163,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Done", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

DIALOG rlist_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,     60-12,   40,   200+24,  148,  vc(14),  vc(1),  0,       D_EXIT,          0,             0,       NULL, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_abclist_proc,       72-12-4,   60+4,   176+24+8,  92+3,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0,       NULL, NULL, NULL },
    { jwin_button_proc,     70,   163,  51,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     190,  163,  51,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { jwin_button_proc,     130,  163,  51,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Help", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};



/*
  typedef struct item_struct {
  char *s;
  int i;
  } item_struct;
  */
item_struct bii[iMax+1];
int bii_cnt=-1;

void build_bii_list(bool usenone)
{
    int start=bii_cnt=0;
    
    if(usenone)
    {
        bii[0].s = (char *)"(None)";
        bii[0].i = -2;
        bii_cnt=1;
        start=0;
    }
    
    for(int i=start; i<iMax; i++)
    {
        bii[bii_cnt].s = item_string[i];
        bii[bii_cnt].i = i;
        ++bii_cnt;
    }
    
    for(int i=start; i<bii_cnt-1; i++)
    {
        for(int j=i+1; j<bii_cnt; j++)
        {
            if(stricmp(bii[i].s,bii[j].s)>0 && strcmp(bii[j].s,""))
            {
                zc_swap(bii[i],bii[j]);
            }
        }
    }
}

const char *itemlist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = bii_cnt;
        return NULL;
    }
    
    return bii[index].s;
}

// disable items on dmaps stuff
int DI[iMax];
int nDI;

void initDI(int index)
{
    int j=0;
    
    for(int i=0; i<iMax; i++)
    {
        int index1=bii[i].i; // true index of item in dmap's DI list
        
        if(DMaps[index].disableditems[index1])
        {
            DI[j]=i;
            j++;
        }
    }
    
    nDI=j;
    
    for(int i=j; i<iMax; i++) DI[j]=0;
    
    return;
}

void insertDI(int id, int index)
{
    int trueid=bii[id].i;
    DMaps[index].disableditems[trueid] |= 1; //bit set
    initDI(index);
    return;
}

void deleteDI(int id, int index)
{
    int i=DI[id];
    int trueid=bii[i].i;
    DMaps[index].disableditems[trueid] &= (~1); // bit clear
    initDI(index);
    return;
}

const char *DIlist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = nDI;
        return NULL;
    }
    
    int i=DI[index];
    return bii[i].s;
    
}

int select_item(const char *prompt,int item,bool is_editor,int &exit_status)
{
    int index=0;
    
    for(int j=0; j<bii_cnt; j++)
    {
        if(bii[j].i == item)
        {
            index=j;
        }
    }
    
    ilist_dlg[0].dp=(void *)prompt;
    ilist_dlg[0].dp2=lfont;
    ilist_dlg[2].d1=index;
    ListData item_list(itemlist, &font);
    ilist_dlg[2].dp=(void *) &item_list;
    
    if(is_large)
        large_dialog(ilist_dlg);
        
    if(is_editor)
    {
        ilist_dlg[2].dp3 = (void *)&ilist_rclick_func;
        ilist_dlg[2].flags|=(D_USER<<1);
        ilist_dlg[3].dp = (void *)"Edit";
        ilist_dlg[4].dp = (void *)"Done";
        ilist_dlg[3].x = is_large?285:90;
        ilist_dlg[4].x = is_large?405:170;
        ilist_dlg[5].flags |= D_HIDDEN;
    }
    else
    {
        ilist_dlg[2].dp3 = NULL;
        ilist_dlg[2].flags&=~(D_USER<<1);
        ilist_dlg[3].dp = (void *)"OK";
        ilist_dlg[4].dp = (void *)"Cancel";
        ilist_dlg[3].x = is_large?240:60;
        ilist_dlg[4].x = is_large?350:135;
        ilist_dlg[5].flags &= ~D_HIDDEN;
    }
    
    exit_status=zc_popup_dialog(ilist_dlg,2);
    
    if(exit_status==0||exit_status==4)
    {
        position_mouse_z(0);
        return -1;
    }
    
    index = ilist_dlg[2].d1;
    position_mouse_z(0);
    return bii[index].i;
}

weapon_struct biw[wMAX];
int biw_cnt=-1;

void build_biw_list()
{
    int start=biw_cnt=0;
    
    for(int i=start; i<wMAX; i++)
    {
        biw[biw_cnt].s = (char *)weapon_string[i];
        biw[biw_cnt].i = i;
        ++biw_cnt;
    }
    
    for(int i=start; i<biw_cnt-1; i++)
    {
        for(int j=i+1; j<biw_cnt; j++)
            if(stricmp(biw[i].s,biw[j].s)>0 && strcmp(biw[j].s,""))
                zc_swap(biw[i],biw[j]);
    }
}

const char *weaponlist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = biw_cnt;
        return NULL;
    }
    
    return biw[index].s;
}

int select_weapon(const char *prompt,int weapon)
{
    if(biw_cnt==-1)
        build_biw_list();
        
    int index=0;
    
    for(int j=0; j<biw_cnt; j++)
    {
        if(biw[j].i == weapon)
        {
            index=j;
        }
    }
    
    wlist_dlg[0].dp=(void *)prompt;
    wlist_dlg[0].dp2=lfont;
    wlist_dlg[2].d1=index;
    ListData weapon_list(weaponlist, &font);
    wlist_dlg[2].dp=(void *) &weapon_list;
    
    if(is_large)
        large_dialog(wlist_dlg);
        
    int ret=zc_popup_dialog(wlist_dlg,2);
    
    if(ret==0||ret==4)
    {
        position_mouse_z(0);
        return -1;
    }
    
    index = wlist_dlg[2].d1;
    position_mouse_z(0);
    return biw[index].i;
}


item_struct bir[rMAX];
int bir_cnt=-1;

void build_bir_list()
{
    bir_cnt=0;
    
    for(int i=0; i<rMAX; i++)
    {
        if(roomtype_string[i][0]!='-')
        {
            bir[bir_cnt].s = (char *)roomtype_string[i];
            bir[bir_cnt].i = i;
            ++bir_cnt;
        }
    }
    
    for(int i=0; i<bir_cnt-1; i++)
    {
        for(int j=i+1; j<bir_cnt; j++)
        {
            if(stricmp(bir[i].s,bir[j].s)>0)
            {
                zc_swap(bir[i],bir[j]);
            }
        }
    }
}

const char *roomlist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = bir_cnt;
        return NULL;
    }
    
    return bir[index].s;
}

int select_room(const char *prompt,int room)
{
    if(bir_cnt==-1)
    {
        build_bir_list();
    }
    
    int index=0;
    
    for(int j=0; j<bir_cnt; j++)
    {
        if(bir[j].i == room)
        {
            index=j;
        }
    }
    
    rlist_dlg[0].dp=(void *)prompt;
    rlist_dlg[0].dp2=lfont;
    rlist_dlg[2].d1=index;
    ListData room_list(roomlist, &font);
    rlist_dlg[2].dp=(void *) &room_list;
    
    if(is_large)
        large_dialog(rlist_dlg);
        
    int ret;
    
    do
    {
        ret=zc_popup_dialog(rlist_dlg,2);
        
        if(ret==5)
        {
            int id = bir[rlist_dlg[2].d1].i;
            
            switch(id)
            {
            case rSP_ITEM:
                jwin_alert(roomtype_string[id],"If a Guy is set, he will offer an item to Link.","Also used for Item Cellar warps, and","'Armos/Chest->Item' and 'Dive For Item' combo flags.","O&K",NULL,'k',0,lfont);
                break;
                
            case rINFO:
                jwin_alert(roomtype_string[id],"Pay rupees to make one of three strings appear.","Strings and prices are set in","Misc. Data -> Info Types.","O&K",NULL,'k',0,lfont);
                break;
                
            case rMONEY:
                jwin_alert(roomtype_string[id],"If a Guy is set, he will offer rupees to Link.",NULL,NULL,"O&K",NULL,'k',0,lfont);
                break;
                
            case rGAMBLE:
                jwin_alert(roomtype_string[id],"The 'Money-Making Game' from The Legend of Zelda.","Risk losing up to 40 rupees for a","chance to win up to 50 rupees.","O&K",NULL,'k',0,lfont);
                break;
                
            case rREPAIR:
                jwin_alert(roomtype_string[id],"When the Guy's String vanishes,","Link loses a given amount of rupees.",NULL,"O&K",NULL,'k',0,lfont);
                break;
                
            case rRP_HC:
                jwin_alert(roomtype_string[id],"The Guy offers item 28 and item 30 to Link.","Taking one makes the other vanish forever.",NULL,"O&K",NULL,'k',0,lfont);
                break;
                
            case rGRUMBLE:
                jwin_alert(roomtype_string[id],"The Guy and his invisible wall won't vanish","until Link uses (and thus loses) a Bait item.","(Shutters won't open until the Guy vanishes, too.)","O&K",NULL,'k',0,lfont);
                break;
                
            case rTRIFORCE:
                jwin_alert(roomtype_string[id],"The Guy and his invisible wall won't vanish","unless Link has Triforces from levels 1-8.","(Shutters won't open until the Guy vanishes, too.)","O&K",NULL,'k',0,lfont);
                break;
                
            case rP_SHOP:
                jwin_alert(roomtype_string[id],"Similar to a Shop, but the items and String","won't appear until Link uses a Letter item.","(Or, if Link already has a Level 2 Letter item.)","O&K",NULL,'k',0,lfont);
                break;
                
            case rSHOP:
                jwin_alert(roomtype_string[id],"The Guy offers three items for a fee.","You can use the Shop as often as you want.","Items and prices are set in Misc. Data -> Shop Types.","O&K",NULL,'k',0,lfont);
                break;
                
            case rBOMBS:
                jwin_alert(roomtype_string[id],"The Guy offers to increase Link's Bombs","and Max. Bombs by 4, for a fee.","You can only buy it once.","O&K",NULL,'k',0,lfont);
                break;
                
            case rSWINDLE:
                jwin_alert(roomtype_string[id],"The Guy and his invisible wall won't vanish","until Link pays the fee or forfeits a Heart Container.","(Shutters won't open until the Guy vanishes, too.)","O&K",NULL,'k',0,lfont);
                break;
                
            case r10RUPIES:
                jwin_alert(roomtype_string[id],"10 instances of item 0 appear in a","diamond formation in the center of the screen.","No Guy or String needs to be set for this.","O&K",NULL,'k',0,lfont);
                break;
                
            case rWARP:
                jwin_alert(roomtype_string[id],"All 'Stair [A]' type combos send Link to","a destination in a given Warp Ring, based","on the combo's X position (<112, >136, or between).","O&K",NULL,'k',0,lfont);
                break;
                
            case rGANON:
                jwin_alert(roomtype_string[id],"Link holds up the Triforce, and Ganon appears.",NULL,"(Unless the current DMap's Dungeon Boss was beaten.)","O&K",NULL,'k',0,lfont);
                break;
                
            case rZELDA:
                jwin_alert(roomtype_string[id],"Four instances of enemy 85 appear","on the screen in front of the Guy.","(That's all it does.)","O&K",NULL,'k',0,lfont);
                break;
                
            case rMUPGRADE:
                jwin_alert(roomtype_string[id],"When the Guy's String finishes,","Link gains the 1/2 Magic Usage attribute.",NULL,"O&K",NULL,'k',0,lfont);
                break;
                
            case rLEARNSLASH:
                jwin_alert(roomtype_string[id],"When the Guy's String finishes,","Link gains the Slash attribute.",NULL,"O&K",NULL,'k',0,lfont);
                break;
                
            case rARROWS:
                jwin_alert(roomtype_string[id],"The Guy offers to increase Link's Arrows","and Max. Arrows by 10, for a fee.","You can only buy it once.","O&K",NULL,'k',0,lfont);
                break;
                
            case rTAKEONE:
                jwin_alert(roomtype_string[id],"The Guy offers three items.","Taking one makes the others vanish forever.","Item choices are set in Misc. Data -> Shop Types.","O&K",NULL,'k',0,lfont);
                break;
                
            default:
                jwin_alert("Help","Select a Room Type, then click","Help to find out what it does.",NULL,"O&K",NULL,'k',0,lfont);
                break;
            }
        }
    }
    while(ret==5);
    
    if(ret==0||ret==4)
    {
        position_mouse_z(0);
        return -1;
    }
    else
        index = rlist_dlg[2].d1;
        
    position_mouse_z(0);
    return bir[index].i;
}

static MENU seldata_rclick_menu[] =
{
    { (char *)"Copy",  NULL, NULL, 0, NULL },
    { (char *)"Paste", NULL, NULL, 0, NULL },
    { NULL,            NULL, NULL, 0, NULL }
};

static int seldata_copy;
static void (*seldata_paste_func)(int, int);

void seldata_rclick_func(int index, int x, int y)
{
    if(seldata_copy<0)
        seldata_rclick_menu[1].flags|=D_DISABLED;
    else
        seldata_rclick_menu[1].flags&=~D_DISABLED;
    
    int ret=popup_menu(seldata_rclick_menu, x, y);
    
    if(ret==0) // copy
        seldata_copy=index;
    else if(ret==1) // paste
    {
        seldata_paste_func(seldata_copy, index);
        saved=false;
    }
}

int select_data(const char *prompt,int index,const char *(proc)(int,int*), FONT *title_font, void (*copyFunc)(int, int))
{
    if(proc==NULL)
        return -1;
    
    list_dlg[0].dp=(void *)prompt;
    list_dlg[0].dp2=title_font;
    list_dlg[2].d1=index;
    ListData select_list(proc, &font);
    list_dlg[2].dp=(void *) &select_list;
    
    if(is_large)
        large_dialog(list_dlg);
    
    seldata_copy=-1;
    seldata_paste_func=copyFunc;
    if(copyFunc)
    {
        list_dlg[2].flags|=D_USER<<1;
        list_dlg[2].dp3=(void*)seldata_rclick_func;
    }
    else
    {
        list_dlg[2].flags&=~(D_USER<<1);
        list_dlg[2].dp3=0;
    }
    
    int ret=zc_popup_dialog(list_dlg,2);
    
    if(ret==0||ret==4)
    {
        position_mouse_z(0);
        return -1;
    }
    
    return list_dlg[2].d1;
}

int select_data(const char *prompt,int index,const char *(proc)(int,int*), const char *b1, const char *b2, FONT *title_font, void (*copyFunc)(int, int))
{
    if(proc==NULL)
        return -1;
        
    list_dlg[0].dp=(void *)prompt;
    list_dlg[0].dp2=title_font;
    list_dlg[2].d1=index;
    ListData select_data_list(proc, &font);
    list_dlg[2].dp=(void *) &select_data_list;
    list_dlg[3].dp=(void *)b1;
    list_dlg[4].dp=(void *)b2;
    
    if(is_large)
        large_dialog(list_dlg);
    
    seldata_copy=-1;
    seldata_paste_func=copyFunc;
    if(copyFunc)
    {
        list_dlg[2].flags|=D_USER<<1;
        list_dlg[2].dp3=(void*)seldata_rclick_func;
    }
    else
    {
        list_dlg[2].flags&=~(D_USER<<1);
        list_dlg[2].dp3=0;
    }
    
    int ret = zc_popup_dialog(list_dlg,2);
    list_dlg[3].dp=(void *) "OK";
    list_dlg[4].dp=(void *) "Cancel";
    
    if(ret==0||ret==4)
    {
        position_mouse_z(0);
        return -1;
    }
    
    position_mouse_z(0);
    return list_dlg[2].d1;
}

static int edit_scrdata1[] = // Flags 1
{
    //6,8,10,11,12,15,18,19,21,22,24,37,57,59,60,-1
    118,45,46,57,  119,21,58,22,24,54,55,8, //Ordered as they are on the dialog
    120,6,43,47,50,  121,37,42,12,135,23,  122,18,56,  -1
};

static int edit_scrdata3[] = // Flags 2
{
    //38,39,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,58,61,-1
    123,15,19,41,51,  124,38,39,48,49, 125,52,53,
    126,10,59,60,  127,11,44,128,129,130,131,132,  -1
};

static int edit_scrdata5[] = // Enemies
{
    7,16,17,25,36,107,108,109,110,111,112,113,20,114,115,116,-1
};

static int edit_scrdata2[] = // Data 1
{
    31,32,33,34,35,62,63,64,65,66,67,68,69,70,71,72,73,
    74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,
    93,94,97,98,133,134,-1
};

static int edit_scrdata4[] = // Data 2
{
    14,95,96,99,100,101,102,103,104,105,106,-1
};

static int edit_scrdata6[] = // Timed Warp
{
    26, 27, 28,29,30,40,117,-1
};

static TABPANEL scrdata_tabs[] =
{
    { (char *)"S.Flags 1", D_SELECTED, edit_scrdata1, 0, NULL },
    { (char *)"S.Flags 2", 0,          edit_scrdata3, 0, NULL },
    { (char *)"E.Flags",   0,          edit_scrdata5, 0, NULL },
    { (char *)"S.Data 1",  0,          edit_scrdata2, 0, NULL },
    { (char *)"S.Data 2",  0,          edit_scrdata4, 0, NULL },
    { (char *)"T.Warp",    0,          edit_scrdata6, 0, NULL },
    { NULL,                0,                   NULL, 0, NULL }
};


static char sfx_str_buf[42];

const char *sfxlist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,WAV_COUNT-1);
        sprintf(sfx_str_buf,"%d: %s",index, index ? sfx_string[index] : "(None)");
        return sfx_str_buf;
    }
    
    *list_size=WAV_COUNT;
    return NULL;
}

static char lenseffect_str_buf[15];

const char *lenseffectlist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,12);
        
        if(index==0)
        {
            sprintf(lenseffect_str_buf,"Normal");
        }
        else if(index<7)
        {
            sprintf(lenseffect_str_buf,"Hide layer %d", index);
        }
        else
        {
            sprintf(lenseffect_str_buf,"Reveal layer %d", index-6);
        }
        
        return lenseffect_str_buf;
    }
    
    *list_size=13;
    return NULL;
}

static ListData nextmap_list(nextmaplist, &font);
static ListData ns_list(nslist,&font);
static ListData screenmidi_list(screenmidilist, &font);
ListData sfx_list(sfxlist, &font);
static ListData lenseffect_list(lenseffectlist, &font);

DIALOG scrdata_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,       4,    53-29,   304+1+5+6,  156+1+38+7+10, vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Screen Data", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    // 2
    { jwin_button_proc,     90,   176+37,  61,   21,   vc(14),  vc(1),  'k',     D_EXIT,     0,             0, (void *) "O&K", NULL, NULL },
    { jwin_button_proc,     170,  176+37,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { d_keyboard_proc,        0,    0,    0,    0,    0,       0,      0,       0,          KEY_F1,        0, (void *) onHelp, NULL, NULL },
    { jwin_tab_proc,        7,   46,   295+15,  147+17,    vc(14),   vc(1),      0,      0,          1,             0, (void *) scrdata_tabs, NULL, (void *)scrdata_dlg },
    // 6
    { jwin_check_proc,      165,   78,   160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Block->Shutters", NULL, NULL },
    //Moved to E. Flags
    { jwin_check_proc,      165,  148,   160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Enemies->Item", NULL, NULL },
    
    { jwin_check_proc,      15,   178,   160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Dark Room", NULL, NULL },
    { d_dummy_proc,         160,  56-24,     0,  8,    vc(15),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    //S.Flags 2
    { jwin_check_proc,     165,   78,   160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Whistle->Stairs", NULL, NULL },
    { jwin_check_proc,     165,   118,   160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Toggle 'Allow Ladder'", NULL, NULL },
    
    { jwin_check_proc,     165,   148,   160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Use Maze Path", NULL, NULL },
    { d_dummy_proc,         160,  56-24,     0,  8,    vc(15),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    //S.Data 2
    { jwin_check_proc,     140,   168,   160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Play Secret SFX On Screen Entry", NULL, NULL },
    
    { jwin_check_proc,      15,   78,   160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Combos Affect Midair Link", NULL, NULL },
    //E.Flags
    { jwin_check_proc,      15,   178,   160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Traps Ignore Walkability", NULL, NULL },
    { jwin_check_proc,      165,  158,   160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Enemies->Secret", NULL, NULL },
    //18
    { jwin_check_proc,      165, 188,   160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Hold Up Item", NULL, NULL },
    //S.Flags 2
    { jwin_check_proc,      15,   88,   160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Cycle Combos On Screen Init", NULL, NULL },
    //E. Flags
    { jwin_check_proc,      15,   158,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "All Enemies Are Invisible", NULL, NULL },
    
    { jwin_check_proc,      15,   118,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Invisible Link", NULL, NULL },
    { jwin_check_proc,      15,   138,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "No Subscreen", NULL, NULL },
    
    { jwin_check_proc,      165,  168,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Sprites Carry Over In Warps", NULL, NULL },
    
    { jwin_check_proc,       15,  148,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "...But Don't Offset Screen", NULL, NULL },
    //E. Flags
    { jwin_check_proc,      165,  138,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Enemies Always Return", NULL, NULL },
    
    // These five now appear on the Timed Warp tab.
    { jwin_check_proc,      15,  118,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Timed Warps are Direct", NULL, NULL },
    { jwin_check_proc,      15,  128,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Secrets Disable Timed Warp", NULL, NULL },
    // 28
    { jwin_text_proc,       15,   88,  128,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Timed Warp Ticks:", NULL, NULL },
    { d_ticsedit_proc,      15,   98,  36,      16,    vc(12),  vc(1),  0,       0,          5,             0,       NULL, NULL, NULL },
    { jwin_text_proc,17+2+36+1, 98+4,   0,   8,    vc(11),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    
    { jwin_text_proc,          15,   68,     200,    8,    vc(14),   vc(1),      0,      0,          0,             0, (void *) "Screen State Carry Over:", NULL, NULL },
    { jwin_text_proc,          15,   88,     72,    8,    vc(14),   vc(1),      0,      0,          0,             0, (void *) "Next Map:", NULL, NULL },
    { jwin_text_proc,          15,   106,     96,    8,   vc(14),   vc(1),      0,      0,          0,             0, (void *) "Next Screen:", NULL, NULL },
    { jwin_droplist_proc,      90,   84,   54,   16,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       0,          1,             0, (void *) &nextmap_list, NULL, NULL },
//  { jwin_edit_proc,          90,    84,    32-6,   16,  vc(12),   vc(1),  0,       0,          3,             0,   NULL, NULL, NULL },
    { jwin_droplist_proc,      90,   102,   54,   16,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       0,          1,             0, (void *) &ns_list, NULL, NULL },
// { jwin_edit_proc,       17,   114,   32-6,   16,    vc(12),  vc(1),  0,       0,          2,             0,       NULL, NULL, NULL },
    // { d_hexedit_proc,      97,   102,   24-3,   16,    vc(12),  vc(1),  0,       0,          2,             0,       NULL, NULL, NULL },
    
    //Moved to E Flags
    { jwin_check_proc,      165,  168,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Enemies->Secret is Permanent", NULL, NULL },
    
    { jwin_check_proc,     165,  128,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Auto-Warps are Direct", NULL, NULL },
    //38
    { jwin_check_proc,      15,  128,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Save Point->Continue Here", NULL, NULL },
    { jwin_check_proc,      15,  138,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Save Game On Entry", NULL, NULL },
    // This now appears on the Timed Warp tab.
    { jwin_check_proc,      15,  138,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Timed Warp Is Random (A, B, C or D)", NULL, NULL },
    
    { jwin_check_proc,      15,   98,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Damage Combos Ignore Boots", NULL, NULL },
    //S.Flags 1
    { jwin_check_proc,     165,  138,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Sensitive Warps are Direct", NULL, NULL },
    { jwin_check_proc,     165,   88,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Secrets are Temporary", NULL, NULL },
    //44
    { jwin_check_proc,     165,  128,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Toggle 'No Diving'", NULL, NULL },
    //S.Flags 1
    { jwin_check_proc,      15,   78,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Treat as Interior Screen", NULL, NULL },
    { jwin_check_proc,      15,   88,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Treat as NES Dungeon Screen", NULL, NULL },
    { jwin_check_proc,     165,   98,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Hit All Triggers->Perm Secret", NULL, NULL },
    
    { jwin_check_proc,      15,  148,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Continue Here", NULL, NULL },
    { jwin_check_proc,      15,  158,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "No Continue Here After Warp", NULL, NULL },
    //50, S.Flags 1
    { jwin_check_proc,      165, 108,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Hit All Triggers->16-31", NULL, NULL },
    
    { jwin_check_proc,       15, 108,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Toggle Rings Affect Combos", NULL, NULL },
    { jwin_check_proc,       15, 178,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "FF Combos Wrap Around", NULL, NULL },
    { jwin_check_proc,       15, 188,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "No FFC Carryover", NULL, NULL },
    //S.Flags 1
    { jwin_check_proc,      15,  168,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Layer 3 Is Background", NULL, NULL },
    { jwin_check_proc,      15,  158,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Layer 2 Is Background", NULL, NULL },
    { jwin_check_proc,      165,  198,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Item Falls From Ceiling", NULL, NULL },
    { jwin_check_proc,      15,    98,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Sideview Gravity", NULL, NULL },
    { jwin_check_proc,      15,   128,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "No Link Marker in Minimap", NULL, NULL },
    //S. Flags 2
    { jwin_check_proc,      165,   88,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Whistle->Palette Change", NULL, NULL },
    { jwin_check_proc,      165,   98,  160+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Whistle->Dry Lake", NULL, NULL },
    { d_dummy_proc,         160,  56-24,     0,  8,    vc(15),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    //62
    { jwin_ctext_proc,       225,   68,  180,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "No Reset     /   No Carry Over", NULL, NULL },
    { jwin_ctext_proc,       225,   78,  140,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Secrets", NULL, NULL },
    { jwin_ctext_proc,       225,   88,  140,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Item", NULL, NULL },
    { jwin_ctext_proc,       225,   98,  140,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Special Item", NULL, NULL },
    { jwin_ctext_proc,       225,   108,  140,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Lock Block", NULL, NULL },
    { jwin_ctext_proc,       225,   118,  140,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Boss Lock Block", NULL, NULL },
    { jwin_ctext_proc,       225,   128,  140,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Chest", NULL, NULL },
    { jwin_ctext_proc,       225,   138,  140,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Locked Chest", NULL, NULL },
    { jwin_ctext_proc,       225,   148,  140,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Boss Locked Chest", NULL, NULL },
    { jwin_ctext_proc,       225,   168,  140,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Door Down(D)", NULL, NULL },
    { jwin_ctext_proc,       225,   178,  140,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Door Left(D)", NULL, NULL },
    { jwin_ctext_proc,       225,   188,  140,    8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Door Right(D)", NULL, NULL },
    //74
    { jwin_check_proc,      160,  78,  8+1,  8+1,       vc(14),        vc(1),              0,  0,    1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      160,  88,  8+1,  8+1,       vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      160,  98,  8+1,  8+1,       vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      160,  108,  8+1,  8+1,      vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      160,  118,  8+1,  8+1,      vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      160,  128,  8+1,  8+1,      vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      160,  138,  8+1,  8+1,      vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      160,  148,  8+1,  8+1,      vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      160,  168,  8+1,  8+1,      vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      160,  178,  8+1,  8+1,      vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      160,  188,  8+1,  8+1,      vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      280,  78,  8+1,  8+1,       vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      280,  88,  8+1,  8+1,       vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      280,  98,  8+1,  8+1,       vc(14),        vc(1),              0,  0,          1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      280,  108,  8+1,  8+1,      vc(14),        vc(1),              0,  0,  1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      280,  118,  8+1,  8+1,      vc(14),        vc(1),              0,  0,  1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      280,  128,  8+1,  8+1,      vc(14),        vc(1),              0,  0,  1,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      280,  138,  8+1,  8+1,      vc(14),        vc(1),              0,  0,  1,  0,       NULL, NULL, NULL },
    { jwin_check_proc,      280,  148,  8+1,  8+1,      vc(14),        vc(1),              0,  0,  1,  0,       NULL, NULL, NULL },
    //93
    { jwin_text_proc,       17,  130,    120,   8,      vc(11),        vc(1),              0,  0,  0,  0, (void *) "Screen MIDI:", NULL, NULL },
    { jwin_droplist_proc,   17,  138,   133,   16, jwin_pal[jcTEXTFG], jwin_pal[jcTEXTBG], 0,  0,  1,  0, (void *) &screenmidi_list, NULL, NULL },
    { jwin_text_proc,       17,   68,   200,    8,      vc(14),        vc(1),              0,  0,  0,  0, (void *) "Damage Combo Sensitivity:", NULL, NULL },
    { jwin_edit_proc,      140,   66,    40,   16,      vc(12),        vc(1),              0,  0,  1,  0,       NULL, NULL, NULL },
    //97
    { jwin_ctext_proc,     225,   158,  140,     8,     vc(14),        vc(1),              0,  0,  0,  0, (void *) "Door Up(D)", NULL, NULL },
    { jwin_check_proc,     160,   158,  8+1,   8+1,     vc(14),        vc(1),              0,  0,  1,  0,       NULL, NULL, NULL },
    
    { jwin_text_proc,       17,   88,   200,     8,     vc(14),         vc(1),             0,  0,  0,  0, (void *) "Ambient Sound:", NULL, NULL },
    { jwin_droplist_proc,  140,   86,   140,    16,          0,             0,             0,  0,  3,  0, (void *) & sfx_list, NULL, NULL },
    
    { jwin_text_proc,       17,   108,   200,    8,     vc(14),         vc(1),             0,  0,  0,  0, (void *) "Boss Roar Sound:", NULL, NULL },
    { jwin_droplist_proc,  140,   106,   140,   16,         0,             0,              0,  0,  3,  0, (void *) & sfx_list, NULL, NULL },
    
    { jwin_text_proc,       17,   148,   200,    8,     vc(14),         vc(1),             0,  0,  0,  0, (void *) "Secret Sound:", NULL, NULL },
    { jwin_droplist_proc,  140,   146,   140,   16,          0,             0,             0,  0,  3,  0, (void *) & sfx_list, NULL, NULL },
    { jwin_text_proc,       17,   128,   200,    8,     vc(14),         vc(1),             0,  0,  0,  0, (void *) "Hold Up Item Sound:", NULL, NULL },
    { jwin_droplist_proc,  140,   126,   140,   16,          0,             0,             0,  0,  3,  0, (void *) & sfx_list, NULL, NULL },
    //107
    { jwin_check_proc,      15,   78,   160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0,       NULL, NULL, NULL }, // Zora
    { jwin_check_proc,      15,   88,   160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0,       NULL, NULL, NULL }, // Corner Traps
    { jwin_check_proc,      15,   98,   160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0,       NULL, NULL, NULL }, // Middle Traps
    { jwin_check_proc,      15,   108,  160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0,       NULL, NULL, NULL }, // Falling Rocks
    { jwin_check_proc,      15,   118,  160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0,       NULL, NULL, NULL }, // Statue Fire
    { jwin_check_proc,      15,   138,  160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0, (void *) "First Enemy Is 'Ring Leader'", NULL, NULL },
    { jwin_check_proc,      15,   148,  160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0, (void *) "First Enemy Carries Item", NULL, NULL },
    // 'Invisible Enemies' goes between these two
    { jwin_check_proc,      15,   168,  160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0, (void *) "Dungeon Boss (Don't Return)", NULL, NULL },
    { jwin_text_proc,       15,   68,     200,    8,     vc(14),        vc(1),             0,  0,  0,  0, (void *) "Environmental Enemies:", NULL, NULL },
    { jwin_text_proc,       15,   128,    200,    8,     vc(14),        vc(1),             0,  0,  0,  0, (void *) "Enemy Flags:", NULL, NULL },
    { jwin_text_proc,       15,   68,     200,    8,     vc(14),        vc(1),             0,  0,  0,  0, (void *) "Timed Warp: After a given time, Side Warp A is triggered.", NULL, NULL },
    //118
    { jwin_text_proc,       15,   68,     120,    8,     vc(11),        vc(1),             0,  0,  0,  0, (void *) "Room Type", NULL, NULL },
    { jwin_text_proc,       15,  108,     120,    8,     vc(11),        vc(1),             0,  0,  0,  0, (void *) "View", NULL, NULL },
    { jwin_text_proc,      165,   68,     120,    8,     vc(11),        vc(1),             0,  0,  0,  0, (void *) "Secrets", NULL, NULL },
    { jwin_text_proc,      165,  118,     120,    8,     vc(11),        vc(1),             0,  0,  0,  0, (void *) "Warp", NULL, NULL },
    { jwin_text_proc,      165,  178,     120,    8,     vc(11),        vc(1),             0,  0,  0,  0, (void *) "Items", NULL, NULL },
    { jwin_text_proc,       15,   68,     120,    8,     vc(11),        vc(1),             0,  0,  0,  0, (void *) "Combos", NULL, NULL },
    { jwin_text_proc,       15,  118,     120,    8,     vc(11),        vc(1),             0,  0,  0,  0, (void *) "Save", NULL, NULL },
    { jwin_text_proc,       15,  168,     120,    8,     vc(11),        vc(1),             0,  0,  0,  0, (void *) "FFC", NULL, NULL },
    { jwin_text_proc,      165,   68,     120,    8,     vc(11),        vc(1),             0,  0,  0,  0, (void *) "Whistle", NULL, NULL },
    { jwin_text_proc,      165,  108,     120,    8,     vc(11),        vc(1),             0,  0,  0,  0, (void *) "Misc.", NULL, NULL },
    //128
    { jwin_check_proc,     165,  138,   160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0, (void *) "General Use 1 (Scripts)", NULL, NULL },
    { jwin_check_proc,     165,  148,   160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0, (void *) "General Use 2 (Scripts)", NULL, NULL },
    { jwin_check_proc,     165,  158,   160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0, (void *) "General Use 3 (Scripts)", NULL, NULL },
    { jwin_check_proc,     165,  168,   160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0, (void *) "General Use 4 (Scripts)", NULL, NULL },
    { jwin_check_proc,     165,  178,   160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0, (void *) "General Use 5 (Scripts)", NULL, NULL },
    
    { jwin_text_proc,       17,  160,     120,    8,     vc(11),        vc(1),             0,  0,  0,  0, (void *) "Lens Effect:", NULL, NULL },
    { jwin_droplist_proc,   17,  168,     133,   16,          0,            0,             0,  0,  0,  0, (void *) & lenseffect_list, NULL, NULL },
    
    { jwin_check_proc,     165,  158,   160+1,  8+1,     vc(14),        vc(1),             0,  0,  1,  0, (void *) "Maze Overrides Side Warps", NULL, NULL },
    { NULL,                  0,    0,       0,    0,          0,            0,             0,  0,  0,  0,       NULL, NULL,  NULL }
};

int onScrData()
{
    restore_mouse();
    char timedstring[6];
// char nmapstring[4];
// char nscrstring[3];
    char csensstring[2];
    char tics_secs_str[80];
    sprintf(tics_secs_str, "=0.00 seconds");
    char zora_str[85];
    char ctraps_str[85];
    char mtraps_str[85];
    char fallrocks_str[85];
    char statues_str[94];
    
    sprintf(zora_str, "Zora");
    sprintf(ctraps_str, "Corner Traps");
    sprintf(mtraps_str, "Middle Traps");
    sprintf(fallrocks_str, "Falling Rocks");
    sprintf(statues_str, "Statues Shoot Fireballs");
    
    {
        bool foundzora = false;
        bool foundctraps = false;
        bool foundmtraps = false;
        bool foundfallrocks = false;
        bool foundstatues = false;
        
        for(int i=0; i<eMAXGUYS && !(foundzora && foundctraps && foundmtraps && foundfallrocks && foundstatues); i++)
        {
            if(!foundzora && guysbuf[i].flags2 & eneflag_zora)
            {
                sprintf(zora_str, "Zora (1 x %s)", guy_string[i]);
                foundzora = true;
            }
            
            if(!foundctraps && guysbuf[i].flags2 & eneflag_trap)
            {
                sprintf(ctraps_str, "Corner Traps (4 x %s)", guy_string[i]);
                foundctraps = true;
            }
            
            if(!foundmtraps && guysbuf[i].flags2 & eneflag_trp2)
            {
                sprintf(mtraps_str, "Middle Traps (2 x %s)", guy_string[i]);
                foundmtraps = true;
            }
            
            if(!foundfallrocks && guysbuf[i].flags2 & eneflag_rock)
            {
                sprintf(fallrocks_str, "Falling Rocks (3 x %s)", guy_string[i]);
                foundfallrocks = true;
            }
            
            if(!foundstatues && guysbuf[i].flags2 & eneflag_fire)
            {
                sprintf(statues_str, "Shooting Statues (%s per combo)", guy_string[i]);
                foundstatues = true;
            }
        }
    }
    scrdata_dlg[107].dp= zora_str;
    scrdata_dlg[108].dp= ctraps_str;
    scrdata_dlg[109].dp= mtraps_str;
    scrdata_dlg[110].dp= fallrocks_str;
    scrdata_dlg[111].dp= statues_str;
    
    scrdata_dlg[0].dp2=lfont;
    sprintf(timedstring,"%d",Map.CurrScr()->timedwarptics);
//  sprintf(nmapstring,"%d",(int)Map.CurrScr()->nextmap);
// sprintf(nscrstring,"%x",(int)Map.CurrScr()->nextscr);
    sprintf(csensstring,"%d",(int)Map.CurrScr()->csensitive);
    
    byte f = Map.CurrScr()->flags;
    
    for(int i=0; i<8; i++)
    {
        scrdata_dlg[i+6].flags = (f&1) ? D_SELECTED : 0;
        f>>=1;
    }
    
    f = Map.CurrScr()->flags2 >> 4;
    
    for(int i=0; i<4; i++)
    {
        scrdata_dlg[i+14].flags = (f&1) ? D_SELECTED : 0;
        f>>=1;
    }
    
    f = Map.CurrScr()->flags3;
    
    for(int i=0; i<8; i++)
    {
        scrdata_dlg[i+18].flags = (f&1) ? D_SELECTED : 0;
        f>>=1;
    }
    
    f = Map.CurrScr()->flags4;
    scrdata_dlg[26].flags = (f&4) ? D_SELECTED : 0;
    scrdata_dlg[27].flags = (f&8) ? D_SELECTED : 0;
    scrdata_dlg[29].dp=timedstring;
    scrdata_dlg[30].dp=tics_secs_str;
// scrdata_dlg[34].dp=nmapstring;
    scrdata_dlg[34].d1 = (Map.CurrScr()->nextmap);
// scrdata_dlg[35].dp=nscrstring;
    scrdata_dlg[35].d1 = (Map.CurrScr()->nextscr);
    scrdata_dlg[96].dp=csensstring;
    scrdata_dlg[100].d1= (int)Map.CurrScr()->oceansfx;
    scrdata_dlg[102].d1= (int)Map.CurrScr()->bosssfx;
    scrdata_dlg[104].d1= (int)Map.CurrScr()->secretsfx;
    scrdata_dlg[106].d1= (int)Map.CurrScr()->holdupsfx;
    scrdata_dlg[36].flags = (f&16) ? D_SELECTED : 0;
    //scrdata_dlg[37].flags = (f&32) ? D_SELECTED : 0;
    scrdata_dlg[38].flags = (f&64) ? D_SELECTED : 0;
    scrdata_dlg[39].flags = (f&128) ? D_SELECTED : 0;
    f = Map.CurrScr()->flags5;
    scrdata_dlg[40].flags = (f&1) ? D_SELECTED : 0;
    scrdata_dlg[41].flags = (f&2) ? D_SELECTED : 0;
    scrdata_dlg[37].flags = (f&4) ? D_SELECTED : 0;
    scrdata_dlg[42].flags = (f&8) ? D_SELECTED : 0;
    scrdata_dlg[43].flags = (f&16) ? D_SELECTED : 0;
    scrdata_dlg[44].flags = (f&64) ? D_SELECTED : 0;
    scrdata_dlg[53].flags = (f&128) ? D_SELECTED : 0;
    f = Map.CurrScr()->flags6;
    scrdata_dlg[45].flags = (f&1) ? D_SELECTED : 0;
    scrdata_dlg[46].flags = (f&2) ? D_SELECTED : 0;
    scrdata_dlg[47].flags = (f&4) ? D_SELECTED : 0;
    scrdata_dlg[48].flags = (f&8) ? D_SELECTED : 0;
    scrdata_dlg[49].flags = (f&16) ? D_SELECTED : 0;
    scrdata_dlg[50].flags = (f&32) ? D_SELECTED : 0;
    scrdata_dlg[51].flags = (f&64) ? D_SELECTED : 0;
    scrdata_dlg[52].flags = (f&128) ? D_SELECTED : 0;
    f = Map.CurrScr()->flags7;
    scrdata_dlg[54].flags = (f&1) ? D_SELECTED : 0;
    scrdata_dlg[55].flags = (f&2) ? D_SELECTED : 0;
    scrdata_dlg[56].flags = (f&4) ? D_SELECTED : 0;
    scrdata_dlg[57].flags = (f&8) ? D_SELECTED : 0;
    scrdata_dlg[58].flags = (f&16) ? D_SELECTED : 0;
    scrdata_dlg[59].flags = (f&64) ? D_SELECTED : 0;
    scrdata_dlg[60].flags = (f&128) ? D_SELECTED : 0;
    f = Map.CurrScr()->flags8;
    scrdata_dlg[128].flags = (f&1) ? D_SELECTED : 0;
    scrdata_dlg[129].flags = (f&2) ? D_SELECTED : 0;
    scrdata_dlg[130].flags = (f&4) ? D_SELECTED : 0;
    scrdata_dlg[131].flags = (f&8) ? D_SELECTED : 0;
    scrdata_dlg[132].flags = (f&16) ? D_SELECTED : 0;
    scrdata_dlg[135].flags = (f&32) ? D_SELECTED : 0;
    
    word g = Map.CurrScr()->noreset;
    scrdata_dlg[74].flags = (g&mSECRET) ? D_SELECTED : 0;
    scrdata_dlg[75].flags = (g&mITEM) ? D_SELECTED : 0;
    scrdata_dlg[76].flags = (g&mBELOW) ? D_SELECTED : 0;
    scrdata_dlg[77].flags = (g&mLOCKBLOCK) ? D_SELECTED : 0;
    scrdata_dlg[78].flags = (g&mBOSSLOCKBLOCK) ? D_SELECTED : 0;
    scrdata_dlg[79].flags = (g&mCHEST) ? D_SELECTED : 0;
    scrdata_dlg[80].flags = (g&mLOCKEDCHEST) ? D_SELECTED : 0;
    scrdata_dlg[81].flags = (g&mBOSSCHEST) ? D_SELECTED : 0;
    scrdata_dlg[82].flags = (g&mDOOR_DOWN) ? D_SELECTED : 0;
    scrdata_dlg[83].flags = (g&mDOOR_LEFT) ? D_SELECTED : 0;
    scrdata_dlg[84].flags = (g&mDOOR_RIGHT) ? D_SELECTED : 0;
    scrdata_dlg[98].flags = (g&mDOOR_UP) ? D_SELECTED : 0;
    g = Map.CurrScr()->nocarry;
    scrdata_dlg[85].flags = (g&mSECRET) ? D_SELECTED : 0;
    scrdata_dlg[86].flags = (g&mITEM) ? D_SELECTED : 0;
    scrdata_dlg[87].flags = (g&mBELOW) ? D_SELECTED : 0;
    scrdata_dlg[88].flags = (g&mLOCKBLOCK) ? D_SELECTED : 0;
    scrdata_dlg[89].flags = (g&mBOSSLOCKBLOCK) ? D_SELECTED : 0;
    scrdata_dlg[90].flags = (g&mCHEST) ? D_SELECTED : 0;
    scrdata_dlg[91].flags = (g&mLOCKEDCHEST) ? D_SELECTED : 0;
    scrdata_dlg[92].flags = (g&mBOSSCHEST) ? D_SELECTED : 0;
    
    scrdata_dlg[94].d1 = (Map.CurrScr()->screen_midi>=0)?(Map.CurrScr()->screen_midi+1):(-(Map.CurrScr()->screen_midi+1));
    scrdata_dlg[134].d1 = Map.CurrScr()->lens_layer==llNORMAL?0:(Map.CurrScr()->lens_layer&llLENSSHOWS?6:0)+(Map.CurrScr()->lens_layer&7)+1;
    
    // A 2.55/3.0 quest's flags and states without a box here stay as they are (2.55/3.0 Screen Data
    // has the ones upstream shows). From MAP version 37 a screen plays one of the quest's music
    // objects, which that window picks: the MIDI list only shows whether there is one.
    const bool newer = zq255_quest_is_newer();
    const int unshown = newer ? 0xFFFF : 0, lens_was = scrdata_dlg[134].d1;
    
    if(newer && zq255_map_version()>=37)
        scrdata_dlg[94].flags |= D_DISABLED;
    else
        scrdata_dlg[94].flags &= ~D_DISABLED;
    
    byte h=Map.CurrScr()->enemyflags;
    
    for(int i=0; i<8; i++)
    {
        scrdata_dlg[i+107].flags = (h&1)?D_SELECTED:0;
        h>>=1;
    }
    
    if(is_large)
        large_dialog(scrdata_dlg);
        
    if(zc_popup_dialog(scrdata_dlg,-1)==2)
    {
        f=0;
        
        for(int i=7; i>=0; i--)
        {
            f<<=1;
            f |= scrdata_dlg[i+6].flags & D_SELECTED ? 1:0;
        }
        
        Map.CurrScr()->flags = f;
        
        f=0;
        
        for(int i=3; i>=0; i--)
        {
            f<<=1;
            f |= scrdata_dlg[i+14].flags & D_SELECTED ? 1:0;
        }
        
        Map.CurrScr()->flags2 &= 0x0F;
        Map.CurrScr()->flags2 |= f<<4;
        
        f=0;
        
        for(int i=7; i>=0; i--)
        {
            f<<=1;
            f |= scrdata_dlg[i+18].flags & D_SELECTED ? 1:0;
        }
        
        Map.CurrScr()->flags3 = f;
        
        f=0;
        f |= scrdata_dlg[26].flags & D_SELECTED ? 4:0;
        f |= scrdata_dlg[27].flags & D_SELECTED ? 8:0;
        f |= scrdata_dlg[36].flags & D_SELECTED ? 16:0;
        //f |= scrdata_dlg[37].flags & D_SELECTED ? 32:0;
        f |= scrdata_dlg[38].flags & D_SELECTED ? 64:0;
        f |= scrdata_dlg[39].flags & D_SELECTED ? 128:0;
        f |= Map.CurrScr()->flags4 & unshown & ~0xDC;
        Map.CurrScr()->flags4 = f;
        
        f=0;
        f |= scrdata_dlg[40].flags & D_SELECTED ? 1:0;
        f |= scrdata_dlg[41].flags & D_SELECTED ? 2:0;
        f |= scrdata_dlg[37].flags & D_SELECTED ? 4:0;
        f |= scrdata_dlg[42].flags & D_SELECTED ? 8:0;
        f |= scrdata_dlg[43].flags & D_SELECTED ? 16:0;
        f |= scrdata_dlg[44].flags & D_SELECTED ? 64:0;
        f |= scrdata_dlg[53].flags & D_SELECTED ? 128:0;
        f |= Map.CurrScr()->flags5 & unshown & ~0xDF;
        Map.CurrScr()->flags5 = f;
        
        f=0;
        f |= scrdata_dlg[45].flags & D_SELECTED ? 1:0;
        f |= scrdata_dlg[46].flags & D_SELECTED ? 2:0;
        f |= scrdata_dlg[47].flags & D_SELECTED ? 4:0;
        f |= scrdata_dlg[48].flags & D_SELECTED ? 8:0;
        f |= scrdata_dlg[49].flags & D_SELECTED ? 16:0;
        f |= scrdata_dlg[50].flags & D_SELECTED ? 32:0;
        f |= scrdata_dlg[51].flags & D_SELECTED ? 64:0;
        f |= scrdata_dlg[52].flags & D_SELECTED ? 128:0;
        Map.CurrScr()->flags6 = f;
        
        f=0;
        f |= scrdata_dlg[54].flags & D_SELECTED ? 1:0;
        f |= scrdata_dlg[55].flags & D_SELECTED ? 2:0;
        f |= scrdata_dlg[56].flags & D_SELECTED ? 4:0;
        f |= scrdata_dlg[57].flags & D_SELECTED ? 8:0;
        f |= scrdata_dlg[58].flags & D_SELECTED ? 16:0;
        f |= scrdata_dlg[59].flags & D_SELECTED ? 64:0;
        f |= scrdata_dlg[60].flags & D_SELECTED ? 128:0;
        f |= Map.CurrScr()->flags7 & unshown & ~0xDF;
        Map.CurrScr()->flags7 = f;
        
        f=0;
        f |= scrdata_dlg[128].flags & D_SELECTED ? 1:0;
        f |= scrdata_dlg[129].flags & D_SELECTED ? 2:0;
        f |= scrdata_dlg[130].flags & D_SELECTED ? 4:0;
        f |= scrdata_dlg[131].flags & D_SELECTED ? 8:0;
        f |= scrdata_dlg[132].flags & D_SELECTED ? 16:0;
        f |= scrdata_dlg[135].flags & D_SELECTED ? 32:0;
        f |= Map.CurrScr()->flags8 & unshown & ~0x3F;
        Map.CurrScr()->flags8 = f;
        
        g=0;
        g |= scrdata_dlg[74].flags & D_SELECTED ? mSECRET:0;
        g |= scrdata_dlg[75].flags & D_SELECTED ? mITEM:0;
        g |= scrdata_dlg[76].flags & D_SELECTED ? mBELOW:0;
        g |= scrdata_dlg[77].flags & D_SELECTED ? mLOCKBLOCK:0;
        g |= scrdata_dlg[78].flags & D_SELECTED ? mBOSSLOCKBLOCK:0;
        g |= scrdata_dlg[79].flags & D_SELECTED ? mCHEST:0;
        g |= scrdata_dlg[80].flags & D_SELECTED ? mLOCKEDCHEST:0;
        g |= scrdata_dlg[81].flags & D_SELECTED ? mBOSSCHEST:0;
        g |= scrdata_dlg[82].flags & D_SELECTED ? mDOOR_DOWN:0;
        g |= scrdata_dlg[83].flags & D_SELECTED ? mDOOR_LEFT:0;
        g |= scrdata_dlg[84].flags & D_SELECTED ? mDOOR_RIGHT:0;
        g |= scrdata_dlg[98].flags & D_SELECTED ? mDOOR_UP:0;
        g |= Map.CurrScr()->noreset & unshown & ~0x3F3F;     // (all but the four doors, the items, the blocks, the chests and the secrets)
        Map.CurrScr()->noreset = g;
        
        g=0;
        g |= scrdata_dlg[85].flags & D_SELECTED ? mSECRET:0;
        g |= scrdata_dlg[86].flags & D_SELECTED ? mITEM:0;
        g |= scrdata_dlg[87].flags & D_SELECTED ? mBELOW:0;
        g |= scrdata_dlg[88].flags & D_SELECTED ? mLOCKBLOCK:0;
        g |= scrdata_dlg[89].flags & D_SELECTED ? mBOSSLOCKBLOCK:0;
        g |= scrdata_dlg[90].flags & D_SELECTED ? mCHEST:0;
        g |= scrdata_dlg[91].flags & D_SELECTED ? mLOCKEDCHEST:0;
        g |= scrdata_dlg[92].flags & D_SELECTED ? mBOSSCHEST:0;
        g |= Map.CurrScr()->nocarry & unshown & ~0x3F30;     // (the same, and it has no boxes for the doors)
        Map.CurrScr()->nocarry = g;
        
        Map.CurrScr()->screen_midi = (scrdata_dlg[94].d1>1)?(scrdata_dlg[94].d1-1):(-(scrdata_dlg[94].d1+1));
        
        if(!newer || scrdata_dlg[134].d1!=lens_was)
            Map.CurrScr()->lens_layer = scrdata_dlg[134].d1==0?0:(scrdata_dlg[134].d1>=7?(llLENSSHOWS|(scrdata_dlg[134].d1-7)):(llLENSHIDES|(scrdata_dlg[134].d1-1)));
            
        Map.CurrScr()->nextmap = scrdata_dlg[34].d1;
        Map.CurrScr()->nextscr = scrdata_dlg[35].d1;
        
        refresh(rMAP+rSCRMAP+rMENU);
        Map.CurrScr()->timedwarptics=atoi(timedstring);
        Map.CurrScr()->csensitive=(atoi(csensstring)<=8?zc_max(1,atoi(csensstring)):Map.CurrScr()->csensitive);
        Map.CurrScr()->oceansfx=scrdata_dlg[100].d1;
        Map.CurrScr()->bosssfx=scrdata_dlg[102].d1;
        Map.CurrScr()->secretsfx=scrdata_dlg[104].d1;
        Map.CurrScr()->holdupsfx=scrdata_dlg[106].d1;
        
        h=0;
        
        for(int i=7; i>=0; i--)
        {
            h<<=1;
            h |= scrdata_dlg[107+i].flags & D_SELECTED ? 1:0;
        }
        
        Map.CurrScr()->enemyflags=h;
        
        saved=false;
    }
    
    return D_O_K;
}

const char *nslist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,MAXSCREENS);
        sprintf(ns_string, " %02X", index);
        return ns_string;
    }
    
    *list_size=MAXSCREENS;
    return NULL;
}

const char *flaglist(int index, int *list_size)
{
    if(index>=0)
    {
        if(index>=MAXFLAGS)
            index=MAXFLAGS-1;
            
        return flag_string[index];
    }
    
    *list_size=MAXFLAGS;
    return NULL;
}

const char *roomslist(int index, int *list_size)
{
    if(index>=0)
    {
        if(index>=MAXROOMTYPES)
            index=MAXROOMTYPES-1;
            
        return roomtype_string[index];
    }
    
    *list_size=MAXROOMTYPES;
    return NULL;
}

static char number_str_buf[MIDI_TRACK_BUFFER_SIZE];
int number_list_size=1;
bool number_list_zero=false;

const char *numberlist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,number_list_size-1);
        sprintf(number_str_buf,"%d",index+(number_list_zero?0:1));
        return number_str_buf;
    }
    
    *list_size=number_list_size;
    return NULL;
}

static char dmap_str_buf[37];
int dmap_list_size=1;
bool dmap_list_zero=true;

const char *dmaplist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,dmap_list_size-1);
        sprintf(dmap_str_buf,"%3d-%s",index+(dmap_list_zero?0:1), DMaps[index].name);
        return dmap_str_buf;
    }
    
    *list_size=dmap_list_size;
    return NULL;
}

char *hexnumlist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,number_list_size-1);
        sprintf(number_str_buf,"%X",index+(number_list_zero?0:1));
        return number_str_buf;
    }
    
    *list_size=number_list_size;
    return NULL;
}

const char *maplist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,MAXMAPS2-1);
        sprintf(number_str_buf,"%d",index+1);
        return number_str_buf;
    }
    
    *list_size=MAXMAPS2;
    return NULL;
}

const char *gotomaplist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,map_count-1);
        sprintf(number_str_buf,"%d",index+1);
        return number_str_buf;
    }
    
    *list_size = map_count;
    return NULL;
}

const char *nextmaplist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,map_count);
        sprintf(number_str_buf,"%3d",index);
        return number_str_buf;
    }
    
    *list_size = map_count+1;
    return NULL;
}

const char *midilist(int index, int *list_size)
{
    if(index>=0)
    
    {
        bound(index,0,MAXCUSTOMMIDIS_ZQ-1);
        return midi_string[index];
    }
    
    *list_size=MAXCUSTOMMIDIS_ZQ;
    return NULL;
}

const char *screenmidilist(int index, int *list_size)
{
    if(index>=0)
    
    {
        bound(index,0,MAXCUSTOMMIDIS_ZQ);
        return screen_midi_string[index];
    }
    
    *list_size=MAXCUSTOMMIDIS_ZQ+1;
    return NULL;
}

const char *custommidilist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,MAXCUSTOMMIDIS_ZQ-1);
        sprintf(number_str_buf,"%3d - %s",index+(number_list_zero?0:1),customtunes[index].data?customtunes[index].title:"(Empty)");
        return number_str_buf;
    }
    
    *list_size=number_list_size;
    return NULL;
}

const char *enhancedmusiclist(int index, int *list_size)
{
    index=index; //this is here to prevent unused parameter warnings
    list_size=list_size; //this is here to prevent unused parameter warnings
    /*if(index>=0)
    {
      bound(index,0,MAXMUSIC-1);
      sprintf(number_str_buf,"%3d - %s",index+(number_list_zero?0:1),enhancedMusic[index].filename[0]?enhancedMusic[index].title:"(Empty)" );
      return number_str_buf;
    }
    *list_size=number_list_size;*/
    return NULL;
}


const char *levelnumlist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,0xFFF);
        sprintf(number_str_buf,"%.3X - %s",index,palnames[index]);
        return number_str_buf;
    }
    
    *list_size=MAXLEVELS;
    return NULL;
}

static char shop_str_buf[40];
int shop_list_size=1;

const char *shoplist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,shop_list_size-1);
        sprintf(shop_str_buf,"%3d:  %s",index,misc.shop[index].name);
        return shop_str_buf;
    }
    
    *list_size=shop_list_size;
    return NULL;
}

static char info_str_buf[40];
int info_list_size=1;

const char *infolist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,info_list_size-1);
        sprintf(info_str_buf,"%3d:  %s",index,misc.info[index].name);
        return info_str_buf;
    }
    
    *list_size=info_list_size;
    return NULL;
}



// What Quest > Map Count does with the count picked (ret: the count less one); ask: whether the
// question about layers is asked (the -qst-map-count test answers it with OK).
static void map_count_apply(int ret, bool ask)
{
    bool makechange=true;
    bool willaffectlayers=false;
    int oldmapcount=map_count-1;
    
    if(ret == oldmapcount)
        return; //they selected the same number of maps they already have.
        
    {
        if(ret < 0)
            makechange=false;
        else if(ret<oldmapcount)
        {
            for(int i=0; i<(ret+1)*MAPSCRS; i++)
            {
                mapscr *layerchecker=&TheMaps[i];
                
                for(int j=0; j<6; j++)
                {
                    if(layerchecker->layermap[j]>(ret+1))
                    {
                        willaffectlayers=true;
                        break;
                    }
                }
                
                if(willaffectlayers)
                {
                    break;
                }
            }
            
            if(willaffectlayers && ask)
            {
                if(jwin_alert("Confirm Change",
                              "This change will delete maps being used for",
                              "layers in the remaining maps. The map numbers",
                              "of the affected layers will be reset to 0.",
                              "O&K", "&Cancel", 'o', 'c', lfont)==2)
                {
                    makechange=false;
                }
            }
        }
        
        if(makechange)
        {
            saved = false;
            setMapCount2(ret+1);
	    //Prevent the nine 'last mapscreen' buttons from pointing to invlid locations
	    //if the user reduces the mapcount. -Z ( 23rd September, 2019 )
	    for ( int q = 0; q < 9; q++ )
	    {
		map_page[q].map = ( map_page[q].map > ret ) ? ret : map_page[q].map;
	    }
            
            if(willaffectlayers)
            {
                for(int i=0; i<(ret+1)*MAPSCRS; i++)
                {
                    fix_layers(&TheMaps[i], false);
                }
            }
        }
    }
}

int onMapCount()
{
    int ret = select_data("Number of Maps",map_count-1,maplist, lfont);
    
    if(ret == map_count-1)
        return D_O_K; //they selected the same number of maps they already have.
        
    map_count_apply(ret, true);
    refresh(rMAP+rSCRMAP+rMENU);
    return D_O_K;
}

// -qst-map-count (main): Quest > Map Count set to count, as picking it there does.
void zq_test_map_count(int count)
{
    map_count_apply(count-1, false);
}

int onGotoMap()
{
    int ret = select_data("Goto Map",Map.getCurrMap(),gotomaplist,lfont);
    
    if(ret >= 0)
    {
        int m=Map.getCurrMap();
        Map.setCurrMap(ret);
        
        if(m!=Map.getCurrMap())
        {
            memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
        }
    }
    
    refresh(rALL);
    return D_O_K;
}

int onFlags()
{
    restore_mouse();
    int ret=select_cflag("Select Combo Flag",Flag);
    position_mouse_z(0);
    
    if(ret>=0)
    {
        Flag=ret;
        setFlagColor();
        refresh(rMENU);
        
        if(!placing_flags)
            doflags();
    }
    
    return D_O_K;
}

static DIALOG usedcombo_list_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,     60-12,   40,   200+24,  148,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Combos Used", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_textbox_proc,       72-12,   60+4,   176+24+1,  92+4,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0,      NULL, NULL, NULL },
    { jwin_button_proc,     130,   163,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};



int onUsedCombos()
{
    restore_mouse();
    usedcombo_list_dlg[0].dp2=lfont;
    
    int usedcombos[7][300][2];
    char combolist_text[65536];
    char temptext[80];
    
    int drawmap=Map.getCurrMap();
    int drawscr=Map.getCurrScr();
    int counter[7];
    
    for(int layer=0; layer<7; ++layer)
    {
        counter[layer]=0;
        
        if(layer==0)
        {
            drawmap=Map.getCurrMap();
            drawscr=Map.getCurrScr();
        }
        else
        {
            if(Map.AbsoluteScr(Map.getCurrMap(), Map.getCurrScr())->layermap[layer-1]>0)
            {
                drawmap=Map.AbsoluteScr(Map.getCurrMap(), Map.getCurrScr())->layermap[layer-1]-1;
                drawscr=Map.AbsoluteScr(Map.getCurrMap(), Map.getCurrScr())->layerscreen[layer-1];
            }
            else
            {
                continue;
            }
        }
        
        usedcombos[layer][0][0]=Map.AbsoluteScr(drawmap, drawscr)->data[0];
        usedcombos[layer][0][1]=1;
        counter[layer]=1;
        
        for(int i=1; i<176; ++i)
        {
            bool used=false;
            
            for(int j=0; j<counter[layer]; ++j)
            {
                if(usedcombos[layer][j][0]==Map.AbsoluteScr(drawmap, drawscr)->data[i])
                {
                    ++usedcombos[layer][j][1];
                    used=true;
                    break;
                }
            }
            
            if(!used)
            {
                usedcombos[layer][counter[layer]][0]=Map.AbsoluteScr(drawmap, drawscr)->data[i];
                usedcombos[layer][counter[layer]][1]=1;
                ++counter[layer];
            }
        }
        
        for(int i=0; i<counter[layer]-1; i++)
        {
            for(int j=i+1; j<counter[layer]; j++)
            {
                if(usedcombos[layer][i][0]>usedcombos[layer][j][0])
                {
                    zc_swap(usedcombos[layer][i][0],usedcombos[layer][j][0]);
                    zc_swap(usedcombos[layer][i][1],usedcombos[layer][j][1]);
                }
            }
        }
    }
    
    sprintf(combolist_text, " ");
    
    for(int layer=0; layer<7; ++layer)
    {
        if(counter[layer]>0)
        {
            if(layer>0)
            {
                strcat(combolist_text, "\n");
            }
            
            sprintf(temptext, "Combos on layer %d\n-----------------\n", layer);
            strcat(combolist_text, temptext);
            
            for(int i=0; i<counter[layer]; i++)
            {
                if((i<counter[layer]-1) && (((usedcombos[layer][i][1]==usedcombos[layer][i+1][1]&&(usedcombos[layer][i][0]+1==usedcombos[layer][i+1][0])) && ((i==0) || ((usedcombos[layer][i][1]!=usedcombos[layer][i-1][1])||((usedcombos[layer][i][0]-1!=usedcombos[layer][i-1][0])))))))
                {
                    sprintf(temptext, "%5d ", usedcombos[layer][i][0]);
                    strcat(combolist_text, temptext);
                }
                else if(((i>0) && (((usedcombos[layer][i][1]==usedcombos[layer][i-1][1])&&((usedcombos[layer][i][0]-1==usedcombos[layer][i-1][0]))) && ((i==counter[layer]-1) || ((usedcombos[layer][i][1]!=usedcombos[layer][i+1][1])||((usedcombos[layer][i][0]+1!=usedcombos[layer][i+1][0])))))))
                {
                    sprintf(temptext, "- %5d (%3d)\n", usedcombos[layer][i][0],usedcombos[layer][i][1]);
                    strcat(combolist_text, temptext);
                }
                else if(((i==0) && ((usedcombos[layer][i][1]!=usedcombos[layer][i+1][1])||((usedcombos[layer][i][0]+1!=usedcombos[layer][i+1][0]))))||
                        ((i==counter[layer]-1) && ((usedcombos[layer][i][1]!=usedcombos[layer][i-1][1])||((usedcombos[layer][i][0]-1!=usedcombos[layer][i-1][0]))))||
                        ((i>0) && (i<counter[layer]-1) && ((usedcombos[layer][i][1]!=usedcombos[layer][i+1][1])||((usedcombos[layer][i][0]+1!=usedcombos[layer][i+1][0]))) && ((usedcombos[layer][i][1]!=usedcombos[layer][i-1][1])||((usedcombos[layer][i][0]-1!=usedcombos[layer][i-1][0])))))
                {
                    sprintf(temptext, "    %5d     (%3d)\n", usedcombos[layer][i][0],usedcombos[layer][i][1]);
                    strcat(combolist_text, temptext);
                }
            }
        }
    }
    
    strcat(combolist_text, "\n");
    usedcombo_list_dlg[2].dp=combolist_text;
    usedcombo_list_dlg[2].d2=0;
    
    if(is_large)
        large_dialog(usedcombo_list_dlg);
        
    zc_popup_dialog(usedcombo_list_dlg,2);
    position_mouse_z(0);
    return D_O_K;
}

int onItem()
{
    restore_mouse();
    
    if(zq_list_shown(ZQL_ITEMS))
    {
        const int ret=zq_list_pick(ZQL_ITEMS,"Select Item",Map.CurrScr()->hasitem ? mapscr_item(Map.CurrScr()) : ZQL_NONE,true);
        
        if(ret!=ZQL_CANCEL)
        {
            saved=false;
            Map.CurrScr()->hasitem=ret!=ZQL_NONE;
            
            if(ret!=ZQL_NONE)
                set_mapscr_item(Map.CurrScr(),ret);
        }
        
        refresh(rMAP+rMENU);
        return D_O_K;
    }
    
    build_bii_list(true);
    int exit_status;
    int current_item=Map.CurrScr()->hasitem != 0 ? Map.CurrScr()->item : -2;
    
    do
    {
        int ret=select_item("Select Item",current_item,false,exit_status);
        
        if(exit_status == 5)
        {
            if(ret>=0)  // Edit
            {
                current_item=ret;
                build_biw_list();
                edit_itemdata(ret);
            }
            else exit_status = -1;
        }
        else  if(exit_status==2 || exit_status==3)   // Double-click or OK
        {
            if(ret>=0)
            {
                saved=false;
                Map.CurrScr()->item=ret;
                Map.CurrScr()->hasitem = true;
            }
            else
            {
                saved=false;
                Map.CurrScr()->hasitem=false;
            }
        }
    }
    while(exit_status == 5);
    
    refresh(rMAP+rMENU);
    return D_O_K;
}

int onRType()
{
    if(prv_mode)
    {
        Map.set_prvscr(Map.get_prv_map(), Map.get_prv_scr());
        Map.set_prvcmb(0);
        return D_O_K;
    }
    
    restore_mouse();
    build_bir_list();
    int ret=select_room("Select Room Type",Map.CurrScr()->room);
    
    if(ret>=0)
    {
        saved=false;
        Map.CurrScr()->room=ret;
    }
    
    int c=Map.CurrScr()->catchall;
    
    switch(Map.CurrScr()->room)
    {
    case rSP_ITEM:
        Map.CurrScr()->catchall=bound(c,0,zq255_quest_is_newer() ? Q30_MAXITEMS-1 : ITEMCNT-1);
        break;
        // etc...
    }
    
    refresh(rMENU);
    
    return D_O_K;
}

int onGuy()
{
    restore_mouse();
    build_big_list(true);
    int ret=select_guy("Select Guy",Map.CurrScr()->guy);
    
    if(ret>=0)
    {
        saved=false;
        Map.CurrScr()->guy=ret;
    }
    
    refresh(rMAP+rMENU);
    return D_O_K;
}

int onString()
{
    if(prv_mode)
    {
        Map.prv_secrets(false);
        refresh(rALL);
        return D_O_K;
    }
    
    restore_mouse();
    int ret=select_data("Select Message String",MsgStrings[Map.CurrScr()->str].listpos,msgslist,lfont);
    
    if(ret>=0)
    {
        saved=false;
        Map.CurrScr()->str=msglistcache[ret];
    }
    
    refresh(rMENU);
    return D_O_K;
}

int onEndString()
{
    int ret=select_data("Select Ending String",misc.endstring,msgslist,lfont);
    
    if(ret>=0)
    {
        saved=false;
        misc.endstring=msglistcache[ret];
    }
    
    refresh(rMENU);
    return D_O_K;
}

int onCatchall()
{
    if(prv_mode)
    {
        Map.set_prvadvance(1);
        return D_O_K;
    }
    
    if(data_menu[13].flags==D_DISABLED)
    {
        return D_O_K;
    }
    
    restore_mouse();
    int ret=-1;
    int rtype=Map.CurrScr()->room;
    
    switch(rtype)
    {
    case rSP_ITEM:
        int exit_status;
        
        if(zq_list_shown(ZQL_ITEMS))
        {
            ret=zq_list_pick(ZQL_ITEMS,"Select Special Item",Map.CurrScr()->catchall,false);
            break;
        }
        
        build_bii_list(false);
        
        do
        {
            ret=select_item("Select Special Item",Map.CurrScr()->catchall,false,exit_status);
            
            if(exit_status == 5 && ret >= 0)
            {
                build_biw_list();
                edit_itemdata(ret);
            }
            else exit_status = -1;
        }
        while(exit_status == 5);
        
        break;
        
    case rINFO:
        info_list_size = 256;
        ret = select_data("Select Info Type",Map.CurrScr()->catchall,infolist,"OK","Cancel",lfont);
        break;
        
    case rTAKEONE:
        shop_list_size = 256;
        ret = select_data("Select \"Take One Item\" Type",Map.CurrScr()->catchall,shoplist,"OK","Cancel",lfont);
        break;
        
    case rP_SHOP:
    case rSHOP:
        shop_list_size = 256;
        ret = select_data("Select Shop Type",Map.CurrScr()->catchall,shoplist,"OK","Cancel",lfont);
        break;
        
    default:
        char buf[80]="Enter ";
        strcat(buf,catchall_string[rtype]);
        ret=getnumber(buf,Map.CurrScr()->catchall);
        break;
    }
    
    if(ret>=0)
    {
        if(ret != Map.CurrScr()->catchall)
            saved=false;
            
        Map.CurrScr()->catchall=ret;
    }
    
    refresh(rMENU);
    return D_O_K;
}

ListData levelnum_list(levelnumlist, &font);

DIALOG screen_pal_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,      60-12,   40,   200-16,  96,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Select Palette", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_droplist_proc, 72-12,   84+4,   161,  16,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       0,     0,             0, (void *) &levelnum_list, NULL, NULL },
    { jwin_button_proc,   70,   111,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,   150,  111,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { jwin_text_proc,       72-12,   60+4,  168,  8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Note: This does not affect how the", NULL, NULL },
    { jwin_text_proc,       72-12,   72+4,  168,  8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "room will be displayed in-game!", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};
//  return list_dlg[2].d1;

int onScreenPalette()
{
    restore_mouse();
    screen_pal_dlg[0].dp2=lfont;
    screen_pal_dlg[2].d1=Map.getcolor();
    
    if(is_large)
        large_dialog(screen_pal_dlg);
        
    if(zc_popup_dialog(screen_pal_dlg,2)==3)
    {
        saved=false;
        Map.setcolor(screen_pal_dlg[2].d1);
        refresh(rALL);
    }
    
    return D_O_K;
}

int onDecScrPal()
{
    restore_mouse();
    
    if(lpal_keys_off())
        return D_O_K;
        
    int c=Map.getcolor();
    c+=511;
    c=c%512;
    Map.setcolor(c);
    refresh(rALL);
    return D_O_K;
}

int onIncScrPal()
{
    restore_mouse();
    
    if(lpal_keys_off())
        return D_O_K;
        
    int c=Map.getcolor();
    c+=1;
    c=c%512;
    Map.setcolor(c);
    refresh(rALL);
    return D_O_K;
}

int PalWrap(int kX, int const kLowerBound, int const kUpperBound)
{
    int range_size = kUpperBound - kLowerBound + 1;

    if (kX < kLowerBound)
        kX += range_size * ((kLowerBound - kX) / range_size + 1);

    return kLowerBound + (kX - kLowerBound) % range_size;
}

int onDecScrPal16()
{
    restore_mouse(); 
    
    if(lpal_keys_off())
        return D_O_K;
        
    int c=Map.getcolor();
    al_trace("Wrapping Pal\n");    
    c = PalWrap( ( c-0x10 ), 0, 511 );
     
    Map.setcolor(c);
    refresh(rALL);
    return D_O_K;
}

int onIncScrPal16()
{
    restore_mouse();
    
    if(lpal_keys_off())
        return D_O_K;
        
    int c=Map.getcolor();
    al_trace("Wrapping pal\n");   	    
    c = PalWrap( ( c+0x10 ), 0, 511 );
    Map.setcolor(c);
    refresh(rALL);
    return D_O_K;
}

#include "port/zqeditor/zq_key_commands.h"   // what 2.55's and 3.0's hotkeys run that no menu entry does

int d_ndroplist_proc(int msg,DIALOG *d,int c)
{
    int ret = jwin_droplist_proc(msg,d,c);
    
    // The only place this proc is used is in the info type editor.
    // If it's ever used anywhere else, this will probably need to be changed.
    // Maybe add a flag for it or something.
    int msgID=msg_at_pos(d->d1);
    
    switch(msg)
    {
    case MSG_DRAW:
    case MSG_CHAR:
    case MSG_CLICK:
        scare_mouse();
        textprintf_ex(screen,font,d->x - 48,d->y + 4,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%5d",msgID);
        unscare_mouse();
    }
    
    return ret;
}

int d_idroplist_proc(int msg,DIALOG *d,int c)
{
    int ret = jwin_droplist_proc(msg,d,c);
    
    switch(msg)
    {
    case MSG_DRAW:
    case MSG_CHAR:
    case MSG_CLICK:
        scare_mouse();
        int tile = bii[d->d1].i >=0 ? itemsbuf[bii[d->d1].i].tile : 0;
        int cset = bii[d->d1].i >=0 ? itemsbuf[bii[d->d1].i].csets&15 : 0;
        int x = d->x + d->w + 4;
        int y = d->y - 2;
        int w = 16;
        int h = 16;
        
        if(is_large)
        {
            w = 32;
            h = 32;
            y -= 6;
        }
        
        BITMAP *buf = create_bitmap_ex(8,16,16);
        BITMAP *bigbmp = create_bitmap_ex(8,w,h);
        
        if(buf && bigbmp)
        {
            clear_bitmap(buf);
            
            if(tile)
                overtile16(buf, tile,0,0,cset,0);
                
            stretch_blit(buf, bigbmp, 0,0, 16, 16, 0, 0, w, h);
            destroy_bitmap(buf);
            jwin_draw_frame(screen,x,y,w+4,h+4,FR_DEEP);
            blit(bigbmp,screen,0,0,x+2,y+2,w,h);
            destroy_bitmap(bigbmp);
        }
        
        unscare_mouse();
    }
    
    return ret;
}

int d_nidroplist_proc(int msg,DIALOG *d,int c)
{
    int ret = d_idroplist_proc(msg,d,c);
    
    switch(msg)
    {
    case MSG_DRAW:
    case MSG_CHAR:
    case MSG_CLICK:
        scare_mouse();
        textprintf_ex(screen,font,d->x - 48,d->y + 4,jwin_pal[jcBOXFG],jwin_pal[jcBOX],"%5d",bii[d->d1].i);
        unscare_mouse();
    }
    
    return ret;
}

int d_ilist_proc(int msg,DIALOG *d,int c)
{
    int ret = jwin_abclist_proc(msg,d,c);
    
    switch(msg)
    {
    case MSG_DRAW:
    case MSG_CHAR:
    case MSG_CLICK:
        scare_mouse();
        
        int tile = 0;
        int cset = 0;
        
        if(bii[d->d1].i >-1)
        {
            tile= itemsbuf[bii[d->d1].i].tile;
            cset= itemsbuf[bii[d->d1].i].csets&15;
        }
        
        int x = d->x + d->w + 4;
        int y = d->y;
        int w = 16;
        int h = 16;
        
        if(is_large)
        {
            w = 32;
            h = 32;
        }
        
        BITMAP *buf = create_bitmap_ex(8,16,16);
        BITMAP *bigbmp = create_bitmap_ex(8,w,h);
        
        if(buf && bigbmp)
        {
            clear_bitmap(buf);
            
            if(tile)
                overtile16(buf, tile,0,0,cset,0);
                
            stretch_blit(buf, bigbmp, 0,0, 16, 16, 0, 0, w, h);
            destroy_bitmap(buf);
            jwin_draw_frame(screen,x,y,w+4,h+4,FR_DEEP);
            blit(bigbmp,screen,0,0,x+2,y+2,w,h);
            destroy_bitmap(bigbmp);
        }
	//Item editor power display in Select Item dialogue. 
        if(bii[d->d1].i>=0)
        {
            textprintf_ex(screen,spfont,x,y+20*(is_large?2:1),jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"#%d  ",bii[d->d1].i);
            
            textprintf_ex(screen,spfont,x,y+26*(is_large?2:1),jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Pow:    ");
		char itempower[10]; 
		sprintf(itempower, "%03d", itemsbuf[bii[d->d1].i].power); //Give leading zeros so that we don't have graphical corruption in the display. 
            //textprintf_ex(screen,spfont,x+int(16*(is_large?1.5:1)),y+26*(is_large?2:1),jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%d",itemsbuf[bii[d->d1].i].power);
            textprintf_ex(screen,spfont,x+int(16*(is_large?1.5:1)),y+26*(is_large?2:1),jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%s",itempower);
        }
        
        // Might be a bit confusing for new users
        /*textprintf_ex(screen,is_large?font:spfont,x,y+32*(is_large?2:1),jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Cost:   ");
        textprintf_ex(screen,is_large?font:spfont,x+int(16*(is_large?1.5:1)),y+32*(is_large?2:1),jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%d",itemsbuf[bii[d->d1].i].magic);*/
        
        unscare_mouse();
    }
    
    return ret;
}

int d_wlist_proc(int msg,DIALOG *d,int c)
{
    int ret = jwin_abclist_proc(msg,d,c);
    
    switch(msg)
    {
    case MSG_DRAW:
    case MSG_CHAR:
    case MSG_CLICK:
        scare_mouse();
        
        int tile = 0;
        int cset = 0;
        tile= wpnsbuf[biw[d->d1].i].tile;
        cset= wpnsbuf[biw[d->d1].i].csets&15;
        int x = d->x + d->w + 4;
        int y = d->y;
        int w = 16;
        int h = 16;
        float temp_scale = 1;
        
        if(is_large)
        {
            w = 32;
            h = 32;
		temp_scale = 2; // Scale up by 1.5
        }
        
        BITMAP *buf = create_bitmap_ex(8,16,16);
        BITMAP *bigbmp = create_bitmap_ex(8,w,h);
        
        if(buf && bigbmp)
        {
            clear_bitmap(buf);
            
            if(tile)
                overtile16(buf, tile,0,0,cset,0);
                
            stretch_blit(buf, bigbmp, 0,0, 16, 16, 0, 0, w, h);
            destroy_bitmap(buf);
            jwin_draw_frame(screen,x,y,w+4,h+4,FR_DEEP);
            blit(bigbmp,screen,0,0,x+2,y+2,w,h);
            destroy_bitmap(bigbmp);
        }
	
	//Display the sprite ID. 
	if (biw[d->d1].i >= 0)
	{
		textprintf_ex(screen, is_large ? font : spfont, x, y + (20 * temp_scale), jwin_pal[jcTEXTFG], jwin_pal[jcBOX], "#%d   ", biw[d->d1].i);
	}
        
        unscare_mouse();
    }
    
    return ret;
}


/**********************************/
//        Triforce Pieces         //
/**********************************/

static byte triframe_points[9*4] =
{
    0,2,2,0,  2,0,4,2,  0,2,4,2,  1,1,3,1,  2,0,2,2,
    1,1,1,2,  1,1,2,2,  3,1,3,2,  3,1,2,2
};

int d_tri_frame_proc(int msg,DIALOG *d,int c)
{
    //these are here to bypass compiler warnings about unused arguments
    c=c;
    
    if(msg==MSG_DRAW)
    {
        int x[5],y[3];
        
        x[0]=d->x;
        x[1]=d->x+(d->w>>2);
        x[2]=d->x+(d->w>>1);
        x[3]=d->x+(d->w>>1)+(d->w>>2);
        x[4]=d->x+d->w;
        y[0]=d->y;
        y[1]=d->y+(d->h>>1);
        y[2]=d->y+d->h;
        
        byte *p = triframe_points;
        
        for(int i=0; i<9; i++)
        {
            line(screen,x[*p],y[*(p+1)],x[*(p+2)],y[*(p+3)],d->fg);
            p+=4;
        }
    }
    
    return D_O_K;
}

int d_tri_edit_proc(int msg,DIALOG *d,int c)
{
    int ret = jwin_button_proc(msg,d,c);
    
    if(msg==MSG_CLICK)
    {
        int v = getnumber("Piece Number",d->d1);
        scare_mouse();
        
        if(v>=0)
        {
            bound(v,1,8);
            
            if(v!=d->d1)
            {
                DIALOG *tp = d - d->d2;
                
                for(int i=0; i<8; i++)
                {
                    if(tp->d1==v)
                    {
                        tp->d1 = d->d1;
                        ((char*)(tp->dp))[0] = d->d1+'0';
                        jwin_button_proc(MSG_DRAW,tp,0);
                    }
                    
                    ++tp;
                }
                
                d->d1 = v;
                ((char*)(d->dp))[0] = v+'0';
            }
        }
        
        d->flags = 0;
        jwin_button_proc(MSG_DRAW,d,0);
        unscare_mouse();
    }
    
    return ret;
}

DIALOG tp_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,     56,   32,   208,  160,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Triforce Pieces", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { d_tri_frame_proc,  64,   56,   192,    96,   jwin_pal[jcBOXFG],  jwin_pal[jcBOX],  0,       0,          0,             0,       NULL, NULL, NULL },
    // 3
    { d_tri_edit_proc,   138,  82,   17,   17,   vc(14),  vc(1),  0,       0,          0,             0, (void *) "1", NULL, NULL },
    { d_tri_edit_proc,   166,  82,   17,   17,   vc(14),  vc(1),  0,       0,          0,             1, (void *) "2", NULL, NULL },
    { d_tri_edit_proc,   90,   130,  17,   17,   vc(14),  vc(1),  0,       0,          0,             2, (void *) "3", NULL, NULL },
    { d_tri_edit_proc,   214,  130,  17,   17,   vc(14),  vc(1),  0,       0,          0,             3, (void *) "4", NULL, NULL },
    // 7
    { d_tri_edit_proc,   138,  110,  17,   17,   vc(14),  vc(1),  0,       0,          0,             4, (void *) "5", NULL, NULL },
    { d_tri_edit_proc,   118,  130,  17,   17,   vc(14),  vc(1),  0,       0,          0,             5, (void *) "6", NULL, NULL },
    { d_tri_edit_proc,   166,  110,  17,   17,   vc(14),  vc(1),  0,       0,          0,             6, (void *) "7", NULL, NULL },
    { d_tri_edit_proc,   186,  130,  17,   17,   vc(14),  vc(1),  0,       0,          0,             7, (void *) "8", NULL, NULL },
    // 11
    { jwin_button_proc,     90,   166,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     170,  166,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onTriPieces()
{
    tp_dlg[0].dp2=lfont;
    char temptext[8][2];
    
    for(int i=0; i<8; i++)
    {
        tp_dlg[i+3].d1 = misc.triforce[i];
        //    ((char*)(tp_dlg[i+3].dp))[0] = misc.triforce[i]+'0';
        sprintf(temptext[i], "%d", misc.triforce[i]);
        tp_dlg[i+3].dp=temptext[i];
    }
    
    if(is_large)
        large_dialog(tp_dlg);
        
    if(zc_popup_dialog(tp_dlg,-1) == 11)
    {
        saved=false;
        
        for(int i=0; i<8; i++)
            misc.triforce[i] = tp_dlg[i+3].d1;
    }
    
    return D_O_K;
}


/**********************************/
/***********  onDMaps  ************/
/**********************************/

bool small_dmap=false;

// Now just calls onScrData()
int onEnemyFlags()
{
    int i=-1;
    
    while(scrdata_tabs[++i].text != NULL)
        scrdata_tabs[i].flags = (i==2 ? D_SELECTED : 0);
        
    onScrData();
    return D_O_K;
}

const char *enemy_viewer(int index, int *list_size)
{
    if(index<0)
    {
        *list_size=10;
        
        return NULL;
    }
    
    int guy=Map.CurrScr()->enemy[index];
    return guy>=eOCTO1S ? guy_string[guy] : (char *) "(None)";
}

enemy_struct bie[eMAXGUYS];
enemy_struct ce[100];
int enemy_type=0,bie_cnt=-1,ce_cnt;

enemy_struct big[zqMAXGUYS];
enemy_struct cg[100];
int guy_type=0,big_cnt=-1,cg_cnt;

void build_bie_list(bool hide)
{
    bie[0].s = (char *)"(None)";
    bie[0].i = 0;
    bie_cnt=1;
    
    for(int i=eOCTO1S; i<eMAXGUYS; i++)
    {
        if(i >= OLDMAXGUYS || old_guy_string[i][strlen(old_guy_string[i])-1]!=' ' || !hide)
        {
            bie[bie_cnt].s = (char *)guy_string[i];
            bie[bie_cnt].i = i;
            ++bie_cnt;
        }
    }
    
    for(int i=0; i<bie_cnt-1; i++)
    {
        for(int j=i+1; j<bie_cnt; j++)
        {
            if(strcmp(bie[i].s,bie[j].s)>0)
            {
                zc_swap(bie[i],bie[j]);
            }
        }
    }
}

void build_big_list(bool hide)
{
    big[0].s = (char *)"(None)";
    big[0].i = 0;
    big_cnt=1;
    
    for(int i=gABEI; i<gDUMMY1; i++)
    {
        if(guy_string[i][strlen(guy_string[i])-1]!=' ' || !hide)
        {
            big[big_cnt].s = (char *)guy_string[i];
            big[big_cnt].i = i;
            ++big_cnt;
        }
    }
    
    for(int i=0; i<big_cnt-1; i++)
    {
        for(int j=i+1; j<big_cnt; j++)
        {
            if(strcmp(big[i].s,big[j].s)>0)
            {
                zc_swap(big[i],big[j]);
            }
        }
    }
}

const char *enemylist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = enemy_type ? ce_cnt : bie_cnt;
        return NULL;
    }
    
    return enemy_type ? ce[index].s : bie[index].s;
}

const char *guylist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = guy_type ? cg_cnt : big_cnt;
        return NULL;
    }
    
    return guy_type ? cg[index].s : big[index].s;
}

void elist_rclick_func(int index, int x, int y);
DIALOG elist_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,     50,   40,   200+24+24,  145,  vc(14),  vc(1),  0,       D_EXIT,          0,             0,       NULL, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { d_enelist_proc,    62,   68,   188,  88,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0,       NULL, NULL, NULL },
    { jwin_button_proc,     90,   160,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "Edit", NULL, NULL },
    { jwin_button_proc,     170,  160,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Done", NULL, NULL },
    { jwin_button_proc,     220,   160,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "Edit", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

DIALOG glist_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,     50,   40,   220,  145,  vc(14),  vc(1),  0,       D_EXIT,          0,             0,       NULL, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_abclist_proc,    62,   68,   196,  88,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0,       NULL, NULL, NULL },
    { jwin_button_proc,     70,   160,  51,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     190,  160,  51,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { jwin_button_proc,     130,  160,  51,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Help", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int efrontfacingtile(int id)
{
    int anim = get_bit(quest_rules,qr_NEWENEMYTILES)?guysbuf[id].e_anim:guysbuf[id].anim;
    int usetile = 0;
    
    switch(anim)
    {
    case aAQUA:
        if(!(get_bit(quest_rules,qr_NEWENEMYTILES) && guysbuf[id].misc1))
            break;
            
    case aWALLM:
    case aGHOMA:
        usetile=1;
        break;
        
        //Fallthrough
    case a2FRM4DIR:
    case aWALK:
        usetile=2;
        break;
        
    case aLEV:
    case a3FRM4DIR:
        usetile=3;
        break;
        
    case aLANM:
        usetile = !(get_bit(quest_rules,qr_NEWENEMYTILES))?0:4;
        break;
        
    case aNEWDONGO:
    case a4FRM8EYE:
    case aNEWWIZZ:
    case aARMOS4:
    case aNEWTEK:
    case aNEWWALLM:
    case a4FRM4DIRF:
    case a4FRM4DIR:
    case a4FRM8DIRF:
    case a4FRMPOS8DIR:
    case a4FRMPOS8DIRF:
    case a4FRMPOS4DIR:
    case a4FRMPOS4DIRF:
        usetile=4;
        break;
        
    case aDONGO:
        usetile=6;
        break;
        
    case aDONGOBS:
        usetile=24;
        break;
        
    case aNEWLEV:
        usetile=40;
        break;
        
    case aNEWZORA:
        if(guysbuf[id].family==eeZORA)
            usetile=44;
            
        break;
        
    case aGLEEOK:
        if(!get_bit(quest_rules,qr_NEWENEMYTILES))
            usetile = (guysbuf[id].s_tile - guysbuf[id].tile)+1;
        else
            usetile = (guysbuf[id].misc8);
            
        break;
    }
    
    return zc_max(get_bit(quest_rules, qr_NEWENEMYTILES) ? -guysbuf[id].e_tile
                  : -guysbuf[id].tile, usetile);
}

static ListData enemy_dlg_list(enemy_viewer, &font);

int enelist_proc(int msg,DIALOG *d,int c,bool use_abc_list)
{
    int ret;
    
    /* copy/paste enemy dialog bug. -Don't change this unless you test it first! -Gleeok */
    if(use_abc_list)
        ret= jwin_abclist_proc(msg,d,c); // This one's better for the full list
    else
        ret= jwin_list_proc(msg,d,c);
        
    if(msg==MSG_DRAW||msg==MSG_CHAR)
    {
        int id;
        
        // Conveniently hacking the Select Enemy and Screen Enemy dialogs together -L
        if(d->dp == &enemy_dlg_list)
        {
            id = Map.CurrScr()->enemy[d->d1];
        }
        else
        {
            id = bie[d->d1].i;
        }
        
        int tile = get_bit(quest_rules, qr_NEWENEMYTILES) ? guysbuf[id].e_tile
                   : guysbuf[id].tile;
        int cset = guysbuf[id].cset;
        int x = d->x + int(195 * (is_large ? 1.5:1));
        int y = d->y + int(2 * (is_large ? 1.5:1));
        int w = 20;
        int h = 20;
        
        if(is_large)
        {
            w = 36;
            h = 36;
        }
        
        BITMAP *buf = create_bitmap_ex(8,20,20);
        BITMAP *bigbmp = create_bitmap_ex(8,w,h);
        
        if(buf && bigbmp)
        {
            clear_bitmap(buf);
            
            if(tile)
                overtile16(buf, tile+efrontfacingtile(id),2,2,cset,0);
                
            stretch_blit(buf, bigbmp, 2,2, 17, 17, 2, 2,w-2, h-2);
            destroy_bitmap(buf);
            jwin_draw_frame(bigbmp,0,0,w,h,FR_DEEP);
            blit(bigbmp,screen,0,0,x,y,w,h);
            destroy_bitmap(bigbmp);
        }
        
        /*
            rectfill(screen, x, y+20*(is_large?2:1), x+int(w*(is_large?1.5:1))-1, y+32*(is_large?2:1)-1, vc(4));
        */
        textprintf_ex(screen,is_large?font:spfont,x,y+20*(is_large?2:1),jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"#%d   ",id);
        
        textprintf_ex(screen,is_large?font:spfont,x,y+26*(is_large?2:1),jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"HP :");
        textprintf_ex(screen,is_large?font:spfont,x+int(14*(is_large?1.5:1)),y+26*(is_large?2:1),jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%d   ",guysbuf[id].hp);
        
        textprintf_ex(screen,is_large?font:spfont,x,y+32*(is_large?2:1),jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Dmg:");
        textprintf_ex(screen,is_large?font:spfont,x+int(14*(is_large?1.5:1)),y+32*(is_large?2:1),jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%d   ",guysbuf[id].dp);
    }
    
    return ret;
}

int select_enemy(const char *prompt,int enemy,bool hide,bool is_editor,int &exit_status)
{
    //if(bie_cnt==-1)
    {
        build_bie_list(hide);
    }
    int index=0;
    
    for(int j=0; j<bie_cnt; j++)
    {
        if(bie[j].i == enemy)
        {
            index=j;
        }
    }
    
    elist_dlg[0].dp=(void *)prompt;
    elist_dlg[0].dp2=lfont;
    elist_dlg[2].d1=index;
    ListData enemy_list(enemylist, &font);
    elist_dlg[2].dp=(void *) &enemy_list;
    
    if(is_large) large_dialog(elist_dlg);
    
    if(is_editor)
    {
        elist_dlg[2].dp3 = (void *)&elist_rclick_func;
        elist_dlg[2].flags|=(D_USER<<1);
        elist_dlg[3].dp = (void *)"Edit";
        elist_dlg[4].dp = (void *)"Done";
        elist_dlg[3].x = is_large?285:90;
        elist_dlg[4].x = is_large?405:170;
        elist_dlg[5].flags |= D_HIDDEN;
    }
    else
    {
        elist_dlg[2].dp3 = NULL;
        elist_dlg[2].flags&=~(D_USER<<1);
        elist_dlg[3].dp = (void *)"OK";
        elist_dlg[4].dp = (void *)"Cancel";
        elist_dlg[3].x = is_large?240:60;
        elist_dlg[4].x = is_large?350:135;
        elist_dlg[5].flags &= ~D_HIDDEN;
    }
    
    exit_status=zc_popup_dialog(elist_dlg,2);
    
    if(exit_status==0||exit_status==4)
    {
        return -1;
    }
    
    index = elist_dlg[2].d1;
    return bie[index].i;
}

int select_guy(const char *prompt,int guy)
{
    //  if(bie_cnt==-1)
    {
        build_big_list(true);
    }
    
    int index=0;
    
    for(int j=0; j<big_cnt; j++)
    {
        if(big[j].i == guy)
        {
            index=j;
        }
    }
    
    glist_dlg[0].dp=(void *)prompt;
    glist_dlg[0].dp2=lfont;
    glist_dlg[2].d1=index;
    ListData guy_list(guylist, &font);
    glist_dlg[2].dp=(void *) &guy_list;
    
    if(is_large)
        large_dialog(glist_dlg);
        
    int ret;
    
    do
    {
        ret=zc_popup_dialog(glist_dlg,2);
        
        if(ret==5)
        {
            int id = big[glist_dlg[2].d1].i;
            
            switch(id)
            {
            case gABEI:
                jwin_alert(old_guy_string[id],"The old man. Uses tile 84.",NULL,NULL,"O&K",NULL,'k',0,lfont);
                break;
                
            case gAMA:
                jwin_alert(old_guy_string[id],"The old woman. Uses tile 85.",NULL,NULL,"O&K",NULL,'k',0,lfont);
                break;
                
            case gDUDE:
                jwin_alert(old_guy_string[id],"The shopkeeper. Uses tile 86.",NULL,NULL,"O&K",NULL,'k',0,lfont);
                break;
                
            case gMOBLIN:
                jwin_alert(old_guy_string[id],"The generous Moblin. Uses tile 116.",NULL,NULL,"O&K",NULL,'k',0,lfont);
                break;
                
            case gGORIYA:
                jwin_alert(old_guy_string[id],"The hungry Goriya. Uses tile 132.","He isn't entirely necessary to make","use of the 'Feed the Goriya' Room Type.","O&K",NULL,'k',0,lfont);
                break;
                
            case gFIRE:
                jwin_alert(old_guy_string[id],"A sentient flame. Uses tile 65, and","flips horizontally as it animates.",NULL,"O&K",NULL,'k',0,lfont);
                break;
                
            case gFAIRY:
                jwin_alert(old_guy_string[id],"A fairy. Uses tiles 63 and 64. Even if the","DMap uses 'Special Rooms/Guys In Caves Only'","she will still appear in regular screens.","O&K",NULL,'k',0,lfont);
                break;
                
            case gZELDA:
                jwin_alert(old_guy_string[id],"The princess. Uses tiles 35 and 36.","Approaching her won't cause the game to end.","(Unless you touch a Zelda combo flag.)","O&K",NULL,'k',0,lfont);
                break;
                
            case gABEI2:
                jwin_alert(old_guy_string[id],"A different old man. Uses tile 87.",NULL,NULL,"O&K",NULL,'k',0,lfont);
                break;
                
            case gEMPTY:
                jwin_alert(old_guy_string[id],"An invisible Guy. Uses tile 259, which is","usually empty. Use it when you just want the","String to appear without a visible Guy.","O&K",NULL,'k',0,lfont);
                break;
                
            default:
                jwin_alert("Help","Select a Guy, then click","Help to find out what it is.",NULL,"O&K",NULL,'k',0,lfont);
                break;
            }
        }
    }
    while(ret==5);
    
    if(ret==0||ret==4)
    {
        return -1;
    }
    
    
    index = glist_dlg[2].d1;
    return big[index].i;
}

unsigned char check[2] = { (unsigned char)'\x81',0 };

DIALOG enemy_dlg[] =
{
    /* (dialog proc)         (x)     (y)    (w)     (h)     (fg)                    (bg)                   (key)    (flags)      (d1)        (d2)  (dp) */
    { jwin_win_proc,          0,      0,    240,    190,    vc(14),                 vc(1),                   0,       D_EXIT,     0,           0, (void *) "Enemies",          NULL,   NULL  },
    { d_timer_proc,           0,      0,      0,      0,    0,                      0,                       0,       0,          0,           0,  NULL,                        NULL,   NULL  },
    { d_enelistnoabc_proc,        14,     24,    188,     97,    jwin_pal[jcTEXTFG],     jwin_pal[jcTEXTBG],      0,       D_EXIT,     0,           0, (void *) &enemy_dlg_list,    NULL,   NULL  },
    { jwin_button_proc,      12,    130,    109,     21,    vc(14),                 vc(1),                   'e',     D_EXIT,     0,           0, (void *) "Paste &Enemies",   NULL,   NULL  },
    { d_dummy_proc,          210,    24,     20,     20,    vc(11),                 vc(1),                   0,       0,          0,           0,  NULL,                        NULL,   NULL  },
    { jwin_button_proc,     127,    130,     42,     21,    vc(14),                 vc(1),                   'f',     D_EXIT,     0,           0, (void *) "&Flags",           NULL,   NULL  },
    { jwin_button_proc,     175,    130,     53,     21,    vc(14),                 vc(1),                   'p',     D_EXIT,     0,           0, (void *) "&Pattern",         NULL,   NULL  },
    { d_keyboard_proc,        0,      0,      0,      0,    0,                      0,                       'c',     0,          0,           0, (void *) close_dlg,          NULL,   NULL  },
    { d_keyboard_proc,        0,      0,      0,      0,    0,                      0,                       'v',     0,          0,           0, (void *) close_dlg,          NULL,   NULL  },
    { d_keyboard_proc,        0,      0,      0,      0,    0,                      0,                       0,       0,          KEY_DEL,     0, (void *) close_dlg,          NULL,   NULL  },
    // 10
    { jwin_button_proc,      50,    156,     61,     21,    vc(14),                 vc(1),                  'k',       D_EXIT,     0,           0, (void *) "O&K",               NULL,   NULL  },
    { jwin_button_proc,     130,    156,     61,     21,    vc(14),                 vc(1),                  27,       D_EXIT,     0,           0, (void *) "Cancel",           NULL,   NULL  },
    { d_keyboard_proc,        0,      0,      0,      0,    0,                      0,                      27,       0,          0,           0, (void *) close_dlg,          NULL,   NULL  },
    { jwin_text_proc,         4,    208,      8,      8,    vc(14),                 vc(1),                   0,       0,          0,           0, (void *) check,              NULL,   NULL  },
    { d_keyboard_proc,        0,      0,      0,      0,    0,                      0,                       0,       0,          KEY_F1,      0, (void *) onHelp,             NULL,   NULL  },
    { NULL,                   0,      0,      0,      0,    0,                      0,                       0,       0,          0,           0,  NULL,                        NULL,   NULL  }
};

int onEnemies()
{
    word oldenemy[10];
    memcpy(oldenemy,Map.CurrScr()->enemy,10*sizeof(word));
    restore_mouse();
    char buf[24] = " ";
    int ret;
    int copy=-1;
    
    build_bie_list(true);
    
    enemy_dlg[0].dp2=lfont;
    
    if(Map.CanPaste())
    {
        enemy_dlg[3].flags=D_EXIT;
        sprintf(buf,"Past&e (from %d:%02X)",(Map.CopyScr()>>8)+1,Map.CopyScr()&255);
    }
    else
    {
        enemy_dlg[3].flags=D_DISABLED;
        sprintf(buf,"Past&e from screen");
    }
    
    enemy_dlg[3].dp=buf;
    enemy_dlg[2].d1=0;
    
    do
    {
        if(copy==-1)
        {
            enemy_dlg[13].y=zq_screen_h;
        }
        else
        {
            enemy_dlg[13].y=(int)((copy<<3)*(is_large?1.6:1))+enemy_dlg[2].y+4;
        }
        
        if(is_large)
        {
            large_dialog(enemy_dlg);
            // Fix d_enelist_proc
            enemy_dlg[2].dp2 = 0;
            //((ListData *)enemy_dlg[2].dp)->font = &sfont3;
            ((ListData *)enemy_dlg[2].dp)->font = &lfont_l;
        }
        
        ret = zc_do_dialog(enemy_dlg,2);
        
        switch(ret)
        {
        case 2:
        {
            int exit_status;
            int i = enemy_dlg[2].d1;
            
            if(zq_list_shown(ZQL_ENEMIES))
            {
                const int enemy = zq_list_pick(ZQL_ENEMIES,"Select Enemy",Map.CurrScr()->enemy[i],true);
                
                if(enemy!=ZQL_CANCEL)
                {
                    saved=false;
                    Map.CurrScr()->enemy[i] = enemy==ZQL_NONE ? 0 : enemy;
                }
                
                break;
            }
            
            do
            {
                int enemy = Map.CurrScr()->enemy[i];
                enemy = select_enemy("Select Enemy",enemy,true,false,exit_status);
                
                if(enemy>=0)
                {
                    if(exit_status==5 && enemy > 0)
                    {
                        edit_enemydata(enemy);
                    }
                    else
                    {
                        saved=false;
                        Map.CurrScr()->enemy[i] = enemy;
                    }
                }
            }
            while(exit_status==5);
        }
        break;
        
        case 3:
            saved=false;
            Map.PasteEnemies();
            break;
            
        case 5:
            onEnemyFlags();
            break;
            
        case 6:
            onPattern();
            break;
            
        case 7:
            copy = enemy_dlg[2].d1;
            break;
            
        case 8:
            saved=false;
            
            if(copy>=0)
            {
                Map.CurrScr()->enemy[enemy_dlg[2].d1] = Map.CurrScr()->enemy[copy];
            }
            
            break;
            
        case 9:
            saved=false;
            Map.CurrScr()->enemy[enemy_dlg[2].d1] = 0;
            break;
            
        case 0:
        case 11: //cancel
            memcpy(Map.CurrScr()->enemy,oldenemy,10*sizeof(word));
            break;
            
        case 10: //ok
        {
            bool end = false;
            
            for(int i=0; i<10; i++)
            {
                if(Map.CurrScr()->enemy[i]==0)
                    end = true;
                else if(end)
                {
                    if(jwin_alert("Inactive Enemies","Enemies won't appear if they're preceded"," by '(None)' in the list! Continue?",NULL,"Yes","No",'y','n',lfont)==2)
                        ret=-1;
                        
                    break;
                }
            }
            
            break;
        }
        }
    }
    while(ret<10&&ret!=0);
    
    refresh(rALL);
    return D_O_K;
}

/*******************************/
/********** onHeader ***********/
/*******************************/

char author[65],title[65],password[32];

DIALOG layerdata_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,     16-12,   20+32,   288+1+24,  200+1-32-16,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Layer Data", NULL, NULL },
    { jwin_button_proc,     170,  180,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { jwin_button_proc,     90,   180,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    // 3
    { jwin_rtext_proc,       72,   88,    40,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Map:", NULL, NULL },
    { jwin_rtext_proc,       72,   88+18,    48,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Screen:", NULL, NULL },
    { jwin_rtext_proc,       72,   88+36,    56,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Transparent:", NULL, NULL },
    { jwin_ctext_proc,       89,  76,   8,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "1", NULL, NULL },
    { jwin_ctext_proc,       89+40,  76,   8,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "2", NULL, NULL },
    { jwin_ctext_proc,       89+80,  76,   8,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "3", NULL, NULL },
    { jwin_ctext_proc,       89+120,  76,   8,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "4", NULL, NULL },
    { jwin_ctext_proc,       89+160,  76,   8,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "5", NULL, NULL },
    { jwin_ctext_proc,       89+200,  76,   8,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "6", NULL, NULL },
    
    //12
    { jwin_edit_proc,      76,   76+8,   32-6,   16,    vc(12),  vc(1),  0,       0,          3,             0,       NULL, NULL, NULL },
    { d_hexedit_proc,      76,   76+18+8,   24-3,   16,    vc(12),  vc(1),  0,       0,          2,             0,       NULL, NULL, NULL },
    { jwin_check_proc,     76,   76+40+8,   17,   9,    vc(12),  vc(1),  0,       0,          1,             0,       NULL, NULL, NULL },
    
    { jwin_edit_proc,      76+40,   76+8,   32-6,   16,    vc(12),  vc(1),  0,       0,          3,             0,       NULL, NULL, NULL },
    { d_hexedit_proc,      76+40,   76+18+8,   24-3,   16,    vc(12),  vc(1),  0,       0,          2,             0,       NULL, NULL, NULL },
    { jwin_check_proc,     76+40,  76+40+8,   17,   9,    vc(12),  vc(1),  0,       0,          1,             0,       NULL, NULL, NULL },
    
    { jwin_edit_proc,      76+80,   76+8,   32-6,   16,    vc(12),  vc(1),  0,       0,          3,             0,       NULL, NULL, NULL },
    { d_hexedit_proc,      76+80,   76+18+8,   24-3,   16,    vc(12),  vc(1),  0,       0,          2,             0,       NULL, NULL, NULL },
    { jwin_check_proc,     76+80,  76+40+8,   17,   9,    vc(12),  vc(1),  0,       0,          1,             0,       NULL, NULL, NULL },
    
    { jwin_edit_proc,      76+120,   76+8,   32-6,   16,    vc(12),  vc(1),  0,       0,          3,             0,       NULL, NULL, NULL },
    { d_hexedit_proc,      76+120,   76+18+8,   24-3,   16,    vc(12),  vc(1),  0,       0,          2,             0,       NULL, NULL, NULL },
    { jwin_check_proc,     76+120,  76+40+8,   17,   9,    vc(12),  vc(1),  0,       0,          1,             0,       NULL, NULL, NULL },
    
    { jwin_edit_proc,      76+160,   76+8,   32-6,   16,    vc(12),  vc(1),  0,       0,          3,             0,       NULL, NULL, NULL },
    { d_hexedit_proc,      76+160,   76+18+8,   24-3,   16,    vc(12),  vc(1),  0,       0,          2,             0,       NULL, NULL, NULL },
    { jwin_check_proc,     76+160,  76+40+8,   17,   9,    vc(12),  vc(1),  0,       0,          1,             0,       NULL, NULL, NULL },
    
    { jwin_edit_proc,      76+200,   76+8,   32-6,   16,    vc(12),  vc(1),  0,       0,          3,             0,       NULL, NULL, NULL },
    { d_hexedit_proc,      76+200,   76+18+8,   24-3,   16,    vc(12),  vc(1),  0,       0,          2,             0,       NULL, NULL, NULL },
    { jwin_check_proc,     76+200,  76+40+8,   17,   9,    vc(12),  vc(1),  0,       0,          1,             0,       NULL, NULL, NULL },
    
    //30
    { jwin_button_proc,     76,  76+40+18+8,  30,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Auto", NULL, NULL },
    { jwin_button_proc,     76+40,  76+40+18+8,  30,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Auto", NULL, NULL },
    { jwin_button_proc,     76+80,  76+40+18+8,  30,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Auto", NULL, NULL },
    { jwin_button_proc,     76+120,  76+40+18+8,  30,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Auto", NULL, NULL },
    { jwin_button_proc,     76+160,  76+40+18+8,  30,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Auto", NULL, NULL },
    { jwin_button_proc,     76+200,  76+40+18+8,  30,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Auto", NULL, NULL },
    
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
    
};

int edit_layers(mapscr* tempscr)
{
    char buf[6][2][8];
    layerdata_dlg[0].dp2 = lfont;
    
    for(int x=0; x<6; x++)
    {
        sprintf(buf[x][0],"%d",tempscr->layermap[x]);
        sprintf(buf[x][1],"%02X",tempscr->layerscreen[x]);
    }
    
    for(int x=0; x<6; x++)
    {
        for(int y=0; y<2; y++)
        {
            layerdata_dlg[(x*3)+y+12].dp = buf[x][y];
        }
    }
    
    for(int x=0; x<6; x++)
    {
        layerdata_dlg[(x*3)+2+12].flags = (tempscr->layeropacity[x]<255) ? D_SELECTED : 0;
    }
    
    if(is_large)
        large_dialog(layerdata_dlg);
        
    int ret=zc_popup_dialog(layerdata_dlg,0);
    
    if(ret>=2)
    {
        for(int x=0; x<6; x++)
        {
        
            tempscr->layermap[x]=atoi(buf[x][0]);
            
            if(tempscr->layermap[x]>map_count)
            {
                tempscr->layermap[x]=0;
            }
            
            tempscr->layerscreen[x]=xtoi(buf[x][1]);
            
            if(xtoi(buf[x][1])>=MAPSCRS)
            {
                tempscr->layerscreen[x]=0;
            }
            
            //      tempscr->layeropacity[x]=layerdata_dlg[(x*9)+8+19].flags & D_SELECTED ? 128:255;
            tempscr->layeropacity[x]=layerdata_dlg[(x*3)+2+12].flags & D_SELECTED ? 128:255;
        }
        
        //  } else if (ret>72&&ret<79) {
        //    return (ret-72);
    }
    
    return ret;
}

DIALOG autolayer_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,        64,   32+48,   192+1,  184+1-64-28,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Autolayer Setup", NULL, NULL },
    { jwin_text_proc,       76,   56+48,   136,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Map for layer ?: ", NULL, NULL },
    { jwin_edit_proc,       212,  56+48,   32,   16,    vc(12),  vc(1),  0,       0,          3,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      76,   56+18+48,   153,   8,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Overwrite current", NULL, NULL },
    
    //5
    { jwin_button_proc,     90,   188-40,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     170,  188-40,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F1,   0, (void *) onHelp, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

void autolayer(mapscr* tempscr, int layer, int al[6][3])
{
    char tbuf[80],mlayer[80];
    autolayer_dlg[0].dp2=lfont;
    sprintf(tbuf, "Map for layer %d: ", layer+1);
    autolayer_dlg[1].dp=tbuf;
    sprintf(mlayer, "%d", tempscr->layermap[layer]);
    autolayer_dlg[2].dp=mlayer;
    
    if(is_large)
        large_dialog(autolayer_dlg);
        
    int ret=zc_popup_dialog(autolayer_dlg,0);
    
    if(ret==4)
    {
        int lmap=vbound(atoi(mlayer),0,Map.getMapCount());
        al[layer][0]=lmap;
        tempscr->layermap[layer]=lmap;
        tempscr->layerscreen[layer]=Map.getCurrScr();
        al[layer][1]=autolayer_dlg[3].flags & D_SELECTED?1:0;
        al[layer][2]=1;
    }
}

int findblankcombo()
{
    for(int i=0; i<MAXCOMBOS; i++)
    {
    
        if(!combobuf[i].flip&&!combobuf[i].walk&&!combobuf[i].type&&
                !combobuf[i].csets&&!combobuf[i].frames&&!combobuf[i].speed&&
                !combobuf[i].nextcombo&&!combobuf[i].nextcset&&
                blank_tile_table[combobuf[i].tile])
        {
            return i;
        }
    }
    
    return 0;
}

int onLayers()
{
    if(zq255_quest_is_newer())
    {
        restore_mouse();

        if(zq_edit_layers(Map.getCurrMap(),Map.getCurrScr()))
            Map.Ugo();

        if(CurrentLayer>0 && Map.CurrScr()->layermap[CurrentLayer-1]==0)
            CurrentLayer=0;

        refresh(rALL);
        return D_O_K;
    }

    mapscr tempscr=*Map.CurrScr();
    int blankcombo=findblankcombo();
    int al[6][3];                                             //autolayer[layer][0=map, 1=overwrite current][go]
    
    for(int i=0; i<6; i++)
    {
        al[i][0]=tempscr.layermap[i];
        al[i][1]=0;
        al[i][2]=0;
    }
    
    int ret;
    
    do
    {
        ret=edit_layers(&tempscr);
        
        if(ret>2)                                               //autolayer button
        {
            autolayer(&tempscr, ret-30, al);
        }
    }
    while(ret>2);                                             //autolayer button
    
    if(ret==2)                                                //OK
    {
        saved=false;
        TheMaps[Map.getCurrMap()*MAPSCRS+Map.getCurrScr()]=tempscr;
        
        for(int i=0; i<6; i++)
        {
            int tm=tempscr.layermap[i]-1;
            
            if(tm!=al[i][0]-1)
            {
                al[i][2]=0;
            }
            
            int ts=tempscr.layerscreen[i];
            
            if(tm>0)
            {
                if(!(TheMaps[tm*MAPSCRS+ts].valid&mVALID))
                {
                    TheMaps[tm*MAPSCRS+ts].valid=mVALID+mVERSION;
                    
                    for(int k=0; k<176; k++)
                    {
                        TheMaps[tm*MAPSCRS+ts].data[k]=blankcombo;
                    }
                }
            }
            
            if(al[i][2]>0)
            {
                for(int j=0; j<128; j++)
                {
                    if((TheMaps[Map.getCurrMap()*MAPSCRS+j].layermap[i]==0) || (al[i][1]))
                    {
                        if(TheMaps[Map.getCurrMap()*MAPSCRS+j].layermap[i]==0)
                        {
                        }
                        
                        if((TheMaps[Map.getCurrMap()*MAPSCRS+j].layermap[i]==0) && (al[i][1]))
                        {
                        }
                        
                        if(al[i][1])
                        {
                        }
                        
                        TheMaps[Map.getCurrMap()*MAPSCRS+j].layermap[i]=al[i][0];
                        TheMaps[Map.getCurrMap()*MAPSCRS+j].layerscreen[i]=al[i][0]?j:0;
                        
                        if(al[i][0])
                        {
                            if(!(TheMaps[(al[i][0]-1)*MAPSCRS+j].valid&mVALID))
                            {
                                TheMaps[(al[i][0]-1)*MAPSCRS+j].valid=mVALID+mVERSION;
                                
                                for(int k=0; k<176; k++)
                                {
                                    TheMaps[(al[i][0]-1)*MAPSCRS+j].data[k]=blankcombo;
                                }
                            }
                        }
                    }
                }
            }
        }
        
        Map.Ugo();
    }
    
    // Check that the working layer wasn't just disabled
    if(CurrentLayer>0 && tempscr.layermap[CurrentLayer-1]==0)
    {
        CurrentLayer=0;
    }
    
    return D_O_K;
}
