// Placing combo flags in the interfaces of 2.55 and 3.0: over all the screens shown, with Shift (no
// flag), Ctrl (fill, as the fill type says) and Alt (take the square's flag), and with the hotkeys
// working. A part of zquest.cpp, which includes it once (after zq_view_many.h). 2.53's interface keeps
// its own doflags.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0: src/zq/zquest.cpp, doflags,
// flood_flag, fill_4_flag and fill_8_flag, GPL).

#ifndef ZQ_FLAG_MODE_H
#define ZQ_FLAG_MODE_H

#include "port/zqeditor/zq_ask.h"
#include "port/zqeditor/zq_flags.h"
#include "port/zqeditor/zq_options.h"

static bool placing_flags=false;        // until the mode is left (the preview only pauses it)

// The pointer is a flag in the colour of one of the 16 (dvc(0) is its colour).
static void flag_pointer(int number)
{
    const RGB &want=RAMpal[vc(number&15)];
    RGB &now=RAMpal[dvc(0)];
    
    if(now.r!=want.r || now.g!=want.g || now.b!=want.b)
    {
        now=want;
        set_palette_range(RAMpal,dvc(0),dvc(0),false);
    }
}

// Upstream's two notices about a flag that does nothing on the layer drawn on. true: one was shown.
static bool flag_layer_notice(int flag)
{
    if(CurrentLayer==0 || zq_opt.no_layer_warning)
        return false;
        
    int most=-1;                        // the highest layer it works on
    
    if((flag>=mfTRAP_H && flag<mfPUSHD) || flag==mfFAIRY || flag==mfMAGICFAIRY || flag==mfALLFAIRY || flag==mfRAFT ||
            flag==mfRAFT_BRANCH || flag==mfDIVE_ITEM || flag==mfARMOS_SECRET || flag==mfNOENEMY || flag==mfZELDA)
        most=0;
    else if(CurrentLayer>2 && (flag==mfBLOCKHOLE || (flag>=mfPUSHD && flag<mfNOBLOCKS) || flag==mfPUSHUD || flag==mfPUSH4))
        most=2;
        
    if(most<0)
        return false;
        
    char buf[160];
    sprintf(buf,"You are currently working on layer %d. This combo flag does not function on layers above '%d'.",CurrentLayer,most);
    zq_tell("Notice",buf);
    return true;
}

static void flag_fill(int gx, int gy, int flag)
{
    int pos=0;
    mapscr *m=view_cell(gx,gy,CurrentLayer,pos,true);
    const int cols=view_cols(), rows=view_rows();
    
    if(!m)
        return;
        
    if(fill_type==0)
    {
        for(int i=0; i<cols*rows; ++i)
            if((m=view_cell(i%cols,i/cols,CurrentLayer,pos,false))!=NULL && (m->valid&mVALID))
                m->sflag[pos]=flag;
                
        return;
    }
    
    const int target=m->sflag[pos];
    const bool diagonal=fill_type==2 || fill_type==4;
    std::vector<int> queue(1,gy*cols+gx);
    
    while(target!=flag && !queue.empty())
    {
        const int x=queue.back()%cols, y=queue.back()/cols;
        queue.pop_back();
        
        if((m=view_cell(x,y,CurrentLayer,pos,false))==NULL || !(m->valid&mVALID) || m->sflag[pos]!=target)
            continue;
            
        m->sflag[pos]=flag;
        
        for(int d=0; d<9; ++d)
        {
            const int dx=d%3-1, dy=d/3-1;
            
            if((dx || dy) && (diagonal || !dx || !dy) && x+dx>=0 && y+dy>=0 && x+dx<cols && y+dy<rows)
                queue.push_back((y+dy)*cols+x+dx);
        }
    }
}

static void place_flags()
{
    const int of=Flags;
    int undo_scr=-1;                    // the current screen of this stroke's undo step
    bool canedit=false, noticed=false;
    
    placing_flags=true;
    Flags=cFLAGS;
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_FLAG][0]);
    refresh(rMAP | rNOCURSOR);
    
    while(!(gui_mouse_b()&2) && !quit && !close_button_quit && zq_opt_on())
    {
        const bool shift=key[KEY_LSHIFT] || key[KEY_RSHIFT];
        int gx=0, gy=0, pos=0;
        
        if(!gui_mouse_b())
        {
            canedit=true;
            noticed=false;
            undo_scr=-1;
        }
        
        if(canedit && gui_mouse_b()==1 && view_mouse(gx,gy))
        {
            view_click();
            mapscr *m=view_cell(gx,gy,CurrentLayer,pos,false);
            
            if(m && (key[KEY_ALT] || key[KEY_ALTGR]))
            {
                if(Flag!=m->sflag[pos])
                {
                    Flag=m->sflag[pos];
                    refresh(rMENU);
                }
            }
            else if(m)
            {
                const int flag=shift ? int(mfNONE) : Flag;
                
                if(!noticed)
                {
                    noticed=true;
                    
                    if(flag_layer_notice(flag))
                        canedit=false;      // (the click was the window's)
                }
                
                if(undo_scr!=Map.getCurrScr())
                {
                    Map.Ugo();
                    undo_scr=Map.getCurrScr();
                }
                
                saved=false;
                
                if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
                    flag_fill(gx,gy,flag);
                else if((m=view_cell(gx,gy,CurrentLayer,pos,true))!=NULL)
                    m->sflag[pos]=flag;
            }
            
            refresh(rMAP | rNOCURSOR);
        }
        
        for(; mouse_z>0; position_mouse_z(mouse_z-1))
            onIncreaseFlag();
            
        for(; mouse_z<0; position_mouse_z(mouse_z+1))
            onDecreaseFlag();
            
        if(keypressed())
        {
            const int k=readkey()>>8;
            
            if(k==KEY_ESC || k==KEY_ENTER)
                break;
                
            zq_hotkeys_key(k,key_shifts);
        }
        
        zq_hotkeys_poll();
        
        if(prv_mode)                    // a hotkey turned the preview on: the main loop comes back here after it
        {
            Flags=of;
            set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
            return;
        }
        
        Flags=cFLAGS;                   // (hotkeys change them too, and a dialog leaves its own pointer)
        set_mouse_sprite(mouse_bmp[MOUSE_BMP_FLAG][0]);
        flag_pointer(shift ? 0 : zq_flag_number(Flag));
        do_animations();
        refresh(rALL | rNOCURSOR);
    }
    
    placing_flags=false;
    Flags=of;
    setFlagColor();
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
    refresh(rMAP+rMENU);
    
    while(gui_mouse_b())
    {
        /* do nothing */
    }
}

#endif
