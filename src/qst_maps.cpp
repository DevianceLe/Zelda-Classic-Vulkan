//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  qst_maps.cpp
//
//  Loading a quest's maps: screens, DMaps, combos, aliases, tiles, colors, doors and favorites.
//  (part of qst.cpp until X.18)
//
//--------------------------------------------------------

#include "qst_local.h"

void clear_combo(int i)
{
    memset(combobuf+i,0,sizeof(newcombo));
}

void clear_combos()
{
    for(int tmpcounter=0; tmpcounter<MAXCOMBOS; tmpcounter++)
        clear_combo(tmpcounter);
}

void pack_combos()
{
    int di = 0;
    
    for(int si=0; si<1024; si+=2)
        combobuf[di++] = combobuf[si];
        
    for(; di<1024; di++)
        clear_combo(di);
}


/*void reset_midi(zcmidi_ *m)
{
  m->title[0]=0;
  m->loop=1;
  m->volume=144;
  m->start=0;
  m->loop_start=-1;
  m->loop_end=-1;
  if(m->midi)
  {
    destroy_midi(m->midi);
  }
  m->midi=NULL;
}


void reset_midis(zcmidi_ *m)
{
  for(int i=0; i<MAXCUSTOMMIDIS; i++)
  {
      reset_midi(m+i);
  }
}
*/

void reset_scr(int scr)
{
    /*
      byte *di=((byte*)TheMaps)+(scr*sizeof(mapscr));
      for(unsigned i=0; i<sizeof(mapscr); i++)
      *(di++) = 0;
      TheMaps[scr].valid=mVERSION;
      */
    
    TheMaps[scr].zero_memory();
    //byte *di=((byte*)TheMaps)+(scr*sizeof(mapscr));
    
    for(int i=0; i<6; i++)
    {
        //these will be uncommented later
        //TheMaps[scr].layerxsize[i]=16;
        //TheMaps[scr].layerysize[i]=11;
        TheMaps[scr].layeropacity[i]=255;
    }
    
    TheMaps[scr].valid=mVERSION;
    
}

/*  For reference:

  enum { qe_OK, qe_notfound, qe_invalid, qe_version, qe_obsolete,
  qe_missing, qe_internal, qe_pwd, qe_match, qe_minver };
  */

int operator ==(DoorComboSet a, DoorComboSet b)
{
    for(int i=0; i<9; i++)
    {
        for(int j=0; j<6; j++)
        {
            if(j<4)
            {
                if(a.doorcombo_u[i][j]!=b.doorcombo_u[i][j])
                {
                    return false;
                }
                
                if(a.doorcset_u[i][j]!=b.doorcset_u[i][j])
                {
                    return false;
                }
                
                if(a.doorcombo_d[i][j]!=b.doorcombo_d[i][j])
                {
                    return false;
                }
                
                if(a.doorcset_d[i][j]!=b.doorcset_d[i][j])
                {
                    return false;
                }
            }
            
            if(a.doorcombo_l[i][j]!=b.doorcombo_l[i][j])
            {
                return false;
            }
            
            if(a.doorcset_l[i][j]!=b.doorcset_l[i][j])
            {
                return false;
            }
            
            if(a.doorcombo_r[i][j]!=b.doorcombo_r[i][j])
            {
                return false;
            }
            
            if(a.doorcset_r[i][j]!=b.doorcset_r[i][j])
            {
                return false;
            }
        }
        
        if(i<2)
        {
            if(a.flags[i]!=b.flags[i])
            {
                return false;
            }
            
            if(a.bombdoorcombo_u[i]!=b.bombdoorcombo_u[i])
            {
                return false;
            }
            
            if(a.bombdoorcset_u[i]!=b.bombdoorcset_u[i])
            {
                return false;
            }
            
            if(a.bombdoorcombo_d[i]!=b.bombdoorcombo_d[i])
            {
                return false;
            }
            
            if(a.bombdoorcset_d[i]!=b.bombdoorcset_d[i])
            {
                return false;
            }
        }
        
        if(i<3)
        {
            if(a.bombdoorcombo_l[i]!=b.bombdoorcombo_l[i])
            {
                return false;
            }
            
            if(a.bombdoorcset_l[i]!=b.bombdoorcset_l[i])
            {
                return false;
            }
            
            if(a.bombdoorcombo_r[i]!=b.bombdoorcombo_r[i])
            {
                return false;
            }
            
            if(a.bombdoorcset_r[i]!=b.bombdoorcset_r[i])
            {
                return false;
            }
        }
        
        // walkthroughcombo and walkthroughcset have 4 entries, but this loop runs to 9: past
        // them it read whatever followed. MSVC builds read it as plain memory; GCC treats it as
        // undefined and the comparison never matched, so loading a pre-1.92-b154 quest made a
        // new door set for every screen (MakeDoors) and ran past the door sets into the
        // strings. Every real field is compared either way.
        if(i<4)
        {
            if(a.walkthroughcombo[i]!=b.walkthroughcombo[i])
            {
                return false;
            }

            if(a.walkthroughcset[i]!=b.walkthroughcset[i])
            {
                return false;
            }
        }
    }
    
    return true;
}

int doortranslations_u[9][4]=
{
    {37,38,53,54},
    {37,38,39,40},
    {37,38,55,56},
    {37,38,39,40},
    {37,38,53,54},
    {37,38,53,54},
    {37,38,53,54},
    {7,8,23,24},
    {7,8,41,42}
};

int doortranslations_d[9][4]=
{
    {117,118,133,134},
    {135,136,133,134},
    {119,120,133,134},
    {135,136,133,134},
    {117,118,133,134},
    {117,118,133,134},
    {117,118,133,134},
    {151,152,167,168},
    {137,138,167,168},
};

//enum {dt_pass=0, dt_lock, dt_shut, dt_boss, dt_olck, dt_osht, dt_obos, dt_wall, dt_bomb, dt_walk, dt_max};
int doortranslations_l[9][6]=
{
    {66,67,82,83,98,99},
    {66,68,82,84,98,100},
    {66,69,82,85,98,101},
    {66,68,82,84,98,100},
    {66,67,82,83,98,99},
    {66,67,82,83,98,99},
    {66,67,82,83,98,99},
    {64,65,80,81,96,97},
    {64,65,80,114,96,97},
};

int doortranslations_r[9][6]=
{

    {76,77,92,93,108,109},
    {75,77,91,93,107,109},
    {74,77,90,93,106,109},
    {75,77,91,93,107,109},
    {76,77,92,93,108,109},
    {76,77,92,93,108,109},
    {76,77,92,93,108,109},
    {78,79,94,95,110,111},
    {78,79,125,95,110,111},
};

int tdcmbdat(int map, int scr, int pos)
{
    return (TheMaps[map*MAPSCRS+TEMPLATE].data[pos]&0xFF)+((TheMaps[map*MAPSCRS+scr].old_cpage)<<8);
}

int tdcmbcset(int map, int scr, int pos)
{
    //these are here to bypass compiler warnings about unused arguments
    map=map;
    scr=scr;
    pos=pos;
    
    //what does this function do?
    //  return TheMaps[map*MAPSCRS+TEMPLATE].cset[pos];
    return 2;
}

int MakeDoors(int map, int scr)
{
    if(!(TheMaps[map*MAPSCRS+scr].valid&mVALID))
    {
        return 0;
    }
    
    DoorComboSet tempdcs;
    memset(&tempdcs, 0, sizeof(DoorComboSet));
    
    //up
    for(int i=0; i<9; i++)
    {
        for(int j=0; j<4; j++)
        {
            tempdcs.doorcombo_u[i][j]=tdcmbdat(map,scr,doortranslations_u[i][j]);
            tempdcs.doorcset_u[i][j]=tdcmbcset(map,scr,doortranslations_u[i][j]);
        }
    }
    
    tempdcs.bombdoorcombo_u[0]=tdcmbdat(map,scr,57);
    tempdcs.bombdoorcset_u[0]=tdcmbcset(map,scr,57);
    tempdcs.bombdoorcombo_u[1]=tdcmbdat(map,scr,58);
    tempdcs.bombdoorcset_u[1]=tdcmbcset(map,scr,58);
    tempdcs.walkthroughcombo[0]=tdcmbdat(map,scr,34);
    tempdcs.walkthroughcset[0]=tdcmbdat(map,scr,34);
    
    //down
    for(int i=0; i<9; i++)
    {
        for(int j=0; j<4; j++)
        {
            tempdcs.doorcombo_d[i][j]=tdcmbdat(map,scr,doortranslations_d[i][j]);
            tempdcs.doorcset_d[i][j]=tdcmbcset(map,scr,doortranslations_d[i][j]);
        }
    }
    
    tempdcs.bombdoorcombo_d[0]=tdcmbdat(map,scr,121);
    
    tempdcs.bombdoorcset_d[0]=tdcmbcset(map,scr,121);
    tempdcs.bombdoorcombo_d[1]=tdcmbdat(map,scr,122);
    tempdcs.bombdoorcset_d[1]=tdcmbcset(map,scr,122);
    tempdcs.walkthroughcombo[1]=tdcmbdat(map,scr,34);
    tempdcs.walkthroughcset[1]=tdcmbdat(map,scr,34);
    
    //left
    //        TheMaps[i*MAPSCRS+j].warpdmap=TheOldMap.warpdmap;
    for(int i=0; i<9; i++)
    {
        for(int j=0; j<6; j++)
        {
            tempdcs.doorcombo_l[i][j]=tdcmbdat(map,scr,doortranslations_l[i][j]);
            tempdcs.doorcset_l[i][j]=tdcmbcset(map,scr,doortranslations_l[i][j]);
        }
    }
    
    for(int j=0; j>6; j++)
    {
        if((j!=2)&&(j!=3))
        {
            tempdcs.doorcombo_l[dt_bomb][j]=TheMaps[map*MAPSCRS+scr].data[doortranslations_l[dt_bomb][j]];
            tempdcs.doorcset_l[dt_bomb][j]=TheMaps[map*MAPSCRS+scr].cset[doortranslations_l[dt_bomb][j]];
        }
    }
    
    tempdcs.bombdoorcombo_l[0]=0;
    tempdcs.bombdoorcset_l[0]=tdcmbcset(map,scr,115);
    tempdcs.bombdoorcombo_l[1]=tdcmbdat(map,scr,115);
    tempdcs.bombdoorcset_l[1]=tdcmbcset(map,scr,115);
    tempdcs.bombdoorcombo_l[2]=0;
    tempdcs.bombdoorcset_l[2]=tdcmbcset(map,scr,115);
    tempdcs.walkthroughcombo[2]=tdcmbdat(map,scr,34);
    tempdcs.walkthroughcset[2]=tdcmbdat(map,scr,34);
    
    //right
    for(int i=0; i<9; i++)
    {
        for(int j=0; j<6; j++)
        {
            tempdcs.doorcombo_r[i][j]=tdcmbdat(map,scr,doortranslations_r[i][j]);
            tempdcs.doorcset_r[i][j]=tdcmbcset(map,scr,doortranslations_r[i][j]);
        }
    }
    
    for(int j=0; j>6; j++)
    {
        if((j!=2)&&(j!=3))
        {
            tempdcs.doorcombo_r[dt_bomb][j]=TheMaps[map*MAPSCRS+scr].data[doortranslations_r[dt_bomb][j]];
            tempdcs.doorcset_r[dt_bomb][j]=TheMaps[map*MAPSCRS+scr].cset[doortranslations_r[dt_bomb][j]];
        }
    }
    
    tempdcs.bombdoorcombo_r[0]=0;
    tempdcs.bombdoorcset_r[0]=tdcmbcset(map,scr,124);
    tempdcs.bombdoorcombo_r[1]=tdcmbdat(map,scr,124);
    tempdcs.bombdoorcset_r[1]=tdcmbcset(map,scr,124);
    tempdcs.bombdoorcombo_r[2]=0;
    tempdcs.bombdoorcset_r[2]=tdcmbcset(map,scr,124);
    tempdcs.walkthroughcombo[3]=tdcmbdat(map,scr,34);
    tempdcs.walkthroughcset[3]=tdcmbdat(map,scr,34);
    
    int k;
    
    for(k=0; k<door_combo_set_count; k++)
    {
        if(DoorComboSets[k]==tempdcs)
        {
            break;
        }
    }
    
    if(k==door_combo_set_count)
    {
        DoorComboSets[k]=tempdcs;
        sprintf(DoorComboSets[k].name, "Door Combo Set %d", k);
        ++door_combo_set_count;
    }
    
    return k;
    /*
      doorcombo_u[9][4];
      doorcset_u[9][4];
      doorcombo_d[9][4];
      doorcset_d[9][4];
      doorcombo_l[9][6];
      doorcset_l[9][6];
      doorcombo_r[9][6];
      doorcset_r[9][6];
      bombdoorcombo_u[2];
      bombdoorcset_u[2];
      bombdoorcombo_d[2];
      bombdoorcset_d[2];
      bombdoorcombo_l[3];
      bombdoorcset_l[3];
      bombdoorcombo_r[3];
      bombdoorcset_r[3];
      walkthroughcombo[4];
      walkthroughcset[4];
      */
}

INLINE int tcmbdat2(int map, int scr, int pos)
{
    return (TheMaps[map*MAPSCRS+TEMPLATE2].data[pos]&0xFF)+((TheMaps[map*MAPSCRS+scr].old_cpage)<<8);
}

INLINE int tcmbcset2(int map, int pos)
{

    return TheMaps[map*MAPSCRS+TEMPLATE2].cset[pos];
}

INLINE int tcmbflag2(int map, int pos)
{
    return TheMaps[map*MAPSCRS+TEMPLATE2].sflag[pos];
}

int readdoorcombosets(PACKFILE *f, zquestheader *Header, bool keepdata)
{
    if((Header->zelda_version < 0x192)||
            ((Header->zelda_version == 0x192)&&(Header->build<158)))
    {
        return 0;
    }
    
    word temp_door_combo_set_count=0;
    DoorComboSet tempDoorComboSet;
    word dummy_word;
    long dummy_long;
    byte padding;
    
    if(keepdata==true)
    {
        for(int i=0; i<MAXDOORCOMBOSETS; i++)
        {
            memset(DoorComboSets+i, 0, sizeof(DoorComboSet));
        }
    }
    
    if(Header->zelda_version > 0x192)
    {
        //section version info
        if(!p_igetw(&dummy_word,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("Door combo sets version %d\n", dummy_word);
        if(!p_igetw(&dummy_word,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&dummy_long,f,true))
        {
            return qe_invalid;
        }
    }
    
    //finally...  section data
    if(!p_igetw(&temp_door_combo_set_count,f,true))
    {
        return qe_invalid;
    }
    
    // There is room for this many, and only a damaged quest holds more (upstream refuses it too).
    if(temp_door_combo_set_count > MAXDOORCOMBOSETS)
    {
        return qe_invalid;
    }
    
    for(int i=0; i<temp_door_combo_set_count; i++)
    {
        memset(&tempDoorComboSet, 0, sizeof(DoorComboSet));
        
        //name
        if(!pfread(&tempDoorComboSet.name,sizeof(tempDoorComboSet.name),f,true))
        {
            return qe_invalid;
        }
        
        if(Header->zelda_version < 0x193)
        {
            if(!p_getc(&padding,f,true))
            {
                return qe_invalid;
            }
        }
        
        //up door
        for(int j=0; j<9; j++)
        {
            for(int k=0; k<4; k++)
            {
                if(!p_igetw(&tempDoorComboSet.doorcombo_u[j][k],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        for(int j=0; j<9; j++)
        {
            for(int k=0; k<4; k++)
            {
                if(!p_getc(&tempDoorComboSet.doorcset_u[j][k],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        //down door
        for(int j=0; j<9; j++)
        {
            for(int k=0; k<4; k++)
            {
                if(!p_igetw(&tempDoorComboSet.doorcombo_d[j][k],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        for(int j=0; j<9; j++)
        {
            for(int k=0; k<4; k++)
            {
                if(!p_getc(&tempDoorComboSet.doorcset_d[j][k],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        //left door
        for(int j=0; j<9; j++)
        {
            for(int k=0; k<6; k++)
            {
                if(!p_igetw(&tempDoorComboSet.doorcombo_l[j][k],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        for(int j=0; j<9; j++)
        {
            for(int k=0; k<6; k++)
            {
                if(!p_getc(&tempDoorComboSet.doorcset_l[j][k],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        //right door
        for(int j=0; j<9; j++)
        {
            for(int k=0; k<6; k++)
            {
                if(!p_igetw(&tempDoorComboSet.doorcombo_r[j][k],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        for(int j=0; j<9; j++)
        {
            for(int k=0; k<6; k++)
            {
                if(!p_getc(&tempDoorComboSet.doorcset_r[j][k],f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        //up bomb rubble
        for(int j=0; j<2; j++)
        {
            if(!p_igetw(&tempDoorComboSet.bombdoorcombo_u[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        for(int j=0; j<2; j++)
        {
            if(!p_getc(&tempDoorComboSet.bombdoorcset_u[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        //down bomb rubble
        for(int j=0; j<2; j++)
        {
            if(!p_igetw(&tempDoorComboSet.bombdoorcombo_d[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        for(int j=0; j<2; j++)
        {
            if(!p_getc(&tempDoorComboSet.bombdoorcset_d[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        //left bomb rubble
        for(int j=0; j<3; j++)
        {
            if(!p_igetw(&tempDoorComboSet.bombdoorcombo_l[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        for(int j=0; j<3; j++)
        {
            if(!p_getc(&tempDoorComboSet.bombdoorcset_l[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        if(Header->zelda_version < 0x193)
        {
            if(!p_getc(&padding,f,true))
            {
                return qe_invalid;
            }
            
        }
        
        //right bomb rubble
        for(int j=0; j<3; j++)
        {
            if(!p_igetw(&tempDoorComboSet.bombdoorcombo_r[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        for(int j=0; j<3; j++)
        {
            if(!p_getc(&tempDoorComboSet.bombdoorcset_r[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        if(Header->zelda_version < 0x193)
        {
            if(!p_getc(&padding,f,true))
            {
                return qe_invalid;
            }
        }
        
        //walkthrough stuff
        for(int j=0; j<4; j++)
        {
            if(!p_igetw(&tempDoorComboSet.walkthroughcombo[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        for(int j=0; j<4; j++)
        {
            if(!p_getc(&tempDoorComboSet.walkthroughcset[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        //flags
        for(int j=0; j<2; j++)
        {
            if(!p_getc(&tempDoorComboSet.flags[j],f,true))
            {
                return qe_invalid;
            }
        }
        
        if(Header->zelda_version < 0x193)
        {
            if(!pfread(&tempDoorComboSet.expansion,sizeof(tempDoorComboSet.expansion),f,true))
            {
                return qe_invalid;
            }
        }
        
        if(keepdata==true)
        {
            memcpy(&DoorComboSets[i], &tempDoorComboSet, sizeof(tempDoorComboSet));
        }
    }
    
    if(keepdata==true)
    {
        door_combo_set_count=temp_door_combo_set_count;
    }
    
    return 0;
}

int count_dmaps()
{
    int i=MAXDMAPS-1;
    bool found=false;
    
    while(i>=0 && !found)
    {
        if((DMaps[i].map!=0)||(DMaps[i].level!=0)||(DMaps[i].xoff!=0)||
                (DMaps[i].compass!=0)||(DMaps[i].color!=0)||(DMaps[i].midi!=0)||
                (DMaps[i].cont!=0)||(DMaps[i].type!=0))
            found=true;
            
        for(int j=0; j<8; j++)
        {
            if(DMaps[i].grid[j]!=0)
            
                found=true;
        }
        
        if((DMaps[i].name[0]!=0)||(DMaps[i].title[0]!=0)||
                (DMaps[i].intro[0]!=0)||(DMaps[i].tmusic[0]!=0))
            found=true;
            
        if((DMaps[i].minimap_1_tile!=0)||(DMaps[i].minimap_2_tile!=0)||
                (DMaps[i].largemap_1_tile!=0)||(DMaps[i].largemap_2_tile!=0)||
                (DMaps[i].minimap_1_cset!=0)||(DMaps[i].minimap_2_cset!=0)||
                (DMaps[i].largemap_1_cset!=0)||(DMaps[i].largemap_2_cset!=0))
            found=true;
            
        if(!found)
        {
            i--;
        }
    }
    
    return i+1;
}


int count_shops(miscQdata *Misc)
{
    int i=255,j;
    bool found=false;
    
    while(i>=0 && !found)
    {
        j=2;
        
        while(j>=0 && !found)
        {
            if((Misc->shop[i].hasitem[j]!=0)||(Misc->shop[i].price[j]!=0))
            {
                found=true;
            }
            else
            {
                j--;
            }
        }
        
        if(Misc->shop[i].name[0]!=0)
        {
            found=true;
        }
        
        if(!found)
        {
            i--;
        }
    }
    
    return i+1;
}

int count_infos(miscQdata *Misc)
{
    int i=255,j;
    bool found=false;
    
    while(i>=0 && !found)
    {
        j=2;
        
        while(j>=0 && !found)
        {
            if((Misc->info[i].str[j]!=0)||(Misc->info[i].price[j]!=0))
            {
                found=true;
            }
            else
            {
                j--;
            }
        }
        
        if(Misc->info[i].name[0]!=0)
        {
            found=true;
        }
        
        if(!found)
        {
            i--;
        }
    }
    
    return i+1;
}

int count_warprings(miscQdata *Misc)
{
    int i=15,j;
    bool found=false;
    
    while(i>=0 && !found)
    {
        j=7;
        
        while(j>=0 && !found)
        {
            if((Misc->warp[i].dmap[j]!=0)||(Misc->warp[i].scr[j]!=0))
            {
                found=true;
            }
            else
            {
                j--;
            }
        }
        
        if(!found)
        {
            i--;
        }
    }
    
    return i+1;
}

int count_palcycles(miscQdata *Misc)
{
    int i=255,j;
    bool found=false;
    
    while(i>=0 && !found)
    {
        j=2;
        
        while(j>=0 && !found)
        {
            if(Misc->cycles[i][j].count!=0)
            {
                found=true;
            }
            else
            {
                j--;
            }
        }
        
        if(!found)
        {
            i--;
        }
    }
    
    return i+1;
}

void clear_screen(mapscr *temp_scr)
{
    temp_scr->zero_memory();
    
    for(int j=0; j<6; j++)
    {
        temp_scr->layeropacity[j]=255;
    }
    
    for(int j=0; j<32; j++)
    {
        temp_scr->ffwidth[j] = 15;
        temp_scr->ffheight[j] = 15;
        //temp_scr->a[j][0] = 10000;
        //temp_scr->a[j][1] = 10000;
    }
}

int readdmaps(PACKFILE *f, zquestheader *Header, word, word, word start_dmap, word max_dmaps, bool keepdata)
{
    word dmapstoread=0;
    dmap tempDMap;
    
    int dummy;
    word s_version=0, s_cversion=0;
    byte padding;
    
    if(keepdata==true)
    {
        for(int i=0; i<max_dmaps; i++)
        {
            memset(&DMaps[start_dmap+i],0,sizeof(dmap));
            sprintf(DMaps[start_dmap+i].title,"                    ");
            sprintf(DMaps[start_dmap+i].intro,"                                                                        ");
            DMaps[start_dmap+i].type |= dmCAVE;
        }
    }
    
    if(!Header || Header->zelda_version > 0x192)
    {
        //section version info
        if(!p_igetw(&s_version,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("DMaps version %d\n", s_version);
        
        if(!p_igetw(&s_cversion,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //finally...  section data
        if(!p_igetw(&dmapstoread,f,true))
        {
            return qe_invalid;
        }
    }
    else
    {
        if((Header->zelda_version < 0x192)||
                ((Header->zelda_version == 0x192)&&(Header->build<5)))
        {
            dmapstoread=32;
        }
        else if(s_version <= 4)
        {
            dmapstoread=OLDMAXDMAPS;
        }
        else
        {
            dmapstoread=MAXDMAPS;
        }
    }
    
    dmapstoread=zc_min(dmapstoread, max_dmaps);
    dmapstoread=zc_min(dmapstoread, MAXDMAPS-start_dmap);
    
    for(int i=start_dmap; i<dmapstoread+start_dmap; i++)
    {
        memset(&tempDMap,0,sizeof(dmap));
        sprintf(tempDMap.title,"                    ");
        sprintf(tempDMap.intro,"                                                                        ");
        
        if(!p_getc(&tempDMap.map,f,keepdata))
        {
            return qe_invalid;
        }
        
        if(s_version <= 4)
        {
            byte tempbyte;
            
            if(!p_getc(&tempbyte,f,keepdata))
            {
                return qe_invalid;
            }
            
            tempDMap.level=(word)tempbyte;
        }
        else
        {
            if(!p_igetw(&tempDMap.level,f,keepdata))
            {
                return qe_invalid;
            }
        }
        
        if(!p_getc(&tempDMap.xoff,f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempDMap.compass,f,keepdata))
        {
            return qe_invalid;
        }
        
        if(s_version > 8) // February 2009
        {
            if(!p_igetw(&tempDMap.color,f,true))
            {
                return qe_invalid;
            }
        }
        else
        {
            byte tempbyte;
            
            if(!p_getc(&tempbyte,f,true))
            {
                return qe_invalid;
            }
            
            tempDMap.color = (word)tempbyte;
        }
        
        if(!p_getc(&tempDMap.midi,f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempDMap.cont,f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempDMap.type,f,keepdata))
        {
            return qe_invalid;
        }
        
        if((tempDMap.type & dmfTYPE) == dmOVERW &&
           (!Header || Header->zelda_version >= 0x210)) // Not sure exactly when this changed
            tempDMap.xoff = 0;
            
        for(int j=0; j<8; j++)
        {
            if(!p_getc(&tempDMap.grid[j],f,keepdata))
            {
                return qe_invalid;
            }
        }
        
        if(Header && ((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<41))))
        {
            if(tempDMap.level>0&&tempDMap.level<10)
            {
                sprintf(tempDMap.title,"LEVEL-%d             ", tempDMap.level);
            }
            
            if(i==0 && Header->zelda_version <= 0x190)
            {
                tempDMap.cont-=tempDMap.xoff;
                tempDMap.compass-=tempDMap.xoff;
            }
            
            //forgotten -DD
            if(tempDMap.level==0)
            {
                tempDMap.flags=dmfCAVES|dmf3STAIR|dmfWHIRLWIND|dmfGUYCAVES;
            }
        }
        else
        {
            if(!pfread(&tempDMap.name,sizeof(DMaps[0].name),f,true))
            {
                return qe_invalid;
            }
            
            if(!pfread(&tempDMap.title,sizeof(DMaps[0].title),f,true))
            {
                return qe_invalid;
            }
            
            if(!pfread(&tempDMap.intro,sizeof(DMaps[0].intro),f,true))
            {
                return qe_invalid;
            }
            
            if(Header && ((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<152))))
            {
                if(keepdata==true)
                {
                    memcpy(&DMaps[i], &tempDMap, sizeof(tempDMap));
                }
                
                continue;
            }
            
            if(Header && (Header->zelda_version < 0x193))
            {
                if(!p_getc(&padding,f,keepdata))
                {
                    return qe_invalid;
                }
            }
            
            if(!p_igetw_tile(&tempDMap.minimap_1_tile,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempDMap.minimap_1_cset,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(Header && (Header->zelda_version < 0x193))
            {
                if(!p_getc(&padding,f,keepdata))
                {
                    return qe_invalid;
                }
            }
            
            if(!p_igetw_tile(&tempDMap.minimap_2_tile,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempDMap.minimap_2_cset,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(Header && (Header->zelda_version < 0x193))
            {
                if(!p_getc(&padding,f,keepdata))
                {
                    return qe_invalid;
                }
            }
            
            if(!p_igetw_tile(&tempDMap.largemap_1_tile,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempDMap.largemap_1_cset,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(Header && (Header->zelda_version < 0x193))
            {
            
                if(!p_getc(&padding,f,keepdata))
                {
                    return qe_invalid;
                }
            }
            
            if(!p_igetw_tile(&tempDMap.largemap_2_tile,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempDMap.largemap_2_cset,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!pfread(&tempDMap.tmusic,sizeof(DMaps[0].tmusic),f,true))
            {
                return qe_invalid;
            }
        }
        
        if(s_version>1)
        {
            if(!p_getc(&tempDMap.tmusictrack,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempDMap.active_subscreen,f,keepdata))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempDMap.passive_subscreen,f,keepdata))
            {
                return qe_invalid;
            }
        }
        
        if(s_version>2)
        {
            byte di[32];
            
            if(!pfread(&di, 32, f, true)) return qe_invalid;
            
            for(int j=0; j<MAXITEMS; j++)
            {
                if(di[j/8] & (1 << (j%8))) tempDMap.disableditems[j]=1;
                else tempDMap.disableditems[j]=0;
            }
        }
        
        if(s_version >= 6)
        {
            if(!p_igetl(&tempDMap.flags,f,keepdata))
            {
                return qe_invalid;
            }
        }
        else if(s_version>3)
        {
            char temp;
            
            if(!p_getc(&temp,f,keepdata))
            {
                return qe_invalid;
            }
            
            tempDMap.flags = temp;
        }
        else if(tempDMap.level==0 && ((Header->zelda_version < 0x211) || ((Header->zelda_version == 0x211) && (Header->build<18))))
        {
            tempDMap.flags=dmfCAVES|dmf3STAIR|dmfWHIRLWIND|dmfGUYCAVES;
        }
        else
            tempDMap.flags=0;
            
        if(s_version<7)
        {
            if(tempDMap.level==0 && get_bit(deprecated_rules,14))
                tempDMap.flags|= dmfVIEWMAP;
        }
        
        if(s_version<8)
        {
            if(tempDMap.level==0 && (tempDMap.type&dmfTYPE)==dmDNGN)
            {
                tempDMap.type &= ~dmDNGN;
                tempDMap.type |= dmCAVE;
            }
            else if((tempDMap.type&dmfTYPE)==dmCAVE)
            {
                tempDMap.flags |= dmfMINIMAPCOLORFIX;
            }
        }
        
        if(Header && ((Header->zelda_version > 0x192)||((Header->zelda_version == 0x192)&&(Header->build>=41)))
                && (Header->zelda_version < 0x193))
        {
            if(!p_getc(&padding,f,keepdata))
            {
                return qe_invalid;
            }
        }
        
        if(keepdata==true)
        {
            memcpy(&DMaps[i], &tempDMap, sizeof(tempDMap));
        }
    }
    
    return 0;
}

void init_favorites()
{
    for(int i=0; i<MAXFAVORITECOMBOS; i++)
    {
        favorite_combos[i]=-1;
    }
    
    for(int i=0; i<MAXFAVORITECOMBOALIASES; i++)
    {
        favorite_comboaliases[i]=-1;
    }
}

const char *ctype_name[cMAX]=
{
    "cNONE", "cSTAIR", "cCAVE", "cWATER", "cARMOS", "cGRAVE", "cDOCK",
    "cUNDEF", "cPUSH_WAIT", "cPUSH_HEAVY", "cPUSH_HW", "cL_STATUE", "cR_STATUE",
    "cWALKSLOW", "cCVUP", "cCVDOWN", "cCVLEFT", "cCVRIGHT", "cSWIMWARP", "cDIVEWARP",
    "cLADDERHOOKSHOT", "cTRIGNOFLAG", "cTRIGFLAG", "cZELDA", "cSLASH", "cSLASHITEM",
    "cPUSH_HEAVY2", "cPUSH_HW2", "cPOUND", "cHSGRAB", "cHSBRIDGE", "cDAMAGE1",
    "cDAMAGE2", "cDAMAGE3", "cDAMAGE4", "cC_STATUE", "cTRAP_H", "cTRAP_V", "cTRAP_4",
    "cTRAP_LR", "cTRAP_UD", "cPIT", "cHOOKSHOTONLY", "cOVERHEAD", "cNOFLYZONE", "cMIRROR",
    "cMIRRORSLASH", "cMIRRORBACKSLASH", "cMAGICPRISM", "cMAGICPRISM4",
    "cMAGICSPONGE", "cCAVE2", "cEYEBALL_A", "cEYEBALL_B", "cNOJUMPZONE", "cBUSH",
    "cFLOWERS", "cTALLGRASS", "cSHALLOWWATER", "cLOCKBLOCK", "cLOCKBLOCK2",
    "cBOSSLOCKBLOCK", "cBOSSLOCKBLOCK2", "cLADDERONLY", "cBSGRAVE",
    "cCHEST", "cCHEST2", "cLOCKEDCHEST", "cLOCKEDCHEST2", "cBOSSCHEST", "cBOSSCHEST2",
    "cRESET", "cSAVE", "cSAVE2", "cCAVEB", "cCAVEC", "cCAVED",
    "cSTAIRB", "cSTAIRC", "cSTAIRD", "cPITB", "cPITC", "cPITD",
    "cCAVE2B", "cCAVE2C", "cCAVE2D", "cSWIMWARPB", "cSWIMWARPC", "cSWIMWARPD",
    "cDIVEWARPB", "cDIVEWARPC", "cDIVEWARPD", "cSTAIRR", "cPITR",
    "cAWARPA", "cAWARPB", "cAWARPC", "cAWARPD", "cAWARPR",
    "cSWARPA", "cSWARPB", "cSWARPC", "cSWARPD", "cSWARPR", "cSTRIGNOFLAG", "cSTRIGFLAG",
    "cSTEP", "cSTEPSAME", "cSTEPALL", "cSTEPCOPY", "cNOENEMY", "cBLOCKARROW1", "cBLOCKARROW2",
    "cBLOCKARROW3", "cBLOCKBRANG1", "cBLOCKBRANG2", "cBLOCKBRANG3", "cBLOCKSBEAM", "cBLOCKALL",
    "cBLOCKFIREBALL", "cDAMAGE5", "cDAMAGE6", "cDAMAGE7", "cCHANGE", "cSPINTILE1", "cSPINTILE2",
    "cSCREENFREEZE", "cSCREENFREEZEFF", "cNOGROUNDENEMY", "cSLASHNEXT", "cSLASHNEXTITEM", "cBUSHNEXT"
    "cSLASHTOUCHY", "cSLASHITEMTOUCHY", "cBUSHTOUCHY", "cFLOWERSTOUCHY", "cTALLGRASSTOUCHY",
    "cSLASHNEXTTOUCHY", "cSLASHNEXTITEMTOUCHY", "cBUSHNEXTTOUCHY", "cEYEBALL_4", "cTALLGRASSNEXT"
};

int init_combo_classes()
{
    for(int i=0; i<cMAX; i++)
    {
        combo_class_buf[i] = default_combo_classes[i];
        continue;
        /*
            al_trace("===== %03d (%s)=====\n", i, ctype_name[i]);
            al_trace("name:  %s\n", combo_class_buf[i].name);
            al_trace("block_enemies:  %d\n", combo_class_buf[i].block_enemies);
            al_trace("block_hole:  %d\n", combo_class_buf[i].block_hole);
            al_trace("block_trigger:  %d\n", combo_class_buf[i].block_trigger);
            for(int j=0; j<32; j++)
            {
              al_trace("block_weapon[%d]:  %d\n", j, combo_class_buf[i].block_weapon[j]);
            }
            al_trace("conveyor_direction:  %d\n", combo_class_buf[i].conveyor_direction);
            al_trace("create_enemy:  %d\n", combo_class_buf[i].create_enemy);
            al_trace("create_enemy_when:  %d\n", combo_class_buf[i].create_enemy_when);
            al_trace("create_enemy_change:  %ld\n", combo_class_buf[i].create_enemy_change);
            al_trace("directional_change_type:  %d\n", combo_class_buf[i].directional_change_type);
            al_trace("distance_change_tiles:  %ld\n", combo_class_buf[i].distance_change_tiles);
            al_trace("dive_item:  %d\n", combo_class_buf[i].dive_item);
            al_trace("dock:  %d\n", combo_class_buf[i].dock);
            al_trace("fairy:  %d\n", combo_class_buf[i].fairy);
            al_trace("ff_combo_attr_change:  %d\n", combo_class_buf[i].ff_combo_attr_change);
            al_trace("foot_decorations_tile:  %ld\n", combo_class_buf[i].foot_decorations_tile);
            al_trace("foot_decorations_type:  %d\n", combo_class_buf[i].foot_decorations_type);
            al_trace("hookshot_grab_point:  %d\n", combo_class_buf[i].hookshot_grab_point);
            al_trace("ladder_pass:  %d\n", combo_class_buf[i].ladder_pass);
            al_trace("lock_block_type:  %d\n", combo_class_buf[i].lock_block_type);
            al_trace("lock_block_change:  %ld\n", combo_class_buf[i].lock_block_change);
            al_trace("magic_mirror_type:  %d\n", combo_class_buf[i].magic_mirror_type);
            al_trace("modify_hp_amount:  %d\n", combo_class_buf[i].modify_hp_amount);
            al_trace("modify_hp_delay:  %d\n", combo_class_buf[i].modify_hp_delay);
            al_trace("modify_hp_type:  %d\n", combo_class_buf[i].modify_hp_type);
            al_trace("modify_mp_amount:  %d\n", combo_class_buf[i].modify_mp_amount);
            al_trace("modify_mp_delay:  %d\n", combo_class_buf[i].modify_mp_delay);
            al_trace("modify_mp_type:  %d\n", combo_class_buf[i].modify_mp_type);
            al_trace("no_push_blocks:  %d\n", combo_class_buf[i].no_push_blocks);
            al_trace("overhead:  %d\n", combo_class_buf[i].overhead);
            al_trace("place_enemy:  %d\n", combo_class_buf[i].place_enemy);
            al_trace("push_direction:  %d\n", combo_class_buf[i].push_direction);
            al_trace("push_weight:  %d\n", combo_class_buf[i].push_weight);
            al_trace("push_wait:  %d\n", combo_class_buf[i].push_wait);
            al_trace("pushed:  %d\n", combo_class_buf[i].pushed);
            al_trace("raft:  %d\n", combo_class_buf[i].raft);
            al_trace("reset_room:  %d\n", combo_class_buf[i].reset_room);
            al_trace("save_point_type:  %d\n", combo_class_buf[i].save_point_type);
            al_trace("screen_freeze_type:  %d\n", combo_class_buf[i].screen_freeze_type);
            al_trace("secret_combo:  %d\n", combo_class_buf[i].secret_combo);
            al_trace("singular:  %d\n", combo_class_buf[i].singular);
            al_trace("slow_movement:  %d\n", combo_class_buf[i].slow_movement);
            al_trace("statue_type:  %d\n", combo_class_buf[i].statue_type);
            al_trace("step_type:  %d\n", combo_class_buf[i].step_type);
            al_trace("step_change_to:  %ld\n", combo_class_buf[i].step_change_to);
            for(int j=0; j<32; j++)
            {
              al_trace("strike_weapons[%d]:  %d\n", j, combo_class_buf[i].strike_weapons[j]);
            }
            al_trace("strike_remnants:  %ld\n", combo_class_buf[i].strike_remnants);
            al_trace("strike_remnants_type:  %d\n", combo_class_buf[i].strike_remnants_type);
            al_trace("strike_change:  %ld\n", combo_class_buf[i].strike_change);
            al_trace("strike_item:  %d\n", combo_class_buf[i].strike_item);
            al_trace("touch_item:  %d\n", combo_class_buf[i].touch_item);
            al_trace("touch_stairs:  %d\n", combo_class_buf[i].touch_stairs);
            al_trace("trigger_type:  %d\n", combo_class_buf[i].trigger_type);
            al_trace("trigger_sensitive:  %d\n", combo_class_buf[i].trigger_sensitive);
            al_trace("warp_type:  %d\n", combo_class_buf[i].warp_type);
            al_trace("warp_sensitive:  %d\n", combo_class_buf[i].warp_sensitive);
            al_trace("warp_direct:  %d\n", combo_class_buf[i].warp_direct);
            al_trace("warp_location:  %d\n", combo_class_buf[i].warp_location);
            al_trace("water:  %d\n", combo_class_buf[i].water);
            al_trace("whistle:  %d\n", combo_class_buf[i].whistle);
            al_trace("win_game:  %d\n", combo_class_buf[i].win_game);
            al_trace("\n\n");
        */
    }
    
    return 0;
}


// Up to 1.92 build 163, warp type 8 was "no warp" and 9 the whistle warp. The wave
// insta-warp was put at 8 later (somewhere in builds 164-181), moving those two up.
static byte renumber_old_warp_type(zquestheader *Header, byte type)
{
    if(Header->zelda_version < 0x192 || (Header->zelda_version == 0x192 && Header->build <= 163))
    {
        if(type == 8) return wtNOWARP;
        if(type == 9) return wtWHISTLE;
    }
    return type;
}

int readmapscreen(PACKFILE *f, zquestheader *Header, mapscr *temp_mapscr, zcmap *temp_map, word version)
{
    byte tempbyte, padding;
    int extras, secretcombos;
    
    if(!p_getc(&(temp_mapscr->valid),f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&(temp_mapscr->guy),f,true))
    {
        return qe_invalid;
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<146)))
    {
        if(!p_getc(&tempbyte,f,true))
        {
            return qe_invalid;
        }
        
        temp_mapscr->str=tempbyte;
    }
    else
    {
        if(!p_igetw(&(temp_mapscr->str),f,true))
        {
            return qe_invalid;
        }
    }
    
    if(!p_getc(&(temp_mapscr->room),f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&(temp_mapscr->item),f,true))
    {
        return qe_invalid;
    }
    
    if(Header->zelda_version < 0x211 || (Header->zelda_version == 0x211 && Header->build < 14))
    {
        temp_mapscr->hasitem = (temp_mapscr->item != 0) ? 1 : 0;
    }
    else
    {
        if(!p_getc(&(temp_mapscr->hasitem),f,true))
            return qe_invalid;
    }
    
    if((Header->zelda_version < 0x192)||
            ((Header->zelda_version == 0x192)&&(Header->build<154)))
    {
        if(!p_getc(&tempbyte,f,true))
        {
            return qe_invalid;
        }
    }
    
    if(!p_getc(&(temp_mapscr->tilewarptype[0]),f,true))
    {
        return qe_invalid;
    }
    temp_mapscr->tilewarptype[0] = renumber_old_warp_type(Header, temp_mapscr->tilewarptype[0]);

    if(Header->zelda_version < 0x193)
    {
        if(!p_getc(&tempbyte,f,true))
        {
            return qe_invalid;
        }
    }
    
    if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>7)))
    {
        for(int i=1; i<4; i++)
        {
            if(!p_getc(&(temp_mapscr->tilewarptype[i]),f,true))
            {
                return qe_invalid;
            }
        }
    }
    else
    {
        temp_mapscr->tilewarptype[1]=0;
        temp_mapscr->tilewarptype[2]=0;
        temp_mapscr->tilewarptype[3]=0;
    }
    
    if((Header->zelda_version > 0x192)||((Header->zelda_version == 0x192)&&(Header->build>153)))
    {
        if(!p_igetw(&(temp_mapscr->door_combo_set),f,true))
        {
            return qe_invalid;
        }
    }
    
    if(!p_getc(&(temp_mapscr->warpreturnx[0]),f,true))
    {
        return qe_invalid;
    }
    
    temp_mapscr->warpreturnx[1]=0;
    temp_mapscr->warpreturnx[2]=0;
    temp_mapscr->warpreturnx[3]=0;
    
    if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>7)))
    {
        for(int i=1; i<4; i++)
        {
            if(!p_getc(&(temp_mapscr->warpreturnx[i]),f,true))
            {
                return qe_invalid;
            }
        }
    }
    
    if(!p_getc(&(temp_mapscr->warpreturny[0]),f,true))
    {
        return qe_invalid;
    }
    
    temp_mapscr->warpreturny[1]=0;
    temp_mapscr->warpreturny[2]=0;
    temp_mapscr->warpreturny[3]=0;
    
    if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>7)))
    {
        for(int i=1; i<4; i++)
        {
            if(!p_getc(&(temp_mapscr->warpreturny[i]),f,true))
            {
                return qe_invalid;
            }
        }
        
        if(version>=18)
        {
            if(!p_igetw(&temp_mapscr->warpreturnc,f,true))
            {
                return qe_invalid;
            }
        }
        else
        {
            byte temp;
            
            if(!p_getc(&temp,f,true))
            {
                return qe_invalid;
            }
            
            temp_mapscr->warpreturnc=temp<<8|temp;
        }
    }
    
    if(!p_getc(&(temp_mapscr->stairx),f,true))
    
    {
        return qe_invalid;
    }
    
    if(!p_getc(&(temp_mapscr->stairy),f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&(temp_mapscr->itemx),f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&(temp_mapscr->itemy),f,true))
    {
        return qe_invalid;
    }
    
    if(version > 15) // February 2009
    {
        if(!p_igetw(&(temp_mapscr->color),f,true))
        {
            return qe_invalid;
        }
    }
    else
    {
        if(!p_getc(& tempbyte,f,true))
        {
            return qe_invalid;
        }
        
        temp_mapscr->color = (word) tempbyte;
    }
    
    if(!p_getc(&(temp_mapscr->enemyflags),f,true))
    {
        return qe_invalid;
    }
    
    for(int k=0; k<4; k++)
    {
        if(!p_getc(&(temp_mapscr->door[k]),f,true))
        {
            return qe_invalid;
            
        }
    }
    
    if(version <= 11)
    {
        if(!p_getc(&(tempbyte),f,true))
        {
            return qe_invalid;
        }
        
        temp_mapscr->tilewarpdmap[0]=(word)tempbyte;
        
        if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>7)))
        {
            for(int i=1; i<4; i++)
            {
                if(!p_getc(&(tempbyte),f,true))
                {
                    return qe_invalid;
                }
                
                temp_mapscr->tilewarpdmap[i]=(word)tempbyte;
            }
        }
        else
        {
            temp_mapscr->tilewarpdmap[1]=0;
            temp_mapscr->tilewarpdmap[2]=0;
            temp_mapscr->tilewarpdmap[3]=0;
        }
    }
    else
    {
        for(int i=0; i<4; i++)
        {
            if(!p_igetw(&(temp_mapscr->tilewarpdmap[i]),f,true))
            {
                return qe_invalid;
            }
        }
    }
    
    if(!p_getc(&(temp_mapscr->tilewarpscr[0]),f,true))
    {
        return qe_invalid;
    }
    
    if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>7)))
    {
        for(int i=1; i<4; i++)
        {
            if(!p_getc(&(temp_mapscr->tilewarpscr[i]),f,true))
            {
                return qe_invalid;
            }
        }
    }
    else
    {
        temp_mapscr->tilewarpscr[1]=0;
        temp_mapscr->tilewarpscr[2]=0;
        temp_mapscr->tilewarpscr[3]=0;
    }
    
    if(version >= 15)
    {
        if(!p_getc(&(temp_mapscr->tilewarpoverlayflags),f,true))
        {
            return qe_invalid;
        }
    }
    else
    {
        temp_mapscr->tilewarpoverlayflags=0;
    }
    
    if(!p_getc(&(temp_mapscr->exitdir),f,true))
    {
        return qe_invalid;
    }
    
    if(Header->zelda_version < 0x193)
    {
        if(!p_getc(&tempbyte,f,true))
        {
            return qe_invalid;
        }
        
    }
    
    if((Header->zelda_version == 0x192)&&(Header->build>145)&&(Header->build<154))
    {
        if(!p_getc(&padding,f,true))
        {
            return qe_invalid;
        }
    }
    
    for(int k=0; k<10; k++)
    {
        /*
            if (!temp_mapscr->enemy[k])
            {
              continue;
            }
        */
        if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<10)))
        {
            if(!p_getc(&tempbyte,f,true))
            {
                return qe_invalid;
            }
            
            temp_mapscr->enemy[k]=tempbyte;
        }
        else
        {
            if(!p_igetw(&(temp_mapscr->enemy[k]),f,true))
            {
                return qe_invalid;
            }
        }
        
        if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<108)))
        {
            //using enumerations here is dangerous
            //very easy to break old quests -DD
            if(temp_mapscr->enemy[k]>=57)  //old eGOHMA1
            {
                temp_mapscr->enemy[k]+=5;
            }
            else if(temp_mapscr->enemy[k]>=52)  //old eGLEEOK2
            {
                temp_mapscr->enemy[k]+=1;
            }
        }
        
        if(version < 9)
        {
            if(temp_mapscr->enemy[k]>0)
            {
                temp_mapscr->enemy[k]+=10;
            }
        }
    }
    
    if(!p_getc(&(temp_mapscr->pattern),f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&(temp_mapscr->sidewarptype[0]),f,true))
    {
        return qe_invalid;
    }
    temp_mapscr->sidewarptype[0] = renumber_old_warp_type(Header, temp_mapscr->sidewarptype[0]);

    if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>7)))
    {
        for(int i=1; i<4; i++)
        {
            if(!p_getc(&(temp_mapscr->sidewarptype[i]),f,true))
            {
                return qe_invalid;
            }
        }
    }
    else
    {
        temp_mapscr->sidewarptype[1]=0;
        temp_mapscr->sidewarptype[2]=0;
        temp_mapscr->sidewarptype[3]=0;
    }
    
    if(version >= 15)
    {
        if(!p_getc(&(temp_mapscr->sidewarpoverlayflags),f,true))
        {
            return qe_invalid;
        }
    }
    else
    {
        temp_mapscr->sidewarpoverlayflags=0;
    }
    
    if(!p_getc(&(temp_mapscr->warparrivalx),f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&(temp_mapscr->warparrivaly),f,true))
    {
        return qe_invalid;
    }
    
    for(int k=0; k<4; k++)
    {
        if(!p_getc(&(temp_mapscr->path[k]),f,true))
        {
            return qe_invalid;
        }
    }
    
    if(!p_getc(&(temp_mapscr->sidewarpscr[0]),f,true))
    {
        return qe_invalid;
    }
    
    if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>7)))
    {
        for(int i=1; i<4; i++)
        {
            if(!p_getc(&(temp_mapscr->sidewarpscr[i]),f,true))
            {
                return qe_invalid;
            }
        }
    }
    else
    {
        temp_mapscr->sidewarpscr[1]=0;
        temp_mapscr->sidewarpscr[2]=0;
        temp_mapscr->sidewarpscr[3]=0;
    }
    
    if(version <= 11)
    {
        if(!p_getc(&(tempbyte),f,true))
        {
            return qe_invalid;
        }
        
        temp_mapscr->sidewarpdmap[0]=(word)tempbyte;
        
        if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>7)))
        {
            for(int i=1; i<4; i++)
            {
                if(!p_getc(&(tempbyte),f,true))
                {
                    return qe_invalid;
                }
                
                temp_mapscr->sidewarpdmap[i]=(word)tempbyte;
            }
        }
        else
        {
            temp_mapscr->sidewarpdmap[1]=0;
            temp_mapscr->sidewarpdmap[2]=0;
            temp_mapscr->sidewarpdmap[3]=0;
        }
    }
    else
    {
        for(int i=0; i<4; i++)
        {
            if(!p_igetw(&(temp_mapscr->sidewarpdmap[i]),f,true))
            {
                return qe_invalid;
            }
        }
    }
    
    if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>7)))
    {
        if(!p_getc(&(temp_mapscr->sidewarpindex),f,true))
        {
            return qe_invalid;
        }
    }
    else temp_mapscr->sidewarpindex = 0;
    
    if(!p_igetw(&(temp_mapscr->undercombo),f,true))
    {
        return qe_invalid;
    }
    
    if(Header->zelda_version < 0x193)
    {
        if(!p_getc(&(temp_mapscr->old_cpage),f,true))
        {
            return qe_invalid;
        }
    }
    
    if(!p_getc(&(temp_mapscr->undercset),f,true))                //recalculated for older quests
    {
        return qe_invalid;
    }
    
    if(!p_igetw(&(temp_mapscr->catchall),f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&(temp_mapscr->flags),f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&(temp_mapscr->flags2),f,true))
    {
        return qe_invalid;
    }
    
    if(!p_getc(&(temp_mapscr->flags3),f,true))
    {
        return qe_invalid;
    }
    
    if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>1)))
        //if (version>2)
    {
        if(!p_getc(&(temp_mapscr->flags4),f,true))
        {
            return qe_invalid;
        }
    }
    
    if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>7)))
    {
        if(!p_getc(&(temp_mapscr->flags5),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&(temp_mapscr->noreset),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&(temp_mapscr->nocarry),f,true))
        {
            return qe_invalid;
        }
        
        if(temp_mapscr->flags5&32)
        {
            temp_mapscr->flags5 &= ~32;
            temp_mapscr->noreset |= 48;
        }
        
        if(version<8)
        {
            if(temp_mapscr->noreset&1)
            {
                temp_mapscr->noreset|=8192;
            }
            
            if(temp_mapscr->nocarry&1)
            {
                temp_mapscr->nocarry|=8192;
                temp_mapscr->nocarry&=~1;
            }
        }
    }
    else
    {
        temp_mapscr->flags5 = 0;
        temp_mapscr->noreset = 0;
        temp_mapscr->nocarry = 0;
    }
    
    if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>9)))
    {
        if(!p_getc(&(temp_mapscr->flags6),f,true))
        {
            return qe_invalid;
        }
    }
    
    if(version>5)
    {
        if(!p_getc(&(temp_mapscr->flags7),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_mapscr->flags8),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_mapscr->flags9),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_mapscr->flags10),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_mapscr->csensitive),f,true))
        {
            return qe_invalid;
        }
    }
    else
    {
        temp_mapscr->csensitive=1;
    }
    
    if(version<14) // August 2007: screen SFX added
    {
        if(temp_mapscr->flags&8) //fROAR
        {
            temp_mapscr->bosssfx=
                (temp_mapscr->flags3&2) ? WAV_DODONGO :  // fDODONGO
                (temp_mapscr->flags2&32) ? WAV_VADER : // fVADER
                WAV_ROAR;
        }
        
        if(temp_mapscr->flags&128) //fSEA
        {
            temp_mapscr->oceansfx=WAV_SEA;
        }
        
        if(!(temp_mapscr->flags3&64)) //fNOSECRETSOUND
        {
            temp_mapscr->secretsfx=WAV_SECRET;
        }
        
        temp_mapscr->flags3 &= ~66; //64|2
        temp_mapscr->flags2 &= ~32;
        temp_mapscr->flags &= ~136; // 128|8
    }
    else
    {
        if(!p_getc(&(temp_mapscr->oceansfx),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_mapscr->bosssfx),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_mapscr->secretsfx),f,true))
        {
            return qe_invalid;
        }
    }
    
    if(version<15) // October 2007: another SFX
    {
        temp_mapscr->holdupsfx=WAV_PICKUP;
    }
    else
    {
        if(!p_getc(&(temp_mapscr->holdupsfx),f,true))
        {
            return qe_invalid;
        }
    }
    
    
    if((Header->zelda_version > 0x192)||((Header->zelda_version == 0x192)&&(Header->build>97)))
    {
        for(int k=0; k<6; k++)
        {
            if(!p_getc(&(temp_mapscr->layermap[k]),f,true))
            {
                return qe_invalid;
            }
        }
        
        for(int k=0; k<6; k++)
        {
            if(!p_getc(&(temp_mapscr->layerscreen[k]),f,true))
            {
                return qe_invalid;
            }
        }
    }
    else if((Header->zelda_version == 0x192)&&(Header->build>23)&&(Header->build<98))
    {
        if(!p_getc(&(temp_mapscr->layermap[2]),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_mapscr->layerscreen[2]),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_mapscr->layermap[4]),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_mapscr->layerscreen[4]),f,true))
        
        {
            return qe_invalid;
        }
    }
    
    if((Header->zelda_version == 0x192)&&(Header->build>149))
    {
        for(int k=0; k<6; k++)
        {
            if(!p_getc(&tempbyte,f,true))                          //layerxsize
            {
                return qe_invalid;
            }
        }
        
        for(int k=0; k<6; k++)
        {
            if(!p_getc(&tempbyte,f,true))                          //layerxspeed
            {
                return qe_invalid;
            }
        }
        
        for(int k=0; k<6; k++)
        {
            if(!p_getc(&tempbyte,f,true))                          //layerxdelay
            {
                return qe_invalid;
            }
        }
        
        for(int k=0; k<6; k++)
        {
            if(!p_getc(&tempbyte,f,true))                          //layerysize
            {
                return qe_invalid;
            }
        }
        
        for(int k=0; k<6; k++)
        {
            if(!p_getc(&tempbyte,f,true))                          //layeryspeed
            {
                return qe_invalid;
            }
        }
        
        for(int k=0; k<6; k++)
        {
            if(!p_getc(&tempbyte,f,true))                          //layerydelay
            {
                return qe_invalid;
            }
        }
    }
    
    if((Header->zelda_version > 0x192)||((Header->zelda_version == 0x192)&&(Header->build>149)))
    {
        for(int k=0; k<6; k++)
        {
            if(!p_getc(&(temp_mapscr->layeropacity[k]),f,true))
            {
                return qe_invalid;
            }
        }
    }
    
    if((Header->zelda_version > 0x192)||((Header->zelda_version == 0x192)&&(Header->build>153)))
    {
        if((Header->zelda_version == 0x192)&&(Header->build>153))
        {
            if(!p_getc(&padding,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(!p_igetw(&(temp_mapscr->timedwarptics),f,true))
        {
            return qe_invalid;
        }
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<24)))
    {
        extras=15;
    }
    else if(((Header->zelda_version == 0x192)&&(Header->build<98)))
    {
        extras=11;
    }
    else if((Header->zelda_version == 0x192)&&(Header->build<150))
    {
        extras=32;
    }
    else if((Header->zelda_version == 0x192)&&(Header->build<154))
    {
        extras=64;
    }
    else if(Header->zelda_version < 0x193)
    {
        extras=62;
    }
    else
    
    {
        extras=0;
    }
    
    for(int k=0; k<extras; k++)
    {
        if(!p_getc(&tempbyte,f,true))                            //extra[k]
        {
            return qe_invalid;
        }
    }
    
    if((Header->zelda_version > 0x211)||((Header->zelda_version == 0x211)&&(Header->build>2)))
        //if (version>3)
    {
        if(!p_getc(&(temp_mapscr->nextmap),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&(temp_mapscr->nextscr),f,true))
        {
            return qe_invalid;
        }
    }
    else
    {
        temp_mapscr->nextmap=0;
        temp_mapscr->nextscr=0;
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<137)))
    {
        secretcombos=20;
    }
    else if((Header->zelda_version == 0x192)&&(Header->build<154))
    {
        secretcombos=256;
    }
    else
    {
        secretcombos=128;
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<154)))
    {
        for(int k=0; k<secretcombos; k++)
        {
            if(!p_getc(&tempbyte,f,true))
            {
                return qe_invalid;
            }
            
            if(k<128)
            {
                temp_mapscr->secretcombo[k]=tempbyte;
            }
        }
    }
    else
    {
        for(int k=0; k<128; k++)
        {
            if(!p_igetw(&(temp_mapscr->secretcombo[k]),f,true))
            {
                return qe_invalid;
            }
            
        }
    }
    
    if((Header->zelda_version > 0x192)||((Header->zelda_version == 0x192)&&(Header->build>153)))
    {
        for(int k=0; k<128; k++)
        {
            if(!p_getc(&(temp_mapscr->secretcset[k]),f,true))
            {
                return qe_invalid;
            }
        }
        
        for(int k=0; k<128; k++)
        {
            if(!p_getc(&(temp_mapscr->secretflag[k]),f,true))
            {
                return qe_invalid;
            }
        }
    }
    
    if((Header->zelda_version == 0x192)&&(Header->build>97)&&(Header->build<154))
    {
        if(!p_getc(&padding,f,true))
        {
            return qe_invalid;
        }
    }
    
    const int _mapsSize = (temp_map->tileWidth*temp_map->tileHeight);
    
    temp_mapscr->data.resize(_mapsSize, 0);
    temp_mapscr->sflag.resize(_mapsSize, 0);
    temp_mapscr->cset.resize(_mapsSize, 0);
    
    for(int k=0; k<(temp_map->tileWidth*temp_map->tileHeight); k++)
    {
        if(!p_igetw(&(temp_mapscr->data[k]),f,true))
        {
            return qe_invalid;
        }
    }
    
    if((Header->zelda_version == 0x192)&&(Header->build>20)&&(Header->build<24))
    {
        if(!p_getc(&padding,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&padding,f,true))
        {
            return qe_invalid;
        }
    }
    
    if((Header->zelda_version > 0x192)||((Header->zelda_version == 0x192)&&(Header->build>20)))
    {
        for(int k=0; k<(temp_map->tileWidth*temp_map->tileHeight); k++)
        {
            if(!p_getc(&(temp_mapscr->sflag[k]),f,true))
            {
                return qe_invalid;
            }
            
            if((Header->zelda_version == 0x192)&&(Header->build<24))
            {
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
            }
        }
    }
    
    if((Header->zelda_version > 0x192)||((Header->zelda_version == 0x192)&&(Header->build>97)))
    {
        for(int k=0; k<(temp_map->tileWidth*temp_map->tileHeight); k++)
        {
        
            if(!p_getc(&(temp_mapscr->cset[k]),f,true))
            {
                return qe_invalid;
            }
        }
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<154)))
    {
        temp_mapscr->undercset=(temp_mapscr->undercombo>>8)&7;
        temp_mapscr->undercombo=(temp_mapscr->undercombo&0xFF)+(temp_mapscr->old_cpage<<8);
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<137)))
    {
        temp_mapscr->secretcombo[sSBOMB]=temp_mapscr->secretcombo[sBOMB];
        temp_mapscr->secretcombo[sRCANDLE]=temp_mapscr->secretcombo[sBCANDLE];
        temp_mapscr->secretcombo[sWANDFIRE]=temp_mapscr->secretcombo[sBCANDLE];
        temp_mapscr->secretcombo[sDINSFIRE]=temp_mapscr->secretcombo[sBCANDLE];
        temp_mapscr->secretcombo[sSARROW]=temp_mapscr->secretcombo[sARROW];
        temp_mapscr->secretcombo[sGARROW]=temp_mapscr->secretcombo[sARROW];
    }
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<154)))
    {
        for(int k=0; k<(temp_map->tileWidth*temp_map->tileHeight); k++)
        {
            if((Header->zelda_version == 0x192)&&(Header->build>149))
            {
                if((Header->zelda_version == 0x192)&&(Header->build!=153))
                {
                    temp_mapscr->cset[k]=((temp_mapscr->data[k]>>8)&7);
                }
            }
            else
            {
                if((Header->zelda_version < 0x192)||
                        ((Header->zelda_version == 0x192)&&(Header->build<21)))
                {
                    temp_mapscr->sflag[k]=(temp_mapscr->data[k]>>11);
                }
                
                temp_mapscr->cset[k]=((temp_mapscr->data[k]>>8)&7);
            }
            
            temp_mapscr->data[k]=(temp_mapscr->data[k]&0xFF)+(temp_mapscr->old_cpage<<8);
        }
    }
    
    /*if(version>12)
    {
      if(!p_getc(&(temp_mapscr->scrWidth),f,true))
      {
        return qe_invalid;
      }
    if(!p_getc(&(temp_mapscr->scrHeight),f,true))
      {
        return qe_invalid;
      }
    }*/
    
    if(version>4)
    {
        if(!p_igetw(&(temp_mapscr->screen_midi),f,true))
        {
            return qe_invalid;
        }
    }
    else
    {
        temp_mapscr->screen_midi = -1;
    }
    
    if(version>=17)
    {
        if(!p_getc(&(temp_mapscr->lens_layer),f,true))
        {
            return qe_invalid;
        }
    }
    else
    {
        temp_mapscr->lens_layer = llNORMAL;
    }
    
    if(version>6)
    {
        if(!p_igetl(&(temp_mapscr->numff),f,true))
        {
            return qe_invalid;
        }
        
        int m;
        float tempfloat;
        
        for(m=0; m<MAXFFCS; m++)
        {
            if((temp_mapscr->numff>>m)&1)
            {
                if(!p_igetw(&(temp_mapscr->ffdata[m]),f,true))
                {
                    return qe_invalid;
                }
                
                if(!p_getc(&(temp_mapscr->ffcset[m]),f,true))
                {
                    return qe_invalid;
                }
                
                if(!p_igetw(&(temp_mapscr->ffdelay[m]),f,true))
                {
                    return qe_invalid;
                }
                
                if(version < 9)
                {
                    if(!p_igetf(&tempfloat,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    temp_mapscr->ffx[m]=int(tempfloat*10000);
                    
                    if(!p_igetf(&tempfloat,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    temp_mapscr->ffy[m]=int(tempfloat*10000);
                    
                    if(!p_igetf(&tempfloat,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    temp_mapscr->ffxdelta[m]=int(tempfloat*10000);
                    
                    if(!p_igetf(&tempfloat,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    temp_mapscr->ffydelta[m]=int(tempfloat*10000);
                    
                    if(!p_igetf(&tempfloat,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    temp_mapscr->ffxdelta2[m]=int(tempfloat*10000);
                    
                    if(!p_igetf(&tempfloat,f,true))
                    {
                        return qe_invalid;
                    }
                    
                    temp_mapscr->ffydelta2[m]=int(tempfloat*10000);
                }
                else
                {
                    if(!p_igetl(&(temp_mapscr->ffx[m]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->ffy[m]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->ffxdelta[m]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->ffydelta[m]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->ffxdelta2[m]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->ffydelta2[m]),f,true))
                    {
                        return qe_invalid;
                    }
                }
                
                if(!p_getc(&(temp_mapscr->fflink[m]),f,true))
                {
                    return qe_invalid;
                }
                
                if(version>7)
                {
                    if(!p_getc(&(temp_mapscr->ffwidth[m]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_getc(&(temp_mapscr->ffheight[m]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->ffflags[m]),f,true))
                    {
                        return qe_invalid;
                    }
                }
                else
                {
                    temp_mapscr->ffwidth[m]=15;
                    temp_mapscr->ffheight[m]=15;
                    temp_mapscr->ffflags[m]=0;
                }
                
                if(Header->zelda_version == 0x211 || (Header->zelda_version == 0x250 && Header->build<20))
                {
                    temp_mapscr->ffflags[m]|=ffIGNOREHOLDUP;
                }
                
                if(version>9)
                {
                    if(!p_igetw(&(temp_mapscr->ffscript[m]),f,true))
                    {
                        return qe_invalid;
                    }
                }
                else
                {
                    temp_mapscr->ffscript[m]=0;
                }
                
                if(version>10)
                {
                    if(!p_igetl(&(temp_mapscr->initd[m][0]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->initd[m][1]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->initd[m][2]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->initd[m][3]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->initd[m][4]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->initd[m][5]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->initd[m][6]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_igetl(&(temp_mapscr->initd[m][7]),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    if(!p_getc(&(tempbyte),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    temp_mapscr->inita[m][0]=tempbyte*10000;
                    
                    if(!p_getc(&(tempbyte),f,true))
                    {
                        return qe_invalid;
                    }
                    
                    temp_mapscr->inita[m][1]=tempbyte*10000;
                }
                else
                {
                    temp_mapscr->inita[m][0] = 10000;
                    temp_mapscr->inita[m][1] = 10000;
                }
                
                temp_mapscr->initialized[m] = false;
                
                if(version <= 11)
                {
                    fixffcs=true;
                }
            }
            else
            {
                temp_mapscr->ffdata[m]=0;
                temp_mapscr->ffcset[m]=0;
                temp_mapscr->ffdelay[m]=0;
                temp_mapscr->ffx[m]=0;
                temp_mapscr->ffy[m]=0;
                temp_mapscr->ffxdelta[m]=0;
                temp_mapscr->ffydelta[m]=0;
                temp_mapscr->ffxdelta2[m]=0;
                temp_mapscr->ffydelta2[m]=0;
                temp_mapscr->ffdata[m]=0;
                temp_mapscr->ffwidth[m]=15;
                temp_mapscr->ffheight[m]=15;
                temp_mapscr->ffflags[m]=0;
                temp_mapscr->ffscript[m]=0;
                //temp_mapscr->a[m][0] = 10000;
                //temp_mapscr->a[m][1] = 10000;
                temp_mapscr->initialized[m] = false;
            }
        }
    }
    
    //add in the new whistle flags
    if(version<13)
    {
        if(temp_mapscr->flags & fWHISTLE)
        {
            temp_mapscr->flags7 |= (fWHISTLEPAL | fWHISTLEWATER);
        }
    }
    
    for(int m=0; m<MAXFFCS; m++)
    {
        // ffcScriptData used to be part of mapscr, and this was handled just above
        ffcScriptData[m].a[0] = 10000;
        ffcScriptData[m].a[1] = 10000;
    }
    
    //Dodongos in 2.10 used the boss roar, not the dodongo sound. -Z
    //May be any version before 2.11. -Z
    /* --not the roar, the HIT SFX
    if ( Header->zelda_version <= 0x210 ) 
    {
	if ( temp_mapscr->bosssfx == WAV_DODONGO ) 
	{
		temp_mapscr->bosssfx = WAV_ROAR;
	}
    }
    */
    
    return 0;
}



int readmaps(PACKFILE *f, zquestheader *Header, bool keepdata)
{

    int scr=0;
    
    word version=0;
    dword dummy;
    int screens_to_read;
    
    mapscr temp_mapscr;
    zcmap temp_map;
    word temp_map_count;
    dword section_size;
    
    if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<137)))
    {
        screens_to_read=MAPSCRS192b136;
    }
    else
    {
        screens_to_read=MAPSCRS;
    }
    
    if(Header->zelda_version > 0x192)
    {
        //section version info
        if(!p_igetw(&version,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("Maps version %d\n", version);
        if(!p_igetw(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&section_size,f,true))
        {
            return qe_invalid;
        }
        
        //finally...  section data
        if(!p_igetw(&temp_map_count,f,true))
        {
            return 5;
        }
    }
    else
    {
        temp_map_count=map_count;
    }
    
    
    if(keepdata)
    {
        const int _mapsSize = MAPSCRS*temp_map_count;
        TheMaps.resize(_mapsSize);
        
        for(int i(0); i<_mapsSize; i++)
            TheMaps[i].zero_memory();
        
        // Used to be done for each screen
        for(int i=0; i<32; i++)
        {
            ffcScriptData[i].a[0] = 10000;
            ffcScriptData[i].a[1] = 10000;
        }
        
        memset(ZCMaps, 0, sizeof(zcmap)*MAXMAPS2);
    }
    
    temp_mapscr.zero_memory();
    
    for(int i=0; i<temp_map_count && i<MAXMAPS2; i++)
    {
        memset(&temp_map, 0, sizeof(zcmap));
        /*if(version>12)
        {
            if(!p_getc(&(temp_map.tileWidth),f,true))
            {
              return qe_invalid;
            }
          if(!p_getc(&(temp_map.tileHeight),f,true))
            {
              return qe_invalid;
            }
          if(!p_igetw(&(temp_map.subaWidth),f,true))
            {
              return qe_invalid;
            }
          if(!p_igetw(&(temp_map.subaHeight),f,true))
            {
              return qe_invalid;
            }
          if(!p_igetw(&(temp_map.subpWidth),f,true))
            {
              return qe_invalid;
            }
          if(!p_igetw(&(temp_map.subpHeight),f,true))
            {
              return qe_invalid;
            }
          if(!p_igetw(&(temp_map.scrResWidth),f,true))
            {
              return qe_invalid;
            }
          if(!p_igetw(&(temp_map.scrResHeight),f,true))
            {
              return qe_invalid;
            }
          if(!p_igetw(&(temp_map.viewWidth),f,true))
            {
              return qe_invalid;
            }
          if(!p_igetw(&(temp_map.viewHeight),f,true))
            {
              return qe_invalid;
            }
          if(!p_igetw(&(temp_map.viewX),f,true))
            {
              return qe_invalid;
            }
          if(!p_igetw(&(temp_map.viewY),f,true))
            {
              return qe_invalid;
            }
          if(!p_getc(&(temp_map.subaTrans),f,true))
            {
              return qe_invalid;
            }
          if(!p_getc(&(temp_map.subpTrans),f,true))
            {
              return qe_invalid;
            }
        }
        else
        {*/
        temp_map.scrResWidth = 256;
        temp_map.scrResHeight = 224;
        temp_map.tileWidth = 16;
        temp_map.tileHeight = 11;
        temp_map.viewWidth = 256;
        temp_map.viewHeight = 176;
        temp_map.viewX = 0;
        temp_map.viewY = 64;
        temp_map.subaWidth = 256;
        temp_map.subaHeight = 168;
        temp_map.subaTrans = false;
        temp_map.subpWidth = 256;
        temp_map.subpHeight = 56;
        temp_map.subpTrans = false;
        
        //}
        for(int j=0; j<screens_to_read; j++)
        {
            scr=i*MAPSCRS+j;
            clear_screen(&temp_mapscr);
            readmapscreen(f, Header, &temp_mapscr, &temp_map, version);

            if(keepdata==true)
            {

//		delete_theMaps_data( scr );
                TheMaps[scr] = temp_mapscr;

            }
        }
        
        if(keepdata==true)
        {
            map_count = temp_map_count;
            
            if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<137)))
            {
                int index = (i*MAPSCRS+132);
                //.....hmmm. todo: test this. >_>
                
//		delete_theMaps_data(index);
                TheMaps[index]=TheMaps[index-1];
                
                const int _mapsSize = (temp_map.tileWidth)*(temp_map.tileHeight);
                
                //err...what? @_@
                TheMaps[index].data.resize(_mapsSize, 0);
                TheMaps[index].sflag.resize(_mapsSize, 0);
                TheMaps[index].cset.resize(_mapsSize, 0);
                
                TheMaps[i*MAPSCRS+132].data = TheMaps[i*MAPSCRS+131].data;
                TheMaps[i*MAPSCRS+132].sflag = TheMaps[i*MAPSCRS+131].sflag;
                TheMaps[i*MAPSCRS+132].cset = TheMaps[i*MAPSCRS+131].cset;
                
                for(int j=133; j<MAPSCRS; j++)
                {
                    scr=i*MAPSCRS+j;
                    
                    TheMaps[scr].zero_memory();
                    TheMaps[scr].valid = mVERSION;
                    TheMaps[scr].screen_midi = -1;
                    TheMaps[scr].csensitive = 1;
                }
            }
            
            if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<154)))
            {
                for(int j=0; j<MAPSCRS; j++)
                {
                    scr=i*MAPSCRS+j;
                    TheMaps[scr].door_combo_set=MakeDoors(i, j);
                    
                    for(int k=0; k<128; k++)
                    {
                        TheMaps[scr].secretcset[k]=tcmbcset2(i, TheMaps[scr].secretcombo[k]);
                        TheMaps[scr].secretflag[k]=tcmbflag2(i, TheMaps[scr].secretcombo[k]);
                        TheMaps[scr].secretcombo[k]=tcmbdat2(i, j, TheMaps[scr].secretcombo[k]);
                    }
                }
            }
        }
        
        if(keepdata==true)
        {
            memcpy(&ZCMaps[i], &temp_map, sizeof(zcmap));
        }
    }
    
    clear_screen(&temp_mapscr);
    return 0;
}


int readcombos(PACKFILE *f, zquestheader *Header, word version, word build, word start_combo, word max_combos, bool keepdata)
{
    //these are here to bypass compiler warnings about unused arguments
    Header=Header;
    
    reset_combo_animations();
    reset_combo_animations2();
    
    init_combo_classes();
    
    // combos
    word combos_used=0;
    int dummy;
    byte padding;
    newcombo temp_combo;
    word section_version=0;
    word section_cversion=0;
    
    if(keepdata==true)
    {
        memset(combobuf+start_combo,0,sizeof(newcombo)*max_combos);
    }
    
    if(version > 0x192)
    {
        //section version info
        if(!p_igetw(&section_version,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("Combos version %d\n", section_version);
        if(!p_igetw(&section_cversion,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&dummy,f,true))
        {
            return qe_invalid;
        }
    }
    
    if(version < 0x174)
    {
        combos_used=1024;
    }
    else if(version < 0x191)
    {
        combos_used=2048;
    }
    else
    {
        if(!p_igetw(&combos_used,f,true))
        {
            return qe_invalid;
        }
    }
    
    //finally...  section data
    for(int i=0; i<combos_used; i++)
    {
        memset(&temp_combo,0,sizeof(temp_combo));
        
        if(!p_igetw_tile(&temp_combo.tile,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_combo.flip,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_combo.walk,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_combo.type,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_combo.csets,f,true))
        {
            return qe_invalid;
        }
        
        if(version < 0x193)
        {
            if(!p_getc(&padding,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&padding,f,true))
            {
                return qe_invalid;
            }
            
            if(version < 0x192)
            {
                if(version == 0x191)
                {
                    for(int tmpcounter=0; tmpcounter<16; tmpcounter++)
                    {
                        if(!p_getc(&padding,f,true))
                        {
                            return qe_invalid;
                        }
                    }
                }
                
                if(keepdata==true)
                {
                    memcpy(&combobuf[i], &temp_combo, sizeof(temp_combo));
                }
                
                continue;
            }
        }
        
        if(!p_getc(&temp_combo.frames,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_combo.speed,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&temp_combo.nextcombo,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_combo.nextcset,f,true))
        {
            return qe_invalid;
        }
        
        //Base flag
        if(section_version>=3)
        {
            if(!p_getc(&temp_combo.flag,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(section_version>=4)
        {
            if(!p_getc(&temp_combo.skipanim,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_combo.nexttimer,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(section_version>=5)
        {
            if(!p_getc(&temp_combo.skipanimy,f,true))
            {
                return qe_invalid;
            }
        }
        
        if(section_version>=6)
        {
            if(!p_getc(&temp_combo.animflags,f,true))
            {
                return qe_invalid;
            }
            
            if(section_version == 6)
                temp_combo.animflags = temp_combo.animflags ? AF_FRESH : 0;
        }
        
        if(version < 0x193)
        {
            for(int q=0; q<11; q++)
            {
                if(!p_getc(&dummy,f,true))
                {
                    return qe_invalid;
                }
            }
        }
        
        //Goriya tiles were flipped around in 2.11 build 7. Compensate for the flip here. -DD
        if((version < 0x211)||((version == 0x211)&&(build<7)))
        {
            if(!get_bit(quest_rules,qr_NEWENEMYTILES))
            {
                switch(temp_combo.tile)
                {
                case 130:
                    temp_combo.tile = 132;
                    break;
                    
                case 131:
                    temp_combo.tile = 133;
                    break;
                    
                case 132:
                    temp_combo.tile = 130;
                    break;
                    
                case 133:
                    temp_combo.tile = 131;
                    break;
                }
            }
        }
        
        if(keepdata==true && i>=start_combo)
        {
            memcpy(&combobuf[i], &temp_combo, sizeof(temp_combo));
        }
    }
    
    if(keepdata==true)
    {
        if((version < 0x192)|| ((version == 0x192)&&(build<185)))
        {
            for(int tmpcounter=0; tmpcounter<MAXCOMBOS; tmpcounter++)
            {
                if(combobuf[tmpcounter].type==cHOOKSHOTONLY)
                {
                    combobuf[tmpcounter].type=cLADDERHOOKSHOT;
                }
            }
        }
        
        //June 3 2012; ladder only is broken in 2.10 and allows the hookshot also. -Gleeok
        if(version == 0x210 && !is_zquest())
        {
            for(int tmpcounter=0; tmpcounter<MAXCOMBOS; tmpcounter++)
                if(combobuf[tmpcounter].type == cLADDERONLY)
                    combobuf[tmpcounter].type = cLADDERHOOKSHOT;
        }
        
        if(section_version<7)
        {
            for(int tmpcounter=0; tmpcounter<MAXCOMBOS; tmpcounter++)
            {
                switch(combobuf[tmpcounter].type)
                {
                case cSLASH:
                    combobuf[tmpcounter].type=cSLASHTOUCHY;
                    break;
                    
                case cSLASHITEM:
                    combobuf[tmpcounter].type=cSLASHITEMTOUCHY;
                    break;
                    
                case cBUSH:
                    combobuf[tmpcounter].type=cBUSHTOUCHY;
                    break;
                    
                case cFLOWERS:
                    combobuf[tmpcounter].type=cFLOWERSTOUCHY;
                    break;
                    
                case cTALLGRASS:
                    combobuf[tmpcounter].type=cTALLGRASSTOUCHY;
                    break;
                    
                case cSLASHNEXT:
                    combobuf[tmpcounter].type=cSLASHNEXTTOUCHY;
                    break;
                    
                case cSLASHNEXTITEM:
                    combobuf[tmpcounter].type=cSLASHNEXTITEMTOUCHY;
                    break;
                    
                case cBUSHNEXT:
                    combobuf[tmpcounter].type=cBUSHNEXTTOUCHY;
                    break;
                }
            }
        }
        
    }
    
    //Now for the new combo alias reset
    if(section_version<2 && keepdata)
    {
        for(int j=0; j<MAXCOMBOALIASES; j++)
        {
            combo_aliases[j].width = 0;
            combo_aliases[j].height = 0;
            combo_aliases[j].layermask = 0;
            
            if(combo_aliases[j].combos != NULL)
            {
                delete[] combo_aliases[j].combos;
            }
            
            if(combo_aliases[j].csets != NULL)
            {
                delete[] combo_aliases[j].csets;
            }
            
            combo_aliases[j].combos = new word[1];
            combo_aliases[j].csets = new byte[1];
            combo_aliases[j].combos[0] = 0;
            combo_aliases[j].csets[0] = 0;
        }
    }
    
    setup_combo_animations();
    setup_combo_animations2();
    return 0;
}

int readcomboaliases(PACKFILE *f, zquestheader *Header, word version, word build, bool keepdata)
{
    //these are here to bypass compiler warnings about unused arguments
    Header=Header;
    version=version;
    build=build;
    
    int dummy;
    word sversion=0, c_sversion;
    
    //section version info
    if(!p_igetw(&sversion,f,true))
    {
        return qe_invalid;
    }
    
    //al_trace("Combo aliases version %d\n", sversion);
    if(!p_igetw(&c_sversion,f,true))
    {
        return qe_invalid;
    }
    
    //section size
    if(!p_igetl(&dummy,f,true))
    {
        return qe_invalid;
    }
    
    int max_num_combo_aliases = MAXCOMBOALIASES;
    
    if(sversion < 2) // max saved combo alias' upped from 256 to 2048.
    {
        max_num_combo_aliases = OLDMAXCOMBOALIASES;
    }
    
    for(int j=0; j<max_num_combo_aliases; j++)
    {
        byte width,height,mask,tempcset;
        int count;
        word tempword;
        byte tempbyte;
        
        if(!p_igetw(&tempword,f,true))
        {
            return qe_invalid;
        }
        
        if(keepdata)
        {
            combo_aliases[j].combo = tempword;
        }
        
        if(!p_getc(&tempbyte,f,true))
        {
            return qe_invalid;
        }
        
        if(keepdata)
        {
            combo_aliases[j].cset = tempbyte;
        }
        
        if(!p_getc(&width,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&height,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&mask,f,true))
        {
            return qe_invalid;
        }
        
        count=(width+1)*(height+1)*(comboa_lmasktotal(mask)+1);
        
        if(keepdata)
        {
            if(combo_aliases[j].combos != NULL)
            {
                delete[] combo_aliases[j].combos;
            }
            
            if(combo_aliases[j].csets != NULL)
            {
                delete[] combo_aliases[j].csets;
            }
            
            combo_aliases[j].width = width;
            combo_aliases[j].height = height;
            combo_aliases[j].layermask = mask;
            combo_aliases[j].combos = new word[count];
            combo_aliases[j].csets = new byte[count];
        }
        
        for(int k=0; k<count; k++)
        {
            if(!p_igetw(&tempword,f,true))
            {
                return qe_invalid;
            }
            
            if(keepdata)
            {
                combo_aliases[j].combos[k] = tempword;
            }
        }
        
        for(int k=0; k<count; k++)
        {
            if(!p_getc(&tempcset,f,true))
            {
                return qe_invalid;
            }
            
            if(keepdata)
            {
                combo_aliases[j].csets[k] = tempcset;
            }
        }
    }
    
    return 0;
}

int readcolordata(PACKFILE *f, miscQdata *Misc, word version, word build, word start_cset, word max_csets, bool keepdata)
{
    //these are here to bypass compiler warnings about unused arguments
    start_cset=start_cset;
    max_csets=max_csets;
    word s_version=0;
    
    miscQdata temp_misc;
    memcpy(&temp_misc, Misc, sizeof(temp_misc));
    
    byte temp_colordata[48];
    char temp_palname[PALNAMESIZE];
    
    int dummy;
    word palcycles;
    
    if(version > 0x192)
    {
        //section version info
        if(!p_igetw(&s_version,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("Color data version %d\n", s_version);
        if(!p_igetw(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&dummy,f,true))
        {
            return qe_invalid;
        }
    }
    
    //finally...  section data
    for(int i=0; i<oldpdTOTAL; ++i)
    {
        memset(temp_colordata, 0, 48);
        
        if(!pfread(temp_colordata,48,f,true))
        {
            return qe_invalid;
        }
        
        if(keepdata==true)
        {
            memcpy(&colordata[i*48], temp_colordata, 48);
        }
    }
    
    if((version < 0x192)||((version == 0x192)&&(build<73)))
    {
        if(keepdata==true)
        {
            memcpy(colordata+(newerpoSPRITE*48), colordata+(oldpoSPRITE*48), 30*16*3);
            memset(colordata+(oldpoSPRITE*48), 0, ((newerpoSPRITE-oldpoSPRITE)*48));
            memcpy(colordata+((newerpoSPRITE+11)*48), colordata+((newerpoSPRITE+10)*48), 48);
            memcpy(colordata+((newerpoSPRITE+10)*48), colordata+((newerpoSPRITE+9)*48), 48);
            memcpy(colordata+((newerpoSPRITE+9)*48), colordata+((newerpoSPRITE+8)*48), 48);
            memset(colordata+((newerpoSPRITE+8)*48), 0, 48);
        }
    }
    else
    {
        memset(temp_colordata, 0, 48);
        
        for(int i=0; i<newpdTOTAL-oldpdTOTAL; ++i)
        {
            if(!pfread(temp_colordata,48,f,true))
            {
                return qe_invalid;
            }
            
            if(keepdata==true)
            {
                memcpy(&colordata[(oldpdTOTAL+i)*48], temp_colordata, 48);
            }
        }
        
        if(s_version < 4)
        {
            if(keepdata==true)
            {
                memcpy(colordata+(newerpoSPRITE*48), colordata+(newpoSPRITE*48), 30*16*3);
                memset(colordata+(newpoSPRITE*48), 0, ((newerpoSPRITE-newpoSPRITE)*48));
            }
        }
        else
        {
            for(int i=0; i<newerpdTOTAL-newpdTOTAL; ++i)
            {
                if(!pfread(temp_colordata,48,f,true))
                {
                    return qe_invalid;
                }
                
                if(keepdata==true)
                {
                    memcpy(&colordata[(newpdTOTAL+i)*48], temp_colordata, 48);
                }
            }
        }
    }
    
    if((version < 0x192)||((version == 0x192)&&(build<76)))
    {
        if(keepdata==true)
        {
            init_palnames();
        }
    }
    else
    {
        int palnamestoread = 0;
        
        if(s_version < 3)
            palnamestoread = OLDMAXLEVELS;
        else
            palnamestoread = 512;
            
        for(int i=0; i<palnamestoread; ++i)
        {
            memset(temp_palname, 0, PALNAMESIZE);
            
            if(!pfread(temp_palname,PALNAMESIZE,f,true))
            {
                return qe_invalid;
            }
            
            if(keepdata==true)
            {
                memcpy(palnames[i], temp_palname, PALNAMESIZE);
            }
        }
        
        if(keepdata)
        {
            for(int i=palnamestoread; i<MAXLEVELS; i++)
            {
                memset(palnames[i], 0, PALNAMESIZE);
            }
        }
    }
    
    if(version > 0x192)
    {
        for(int i=0; i<256; i++)
        {
            for(int j=0; j<3; j++)
            {
                temp_misc.cycles[i][j].first=0;
                temp_misc.cycles[i][j].count=0;
                temp_misc.cycles[i][j].speed=0;
            }
        }
        
        if(!p_igetw(&palcycles,f,true))
        {
            return qe_invalid;
        }
        
        for(int i=0; i<palcycles; i++)
        {
            for(int j=0; j<3; j++)
            {
                if(!p_getc(&temp_misc.cycles[i][j].first,f,true))
                {
                    return qe_invalid;
                }
            }
            
            for(int j=0; j<3; j++)
            {
                if(!p_getc(&temp_misc.cycles[i][j].count,f,true))
                {
                    return qe_invalid;
                }
            }
            
            for(int j=0; j<3; j++)
            {
                if(!p_getc(&temp_misc.cycles[i][j].speed,f,true))
                {
                    return qe_invalid;
                }
            }
        }
	//A quick way to clear out rubbish palette cycle data from the default quest.
	//palcycle null_palcycle[1][3];
	//memset(null_palcycle, 0, sizeof(null_palcycle));
	    //strip out palette cycles from every palette
	//    for(int i=0; i<256; i++)
	//	{
	//		for ( int q = 0; q < 3; q++ ) 
	//		temp_misc.cycles[i][q] = null_palcycle[0][q];
		   
	//	}
        
        if(keepdata==true)
        {
            memcpy(Misc, &temp_misc, sizeof(temp_misc));
        }
    }
    
    return 0;
}

int readtiles(PACKFILE *f, tiledata *buf, zquestheader *Header, word version, word build, int start_tile, int max_tiles, bool from_init, bool keepdata)
{
    int dummy;
    word tiles_used=0;
    byte *temp_tile = new byte[tilesize(tf32Bit)];
    
    if(Header!=NULL&&(!Header->data_flags[ZQ_TILES]&&!from_init))         //keep for old quests
    {
        if(keepdata==true)
        {
            if(!init_tiles(true, Header))
            {
                al_trace("Unable to initialize tiles\n");
            }
        }
        
        delete[] temp_tile;
        temp_tile=NULL;
        return 0;
    }
    else
    {
        if(version > 0x192)
        {
            //section version info
            if(!p_igetw(&dummy,f,true))
            {
                delete[] temp_tile;
                return qe_invalid;
            }
            
            if(!p_igetw(&dummy,f,true))
            {
                delete[] temp_tile;
                return qe_invalid;
            }
            
            //section size
            if(!p_igetl(&dummy,f,true))
            {
                delete[] temp_tile;
                return qe_invalid;
            }
        }
        
        if(version < 0x174)
        {
            tiles_used=TILES_PER_PAGE*4;
        }                                                       //no expanded tile space
        else if(version < 0x191)
        {
            tiles_used=OLDMAXTILES;
        }
        else
        {
            //finally...  section data
            
            if(!p_igetw(&tiles_used,f,true))
            {
                delete[] temp_tile;
                return qe_invalid;
            }
        }
        
        tiles_used=zc_min(tiles_used, max_tiles);
        
        tiles_used=zc_min(tiles_used, NEWMAXTILES-start_tile);
        
        for(word i=0; i<tiles_used; ++i)
        {
            byte format=tf4Bit;
            memset(temp_tile, 0, tilesize(tf32Bit));
            
            if((version>0x211)||((version==0x211)&&(build>4)))
            {
                if(!p_getc(&format,f,true))
                {
                    delete[] temp_tile;
                    return qe_invalid;
                }
            }
            
            if(!pfread(temp_tile,tilesize(format),f,true))
            {
                delete[] temp_tile;
                return qe_invalid;
            }
            
            if(keepdata==true)
            {
                buf[start_tile+i].format=format;
                
                if(buf[start_tile+i].data)
                {
                    zc_free(buf[start_tile+i].data);
                    buf[start_tile+i].data=NULL;
                }
                
                buf[start_tile+i].data=(byte *)zc_malloc(tilesize(buf[start_tile+i].format));
                memcpy(buf[start_tile+i].data,temp_tile,tilesize(buf[start_tile+i].format));
            }
        }
    }
    
    if(keepdata==true)
    {
        for(int i=start_tile+tiles_used; i<max_tiles; ++i)
        {
            reset_tile(buf,i,tf4Bit);
        }
        
        if((version < 0x192)|| ((version == 0x192)&&(build<186)))
        {
            if(get_bit(quest_rules,qr_BSZELDA))   //
            {
                byte tempbyte;
                int floattile=wpnsbuf[iwSwim].tile;
                
                for(int i=0; i<tilesize(tf4Bit); i++)  //BSZelda tiles are out of order
                {
                    tempbyte=buf[23].data[i];
                    buf[23].data[i]=buf[24].data[i];
                    buf[24].data[i]=buf[25].data[i];
                    buf[25].data[i]=buf[26].data[i];
                    buf[26].data[i]=tempbyte;
                }
                
                for(int i=0; i<tilesize(tf4Bit); i++)
                {
                    tempbyte=buf[floattile+11].data[i];
                    buf[floattile+11].data[i]=buf[floattile+12].data[i];
                    buf[floattile+12].data[i]=tempbyte;
                }
            }
        }
        
        if((version < 0x211)||((version == 0x211)&&(build<7)))   //Goriya tiles are out of order
        {
            if(!get_bit(quest_rules,qr_NEWENEMYTILES))
            {
                byte tempbyte;
                
                for(int i=0; i<tilesize(tf4Bit); i++)
                {
                    tempbyte=buf[130].data[i];
                    buf[130].data[i]=buf[132].data[i];
                    buf[132].data[i]=tempbyte;
                    
                    tempbyte=buf[131].data[i];
                    buf[131].data[i]=buf[133].data[i];
                    buf[133].data[i]=tempbyte;
                }
            }
        }
        
        register_blank_tiles();
    }
    
    //memset(temp_tile, 0, tilesize(tf32Bit));
    delete[] temp_tile;
    temp_tile=NULL;
    return 0;
}

int readfavorites(PACKFILE *f, int, word, bool keepdata)
{
    int temp_num;
    dword dummy_dword;
    word num_favorite_combos;
    word num_favorite_combo_aliases;
    word s_version=0, s_cversion=0;
    
    //section version info
    if(!p_igetw(&s_version,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_igetw(&s_cversion,f,true))
    {
        return qe_invalid;
    }
    
    //section size
    if(!p_igetl(&dummy_dword,f,true))
    {
        return qe_invalid;
    }
    
    //finally...  section data
    if(!p_igetw(&num_favorite_combos,f,true))
    {
        return qe_invalid;
    }
    
    for(int i=0; i<num_favorite_combos; i++)
    {
        if(!p_igetl(&temp_num,f,true))
        {
            return qe_invalid;
        }
        
        if(keepdata)
        {
            favorite_combos[i]=temp_num;
        }
    }
    
    if(!p_igetw(&num_favorite_combo_aliases,f,true))
    {
        return qe_invalid;
    }
    
    for(int i=0; i<num_favorite_combo_aliases; i++)
    {
        if(!p_igetl(&temp_num,f,true))
        {
            return qe_invalid;
        }
        
        if(keepdata)
        {
            favorite_comboaliases[i]=temp_num;
        }
    }
    
    return 0;
}
