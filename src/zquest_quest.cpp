//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  zquest_quest.cpp
//
//  The quest's own windows: header, cheats, subscreens, sounds, map styles, colors and help.
//  (part of zquest.cpp until X.18)
//
//--------------------------------------------------------

#include "zquest_local.h"

int d_showedit_proc(int msg,DIALOG *d,int c)
{
    int ret = jwin_edit_proc(msg,d,c);
    
    if(msg==MSG_DRAW)
    {
        scare_mouse();
        (d+1)->proc(MSG_DRAW,d+1,0);
        unscare_mouse();
    }
    
    return ret;
}

DIALOG header_dlg[] =
{
    /* (dialog proc)        (x)   (y)   (w)   (h)   (fg)                (bg)              (key)    (flags)       (d1)           (d2)     (dp) */
    { jwin_win_proc,        20,   16,   280,  205,  vc(14),             vc(1),            0,       D_EXIT,        0,             0, (void *) "Quest Header", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_text_proc,       26,   40,    96,    8,  jwin_pal[jcBOXFG],  jwin_pal[jcBOX],  0,       0,             0,             0, (void *) "Quest Made in ZQ Version:", NULL, NULL },
    { jwin_text_proc,       126,  40,    96,    8,  jwin_pal[jcBOXFG],  jwin_pal[jcBOX],  0,       D_DISABLED,    0,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       204,   43,    96,    8,  jwin_pal[jcBOXFG],  jwin_pal[jcBOX],  0,       0,             0,             0, (void *) "Quest Number:", NULL, NULL },
    //5
    { jwin_edit_proc,       260,  40,    32,   16,  vc(12),             vc(1),            0,       0,             2,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       26,   90-16,    96,    8,  jwin_pal[jcBOXFG],  jwin_pal[jcBOX],  0,       0,             0,             0, (void *) "Quest Rev:", NULL, NULL },
    { jwin_edit_proc,       66,  86-16,    80,   16,  vc(12),             vc(1),            0,       0,             8,             0,       NULL, NULL, NULL },
    { jwin_text_proc,       26,   108-16,   96,    8,  jwin_pal[jcBOXFG],  jwin_pal[jcBOX],  0,       0,             0,             0, (void *) "Min. Rev:", NULL, NULL },
    { jwin_edit_proc,       66,  104-16,   80,   16,  vc(12),             vc(1),            0,       0,             8,             0,       NULL, NULL, NULL },
    // 10
    { jwin_text_proc,       26,   126-16,   96,    8,  jwin_pal[jcBOXFG],  jwin_pal[jcBOX],  0,       0,             0,             0, (void *) "Title:", NULL, NULL },
    { d_showedit_proc,      66,   122-16,   80,   16,  vc(12),             vc(1),            0,       0,            64,             0,       title, NULL, NULL },
    { jwin_textbox_proc,    26,   138-16,   120,  40,  vc(11),  vc(1),  0,       0,          64,            0,       title, NULL, NULL },
    { jwin_text_proc,       174,  126-16,   96,   8,    jwin_pal[jcBOXFG],  jwin_pal[jcBOX],  0,       0,          0,             0, (void *) "Author:", NULL, NULL },
    { d_showedit_proc,      214,  122-16,   80,   16,    vc(12),  vc(1),  0,       0,          64,            0,       author, NULL, NULL },
    { jwin_textbox_proc,    174,  138-16,   120,  40,   vc(11),  vc(1),  0,       0,          64,            0,       author, NULL, NULL },
    // 16
    { jwin_button_proc,     110,  204-32,  101,   21,   vc(14),             vc(1),            13,      D_EXIT,        0,             0, (void *) "Change Password", NULL, NULL },
    { jwin_button_proc,     90,   204-8,  61,   21,   vc(14),             vc(1),            13,      D_EXIT,        0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     170,  204-8,  61,   21,   vc(14),             vc(1),            27,      D_EXIT,        0,             0, (void *) "Cancel", NULL, NULL },
    { d_keyboard_proc,      0,    0,    0,    0,    0,                  0,                0,       0,             KEY_F1,        0, (void *) onHelp, NULL, NULL },
    //20
    { jwin_button_proc,     150,  69-16,  12,   12,   vc(14),  vc(1),  0,      D_EXIT,     0,             0, (void *) "?", NULL, NULL },
    { jwin_button_proc,     150,  88-16,  12,   12,   vc(14),  vc(1),  0,      D_EXIT,     0,             0, (void *) "?", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

DIALOG password_dlg[] =
{
    /* (dialog proc)        (x)   (y)   (w)   (h)   (fg)                (bg)              (key)    (flags)       (d1)           (d2)     (dp) */
    { jwin_win_proc,        0,    0,   300,  111-32,  vc(14),             vc(1),            0,       D_EXIT,        0,             0, (void *) "Set Password", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_text_proc,       6,   30,   96,    8,  jwin_pal[jcBOXFG],  jwin_pal[jcBOX],  0,       0,             0,             0, (void *) "Enter new password:", NULL, NULL },
    { jwin_edit_proc,       104,  26,   190,   16,  vc(12),             vc(1),            0,       0,             255,             0,       NULL, NULL, NULL },
    { jwin_check_proc,      6,   42,   128+1,  8+1,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Save key file", NULL, NULL },
    { jwin_button_proc,     80,   54,  61,   21,   vc(14),             vc(1),            13,      D_EXIT,        0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,    160,   54,  61,   21,   vc(14),             vc(1),            27,      D_EXIT,        0,             0, (void *) "Cancel", NULL, NULL },
    { d_keyboard_proc,      0,    0,    0,    0,    0,                  0,                0,       0,             KEY_F1,        0, (void *) onHelp, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};



int onHeader()
{
    char zver_str[11],q_num[8],version[10],minver[10];
    
    bool resize=!(get_debug()||key[KEY_LSHIFT]||key[KEY_RSHIFT]);
    
    if(resize)
    {
        for(int i=6; i<19; ++i)
        {
            header_dlg[i].y-=18;
        }
        
        header_dlg[0].h-=18;
	
	header_dlg[4].flags |= D_DISABLED;
	header_dlg[5].flags |= D_DISABLED;
        //header_dlg[4].proc=d_dummy_proc;
        //header_dlg[5].proc=d_dummy_proc;
    }
    
    if ( key[KEY_LSHIFT]||key[KEY_RSHIFT] )
    {
	header_dlg[4].flags &= ~D_DISABLED;
	header_dlg[5].flags &= ~D_DISABLED;    
    }
    
    jwin_center_dialog(header_dlg);
    
    sprintf(zver_str,"%d.%02X (%d)",header.zelda_version>>8,header.zelda_version&0xFF,header.build);
    sprintf(q_num,"%d",header.quest_number);
    strcpy(version,header.version);
    strcpy(minver,header.minver);
    strcpy(author,header.author);
    strcpy(title,header.title);
    //header_dlg[17].flags |= D_GOTFOCUS
    header_dlg[0].dp2 = lfont;
    header_dlg[3].dp = zver_str;
    header_dlg[5].dp = q_num;
    header_dlg[7].dp = version;
    header_dlg[9].dp = minver;
    
    password_dlg[0].dp2=lfont;
    char pwd[256];
    memset(pwd,0,256);
    password_dlg[3].dp=pwd;
    password_dlg[4].flags=header.use_keyfile?D_SELECTED:0;
    
    if(is_large)
    {
        large_dialog(header_dlg);
        large_dialog(password_dlg);
    }
    
    int ret = -1;
    
    do
    {
        ret=zc_popup_dialog(header_dlg,17);
	    
	if ( key[KEY_ENTER] )
	{
		for ( int q = 0; q < 22; q++ )
		{
			if ( header_dlg[q].flags&D_GOTFOCUS )
			{
				key[KEY_ENTER] = 0; 
				//Always save if the proc type is a text edit field. 
				if ( header_dlg[q].proc == jwin_edit_proc || header_dlg[q].proc == d_showedit_proc ) 
				{
					ret = 17; //always SAVE on Enter key from A TEXT PROC
					break;
				}
				else if ( header_dlg[q].proc == jwin_textbox_proc ) break; //allow CR in these boxes. 
				else ret = q;
				break;
			}
		}
		//if ( ret == -1 )
		//{
		//	key[KEY_ENTER] = 0; 
		//	ret = 17;
		//}
	}
	if ( key[KEY_ENTER_PAD] )
	{
		//if ( ret == -1 )
		//{
		//	key[KEY_ENTER_PAD] = 0; 
		//	ret = 17;
		//}
		for ( int q = 0; q < 22; q++ )
		{
			if ( header_dlg[q].flags&D_GOTFOCUS )
			{
				key[KEY_ENTER_PAD] = 0; 
				//Always save if the proc type is a text edit field. 
				if ( header_dlg[q].proc == jwin_edit_proc || header_dlg[q].proc == d_showedit_proc ) 
				{
					ret = 17; //always SAVE on Enter key from A TEXT PROC
					break;
				}
				else if ( header_dlg[q].proc == jwin_textbox_proc ) break; //allow CR in these boxes. 
				else ret = q;
				break;
			}
		}
	}
		
	//if (ReadKey(KEY_ENTER)||ReadKey(KEY_ENTER_PAD) && ret == -1) ret = 17; 
        
        if(ret==20)
            questrev_help();
        else if(ret==21)
            questminrev_help();
	else if(ret==16)
        {
            ret=zc_popup_dialog(password_dlg,-1);
            
            if(ret==5)
            {
                header.use_keyfile=password_dlg[4].flags&D_SELECTED?1:0;
                set_questpwd(pwd,header.use_keyfile!=0);
            }
            
            ret=16;
        }
    }
    while(ret == 20 || ret == 21 || ret == 16);
    
    //do
    //{
    //    ret=zc_popup_dialog(header_dlg,-1);
        /*
	if ( !( key[KEY_LSHIFT]||key[KEY_RSHIFT] ) )
	{
	    header_dlg[4].flags |= D_DISABLED;
	    header_dlg[5].flags |= D_DISABLED;
        }
    
	if ( key[KEY_LSHIFT]||key[KEY_RSHIFT] )
	{
	    header_dlg[4].flags &= ~D_DISABLED;
	    header_dlg[5].flags &= ~D_DISABLED;    
	}
        */
	
     //   if(ret==16)
     //   {
     //       ret=zc_popup_dialog(password_dlg,-1);
            
     //       if(ret==5)
     //       {
     //           header.use_keyfile=password_dlg[4].flags&D_SELECTED?1:0;
     //           set_questpwd(pwd,header.use_keyfile!=0);
     //       }
            
     //       ret=16;
     //   }
    //}
    //while(ret==16);
    
    
    
    
    if(ret==17)
    {
        saved=false;
        header.quest_number=atoi(q_num);
        strcpy(header.author,author);
        strcpy(header.title,title);
        strcpy(header.version,version);
        strcpy(header.minver,minver);
    }
    
    if(resize)
    {
        for(int i=6; i<19; ++i)
        {
            header_dlg[i].y+=18;
        }
        
        header_dlg[0].h+=18;
        header_dlg[4].proc=jwin_text_proc;
        header_dlg[5].proc=jwin_edit_proc;
    }
    
    jwin_center_dialog(header_dlg);
    
    return D_O_K;
}


static ZCHEATS tmpcheats;


DIALOG cheats_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,      32,   44,   256,  142,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Cheat Codes", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    // 2
    { jwin_button_proc,     90,   160,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     170,  160,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { d_keyboard_proc,       0,    0,    0,    0,    0,       0,      0,       0,          KEY_F1,        0, (void *) onHelp, NULL, NULL },
    // 5
    { jwin_check_proc,      104,  72,   0,    9,    vc(14),  vc(1),  0,       0,          1,             0, (void *) "Enable Cheats", NULL, NULL },
    { jwin_text_proc,       40,   72,   0,    8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Lvl  Code", NULL, NULL },
    { jwin_text_proc,       48,   90,   8,    8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "1", NULL, NULL },
    { jwin_text_proc,       48,   108,  8,    8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "2", NULL, NULL },
    { jwin_text_proc,       48,   126,  8,    8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "3", NULL, NULL },
    { jwin_text_proc,       48,   144,  8,    8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "4", NULL, NULL },
    // 11
    { jwin_edit_proc,       61,   86,   210,  16,    vc(12),  vc(1),  0,       0,          40,            0,       tmpcheats.codes[0], NULL, NULL },
    { jwin_edit_proc,       61,   104,  210,  16,    vc(12),  vc(1),  0,       0,          40,            0,       tmpcheats.codes[1], NULL, NULL },
    { jwin_edit_proc,       61,   122,  210,  16,    vc(12),  vc(1),  0,       0,          40,            0,       tmpcheats.codes[2], NULL, NULL },
    { jwin_edit_proc,       61,   140,  210,  16,    vc(12),  vc(1),  0,       0,          40,            0,       tmpcheats.codes[3], NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onCheats()
{
    cheats_dlg[0].dp2=lfont;
    tmpcheats = zcheats;
    cheats_dlg[5].flags = zcheats.flags ? D_SELECTED : 0;
    
    if(is_large)
        large_dialog(cheats_dlg);
        
    int ret = zc_popup_dialog(cheats_dlg, 3);
    
    if(ret == 2)
    {
        saved = false;
        zcheats = tmpcheats;
        zcheats.flags = (cheats_dlg[5].flags & D_SELECTED) ? 1 : 0;
    }
    
    return D_O_K;
}

const char *subscrtype_str[ssdtMAX+1] = { "Original","New Subscreen","Revision 2","BS Zelda Original","BS Zelda Modified","BS Zelda Enhanced","BS Zelda Complete","Zelda 3","Custom" };

const char *subscrtypelist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,ssdtMAX);
        return subscrtype_str[index];
    }
    
    *list_size=ssdtMAX+1;
    return NULL;
}

static ListData subscreen_type_dlg_list(subscrtypelist, &font);

DIALOG subscreen_type_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp) */
    { jwin_win_proc,     83,   32,   154,  70,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Subscreen Type", NULL, NULL },
    { jwin_button_proc,     89,  77,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     170,  77,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { jwin_droplist_proc,   107-8,  57,   106+15,  16,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       0,          1,             0, (void *) &subscreen_type_dlg_list, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onSubscreen()
{
    int tempsubscreen=zinit.subscreen;
    subscreen_type_dlg[0].dp2=lfont;
    subscreen_type_dlg[3].d1=zinit.subscreen;
    
    if(is_large)
        large_dialog(subscreen_type_dlg);
        
    int ret = zc_popup_dialog(subscreen_type_dlg,2);
    
    if(ret==1)
    {
        if(subscreen_type_dlg[3].d1!=tempsubscreen)
        {
            zinit.subscreen=subscreen_type_dlg[3].d1;
            
            if(zinit.subscreen!=ssdtMAX)  //custom
            {
                if(tempsubscreen==ssdtMAX)
                {
                    if(jwin_alert("Reset Custom Subscreens","This will delete all of your custom subscreens!","Proceed?",NULL,"&OK","&Cancel",13,27,lfont)==2)
                    {
                        zinit.subscreen=ssdtMAX;
                        return D_O_K;
                    }
                }
                
                reset_subscreens();
                setupsubscreens();
            }
            
            saved=false;
        }
    }
    
    return D_O_K;
}

DIALOG sfxlist_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,     60-12,   40,   200+24,  148,  vc(14),  vc(1),  0,       D_EXIT,          0,             0,       NULL, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_abclist_proc,       72-12-4,   60+4,   176+24+8,  92+3,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       D_EXIT,     0,             0,       NULL, NULL, NULL },
    { jwin_button_proc,     90,   163,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "Edit", NULL, NULL },
    { jwin_button_proc,     170,  163,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Done", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int select_sfx(const char *prompt,int index)
{
    sfxlist_dlg[0].dp=(void *)prompt;
    sfxlist_dlg[0].dp2=lfont;
    sfxlist_dlg[2].d1=index;
    sfxlist_dlg[2].dp=(void *) & sfx_list;
    
    if(is_large)
        large_dialog(sfxlist_dlg);
        
    int ret=zc_popup_dialog(sfxlist_dlg,2);
    
    if(ret==0||ret==4)
    {
        position_mouse_z(0);
        return -1;
    }
    
    index = sfxlist_dlg[2].d1;
    position_mouse_z(0);
    return index;
}

DIALOG sfx_edit_dlg[] =
{
    { jwin_win_proc,           0,     0,  200,   159,  vc(14),              vc(1),                 0,       D_EXIT,     0,             0, (void *) "SFX", NULL, NULL },
    { jwin_button_proc,       35,   132,   61,    21,  vc(14),              vc(1),                13,       D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,      104,   132,   61,    21,  vc(14),              vc(1),                27,       D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { jwin_button_proc,       35,    78,   61,    21,  vc(14),              vc(1),                 0,       D_EXIT,     0,             0, (void *) "Load", NULL, NULL },
    { jwin_button_proc,       35,   105,   61,    21,  vc(14),              vc(1),                 0,       D_EXIT,     0,             0, (void *) "Play", NULL, NULL },
    { jwin_button_proc,      104,   105,   61,    21,  vc(14),              vc(1),                 0,       D_EXIT,     0,             0, (void *) "Stop", NULL, NULL },
    { jwin_button_proc,      104,    78,   61,    21,  vc(14),              vc(1),                 0,       D_EXIT,     0,             0, (void *) "Default", NULL, NULL },
    { jwin_edit_proc,     36,    25,   154,    16,  vc(12),  vc(1),    0,       0,         36,             0,       NULL, NULL, NULL },
    { jwin_text_proc,     8,    30,     16,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Name:", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};



void Z_init_sound()
{
    for(int i=0; i<WAV_COUNT; i++)
        sfx_voice[i]=-1;
        
//  master_volume(digi_volume,midi_volume);
}

// returns number of voices currently allocated
int sfx_count()
{
    int c=0;
    
    for(int i=0; i<WAV_COUNT; i++)
        if(sfx_voice[i]!=-1)
            ++c;
            
    return c;
}

// clean up finished samples
void sfx_cleanup()
{
    for(int i=0; i<WAV_COUNT; i++)
        if(sfx_voice[i]!=-1 && voice_get_position(sfx_voice[i])<0)
        {
            deallocate_voice(sfx_voice[i]);
            sfx_voice[i]=-1;
        }
}

// allocates a voice for the sample "wav_index" (index into zelda.dat)
// if a voice is already allocated (and/or playing), then it just returns true
// Returns true:  voice is allocated
//         false: unsuccessful
SAMPLE templist[WAV_COUNT];

bool sfx_init(int index)
{
    // check index
    if(index<0 || index>=WAV_COUNT)
        return false;
        
    if(sfx_voice[index]==-1)
    {
        sfx_voice[index]=allocate_voice(&templist[index]);
    }
    
    return sfx_voice[index] != -1;
}

// plays an sfx sample
void sfx(int index,int pan,bool loop,bool restart)
{
    if(!sfx_init(index))
        return;
        
    voice_set_playmode(sfx_voice[index],loop?PLAYMODE_LOOP:PLAYMODE_PLAY);
    voice_set_pan(sfx_voice[index],pan);
    
    int pos = voice_get_position(sfx_voice[index]);
    
    if(restart) voice_set_position(sfx_voice[index],0);
    
    if(pos<=0)
        voice_start(sfx_voice[index]);
}

// start it (in loop mode) if it's not already playing,
// otherwise just leave it in its current position
void cont_sfx(int index)
{
    if(!sfx_init(index))
        return;
        
    if(voice_get_position(sfx_voice[index])<=0)
    {
        voice_set_position(sfx_voice[index],0);
        voice_set_playmode(sfx_voice[index],PLAYMODE_LOOP);
        voice_start(sfx_voice[index]);
    }
}

// adjust parameters while playing
void adjust_sfx(int index,int pan,bool loop)
{
    if(index<0 || index>=WAV_COUNT || sfx_voice[index]==-1)
        return;
        
    voice_set_playmode(sfx_voice[index],loop?PLAYMODE_LOOP:PLAYMODE_PLAY);
    voice_set_pan(sfx_voice[index],pan);
}

// pauses a voice
void pause_sfx(int index)
{
    if(index>=0 && index<WAV_COUNT && sfx_voice[index]!=-1)
        voice_stop(sfx_voice[index]);
}

// resumes a voice
void resume_sfx(int index)
{
    if(index>=0 && index<WAV_COUNT && sfx_voice[index]!=-1)
        voice_start(sfx_voice[index]);
}

// pauses all active voices
void pause_all_sfx()
{
    for(int i=0; i<WAV_COUNT; i++)
        if(sfx_voice[i]!=-1)
            voice_stop(sfx_voice[i]);
}

// resumes all paused voices
void resume_all_sfx()
{
    for(int i=0; i<WAV_COUNT; i++)
        if(sfx_voice[i]!=-1)
            voice_start(sfx_voice[i]);
}

// stops an sfx and deallocates the voice
void stop_sfx(int index)
{
    if(index<0 || index>=WAV_COUNT)
        return;
        
    if(sfx_voice[index]!=-1)
    {
        deallocate_voice(sfx_voice[index]);
        sfx_voice[index]=-1;
    }
}

void kill_sfx()
{
    for(int i=0; i<WAV_COUNT; i++)
        if(sfx_voice[i]!=-1)
        {
            deallocate_voice(sfx_voice[i]);
            sfx_voice[i]=-1;
        }
}

/*int pan(int x)
{
  switch(pan_style)
  {
    case 0: return 128;
    case 1: return vbound((x>>1)+68,0,255);
    case 2: return vbound(((x*3)>>2)+36,0,255);
  }
  return vbound(x,0,255);
}*/


void change_sfx(SAMPLE *sfx1, SAMPLE *sfx2)
{
    sfx1->bits = sfx2->bits;
    sfx1->stereo = sfx2->stereo;
    sfx1->freq = sfx2->freq;
    sfx1->priority = sfx2->priority;
    sfx1->len = sfx2->len;
    sfx1->loop_start = sfx2->loop_start;
    sfx1->loop_end = sfx2->loop_end;
    sfx1->param = sfx2->param;
    
    if(sfx1->data != NULL)
    {
        zc_free(sfx1->data);
    }
    
    if(sfx2->data == NULL)
        sfx1->data = NULL;
    else
    {
        // When quests are saved and loaded, data is written in words.
        // If the last byte is dropped, it'll cause the sound to end with
        // a click. It could simply be extended and padded with 0, but
        // that causes compatibility issues... So we'll cut off
        // the last byte and decrease the length.
        
        int len = (sfx1->bits==8?1:2)*(sfx1->stereo == 0 ? 1 : 2)*sfx1->len;
        
        while(len%sizeof(word))
        {
            // sizeof(word) should be 2, so this doesn't really need
            // to be a loop, but what the heck.
            sfx1->len--;
            len = (sfx1->bits==8?1:2)*(sfx1->stereo == 0 ? 1 : 2)*sfx1->len;
        }
        
        sfx1->data = zc_malloc(len);
        memcpy(sfx1->data, sfx2->data, len);
    }
}

int onSelectSFX()
{
    if(zq_list_edit(ZQL_SOUNDS))
    {
        refresh(rMAP+rCOMBOS);
        return D_O_K;
    }
    
    int index = select_sfx("Select SFX",0);
    
    while(index >= 0)
    {
        if(index)
            onEditSFX(index);
            
        index = select_sfx("Select SFX",index);
    }
    
    refresh(rMAP+rCOMBOS);
    return D_O_K;
}

int onEditSFX(int index)
{
    if(zq_sound_window_shown())
    {
        zq_sound_edit(index);
        return D_O_K;
    }

    kill_sfx();
    stop_midi();
    set_volume(255,-1);
    int ret;
    sfx_edit_dlg[0].dp2=lfont;
    unsigned char tempflag;
    tempflag = get_bit(customsfxflag,index-1);
    change_sfx(&templist[index], &customsfxdata[index]);
    
    char sfxnumstr[50];
    sprintf(sfxnumstr,"SFX %d: %s", index, sfx_string[index]);
    sfx_edit_dlg[0].dp = sfxnumstr;
    
    char name[37];                  // a loaded name can be 36 characters (readsfx in qst.cpp)
    strcpy(name,sfx_string[index]);
    sfx_edit_dlg[7].dp = name;
    
    if(is_large)
        large_dialog(sfx_edit_dlg);
        
    do
    {
        ret=zc_popup_dialog(sfx_edit_dlg,1);
        
        switch(ret)
        {
        case 1:
            saved= false;
            kill_sfx();
            change_sfx(&customsfxdata[index],&templist[index]);
            set_bit(customsfxflag,index-1,tempflag);
            strcpy(sfx_string[index], name);
            
        case 2:
        case 0:
            // Fall Through
            kill_sfx();
            
            for(int i=1; i<WAV_COUNT; i++)
            {
                if(templist[i].data != NULL)
                {
                    zc_free(templist[i].data);
                    templist[i].data = NULL;
                }
            }
            
            break;
            
        case 3:
            if(getname("Open .WAV file", "wav", NULL,temppath, true))
            {
                SAMPLE * temp_sample;
                
                if((temp_sample = load_wav(temppath))==NULL)
                {
                    jwin_alert("Error","Could not open file",temppath,NULL,"OK",NULL,13,27,lfont);
                }
                else
                {
                    char sfxtitle[36];
                    char *t = get_filename(temppath);
                    int j;
                    
                    for(j=0; j<35 && t[j]!=0 && t[j]!='.'; j++)
                    {
                        sfxtitle[j]=t[j];
                    }
                    
                    sfxtitle[j]=0;
                    strcpy(name,sfxtitle);
                    kill_sfx();
                    change_sfx(&templist[index], temp_sample);
                    destroy_sample(temp_sample);
                    tempflag = 1;
                }
            }
            
            break;
            
        case 4:
        {
            kill_sfx();
            
            if(templist[index].data != NULL)
            {
                sfx(index, 128, false,true);
            }
        }
        break;
        
        case 5:
            kill_sfx();
            break;
            
        case 6:
            kill_sfx();
            
            if(index < WAV_COUNT)
            {
                SAMPLE *temp_sample = (SAMPLE *)sfxdata[zc_min(index,Z35)].dat;
                change_sfx(&templist[index], temp_sample);
                tempflag = 0;
                sprintf(name,"s%03d", index);
                
                if(index <Z35)
                {
                    strcpy(name, old_sfx_string[index-1]);
                }
            }
            
            break;
        }
    }
    while(ret>2);
    
    return D_O_K;
}


DIALOG mapstyles_dlg[] =
{
    /* (dialog proc)     (x)   (y)    (w)   (h)   (fg)      (bg)     (key)    (flags)       (d1)           (d2)      (dp) */
    { jwin_win_proc,        0,    0,  307,  186,  vc(14),   vc(1),      0,       D_EXIT,     0,             0, (void *) "Map Styles", NULL, NULL },
    { jwin_ctext_proc,     24,   34,   36,   36,       0,       0,      0,       0,          0,             0, (void *) "Frame", NULL, NULL },       //frame
    { jwin_ctext_proc,     68,   26,   20,   20,       0,       0,      0,       0,          0,             0, (void *) "Triforce", NULL, NULL },       //triforce fragment
    { jwin_ctext_proc,     68,   34,   20,   20,       0,       0,      0,       0,          0,             0, (void *) "Fragment", NULL, NULL },       //triforce fragment
    { jwin_ctext_proc,    152,   26,  100,   52,       0,       0,      0,       0,          0,             0, (void *) "Triforce Frame", NULL, NULL },       //triforce frame
    { jwin_ctext_proc,    152,   34,  100,   52,       0,       0,      0,       0,          0,             0, (void *) "(Normal or Double Sized)", NULL, NULL },       //triforce frame
    { jwin_ctext_proc,    260,   34,   84,   52,       0,       0,      0,       0,          0,             0, (void *) "Overworld Map", NULL, NULL },       //overworld map
    { jwin_ctext_proc,     24,   82,   20,   20,       0,       0,      0,       0,          0,             0, (void *) "Heart", NULL, NULL },       //heart container piece
    { jwin_ctext_proc,     24,   90,   20,   20,       0,       0,      0,       0,          0,             0, (void *) "Container", NULL, NULL },       //heart container piece
    { jwin_ctext_proc,     24,   98,   20,   20,       0,       0,      0,       0,          0,             0, (void *) "Piece", NULL, NULL },       //heart container piece
    { jwin_ctext_proc,    260,   98,   84,   52,       0,       0,      0,       0,          0,             0, (void *) "Dungeon Map", NULL, NULL },       //dungeon map
    // 11
    { jwin_frame_proc,      6,   42,   36,   36,       0,       0,      0,       0,          FR_DEEP,       0,       NULL, NULL, NULL },             //frame
    //  { jwin_frame_proc,     50,   42,   36,   52,       0,       0,      0,       0,          FR_DEEP,       0,       NULL, NULL, NULL }, //bs triforce fragment
    { jwin_frame_proc,     58,   42,   20,   20,       0,       0,      0,       0,          FR_DEEP,       0,       NULL, NULL, NULL },             //normal triforce fragment
    //  { jwin_frame_proc,     94,   42,  116,  116,       0,       0,      0,       0,          FR_DEEP,       0,       NULL, NULL, NULL }, //bs triforce frame
    { jwin_frame_proc,    102,   42,  100,   52,       0,       0,      0,       0,          FR_DEEP,       0,       NULL, NULL, NULL },             //normaltriforce frame
    { jwin_frame_proc,    218,   42,   84,   52,       0,       0,      0,       0,          FR_DEEP,       0,       NULL, NULL, NULL },             //overworld map
    { jwin_frame_proc,     14,  106,   20,   20,       0,       0,      0,       0,          FR_DEEP,       0,       NULL, NULL, NULL },             //heart container piece
    { jwin_frame_proc,    218,  106,   84,   52,       0,       0,      0,       0,          FR_DEEP,       0,       NULL, NULL, NULL },             //dungeon map
    // 17
    { d_maptile_proc,       8,   44,   32,   32,       0,       0,      0,       0,          0,             0,       NULL, (void*)1, NULL },             //frame
    //  { d_maptile_proc,      52,   44,   32,   48,       0,       0,      0,       0,          0,             0,       NULL, NULL, NULL }, //bs triforce fragment
    { d_maptile_proc,      60,   44,   16,   16,       0,       0,      0,       0,          0,             0,       NULL, (void*)1, NULL },             //normal triforce fragment
    //  { d_maptile_proc,      96,   44,  112,  112,       0,       0,      0,       0,          0,             0,       NULL, NULL, NULL }, //bs triforce frame
    { d_maptile_proc,     104,   44,   96,   48,       0,       0,      0,       0,          0,             0,       NULL, (void*)1, NULL },             //normal triforce frame
    { d_maptile_proc,     220,   44,   80,   48,       0,       0,      0,       0,          0,             0,       NULL, (void*)1, NULL },             //overworld map
    { d_maptile_proc,      16,  108,   16,   16,       0,       0,      0,       0,          0,             0,       NULL, (void*)1, NULL },             //heart container piece
    { d_maptile_proc,     220,  108,   80,   48,       0,       0,      0,       0,          0,             0,       NULL, (void*)1, NULL },             //dungeon map
    // 23
    { jwin_button_proc,    83,  162,   61,   21,  vc(14),   vc(1),     13,       D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,   163,  162,   61,   21,  vc(14),   vc(1),     27,       D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int onMapStyles()
{
    if(mapstyles_dlg[0].d1<1)
    {
        mapstyles_dlg[12].x=mapstyles_dlg[0].x+50;
        mapstyles_dlg[12].w=36;
        mapstyles_dlg[12].h=52;
        mapstyles_dlg[13].x=mapstyles_dlg[0].x+94;
        mapstyles_dlg[13].w=116;
        mapstyles_dlg[13].h=116;
        mapstyles_dlg[18].x=mapstyles_dlg[12].x+2;
        mapstyles_dlg[18].w=mapstyles_dlg[12].w-4;
        mapstyles_dlg[18].h=mapstyles_dlg[12].h-4;
        mapstyles_dlg[19].x=mapstyles_dlg[13].x+2;
        mapstyles_dlg[19].w=mapstyles_dlg[13].w-4;
        mapstyles_dlg[19].h=mapstyles_dlg[13].h-4;
    }
    
    mapstyles_dlg[0].dp2 = lfont;
    mapstyles_dlg[17].d1  = misc.colors.blueframe_tile;
    mapstyles_dlg[17].fg  = misc.colors.blueframe_cset;
    mapstyles_dlg[18].d1  = misc.colors.triforce_tile;
    mapstyles_dlg[18].fg  = misc.colors.triforce_cset;
    mapstyles_dlg[19].d1  = misc.colors.triframe_tile;
    mapstyles_dlg[19].fg  = misc.colors.triframe_cset;
    mapstyles_dlg[20].d1  = misc.colors.overworld_map_tile;
    mapstyles_dlg[20].fg  = misc.colors.overworld_map_cset;
    mapstyles_dlg[21].d1 = misc.colors.HCpieces_tile;
    mapstyles_dlg[21].fg = misc.colors.HCpieces_cset;
    mapstyles_dlg[22].d1  = misc.colors.dungeon_map_tile;
    mapstyles_dlg[22].fg  = misc.colors.dungeon_map_cset;
    
    if(is_large)
        large_dialog(mapstyles_dlg,2);
        
    go();
    int ret = zc_do_dialog(mapstyles_dlg,-1);
    comeback();
    
    if(ret==23)
    {
        misc.colors.blueframe_tile     = mapstyles_dlg[17].d1;
        misc.colors.blueframe_cset     = mapstyles_dlg[17].fg;
        misc.colors.triforce_tile      = mapstyles_dlg[18].d1;
        misc.colors.triforce_cset      = mapstyles_dlg[18].fg;
        misc.colors.triframe_tile      = mapstyles_dlg[19].d1;
        misc.colors.triframe_cset      = mapstyles_dlg[19].fg;
        misc.colors.overworld_map_tile = mapstyles_dlg[20].d1;
        misc.colors.overworld_map_cset = mapstyles_dlg[20].fg;
        misc.colors.HCpieces_tile      = mapstyles_dlg[21].d1;
        misc.colors.HCpieces_cset      = mapstyles_dlg[21].fg;
        misc.colors.dungeon_map_tile   = mapstyles_dlg[22].d1;
        misc.colors.dungeon_map_cset   = mapstyles_dlg[22].fg;
        saved=false;
    }
    
    return D_O_K;
}

int d_misccolors_old_proc(int msg,DIALOG *d,int c)
{
    //these are here to bypass compiler warnings about unused arguments
    c=c;
    
    if(msg==MSG_DRAW)
    {
        textout_ex(screen,font,"0123456789ABCDEF",d->x+8,d->y,d->fg,d->bg);
        textout_ex(screen,font,"0",d->x,d->y+8,d->fg,d->bg);
        textout_ex(screen,font,"1",d->x,d->y+16,d->fg,d->bg);
        textout_ex(screen,font,"5",d->x,d->y+24,d->fg,d->bg);
        
        for(int i=0; i<32; i++)
        {
            int px2 = d->x+((i&15)<<3)+8;
            int py2 = d->y+((i>>4)<<3)+8;
            rectfill(screen,px2,py2,px2+7,py2+7,i);
        }
        
        for(int i=0; i<16; i++)
        {
            int px2 = d->x+(i<<3)+8;
            rectfill(screen,px2,d->y+24,px2+7,d->y+31,i+80);
        }
    }
    
    return D_O_K;
}

int hexclicked=-1;

int d_misccolors_hexedit_proc(int msg,DIALOG *d,int c)
{
    switch(msg)
    {
    case MSG_GOTFOCUS:
        hexclicked=((int)(size_t)(d->dp3))+20;
        break;
        
    case MSG_LOSTFOCUS:
        hexclicked=-1;
        break;
    }
    
    return d_hexedit_proc(msg,d,c);
}


int d_misccolors_proc(int msg,DIALOG *d,int c);

static int misccolor1_list[] =
{
    // dialog control number
    4, 5, 6, 7, 8, 20, 21, 22, 23, 24, 36, 37, 38, 39, 40, -1
};

static int misccolor2_list[] =
{
    // dialog control number
    9, 10, 11, 12, 13, 25, 26, 27, 28, 29, 41, 42, 43, 44, 45, -1
};

static int misccolor3_list[] =
{
    // dialog control number
    14, 15, 16, 17, 18, 30, 31, 32, 33, 34, 46, 47, 48, 49, 50, -1
};

static int misccolor4_list[] =
{
    19, 35, 51, 54, 55, 56, -1
};

static TABPANEL misccolor_tabs[] =
{
    // (text)
    { (char *)"1",  D_SELECTED,  misccolor1_list, 0, NULL },
    { (char *)"2",  0,           misccolor2_list, 0, NULL },
    { (char *)"3",  0,           misccolor3_list, 0, NULL },
    { (char *)"4",  0,           misccolor4_list, 0, NULL },
    { NULL,         0,           NULL, 0, NULL }
};

int d_misccolors_tab_proc(int msg,DIALOG *d,int c);

DIALOG misccolors_dlg[] =
{
    // (dialog proc)        (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,        2,   21,    316,  197-23,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Misc Colors", NULL, NULL },
    //  { jwin_frame_proc,      98-84+1+2,   52+8-6+4,   132,  100,  vc(15),  vc(1),  0,       0,          FR_DEEP,             0,       NULL, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { d_misccolors_proc,    92-84+1+2,   44+8-6+4,   128+8,  96+8,   vc(9),   vc(1),  0,       0,          0,             0,       NULL, NULL, NULL },
    //3
    { d_misccolors_tab_proc,  150+14-2+10-15,   60-14,  150-10+15,  144-20-10,    jwin_pal[jcBOXFG],  jwin_pal[jcBOX],      0,      0,          0,             0, (void *) misccolor_tabs, NULL, (void *)misccolors_dlg },
    //4
    { jwin_text_proc,       215-25-12-15,    76-4,     0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Text:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,    94-4,     0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Caption:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,    112-4,    0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Overworld Minmap:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,    130-4,    0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Minimap Background:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,    148-4,    0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Minimap Foreground 1:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,   76-4,      0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Minimap Foreground 2:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,   94-4,      0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "BS Minimap Dark:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,   112-4,     0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "BS Minimap Goal:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,   130-4,     0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Compass Mark (Light):", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,   148-4,     0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Compass Mark (Dark):", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,   76-4,      0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Subscreen Background:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,   94-4,      0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Subscreen Shadow:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,   112-4,     0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Triforce Frame:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,   130-4,     0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Big Map Background:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,   148-4,     0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Big Map Foreground:", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,   76-4,      0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Link's Position:", NULL, NULL },
    
    //20
    { d_misccolors_hexedit_proc,       294-25+14+2,   76-8,    21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)0, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   94-8,    21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)1, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   112-8,   21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)2, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   130-8,   21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)3, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   148-8,   21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)4, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   76-8,    21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)5, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   94-8,    21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)6, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   112-8,   21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)7, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   130-8,   21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)8, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   148-8,   21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)9, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   76-8,    21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)10, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   94-8,    21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)11, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   112-8,   21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)12, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   130-8,   21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)13, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   148-8,   21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)14, },
    { d_misccolors_hexedit_proc,       294-25+14+2,   76-8,    21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)15, },
    
    //36
    { jwin_text_proc,       283-25+14+2,    76-4,     0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,    94-4,     0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,    112-4,    0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,    130-4,    0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,    148-4,    0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,   76-4,     0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,   94-4,     0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,   112-4,    0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,   130-4,    0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,   148-4,    0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,   76-4,     0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,   94-4,     0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,   112-4,    0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,   130-4,    0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,   148-4,    0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { jwin_text_proc,       283-25+14+2,   76-4,     0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    
    //52
    { jwin_button_proc,     90,   190-20,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     170,  190-20,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { jwin_text_proc,       215-25-12-15,   94-4,      0,  8,    vc(11),  vc(1),  0,       0,          0,             0, (void *) "Message Text:", NULL, NULL },
    { d_misccolors_hexedit_proc,       294-25+14+2,   94-8,    21,   16,    vc(11),  vc(1),  0,       0,          2,             0,       NULL, NULL, (void *)35, },
    { jwin_text_proc,		  283-25+14+2,   94-4,    0,    8,    vc(11),  vc(1),  0,       0,          2,             0, (void *) "0x", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int d_misccolors_tab_proc(int msg,DIALOG *d,int c)
{

    switch(msg)
    {
    case MSG_WANTFOCUS:
        return D_WANTFOCUS;
        break;
    }
    
    return jwin_tab_proc(msg,d,c);
}


int d_misccolors_proc(int msg,DIALOG *d,int c)
{
    //these are here to bypass compiler warnings about unused arguments
    c=c;
    int mul=8;
    
    if(is_large)
        mul=(int)(mul*1.5);
        
    switch(msg)
    {
    case MSG_CLICK:
        if(hexclicked!=-1)
        {
            int color_col=vbound(((gui_mouse_x()-d->x-8)/mul),0,15);
            int color_row=vbound(((gui_mouse_y()-d->y-10)/mul),0,11);
            sprintf((char*)misccolors_dlg[hexclicked].dp,"%X%X",color_row,color_col);
            object_message(misccolors_dlg+hexclicked,MSG_DRAW,0);
        }
        
        break;
        
    case MSG_DRAW:
        for(int i=0; i<10; i++)
        {
            textprintf_centre_ex(screen,font,d->x+8+4+(i*mul),d->y,jwin_pal[jcBOXFG],jwin_pal[jcBOX], "%d", i);
        }
        
        for(int i=0; i<6; i++)
        {
            textprintf_centre_ex(screen,font,d->x+8+4+((10+i)*mul),d->y,jwin_pal[jcBOXFG],jwin_pal[jcBOX], "%c", i+'A');
        }
        
        for(int i=0; i<10; i++)
        {
            textprintf_right_ex(screen,font,d->x+6,d->y+(i*mul)+10,jwin_pal[jcBOXFG],jwin_pal[jcBOX], "%d", i);
        }
        
        for(int i=0; i<2; i++)
        {
            textprintf_right_ex(screen,font,d->x+6,d->y+((i+10)*mul)+10,jwin_pal[jcBOXFG],jwin_pal[jcBOX], "%c", i+'A');
        }
        
        jwin_draw_frame(screen,d->x+6,d->y+8,int(132*(is_large?1.5:1))-(1+is_large),int(100*(is_large?1.5:1))-(1+is_large),FR_DEEP);
        
        for(int i=0; i<192; i++)
        {
            int px2 = d->x+int(((i&15)<<3)*(is_large?1.5 : 1))+8;
            int py2 = d->y+int(((i>>4)<<3)*(is_large?1.5 : 1))+8+2;
            rectfill(screen,px2,py2,px2+(mul-1),py2+(mul-1),i);
        }
        
        break;
    }
    
    return D_O_K;
}


int onMiscColors()
{
    char buf[17][3];
    byte *si = &(misc.colors.text);
    misccolors_dlg[0].dp2=lfont;
    
    for(int i=0; i<16; i++)
    {
        sprintf(buf[i],"%02X",*(si++));
        sprintf(buf[16], "%02X", misc.colors.msgtext);
        misccolors_dlg[i+20].dp = buf[i];
        misccolors_dlg[55].dp = buf[16];
    }
    
    if(is_large)
        large_dialog(misccolors_dlg);
        
    if(zc_popup_dialog(misccolors_dlg,0)==52)
    {
        saved=false;
        si = &(misc.colors.text);
        
        for(int i=0; i<16; i++)
        {
            *si = xtoi(buf[i]);
            ++si;
        }
        
        misc.colors.msgtext = xtoi(buf[16]);
    }
    
    return D_O_K;
}

// ****  Palette cycling  ****

static int palclk[3];
static int palpos[3];

void reset_pal_cycling()
{
    for(int i=0; i<3; i++)
        palclk[i]=palpos[i]=0;
}

void cycle_palette()
{
    if(!get_bit(quest_rules,qr_FADE))
        return;
        
    int level = Map.CurrScr()->color;
    bool refreshpal = false;
    
    for(int i=0; i<3; i++)
    {
        palcycle c = misc.cycles[level][i];
        
        if(c.count&0xF0)
        {
            if(++palclk[i] >= c.speed)
            {
                palclk[i]=0;
                
                if(++palpos[i] >= (c.count>>4))
                    palpos[i]=0;
                    
                byte *si = colordata + CSET(level*pdLEVEL+poFADE1+1+palpos[i])*3;
                
                si += (c.first&15)*3;
                
                for(int col=c.first&15; col<=(c.count&15); col++)
                {
                    RAMpal[CSET(c.first>>4)+col] = _RGB(si);
                    si+=3;
                }
                
                refreshpal = true;
            }
        }
    }
    
    if(refreshpal)
    {
        rebuild_trans_table();
        set_palette_range(RAMpal,0,192,false);
    }
}


/********************/
/******  Help  ******/
/********************/

DIALOG help_dlg[] =
{
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)      (d2)      (dp) */
//  { jwin_textbox_proc,    4,   2+21,   320-8,  240-6-21,  0,       0,      0,       0,          0,        0,        NULL, NULL, NULL },
    { jwin_win_proc,        0,   0,   320,  240,  0,       vc(15), 0,      D_EXIT,       0,          0, (void *) "ZQuest Help", NULL, NULL },
    { jwin_frame_proc,   4,   23,   320-8,  240-27,   0,       0,      0,       0,             FR_DEEP,       0,       NULL, NULL, NULL },
    { d_editbox_proc,    6,   25,   320-8-4,  240-27-4,  0,       0,      0,       0/*D_SELECTED*/,          0,        0,       NULL, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,       0,      0,       0,          0,        KEY_ESC, (void *) close_dlg, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,       0,      0,       0,          0,        KEY_F12, (void *) onSnapshot, NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

void doHelp(int bg,int fg)
{
    help_dlg[0].dp2= lfont;
    help_dlg[2].dp = new EditboxModel(helpstr, new EditboxWordWrapView(&help_dlg[2],is_large?sfont3:font,fg,bg,BasicEditboxView::HSTYLE_EOTEXT),true);
    help_dlg[2].bg = bg;
    zc_popup_dialog(help_dlg,2);
    delete(EditboxModel*)(help_dlg[2].dp);
}

int onOldHelp()
{
    restore_mouse();
    doHelp(vc(15),vc(0));
    return D_O_K;
}

// F1
int onHelp()
{
    if(zq_ui_profile_gen()<0x300)
        return onOldHelp();
        
    restore_mouse();
    zq_editor_help();
    return D_O_K;
}
