//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  zquest_scripts.cpp
//
//  Freeform combos, and compiling and assigning scripts.
//  (part of zquest.cpp until X.18)
//
//--------------------------------------------------------

#include "zquest_local.h"

const char *ffcombolist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,ffc_list_slots-1);
        sprintf(ffcombo_str_buf,"%d",index+1);
        return ffcombo_str_buf;
    }
    
    *list_size=ffc_list_slots;
    return NULL;
}

const char *fflinklist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,ffc_list_slots);
        
        if(index)
            sprintf(fflink_str_buf,"%d",index);
        else sprintf(fflink_str_buf,"(None)");
        
        return fflink_str_buf;
    }
    
    *list_size=ffc_list_slots+1;
    return NULL;
}

static ListData ffcombo_list(ffcombolist, &font);

DIALOG ffcombo_sel_dlg[] =
{
    { jwin_win_proc,        0,    0,  200,   179,  vc(14),   vc(1),      0,       D_EXIT,     0,             0, (void *) "Choose Freeform Combo", NULL, NULL },
    { jwin_button_proc,     35,   152,   61,   21,  vc(14),   vc(1),     13,       D_EXIT,     0,             0, (void *) "Edit", NULL, NULL },
    { jwin_button_proc,    104,   152,   61,   21,  vc(14),   vc(1),     27,       D_EXIT,     0,             0, (void *) "Done", NULL, NULL },
    { d_ffcombolist_proc,  11,   24,   49,   16,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       0,          1,             0, (void *) &ffcombo_list, NULL, NULL },
    { d_comboframe_proc,   68,  23,   20,   20,   0,       0,      0,       0,             FR_DEEP,       0,       NULL, NULL, NULL },
    { d_bitmap_proc,     70,  25,   16,   16,   0,       0,      0,       0,             0,             0,       NULL, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int d_ffcombolist_proc(int msg,DIALOG *d,int c)
{
    int ret = jwin_droplist_proc(msg,d,c);
    int d1 = d->d1;
    int x=ffcombo_sel_dlg[0].x;
    int y=ffcombo_sel_dlg[0].y;
    FONT *tempfont=(is_large?font:spfont);
    int x2=text_length(tempfont, "Move Delay:")+4;
    
    switch(msg)
    {
    case MSG_DRAW:
        if(!ffcur) return D_O_K;
        
        BITMAP *buf = create_bitmap_ex(8,16,16);
        
        if(buf)
        {
            clear_bitmap(buf);
            putcombo(buf,0,0,Map.CurrScr()->ffdata[d1],Map.CurrScr()->ffcset[d1]);
            stretch_blit(buf, ffcur, 0,0, 16, 16, 0, 0, ffcur->w, ffcur->h);
            destroy_bitmap(buf);
        }
        
        object_message(&ffcombo_sel_dlg[5],MSG_DRAW,0);
        
        int xd = x+int(68*(is_large?1.5:1));
        int y2 = y+int(55*(is_large?1.5:1));
        int yd = is_large ? 9 : 6;
        
        rectfill(screen,xd,y2,x+196*int(is_large?1.5:1),y+127*int(is_large?1.5:1),jwin_pal[jcBOX]);
        
        textprintf_ex(screen,tempfont,xd,y2,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Combo #:");
        textprintf_ex(screen,tempfont,xd+x2,y2,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%d",Map.CurrScr()->ffdata[d1]);
        
        textprintf_ex(screen,tempfont,xd,y2+yd,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"CSet #:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%d",Map.CurrScr()->ffcset[d1]);
        
        textprintf_ex(screen,tempfont,xd,y2+yd*2,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"X Pos:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd*2,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%.4f",Map.CurrScr()->ffx[d1]/10000.0);
        
        textprintf_ex(screen,tempfont,xd,y2+yd*3,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Y Pos:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd*3,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%.4f",Map.CurrScr()->ffy[d1]/10000.0);
        
        textprintf_ex(screen,tempfont,xd,y2+yd*4,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"X Speed:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd*4,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%.4f",Map.CurrScr()->ffxdelta[d1]/10000.0);
        
        textprintf_ex(screen,tempfont,xd,y2+yd*5,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Y Speed:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd*5,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%.4f",Map.CurrScr()->ffydelta[d1]/10000.0);
        
        textprintf_ex(screen,tempfont,xd,y2+yd*6,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"X Accel:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd*6,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%.4f",Map.CurrScr()->ffxdelta2[d1]/10000.0);
        
        textprintf_ex(screen,tempfont,xd,y2+yd*7,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Y Accel:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd*7,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%.4f",Map.CurrScr()->ffydelta2[d1]/10000.0);
        
        textprintf_ex(screen,tempfont,xd,y2+yd*8,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Linked To:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd*8,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%d",Map.CurrScr()->fflink[d1]);
        
        textprintf_ex(screen,tempfont,xd,y2+yd*9,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Move Delay:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd*9,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%d",Map.CurrScr()->ffdelay[d1]);
        
        textprintf_ex(screen,tempfont,xd,y2+yd*10,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Combo W:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd*10,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%d",(Map.CurrScr()->ffwidth[d1]&63)+1);
        
        textprintf_ex(screen,tempfont,xd,y2+yd*11,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Combo H:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd*11,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%d",(Map.CurrScr()->ffheight[d1]&63)+1);
        
        textprintf_ex(screen,tempfont,xd,y2+yd*12,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Tile W:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd*12,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%d",(Map.CurrScr()->ffwidth[d1]>>6)+1);
        
        textprintf_ex(screen,tempfont,xd,y2+yd*13,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"Tile H:");
        textprintf_ex(screen,tempfont,xd+x2,y2+yd*13,jwin_pal[jcTEXTFG],jwin_pal[jcBOX],"%d",(Map.CurrScr()->ffheight[d1]>>6)+1);
        
        break;
    }
    
    return ret;
}
int onSelectFFCombo()
{
    ffc_list_slots = zq_ffc_slots();
    ff_combo = vbound(ff_combo,0,ffc_list_slots-1);
    ffcombo_sel_dlg[0].dp2 = lfont;
    ffcombo_sel_dlg[3].d1 = ff_combo;
    ffcur = create_bitmap_ex(8,is_large?32:16,is_large?32:16);
    
    if(!ffcur) return D_O_K;
    
    putcombo(ffcur,0,0,Map.CurrScr()->ffdata[ff_combo],Map.CurrScr()->ffcset[ff_combo]);
    ffcombo_sel_dlg[5].dp = ffcur;
    
    if(is_large)
    {
        bool resize = !(ffcombo_sel_dlg[0].d1);
        large_dialog(ffcombo_sel_dlg);
        
        if(resize)
        {
            ffcombo_sel_dlg[5].x--;
            ffcombo_sel_dlg[5].y--;
        }
    }
    
    int ret=zc_popup_dialog(ffcombo_sel_dlg,0);
    
    while(ret==1)
    {
        ff_combo = ffcombo_sel_dlg[3].d1;
        onEditFFCombo(ff_combo);
        ret=zc_popup_dialog(ffcombo_sel_dlg,0);
    }
    
    destroy_bitmap(ffcur);
    return D_O_K;
}

static int ffcombo_data_list[] =
{
    4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,54,55,-1
};

static int ffcombo_flag_list[] =
{
    31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,-1
};

static int ffcombo_arg_list[] =
{
    56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,74,75,-1
};

static TABPANEL ffcombo_tabs[] =
{
    // (text)
    { (char *)"Data",        D_SELECTED,  ffcombo_data_list, 0, NULL },
    { (char *)"Flags",       0,           ffcombo_flag_list, 0, NULL },
    { (char *)"Arguments",   0,           ffcombo_arg_list , 0, NULL },
    { NULL,                  0,           NULL,              0, NULL }
};

const char *ffscriptlist(int index, int *list_size);

static ListData fflink_list(fflinklist, &font);
static ListData ffscript_list(ffscriptlist, &font);

DIALOG ffcombo_dlg[] =
{
    /* (dialog proc)     (x)   (y)    (w)   (h)   (fg)      (bg)     (key)    (flags)       (d1)           (d2)      (dp) */
    { jwin_win_proc,        0,    0,  240,   215,   vc(14),   vc(1),   0,       D_EXIT,     0,             0, (void *) "Edit Freeform Combo      ", NULL, NULL },
    { jwin_tab_proc,   10,  23,  220,  165,   0,       0,      0,       0,             0,       0, (void *) ffcombo_tabs, NULL, (void *)ffcombo_dlg },
    { jwin_button_proc,    30+10,  171+20,   61,    21,   vc(14),   vc(1),   13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,   100+10,  171+20,   61,    21,   vc(14),   vc(1),   27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    // 4
    { jwin_ctext_proc,    126+10,   25+20,   70,    36,   0,        0,       0,       D_DISABLED, 0,             0, (void *) "COMBO", NULL, NULL },
    { d_comboframe_proc,    116+10,   31+20,   20,    20,   0,        0,       0,       0,          FR_DEEP,       0,       NULL, NULL, NULL },
    { d_combo_proc,       118+10,   33+20,   16,    16,   0,        0,       0,       0,          0,             0,       NULL, NULL, NULL },
    // 7
    { jwin_text_proc,       6+10,   29+20,   70,    36,   0,        0,       0,       0,          0,             0, (void *) "Link to:", NULL, NULL },
    { jwin_text_proc,       6+10,   47+20,   36,    36,   0,        0,       0,       0,          0,             0, (void *) "X Pos:", NULL, NULL },
    { jwin_text_proc,       6+10,   65+20,   36,    36,   0,        0,       0,       0,          0,             0, (void *) "Y Pos:", NULL, NULL },
    { jwin_text_proc,       6+10,   83+20,   70,    36,   0,        0,       0,       0,          0,             0, (void *) "X Speed:", NULL, NULL },
    { jwin_text_proc,       6+10,  101+20,   70,    36,   0,        0,       0,       0,          0,             0, (void *) "Y Speed:", NULL, NULL },
    { jwin_text_proc,       6+10,  119+20,   70,    36,   0,        0,       0,       0,          0,             0, (void *) "X Accel:", NULL, NULL },
    { jwin_text_proc,       6+10,  137+20,   70,    36,   0,        0,       0,       0,          0,             0, (void *) "Y Accel:", NULL, NULL },
    { jwin_text_proc,     112+10,  137+20,   70,    12,   0,        0,       0,       0,          0,             0, (void *) "A. Delay:", NULL, NULL },
    // 15
    { jwin_droplist_proc,  50+10,   25+20,   60,    16,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],   0,       0,          1,             0, (void *) &fflink_list, NULL, NULL },
    { jwin_edit_proc,      50+10,   43+20,   56,    16,   vc(12),   vc(1),   0,       0,          9,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      50+10,   61+20,   56,    16,   vc(12),   vc(1),   0,       0,          9,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      50+10,   79+20,   56,    16,   vc(12),   vc(1),   0,       0,          9,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      50+10,   97+20,   56,    16,   vc(12),   vc(1),   0,       0,          9,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      50+10,  115+20,   56,    16,   vc(12),   vc(1),   0,       0,          9,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      50+10,  133+20,   56,    16,   vc(12),   vc(1),   0,       0,          9,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,     156+10,  133+20,   32,    16,   vc(12),   vc(1),   0,       0,          4,             0,       NULL, NULL, NULL },
    //23
    { jwin_text_proc,       112+10,  65+20,   70,    36,   0,        0,       0,       0,          0,             0, (void *) "Combo W:", NULL, NULL },
    { jwin_text_proc,       112+10,  83+20,   70,    36,   0,        0,       0,       0,          0,             0, (void *) "Combo H:", NULL, NULL },
    { jwin_text_proc,       112+10,  101+20,   70,    36,   0,        0,       0,       0,          0,             0, (void *) "Tile W:", NULL, NULL },
    { jwin_text_proc,       112+10,  119+20,   70,    36,   0,        0,       0,       0,          0,             0, (void *) "Tile H:", NULL, NULL },
    //27
    { jwin_edit_proc,      156+10,  61+20,   32,    16,   vc(12),   vc(1),   0,       0,          2,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      156+10,  79+20,   32,    16,   vc(12),   vc(1),   0,       0,          2,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      156+10,  97+20,   24,    16,   vc(12),   vc(1),   0,       0,          1,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      156+10,  115+20,   24,    16,   vc(12),   vc(1),   0,       0,          1,             0,       NULL, NULL, NULL },
    //31
    { jwin_text_proc,       6+10,  25+20,   160,    36,   0,        0,       0,       0,          0,             0, (void *) "Flags (Normal):", NULL, NULL },
    { jwin_text_proc,       6+10,  105+20,   160,    36,   0,        0,       0,       0,          0,             0, (void *) "Flags (Changer specific):", NULL, NULL },
    //33
    { jwin_check_proc,      6+10,  35+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Draw Over", NULL, NULL },
    { jwin_check_proc,      6+10,  45+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Translucent", NULL, NULL },
    { jwin_check_proc,     80+10,  35+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Carry-Over", NULL, NULL },
    { jwin_check_proc,     80+10,  45+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Stationary", NULL, NULL },
    { jwin_check_proc,      6+10,  55+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Is a Changer (Invisible, Ethereal)", NULL, NULL },
    { jwin_check_proc,      6+10,  65+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Run Script at Screen Init", NULL, NULL },
    { jwin_check_proc,      6+10,  75+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Only Visible to Lens of Truth", NULL, NULL },
    { jwin_check_proc,      6+10,  85+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Script Restarts When Carried Over", NULL, NULL },
    //41
    { jwin_check_proc,    154+10,  35+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Ethereal", NULL, NULL },
    { jwin_check_proc,      6+10,  95+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Active While Link is Holding an Item", NULL, NULL },
    { d_dummy_proc,      6+10,  25+20,     0,  8,    vc(15),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { d_dummy_proc,      6+10,  25+20,     0,  8,    vc(15),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { d_dummy_proc,      6+10,  25+20,     0,  8,    vc(15),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { d_dummy_proc,      6+10,  25+20,     0,  8,    vc(15),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { d_dummy_proc,      6+10,  25+20,     0,  8,    vc(15),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    { d_dummy_proc,      6+10,  25+20,     0,  8,    vc(15),  vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    //49
    { jwin_check_proc,      6+10,  115+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Swap with next FFC", NULL, NULL },
    { jwin_check_proc,      6+10,  125+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Swap with prev. FFC", NULL, NULL },
    { jwin_check_proc,      6+10,  135+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Increase combo ID", NULL, NULL },
    { jwin_check_proc,      6+10,  145+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Decrease combo ID", NULL, NULL },
    { jwin_check_proc,      6+10,  155+20,  80+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Change combo/cset to this", NULL, NULL },
    //54
    { jwin_text_proc,       6+10,  155+20,   70,    12,   0,        0,       0,       0,          0,             0, (void *) "Script:", NULL, NULL },
    { jwin_droplist_proc,   50+10,   151+20,  150,    16,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],   0,       0,          1,             0, (void *) &ffscript_list, NULL, NULL },
    //56
    { jwin_text_proc,       6+10,   29+20,   24,    36,   0,        0,       0,       0,          0,             0, (void *) "D0:", NULL, NULL },
    { jwin_text_proc,       6+10,   47+20,   24,    36,   0,        0,       0,       0,          0,             0, (void *) "D1:", NULL, NULL },
    { jwin_text_proc,       6+10,   65+20,   24,    36,   0,        0,       0,       0,          0,             0, (void *) "D2:", NULL, NULL },
    { jwin_text_proc,       6+10,   83+20,   24,    36,   0,        0,       0,       0,          0,             0, (void *) "D3:", NULL, NULL },
    { jwin_text_proc,       6+10,  101+20,   24,    36,   0,        0,       0,       0,          0,             0, (void *) "D4:", NULL, NULL },
    { jwin_text_proc,       6+10,  119+20,   24,    36,   0,        0,       0,       0,          0,             0, (void *) "D5:", NULL, NULL },
    { jwin_text_proc,       6+10,  137+20,   24,    36,   0,        0,       0,       0,          0,             0, (void *) "D6:", NULL, NULL },
    { jwin_text_proc,       6+10,  155+20,   24,    12,   0,        0,       0,       0,          0,             0, (void *) "D7:", NULL, NULL },
    //64
    { jwin_edit_proc,      34+10,   25+20,   72,    16,   vc(12),   vc(1),   0,       0,          12,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      34+10,   43+20,   72,    16,   vc(12),   vc(1),   0,       0,          12,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      34+10,   61+20,   72,    16,   vc(12),   vc(1),   0,       0,          12,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      34+10,   79+20,   72,    16,   vc(12),   vc(1),   0,       0,          12,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      34+10,   97+20,   72,    16,   vc(12),   vc(1),   0,       0,          12,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      34+10,  115+20,   72,    16,   vc(12),   vc(1),   0,       0,          12,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      34+10,  133+20,   72,    16,   vc(12),   vc(1),   0,       0,          12,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      34+10,  151+20,   72,    16,   vc(12),   vc(1),   0,       0,          12,             0,       NULL, NULL, NULL },
    //72
    { jwin_text_proc,       112+10,  29+20,   24,    36,   0,        0,       0,       0,          0,             0, (void *) "A1:", NULL, NULL },
    { jwin_text_proc,       112+10,  47+20,   24,    36,   0,        0,       0,       0,          0,             0, (void *) "A2:", NULL, NULL },
    //74
    { jwin_edit_proc,      140+10,  25+20,   32,    16,   vc(12),   vc(1),   0,       0,          2,             0,       NULL, NULL, NULL },
    { jwin_edit_proc,      140+10,  43+20,   32,    16,   vc(12),   vc(1),   0,       0,          2,             0,       NULL, NULL, NULL },
    { jwin_text_proc,      220, 151+20,   24,    36,   0,        0,       0,       0,          0,             0, (void*) "", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};


char *strip_decimals(char *string)
{
    int len=(int)strlen(string);
    char *src=(char *)zc_malloc(len+1);
    char *tmpsrc=src;
    memcpy(src,string,len+1);
    memset(src,0,len+1);
    
    for(unsigned int i=0; string[i]&&i<=strlen(string); i++)
    {
        *tmpsrc=string[i];
        
        if(*tmpsrc=='.')
        {
            while(string[i+1]=='.'&&i<=strlen(string))
            {
                i++;
            }
        }
        
        tmpsrc++;
    }
    
    memcpy(string,src,len);
    zc_free(src);
    return string;
}

// Unused??? -L 6/6/11
char *clean_numeric_string(char *string)
{
    bool found_sign=false;
    bool found_decimal=false;
    int len=(int)strlen(string);
    char *src=(char *)zc_malloc(len+1);
    char *tmpsrc=src;
    memcpy(src,string,len+1);
    memset(src,0,len+1);
    
    // strip out non-numerical characters
    for(unsigned int i=0; string[i]&&i<=strlen(string); i++)
    {
        *tmpsrc=string[i];
        
        if(*tmpsrc!='.'&&*tmpsrc!='-'&&*tmpsrc!='+'&&!isdigit(*tmpsrc))
        {
            while(*tmpsrc!='.'&&*tmpsrc!='-'&&*tmpsrc!='+'&&!isdigit(*tmpsrc))
            {
                i++;
            }
        }
        
        tmpsrc++;
    }
    
    len=(int)strlen(src);
    char *src2=(char *)zc_malloc(len+1);
    tmpsrc=src2;
    memcpy(src,src2,len+1);
    memset(src2,0,len+1);
    
    // second purge
    for(unsigned int i=0; src[i]&&i<=strlen(src); i++)
    {
        *tmpsrc=src[i];
        
        if(*tmpsrc=='-'||*tmpsrc=='+')
        {
            if(found_sign||found_decimal)
            {
                while(*tmpsrc=='-'||*tmpsrc=='+')
                {
                    i++;
                }
            }
            
            found_sign=true;
        }
        
        if(*tmpsrc=='.')
        {
            if(found_decimal)
            {
                while(*tmpsrc=='.')
                {
                    i++;
                }
            }
            
            found_decimal=true;
        }
        
        tmpsrc++;
    }
    
    sprintf(string, "%s", src2);
    zc_free(src);
    zc_free(src2);
    return string;
}

script_struct biffs[NUMSCRIPTFFC]; //ff script
int biffs_cnt = -1;
script_struct biitems[NUMSCRIPTFFC]; //item script
int biitems_cnt = -1;
//static char ffscript_str_buf[32];

void build_biffs_list()
{
    biffs[0].first = "(None)";
    biffs[0].second = -1;
    biffs_cnt = 1;
    
    for(int i = 0; i < NUMSCRIPTFFC - 1; i++)
    {
        if(ffcmap[i].second.length()==0)
            continue;
            
        std::stringstream ss;
        ss << ffcmap[i].second << " (" << i+1 << ")"; // The word 'slot' preceding all of the numbers is a bit cluttersome. -L.
        biffs[biffs_cnt].first = ss.str();
        biffs[biffs_cnt].second = i;
        biffs_cnt++;
    }
    
    // Blank out the rest of the list
    for(int i=biffs_cnt; i<NUMSCRIPTFFC; i++)
    {
        biffs[i].first="";
        biffs[i].second=-1;
    }
    
    //Bubble sort! (doesn't account for gaps between scripts)
    for(int i = 0; i < biffs_cnt - 1; i++)
    {
        for(int j = i + 1; j < biffs_cnt; j++)
        {
            if(stricmp(biffs[i].first.c_str(),biffs[j].first.c_str()) > 0 && strcmp(biffs[j].first.c_str(),""))
                zc_swap(biffs[i],biffs[j]);
        }
    }
    
    biffs_cnt = 0;
    
    for(int i = 0; i < NUMSCRIPTFFC; i++)
        if(biffs[i].first.length() > 0)
            biffs_cnt = i+1;
}

void build_biitems_list()
{
    biitems[0].first = "(None)";
    biitems[0].second = -1;
    biitems_cnt = 1;
    
    for(int i = 0; i < NUMSCRIPTITEM - 1; i++, biitems_cnt++)
    {
        std::stringstream ss;
        
        if(itemmap[i].second != "")
            ss << itemmap[i].second << " (" << i+1 << ")";
            
        biitems[biitems_cnt].first = ss.str();
        biitems[biitems_cnt].second = i;
    }
    
    for(int i = 0; i < biitems_cnt - 1; i++)
    {
        for(int j = i + 1; j < biitems_cnt; j++)
        {
            if(stricmp(biitems[i].first.c_str(), biitems[j].first.c_str()) > 0 && strcmp(biitems[j].first.c_str(),""))
                zc_swap(biitems[i], biitems[j]);
        }
    }
    
    biitems_cnt = 0;
    
    for(int i = 0; i < NUMSCRIPTITEM; i++)
        if(biitems[i].first.length() > 0)
            biitems_cnt = i+1;
}

const char *ffscriptlist(int index, int *list_size)
{
    if(index < 0)
    {
        *list_size = biffs_cnt;
        return NULL;
    }
    
    return biffs[index].first.c_str();
}

static char itemscript_str_buf[32];

char *itemscriptlist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,255);
        sprintf(itemscript_str_buf,"%d: %s",index, ffcmap[index-1].second.c_str());
        return itemscript_str_buf;
    }
    
    *list_size=256;
    return NULL;
}

static char ffscript_str_buf2[32];

const char *ffscriptlist2(int index, int *list_size)
{
    if(index>=0)
    {
        char buf[20];
        bound(index,0,510);
        
        if(ffcmap[index].second=="")
            strcpy(buf, "<none>");
        else
        {
            strncpy(buf, ffcmap[index].second.c_str(), 19);
            buf[19]='\0';
        }
        
        sprintf(ffscript_str_buf2,"%d: %s",index+1, buf);
        return ffscript_str_buf2;
    }
    
    *list_size=511;
    return NULL;
}

static char itemscript_str_buf2[32];

const char *itemscriptlist2(int index, int *list_size)
{
    if(index>=0)
    {
        char buf[20];
        bound(index,0,254);
        
        if(itemmap[index].second=="")
            strcpy(buf, "<none>");
        else
        {
            strncpy(buf, itemmap[index].second.c_str(), 19);
            buf[19]='\0';
        }
        
        sprintf(itemscript_str_buf2,"%d: %s",index+1, buf);
        return itemscript_str_buf2;
    }
    
    *list_size=255;
    return NULL;
}

static char gscript_str_buf2[32];

const char *gscriptlist2(int index, int *list_size)
{
    if(index >= 0)
    {
        bound(index,0,3);
        
        char buf[20];
        
        if(globalmap[index].second == "")
            strcpy(buf, "<none>");
        else
        {
            strncpy(buf, globalmap[index].second.c_str(), 19);
            buf[19]='\0';
        }
        
        if(index==0)
            sprintf(gscript_str_buf2,"Initialization: %s", buf);
            
        if(index==1)
            sprintf(gscript_str_buf2,"Active: %s", buf);
            
        if(index==2)
            sprintf(gscript_str_buf2,"onExit: %s", buf);
            
        if(index==3)
            sprintf(gscript_str_buf2,"onContinue: %s", buf);
            
        return gscript_str_buf2;
    }
    
    if(list_size != NULL)
        *list_size=4;
        
    return NULL;
}

DIALOG compile_dlg[] =
{
    //						x		y		w		h		fg		bg		key	flags	d1	d2	dp
    { jwin_win_proc,		0,		0,		200,	118,	vc(14),	vc(1),	0,	D_EXIT,	0,	0,	(void *) "Compile ZScript", NULL, NULL },
    { jwin_button_proc,		109,	89,		61,		21,		vc(14),	vc(1),	27,	D_EXIT,	0,	0,	(void *) "Cancel", NULL, NULL },
    { jwin_button_proc,		131,	30,		61,		21,		vc(14),	vc(1),	'e',	D_EXIT,	0,	0,	(void *) "&Edit", NULL, NULL },
    { jwin_button_proc,		30,		60,		61,		21,		vc(14), vc(1),	'i',	D_EXIT,	0,	0,	(void *) "&Import", NULL, NULL },
    { jwin_text_proc,		8,		35,		61,		21,		vc(14),	vc(1),	0,	0,		0,	0,	(void *) zScriptBytes, NULL, NULL },
    { jwin_button_proc,		30,		89,		61,		21,		vc(14),	vc(1),  'c',	D_EXIT,	0,	0,	(void *) "&Compile!", NULL, NULL },
    { jwin_button_proc,		109,	60,		61,		21,		vc(14),	vc(1),	'x',	D_EXIT,	0,	0,	(void *) "E&xport", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,   NULL,  NULL }
};

static int as_ffc_list[] = { 4, 5, 6, -1};
static int as_global_list[] = { 7, 8, 9, -1}; //Why does putting 15 in here not place my message only on the global tab? ~Joe
static int as_item_list[] = { 10, 11, 12, -1};

static TABPANEL assignscript_tabs[] =
{
    // (text)
    { (char *)"FFC",     D_SELECTED,  as_ffc_list,    0, NULL },
    { (char *)"Global",	 0,         as_global_list, 0, NULL },
    { (char *)"Item",		 0,         as_item_list,   0, NULL },
    { NULL,                0,           NULL,         0, NULL }
};

const char *assignffclist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = (int)ffcmap.size();
        return NULL;
    }
    
    return ffcmap[index].first.c_str();
}

const char *assigngloballist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = (int)globalmap.size();
        return NULL;
    }
    
    return globalmap[index].first.c_str();
}

const char *assignitemlist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = (int)itemmap.size();
        return NULL;
    }
    
    return itemmap[index].first.c_str();
}

const char *assignffcscriptlist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = (int)asffcscripts.size();
        return NULL;
    }
    
    return asffcscripts[index].c_str();
}

const char *assignglobalscriptlist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = (int)asglobalscripts.size();
        return NULL;
    }
    
    return asglobalscripts[index].c_str();
}

const char *assignitemscriptlist(int index, int *list_size)
{
    if(index<0)
    {
        *list_size = (int)asitemscripts.size();
        return NULL;
    }
    
    return asitemscripts[index].c_str();
}

static ListData assignffc_list(assignffclist, &font);
static ListData assignffcscript_list(assignffcscriptlist, &font);
static ListData assignglobal_list(assigngloballist, &font);
static ListData assignglobalscript_list(assignglobalscriptlist, &font);
static ListData assignitem_list(assignitemlist, &font);
static ListData assignitemscript_list(assignitemscriptlist, &font);

DIALOG assignscript_dlg[] =
{
    //						x		y		w		h		fg		bg		key	flags	d1	d2	dp
    { jwin_win_proc,		  0,	0,		320,	220,	vc(14),	vc(1),	0,	D_EXIT,	0,	0,	(void *) "Assign Compiled Script", NULL, NULL },
    { jwin_tab_proc,		  6,	25,		308,	130,	0,		0,		0,	0,		0,  0,  assignscript_tabs, NULL, (void*)assignscript_dlg },
    { jwin_button_proc,	  251,	191,	61,		21,		vc(14),	vc(1),	27,	D_EXIT,	0,	0,	(void *) "Cancel", NULL, NULL },
    { jwin_button_proc,	  182,	191,	61,		21,		vc(14), vc(1),	'k',	    D_EXIT,	0,	0,	(void *) "O&K", NULL, NULL },
    { jwin_abclist_proc,    10,	45,		136,	105,	jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,0,0, 0, (void *)&assignffc_list, NULL, NULL },
    { jwin_abclist_proc,    174,	45,		136,	105,	jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,0,0, 0, (void *)&assignffcscript_list, NULL, NULL },
    { jwin_button_proc,	  154,	93,		15,		10,		vc(14),	vc(1),	0,	D_EXIT,	0,	0,	(void *) "<<", NULL, NULL },
    { jwin_abclist_proc,    10,	45,		136,	105,	jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,0,0, 0, (void *)&assignglobal_list, NULL, NULL },
    { jwin_abclist_proc,    174,	45,		136,	105,	jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,0,0, 0, (void *)&assignglobalscript_list, NULL, NULL },
    { jwin_button_proc,	  154,	93,		15,		10,		vc(14),	vc(1),	0,	D_EXIT,	0,	0,	(void *) "<<", NULL, NULL },
    { jwin_abclist_proc,    10,	45,		136,	105,	jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,0,0, 0, (void *)&assignitem_list, NULL, NULL },
    { jwin_abclist_proc,    174,	45,		136,	105,	jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,0,0, 0, (void *)&assignitemscript_list, NULL, NULL },
    { jwin_button_proc,	  154,	93,		15,		10,		vc(14),	vc(1),	0,	D_EXIT,	0,	0,	(void *) "<<", NULL, NULL },
    
    { jwin_check_proc,      22,  195,   90,   8,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Output ZASM code to allegro.log", NULL, NULL },
    { jwin_text_proc,       22,  158,   90,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Slots with matching names have been updated. Scripts marked", NULL, NULL },
    { jwin_text_proc,       22,  168,  90,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "with ** were not found in the buffer and will not function.", NULL, NULL },
    { jwin_text_proc,       22,  178,  90,   8,    vc(14),  vc(1),  0,       0,          0,             0, (void *) "Global scripts named 'Init' will be appended to '~Init'", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,        NULL, NULL, NULL }
    
};

//editbox_data zscript_edit_data;

DIALOG edit_zscript_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)      (d2)      (dp) */
    { jwin_win_proc,        0,   0,   320,  240,  0,       vc(15), 0,      D_EXIT,       0,          0, (void *) "Edit ZScript", NULL, NULL },
    { jwin_frame_proc,   4,   23,   320-8,  240-27,   0,       0,      0,       0,             FR_DEEP,       0,       NULL, NULL, NULL },
    { d_editbox_proc,    6,   25,   320-12,  240-6-25,  0,       0,      0,       0/*D_SELECTED*/,          0,        0,        NULL, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,       0,      0,       0,          0,        KEY_ESC, (void *) close_dlg, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,       0,      0,       0,          0,        KEY_F12, (void *) onSnapshot, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

void doEditZScript(int bg,int fg)
{
    string old = zScript;
    EditboxModel *em = new EditboxModel(zScript, new EditboxScriptView(&edit_zscript_dlg[2],(is_large?sfont3:sfont2),fg,bg,BasicEditboxView::HSTYLE_EOTEXT), false, (char *)"zscript.txt");
    edit_zscript_dlg[0].dp2= lfont;
    edit_zscript_dlg[2].dp = em;
    edit_zscript_dlg[2].bg = bg;
    
    zc_popup_dialog(edit_zscript_dlg,2);
    
    if(jwin_alert("ZScript Buffer","Save changes to buffer?",NULL,NULL,"Yes","No",'y','n',lfont)==2)
        zScript = old;
    else
        saved=false;
        
    delete em;
}

static ListData ffscript_sel_dlg_list(ffscriptlist2, &font);

DIALOG ffscript_sel_dlg[] =
{
    { jwin_win_proc,        0,    0,    200, 159, vc(14),   vc(1),      0,       D_EXIT,     0,             0, (void *) "Choose Slot And Name", NULL, NULL },
    { jwin_text_proc,       8,    80,   36,  8,   vc(14),   vc(1),     0,       0,          0,             0, (void *) "Name:", NULL, NULL },
    { jwin_edit_proc,       44,   80-4, 146, 16,  vc(12),   vc(1),     0,       0,          19,            0,       NULL, NULL, NULL },
    { jwin_button_proc,     35,   132,  61,   21, vc(14),   vc(1),     13,       D_EXIT,     0,             0, (void *) "Load", NULL, NULL },
    { jwin_button_proc,     104,  132,  61,   21, vc(14),   vc(1),     27,       D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { jwin_droplist_proc,   26,   45,   146,   16, jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       0,          1,             0, (void *) &ffscript_sel_dlg_list, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

static ListData itemscript_sel_dlg_list(itemscriptlist2, &font);

DIALOG itemscript_sel_dlg[] =
{
    { jwin_win_proc,        0,    0,    200, 159, vc(14),   vc(1),      0,       D_EXIT,     0,             0, (void *) "Choose Slot And Name", NULL, NULL },
    { jwin_text_proc,       8,    80,   36,  8,   vc(14),   vc(1),     0,       0,          0,             0, (void *) "Name:", NULL, NULL },
    { jwin_edit_proc,       44,   80-4, 146, 16,  vc(12),   vc(1),     0,       0,          19,            0,       NULL, NULL, NULL },
    { jwin_button_proc,     35,   132,  61,   21, vc(14),   vc(1),     13,       D_EXIT,     0,             0, (void *) "Load", NULL, NULL },
    { jwin_button_proc,     104,  132,  61,   21, vc(14),   vc(1),     27,       D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { jwin_droplist_proc,   26,   45,   146,   16, jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       0,          1,             0, (void *) &itemscript_sel_dlg_list, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

static ListData gscript_sel_dlg_list(gscriptlist2, &font);

DIALOG gscript_sel_dlg[] =
{
    { jwin_win_proc,        0,    0,    200, 159, vc(14),   vc(1),      0,       D_EXIT,     0,             0, (void *) "Choose Slot And Name", NULL, NULL },
    { jwin_text_proc,       8,    80,   36,  8,   vc(14),   vc(1),     0,       0,          0,             0, (void *) "Name:", NULL, NULL },
    { jwin_edit_proc,       44,   80-4, 146, 16,  vc(12),   vc(1),     0,       0,          19,            0,       NULL, NULL, NULL },
    { jwin_button_proc,     35,   132,  61,   21, vc(14),   vc(1),     13,       D_EXIT,     0,             0, (void *) "Load", NULL, NULL },
    { jwin_button_proc,     104,  132,  61,   21, vc(14),   vc(1),     27,       D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { jwin_droplist_proc,   26,   45,   146,   16, jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       0,          1,             0, (void *) &gscript_sel_dlg_list, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};


int onCompileScript()
{
    // 2.53's compiler builds 2.53 scripts; a 2.55 or 3.0 quest is compiled by its own
    // generation's compiler in the newer-quest compile dialog (port/zqeditor/zq_compile*.cpp).
    if(zq255_quest_is_newer())
    {
        extern bool zq_compile_available();
        extern void zq_compile_dialog();

        if(zq_compile_available())
            zq_compile_dialog();
        else
            jwin_alert("Compile ZScript","This quest was made in ZC 2.55 or a 3.0 Nightly,",
                       "but its scripts section couldn't be read, so it can't be compiled.",
                       "The quest keeps the compiled scripts it came with.","O&K",NULL,'k',0,lfont);
        return D_O_K;
    }
    compile_dlg[0].dp2 = lfont;
    
    if(is_large)
        large_dialog(compile_dlg);
        
    for(;;) //while(true)
    {
        sprintf(zScriptBytes, "%d Bytes in Buffer", (int)(zScript.size()));
        int ret = zc_popup_dialog(compile_dlg,5);
        
        switch(ret)
        {
        case 0:
        case 1:
            //Cancel
            return D_O_K;
            
        case 2:
            //Edit
            doEditZScript(vc(15),vc(0));
            break;
            
        case 3:
        {
            //Load from File
            if(zScript.size() > 0)
            {
                if(jwin_alert("Confirm Overwrite","Loading will erase the current buffer.","Proceed anyway?",NULL,"Yes","No",'y','n',lfont)==2)
                    break;
                    
                zScript.clear();
            }
            
            if(!getname("Load ZScript (.z, .zh, .zs, .zlib, etc.)", (char *)"z,zh,zs,zlib,zasm,zscript,squid" ,NULL,datapath,false))
                break;
                
            FILE *zscript = fopen(temppath,"r");
            
            if(zscript == NULL)
            {
                jwin_alert("Error","Cannot open specified file!",NULL,NULL,"O&K",NULL,'k',0,lfont);
                break;
            }
            
            char c = fgetc(zscript);
            
            while(!feof(zscript))
            {
                zScript += c;
                c = fgetc(zscript);
            }
            
            fclose(zscript);
            saved = false;
            break;
        }
        
        case 6:
            //Export
        {
            if(!getname("Save ZScript (.zs)", "zs", NULL,datapath,false))
                break;
                
            if(exists(temppath))
            {
                if(jwin_alert("Confirm Overwrite","File already exists.","Overwrite?",NULL,"Yes","No",'y','n',lfont)==2)
                    break;
            }
            
            FILE *zscript = fopen(temppath,"w");
            
            if(!zscript)
            {
                jwin_alert("Error","Unable to open file for writing!",NULL,NULL,"O&K",NULL,'k',0,lfont);
                break;
            }
            
            int written = (int)fwrite(zScript.c_str(), sizeof(char), zScript.size(), zscript);
            
            if(written != (int)zScript.size())
                jwin_alert("Error","IO error while writing script to file!",NULL,NULL,"O&K",NULL,'k',0,lfont);
                
            fclose(zscript);
            break;
        }
        
        case 5:
            //Compile!
            FILE *tempfile = fopen("tmp","w");
            
            if(!tempfile)
            {
                jwin_alert("Error","Unable to create a temporary file in current directory!",NULL,NULL,"O&K",NULL,'k',0,lfont);
                return D_O_K;
            }
            
            fwrite(zScript.c_str(), sizeof(char), zScript.size(), tempfile);
            fclose(tempfile);
            box_start(1, "Compile Progress", lfont, sfont,true);
            gotoless_not_equal = (0 != get_bit(quest_rules, qr_GOTOLESSNOTEQUAL)); // Used by BuildVisitors.cpp
            ScriptsData *result = compile("tmp");
            unlink("tmp");
	    
	    if ( result )
	    {
		compile_success_sample = get_config_int("Compiler","compile_success_sample",20);
		compile_audio_volume = get_config_int("Compiler","compile_audio_volume",200);
		if(sfxdat)
		sfx_voice[compile_success_sample]=allocate_voice((SAMPLE*)sfxdata[compile_success_sample].dat);
		else sfx_voice[compile_success_sample]=allocate_voice(&customsfxdata[compile_success_sample]);
		voice_set_volume(sfx_voice[compile_success_sample], compile_audio_volume);
		voice_start(sfx_voice[compile_success_sample]);
			
	    }
	    else
	    {
		//al_trace("Error, play err sfx.\n");
		    compile_error_sample = get_config_int("Compiler","compile_error_sample",28);
		    compile_audio_volume = get_config_int("Compiler","compile_audio_volume",200);
		//al_trace("Module SFX datafile is %s \n",moduledata.datafiles[sfx_dat]);
		    if(sfxdat)
		    sfx_voice[compile_error_sample]=allocate_voice((SAMPLE*)sfxdata[compile_error_sample].dat);
		    else sfx_voice[compile_error_sample]=allocate_voice(&customsfxdata[compile_error_sample]);
		    voice_set_volume(sfx_voice[compile_error_sample], compile_audio_volume);
		//set_volume(255,-1);
		//kill_sfx();
		    voice_start(sfx_voice[compile_error_sample]);
		//sfx(28, 128, false,true);  
		    
	    }
	    
            box_end(true);
	    if(sfx_voice[compile_success_sample]!=-1)
	    {
		deallocate_voice(sfx_voice[compile_success_sample]);
		sfx_voice[compile_success_sample]=-1;
	    }
	    if(sfx_voice[compile_error_sample]!=-1)
	    {
		deallocate_voice(sfx_voice[compile_error_sample]);
		sfx_voice[compile_error_sample]=-1;
	    }
            refresh(rALL);
            
            if(result == NULL)
            {
                jwin_alert("Error","There were compile errors.","Compilation halted.",NULL,"O&K",NULL,'k',0,lfont);
                break;
            }
            
            std::map<string, int> stypes = result->scriptTypes;
            std::map<string, vector<Opcode *> > scripts = result->theScripts;
            delete result;
            asffcscripts.clear();
            asffcscripts.push_back("<none>");
            asglobalscripts.clear();
            asglobalscripts.push_back("<none>");
            asitemscripts.clear();
            asitemscripts.push_back("<none>");
            
            for(std::map<string, int>::iterator it = stypes.begin(); it != stypes.end(); it++)
            {
                switch(it->second)
                {
                case ScriptParser::TYPE_FFC:
                {
                    asffcscripts.push_back(it->first);
                    break;
                }
                
                case ScriptParser::TYPE_GLOBAL:
                {
                    if(it->first != "~Init") //Don't allow assigning the allocate memory script, bad things could happen
                        asglobalscripts.push_back(it->first);
                        
                    break;
                }
                
                case ScriptParser::TYPE_ITEMCLASS: //Technically they're now itemclass scripts
                {
                    asitemscripts.push_back(it->first);
                    break;
                }
                }
            }
            
            assignscript_dlg[0].dp2 = lfont;
            assignscript_dlg[4].d1 = -1;
            assignscript_dlg[5].d1 = -1;
            assignscript_dlg[7].d1 = -1;
            assignscript_dlg[8].d1 = -1;
            assignscript_dlg[10].d1 = -1;
            assignscript_dlg[11].d1 = -1;
            assignscript_dlg[13].flags = 0;
            
            //assign scripts to slots
            for(;;) //while(true)
            {
                char temp[100];
                
                for(int i = 0; i < NUMSCRIPTFFC-1; i++)
                {
                    if(ffcmap[i].second == "")
                        sprintf(temp, "Slot %d: <none>", i+1);
                    else if(scripts.find(ffcmap[i].second) != scripts.end())
                        sprintf(temp, "Slot %d: %s", i+1, ffcmap[i].second.c_str());
                    else // Previously loaded script not found
                        sprintf(temp, "Slot %d: **%s**", i+1, ffcmap[i].second.c_str());
                    ffcmap[i].first = temp;
                }
                
                for(int i = 0; i < NUMSCRIPTGLOBAL; i++)
                {
                    char buffer[64];
                    const char* format;
                    const char* asterisks;
                    switch(i)
                    {
                        case 0: format="Initialization: %s%s%s"; break;
                        case 1: format="Active: %s%s%s"; break;
                        case 2: format="onExit: %s%s%s"; break;
                        case 3: format="onContinue: %s%s%s"; break;
                    }
                    if(globalmap[i].second == "")
                        asterisks="";
                    else if(scripts.find(globalmap[i].second) != scripts.end())
                        asterisks="";
                    else // Unloaded
                        asterisks="**";
                    snprintf(buffer, 50, format, asterisks, globalmap[i].second.c_str(), asterisks);
                    globalmap[i].first=buffer;
                }
                
                for(int i = 0; i < NUMSCRIPTITEM-1; i++)
                {
                    if(itemmap[i].second == "")
                        sprintf(temp, "Slot %d: <none>", i+1);
                    else if(scripts.find(itemmap[i].second) != scripts.end())
                        sprintf(temp, "Slot %d: %s", i+1, itemmap[i].second.c_str());
                    else // Previously loaded script not found
                        sprintf(temp, "Slot %d: **%s**", i+1, itemmap[i].second.c_str());
                    itemmap[i].first = temp;
                }
                
                if(is_large)
                    large_dialog(assignscript_dlg);
                    
                int ret2 = zc_popup_dialog(assignscript_dlg,3);
                
                switch(ret2)
                {
                case 0:
                case 2:
                    //Cancel
                    return D_O_K;
                    
                case 3:
                {
                
                    //OK
                    bool output = (assignscript_dlg[13].flags == D_SELECTED);
                    
                    for(std::map<int, pair<string,string> >::iterator it = ffcmap.begin(); it != ffcmap.end(); it++)
                    {
                        if(it->second.second != "")
                        {
                            tempfile = fopen("tmp","w");
                            
                            if(!tempfile)
                            {
                                jwin_alert("Error","Unable to create a temporary file in current directory!",NULL,NULL,"O&K",NULL,'k',0,lfont);
                                return D_O_K;
                            }
                            
                            if(output)
                            {
                                al_trace("\n");
                                al_trace("%s",it->second.second.c_str());
                                al_trace("\n");
                            }
                            
                            for(vector<Opcode *>::iterator line = scripts[it->second.second].begin(); line != scripts[it->second.second].end(); line++)
                            {
                                string theline = (*line)->printLine();
                                fwrite(theline.c_str(), sizeof(char), theline.size(),tempfile);
                                
                                if(output)
                                {
                                    al_trace("%s",theline.c_str());
                                }
                            }
                            
                            fclose(tempfile);
                            parse_script_file(&ffscripts[it->first+1],"tmp",false);
                        }
                        else if(ffscripts[it->first+1])
                        {
                            delete[] ffscripts[it->first+1];
                            ffscripts[it->first+1] = new ffscript[1];
                            ffscripts[it->first+1][0].command = 0xFFFF;
                        }
                    }
                    
                    for(std::map<int, pair<string,string> >::iterator it = globalmap.begin(); it != globalmap.end(); it++)
                    {
                        if(it->second.second != "")
                        {
                            tempfile = fopen("tmp","w");
                            
                            if(!tempfile)
                            {
                                jwin_alert("Error","Unable to create a temporary file in current directory!",NULL,NULL,"O&K",NULL,'k',0,lfont);
                                return D_O_K;
                            }
                            
                            if(output)
                            {
                                al_trace("\n");
                                al_trace("%s",it->second.second.c_str());
                                al_trace("\n");
                            }
                            
                            for(vector<Opcode *>::iterator line = scripts[it->second.second].begin(); line != scripts[it->second.second].end(); line++)
                            {
                                string theline = (*line)->printLine();
                                fwrite(theline.c_str(), sizeof(char), theline.size(),tempfile);
                                
                                if(output)
                                {
                                    al_trace("%s",theline.c_str());
                                }
                            }
                            
                            fclose(tempfile);
                            parse_script_file(&globalscripts[it->first],"tmp",false);
                        }
                        else if(globalscripts[it->first])
                        {
                            delete[] globalscripts[it->first];
                            globalscripts[it->first] = new ffscript[1];
                            globalscripts[it->first][0].command = 0xFFFF;
                        }
                    }
                    
                    for(std::map<int, pair<string,string> >::iterator it = itemmap.begin(); it != itemmap.end(); it++)
                    {
                        if(it->second.second != "")
                        {
                            tempfile = fopen("tmp","w");
                            
                            if(!tempfile)
                            {
                                jwin_alert("Error","Unable to create a temporary file in current directory!",NULL,NULL,"O&K",NULL,'k',0,lfont);
                                return D_O_K;
                            }
                            
                            if(output)
                            {
                                al_trace("\n");
                                al_trace("%s",it->second.second.c_str());
                                al_trace("\n");
                            }
                            
                            for(vector<Opcode *>::iterator line = scripts[it->second.second].begin(); line != scripts[it->second.second].end(); line++)
                            {
                                string theline = (*line)->printLine();
                                fwrite(theline.c_str(), sizeof(char), theline.size(),tempfile);
                                
                                if(output)
                                {
                                    al_trace("%s",theline.c_str());
                                }
                            }
                            
                            fclose(tempfile);
                            parse_script_file(&itemscripts[it->first+1],"tmp",false);
                        }
                        else if(itemscripts[it->first+1])
                        {
                            delete[] itemscripts[it->first+1];
                            itemscripts[it->first+1] = new ffscript[1];
                            itemscripts[it->first+1][0].command = 0xFFFF;
                        }
                    }
                    
                    unlink("tmp");
		  
		//al_trace("Module SFX datafile is %s \n",moduledata.datafiles[sfx_dat]);
		    compile_finish_sample = get_config_int("Compiler","compile_finish_sample",34);
		    compile_audio_volume = get_config_int("Compiler","compile_audio_volume",200);
		    if(sfxdat)
		    sfx_voice[compile_finish_sample]=allocate_voice((SAMPLE*)sfxdata[compile_finish_sample].dat);
		    else sfx_voice[compile_finish_sample]=allocate_voice(&customsfxdata[compile_finish_sample]);
		    voice_set_volume(sfx_voice[compile_finish_sample], compile_audio_volume);
		//set_volume(255,-1);
		//kill_sfx();
		    voice_start(sfx_voice[compile_finish_sample]);
                    jwin_alert("Done!","ZScripts successfully loaded into script slots",NULL,NULL,"O&K",NULL,'k',0,lfont);
		    if(sfx_voice[compile_finish_sample]!=-1)
		    {
			deallocate_voice(sfx_voice[compile_finish_sample]);
			sfx_voice[compile_finish_sample]=-1;
		    }
                    build_biffs_list();
                    build_biitems_list();
                    
                    for(map<string, vector<Opcode *> >::iterator it = scripts.begin(); it != scripts.end(); it++)
                    {
                        for(vector<Opcode *>::iterator it2 = it->second.begin(); it2 != it->second.end(); it2++)
                        {
                            delete *it2;
                        }
                    }
                    
                    return D_O_K;
                }
                
                case 6:
                    //<<, FFC
                {
                    int lind = assignscript_dlg[4].d1;
                    int rind = assignscript_dlg[5].d1;
                    
                    if(lind < 0 || rind < 0)
                        break;
                        
                    if(asffcscripts[rind] == "<none>")
                    {
                        ffcmap[lind].second = "";
                    }
                    else
                    {
                        ffcmap[lind].second = asffcscripts[rind];
                    }
                    
                    break;
                }
                
                case 9:
                    //<<, Global
                {
                    int lind = assignscript_dlg[7].d1;
                    int rind = assignscript_dlg[8].d1;
                    
                    if(lind < 0 || rind < 0)
                        break;
                        
                    if(lind == 0)
                    {
                        jwin_alert("Error","ZScript reserves this slot.",NULL,NULL,"O&K",NULL,'k',0,lfont);
                        break;
                    }
                    
                    if(asglobalscripts[rind] == "<none>")
                    {
                        globalmap[lind].second = "";
                    }
                    else
                    {
                        globalmap[lind].second = asglobalscripts[rind];
                    }
                    
                    break;
                }
                
                case 12:
                    //<<, ITEM
                {
                    int lind = assignscript_dlg[10].d1;
                    int rind = assignscript_dlg[11].d1;
                    
                    if(lind < 0 || rind < 0)
                        break;
                        
                    if(asitemscripts[rind] == "<none>")
                    {
                        itemmap[lind].second = "";
                    }
                    else
                    {
                        itemmap[lind].second = asitemscripts[rind];
                    }
                    
                    break;
                }
                }
            }
            
            break;
        }
    }
    
// return D_O_K;//unreachable
}

// After a compile has been assigned in the newer-quest compile dialog, the scripts section is
// written from that compile (zq_compile_section), so an ASM import into the 2.53 tables would
// be lost on save. Refuse the import with the reason instead (after a save the import works:
// the old path keeps the saved compile and rewrites only the imported slot). True when refused.
static bool import_asm_refused()
{
    extern bool zq_compile_pending();

    if(zq255_quest_is_newer() && zq_compile_pending())
    {
        jwin_alert("Import ASM Script","Scripts were compiled and assigned since the quest was last",
                   "saved or opened. They go into the quest when it is saved: save",
                   "it first, then import the ASM script.","O&K",NULL,'k',0,lfont);
        return true;
    }
    return false;
}

int onImportFFScript()
{
    if(import_asm_refused())
        return D_O_K;

    char name[20]="";
    
    ffscript_sel_dlg[0].dp2 = lfont;
    ffscript_sel_dlg[2].dp = name;
    ffscript_sel_dlg[5].d1 = 0;
    
    if(is_large)
        large_dialog(ffscript_sel_dlg);
        
    int ret=zc_popup_dialog(ffscript_sel_dlg,0);
    
    if(ret==3)
    {
        if(parse_script(&ffscripts[ffscript_sel_dlg[5].d1+1])==D_O_K)
        {
            if(strlen((char *)ffscript_sel_dlg[2].dp)>0)
                ffcmap[ffscript_sel_dlg[5].d1].second=(char *)ffscript_sel_dlg[2].dp;
            else
                ffcmap[ffscript_sel_dlg[5].d1].second="ASM script";
                
            build_biffs_list();
        }
    }
    
    return D_O_K;
}

int onImportItemScript()
{
    if(import_asm_refused())
        return D_O_K;

    char name[20]="";
    
    itemscript_sel_dlg[0].dp2 = lfont;
    itemscript_sel_dlg[2].dp = name;
    itemscript_sel_dlg[5].d1 = 0;
    
    if(is_large)
        large_dialog(itemscript_sel_dlg);
        
    int ret=zc_popup_dialog(itemscript_sel_dlg,0);
    
    if(ret==3)
    {
        if(parse_script(&itemscripts[itemscript_sel_dlg[5].d1+1])==D_O_K)
        {
            if(strlen((char *)itemscript_sel_dlg[2].dp)>0)
                itemmap[itemscript_sel_dlg[5].d1].second=(char *)itemscript_sel_dlg[2].dp;
            else
                itemmap[itemscript_sel_dlg[5].d1].second="ASM script";
                
            build_biitems_list();
        }
    }
    
    return D_O_K;
}

int onImportGScript()
{
    if(import_asm_refused())
        return D_O_K;

    char name[20]="";
    
    gscript_sel_dlg[0].dp2 = lfont;
    gscript_sel_dlg[2].dp = name;
    gscript_sel_dlg[5].d1 = 0;
    
    if(is_large)
        large_dialog(gscript_sel_dlg);
        
    int ret=zc_popup_dialog(gscript_sel_dlg,0);
    
    if(ret==3)
    {
        if(parse_script(&globalscripts[gscript_sel_dlg[5].d1])==D_O_K)
        {
            if(strlen((char *)gscript_sel_dlg[2].dp)>0)
                globalmap[gscript_sel_dlg[5].d1].second=(char *)gscript_sel_dlg[2].dp;
            else
                globalmap[gscript_sel_dlg[5].d1].second="ASM script";
        }
    }
    
    return D_O_K;
}

// A position, speed or acceleration from the FFC dialog, within 2.53's limits. 2.55/3.0 have none: there one
// whose text wasn't changed stays as it was.
static long ffc_number(char *text, long was, int low, int high)
{
    char shown[16];
    sprintf(shown,"%.4f",was/10000.0);
    
    if(zq255_quest_is_newer() && !strcmp(text,shown))
        return was;
        
    return vbound(ffparse(text),low,high);
}

int onEditFFCombo(int ffcombo)
{
    ffc_list_slots = zq_ffc_slots();
    Map.RoomForFFC(ffcombo);
    char xystring[8][16];
    char wstring[4][10];
    char dastring[10][13];
    sprintf(xystring[0],"%.4f",Map.CurrScr()->ffx[ffcombo]/10000.0);
    sprintf(xystring[1],"%.4f",Map.CurrScr()->ffy[ffcombo]/10000.0);
    sprintf(xystring[2],"%.4f",Map.CurrScr()->ffxdelta[ffcombo]/10000.0);
    sprintf(xystring[3],"%.4f",Map.CurrScr()->ffydelta[ffcombo]/10000.0);
    sprintf(xystring[4],"%.4f",Map.CurrScr()->ffxdelta2[ffcombo]/10000.0);
    sprintf(xystring[5],"%.4f",Map.CurrScr()->ffydelta2[ffcombo]/10000.0);
    sprintf(xystring[6],"%d",Map.CurrScr()->ffdelay[ffcombo]);
    
    sprintf(wstring[0],"%d",(Map.CurrScr()->ffwidth[ffcombo]&63)+1);
    sprintf(wstring[1],"%d",(Map.CurrScr()->ffheight[ffcombo]&63)+1);
    sprintf(wstring[2],"%d",(Map.CurrScr()->ffwidth[ffcombo]>>6)+1);
    sprintf(wstring[3],"%d",(Map.CurrScr()->ffheight[ffcombo]>>6)+1);
    
    sprintf(dastring[0],"%.4f",Map.CurrScr()->initd[ffcombo][0]/10000.0);
    sprintf(dastring[1],"%.4f",Map.CurrScr()->initd[ffcombo][1]/10000.0);
    sprintf(dastring[2],"%.4f",Map.CurrScr()->initd[ffcombo][2]/10000.0);
    sprintf(dastring[3],"%.4f",Map.CurrScr()->initd[ffcombo][3]/10000.0);
    sprintf(dastring[4],"%.4f",Map.CurrScr()->initd[ffcombo][4]/10000.0);
    sprintf(dastring[5],"%.4f",Map.CurrScr()->initd[ffcombo][5]/10000.0);
    sprintf(dastring[6],"%.4f",Map.CurrScr()->initd[ffcombo][6]/10000.0);
    sprintf(dastring[7],"%.4f",Map.CurrScr()->initd[ffcombo][7]/10000.0);
    sprintf(dastring[8],"%ld",Map.CurrScr()->inita[ffcombo][0]/10000);
    sprintf(dastring[9],"%ld",Map.CurrScr()->inita[ffcombo][1]/10000);
    
    char wtitle[80];
    sprintf(wtitle,"Edit Freeform Combo (#%d)", ffcombo+1);
    ffcombo_dlg[0].dp2 = lfont;
    ffcombo_dlg[0].dp = wtitle;
    ffcombo_dlg[4].dp2 = spfont;
    
    ffcombo_dlg[6].d1 = Map.CurrScr()->ffdata[ffcombo];
    ffcombo_dlg[6].fg = Map.CurrScr()->ffcset[ffcombo];
    
    ffcombo_dlg[15].d1 = Map.CurrScr()->fflink[ffcombo];
    ffcombo_dlg[16].dp = xystring[0];
    ffcombo_dlg[17].dp = xystring[1];
    ffcombo_dlg[18].dp = xystring[2];
    ffcombo_dlg[19].dp = xystring[3];
    ffcombo_dlg[20].dp = xystring[4];
    ffcombo_dlg[21].dp = xystring[5];
    ffcombo_dlg[22].dp = xystring[6];
    
    ffcombo_dlg[27].dp = wstring[0];
    ffcombo_dlg[28].dp = wstring[1];
    ffcombo_dlg[29].dp = wstring[2];
    ffcombo_dlg[30].dp = wstring[3];
    
    ffcombo_dlg[64].dp = dastring[0];
    ffcombo_dlg[65].dp = dastring[1];
    ffcombo_dlg[66].dp = dastring[2];
    ffcombo_dlg[67].dp = dastring[3];
    ffcombo_dlg[68].dp = dastring[4];
    ffcombo_dlg[69].dp = dastring[5];
    ffcombo_dlg[70].dp = dastring[6];
    ffcombo_dlg[71].dp = dastring[7];
    ffcombo_dlg[74].dp = dastring[8];
    ffcombo_dlg[75].dp = dastring[9];
    
    build_biffs_list();
    int index = 0;
    
    for(int j = 0; j < biffs_cnt; j++)
    {
        if(biffs[j].second == Map.CurrScr()->ffscript[ffcombo] - 1)
        {
            index = j;
        }
    }
    
    ffcombo_dlg[55].d1 = index;
    
    int f=Map.CurrScr()->ffflags[ffcombo];
    ffcombo_dlg[33].flags = (f&ffOVERLAY) ? D_SELECTED : 0;
    ffcombo_dlg[34].flags = (f&ffTRANS) ? D_SELECTED : 0;
    ffcombo_dlg[35].flags = (f&ffCARRYOVER) ? D_SELECTED : 0;
    ffcombo_dlg[36].flags = (f&ffSTATIONARY) ? D_SELECTED : 0;
    ffcombo_dlg[37].flags = (f&ffCHANGER) ? D_SELECTED : 0;
    ffcombo_dlg[38].flags = (f&ffPRELOAD) ? D_SELECTED : 0;
    ffcombo_dlg[39].flags = (f&ffLENSVIS) ? D_SELECTED : 0;
    ffcombo_dlg[40].flags = (f&ffSCRIPTRESET) ? D_SELECTED : 0;
    ffcombo_dlg[41].flags = (f&ffETHEREAL) ? D_SELECTED : 0;
    ffcombo_dlg[42].flags = (f&ffIGNOREHOLDUP) ? D_SELECTED : 0;
    
    ffcombo_dlg[49].flags = (f&ffSWAPNEXT) ? D_SELECTED : 0;
    ffcombo_dlg[50].flags = (f&ffSWAPPREV) ? D_SELECTED : 0;
    ffcombo_dlg[51].flags = (f&ffCHANGENEXT) ? D_SELECTED : 0;
    ffcombo_dlg[52].flags = (f&ffCHANGEPREV) ? D_SELECTED : 0;
    ffcombo_dlg[53].flags = (f&ffCHANGETHIS) ? D_SELECTED : 0;
    
    if(is_large)
        large_dialog(ffcombo_dlg);
        
    int ret = -1;
    
    do
    {
        ret=zc_popup_dialog(ffcombo_dlg,0);
        
        // A polite warning about FFC 0 and scripts
        if(ret==2 && !ffcombo_dlg[6].d1 && ffcombo_dlg[55].d1>0)
            if(jwin_alert("Inactive FFC","FFCs that use Combo 0 cannot run scripts! Continue?",NULL,NULL,"Yes","No",'y','n',lfont)==2)
                ret=-1;
    }
    while(ret<0);
    
    if(ret==2)
    {
        saved=false;
        ffcombo_done=true;
        Map.CurrScr()->ffdata[ffcombo] = ffcombo_dlg[6].d1;
        Map.CurrScr()->ffcset[ffcombo] = ffcombo_dlg[6].fg;
        
        // (a link past the list's end stays until another is picked)
        if(!zq255_quest_is_newer() || Map.CurrScr()->fflink[ffcombo]<=ffc_list_slots || ffcombo_dlg[15].d1<ffc_list_slots)
            Map.CurrScr()->fflink[ffcombo] = ffcombo_dlg[15].d1;
            
        Map.CurrScr()->ffx[ffcombo] = ffc_number(xystring[0], Map.CurrScr()->ffx[ffcombo], -320000, 2880000);
        Map.CurrScr()->ffy[ffcombo] = ffc_number(xystring[1], Map.CurrScr()->ffy[ffcombo], -320000, 2080000);
        Map.CurrScr()->ffxdelta[ffcombo] = ffc_number(xystring[2], Map.CurrScr()->ffxdelta[ffcombo], -1280000, 1280000);
        Map.CurrScr()->ffydelta[ffcombo] = ffc_number(xystring[3], Map.CurrScr()->ffydelta[ffcombo], -1280000, 1280000);
        Map.CurrScr()->ffxdelta2[ffcombo] = ffc_number(xystring[4], Map.CurrScr()->ffxdelta2[ffcombo], -1280000, 1280000);
        Map.CurrScr()->ffydelta2[ffcombo] = ffc_number(xystring[5], Map.CurrScr()->ffydelta2[ffcombo], -1280000, 1280000);
        
        if(!zq255_quest_is_newer() || atoi(xystring[6])!=Map.CurrScr()->ffdelay[ffcombo])
            Map.CurrScr()->ffdelay[ffcombo] = atoi(xystring[6])<10000?zc_max(0,atoi(xystring[6])):9999;
            
        const word script = biffs[ffcombo_dlg[55].d1].second + 1;
        
        if(script!=Map.CurrScr()->ffscript[ffcombo])
            zq255_screen_ffc_script_new(Map.getCurrMap()*MAPSCRS+Map.getCurrScr(),ffcombo);
            
        Map.CurrScr()->ffscript[ffcombo] = script;
        
        int cw = atoi(wstring[0])<65?zc_max(1,atoi(wstring[0])):64;
        int ch = atoi(wstring[1])<65?zc_max(1,atoi(wstring[1])):64;
        int tw = atoi(wstring[2])<5?zc_max(1,atoi(wstring[2])):4;
        int th = atoi(wstring[3])<5?zc_max(1,atoi(wstring[3])):4;
        Map.CurrScr()->ffwidth[ffcombo] = (cw-1)+((tw-1)<<6);
        Map.CurrScr()->ffheight[ffcombo] = (ch-1)+((th-1)<<6);
        
        Map.CurrScr()->initd[ffcombo][0] = vbound(ffparse(dastring[0]),-2147483647, 2147483647);
        Map.CurrScr()->initd[ffcombo][1] = vbound(ffparse(dastring[1]),-2147483647, 2147483647);
        Map.CurrScr()->initd[ffcombo][2] = vbound(ffparse(dastring[2]),-2147483647, 2147483647);
        Map.CurrScr()->initd[ffcombo][3] = vbound(ffparse(dastring[3]),-2147483647, 2147483647);
        Map.CurrScr()->initd[ffcombo][4] = vbound(ffparse(dastring[4]),-2147483647, 2147483647);
        Map.CurrScr()->initd[ffcombo][5] = vbound(ffparse(dastring[5]),-2147483647, 2147483647);
        Map.CurrScr()->initd[ffcombo][6] = vbound(ffparse(dastring[6]),-2147483647, 2147483647);
        Map.CurrScr()->initd[ffcombo][7] = vbound(ffparse(dastring[7]),-2147483647, 2147483647);
        
        Map.CurrScr()->inita[ffcombo][0] = vbound(atoi(dastring[8])*10000,0,320000);
        Map.CurrScr()->inita[ffcombo][1] = vbound(atoi(dastring[9])*10000,0,320000);
        
        f=0;
        f |= (ffcombo_dlg[33].flags&D_SELECTED) ? ffOVERLAY : 0;
        f |= (ffcombo_dlg[34].flags&D_SELECTED) ? ffTRANS : 0;
        f |= (ffcombo_dlg[35].flags&D_SELECTED) ? ffCARRYOVER : 0;
        f |= (ffcombo_dlg[36].flags&D_SELECTED) ? ffSTATIONARY : 0;
        f |= (ffcombo_dlg[37].flags&D_SELECTED) ? ffCHANGER : 0;
        f |= (ffcombo_dlg[38].flags&D_SELECTED) ? ffPRELOAD : 0;
        f |= (ffcombo_dlg[39].flags&D_SELECTED) ? ffLENSVIS : 0;
        f |= (ffcombo_dlg[40].flags&D_SELECTED) ? ffSCRIPTRESET : 0;
        f |= (ffcombo_dlg[41].flags&D_SELECTED) ? ffETHEREAL : 0;
        f |= (ffcombo_dlg[42].flags&D_SELECTED) ? ffIGNOREHOLDUP : 0;
        
        f |= (ffcombo_dlg[49].flags&D_SELECTED) ? ffSWAPNEXT : 0;
        f |= (ffcombo_dlg[50].flags&D_SELECTED) ? ffSWAPPREV : 0;
        f |= (ffcombo_dlg[51].flags&D_SELECTED) ? ffCHANGENEXT : 0;
        f |= (ffcombo_dlg[52].flags&D_SELECTED) ? ffCHANGEPREV : 0;
        f |= (ffcombo_dlg[53].flags&D_SELECTED) ? ffCHANGETHIS : 0;
        
        // a 2.55/3.0 quest's flags without a box here (solid, platform...) stay: 2.55/3.0 Screen Data has them
        if(zq255_quest_is_newer())
            f |= Map.CurrScr()->ffflags[ffcombo] & ~(ffOVERLAY|ffTRANS|ffCARRYOVER|ffSTATIONARY|ffCHANGER|ffPRELOAD|ffLENSVIS|ffSCRIPTRESET|
                                                     ffETHEREAL|ffIGNOREHOLDUP|ffSWAPNEXT|ffSWAPPREV|ffCHANGENEXT|ffCHANGEPREV|ffCHANGETHIS);
            
        Map.CurrScr()->ffflags[ffcombo] = f;
        
        if(ffcombo>=MAXFFCS)
            ;   // (in use while its combo isn't 0)
        else if(Map.CurrScr()->ffdata[ffcombo]!=0)
        {
            Map.CurrScr()->numff|=(1<<ffcombo);
        }
        else
        {
            Map.CurrScr()->numff&=~(1<<ffcombo);
        }
    }
    
    return D_O_K;
}
