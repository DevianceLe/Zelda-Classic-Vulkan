//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  qst_sound.cpp
//
//  Loading a quest's sounds: MIDIs, tunes and sound effects.
//  (part of qst.cpp until X.18)
//
//--------------------------------------------------------

#include "qst_local.h"

static void *read_block(PACKFILE *f, int size, int alloc_size, bool keepdata)
{
    void *p;
    
    p = _AL_MALLOC(MAX(size, alloc_size));
    
    if(!p)
    {
        return NULL;
    }
    
    if(!pfread(p,size,f,keepdata))
    {
        _AL_FREE(p);
        return NULL;
    }
    
    if(pack_ferror(f))
    {
        _AL_FREE(p);
        return NULL;
    }
    
    return p;
}

/* read_midi:
  *  Reads MIDI data from a datafile (this is not the same thing as the
  *  standard midi file format).
  */

static MIDI *read_midi(PACKFILE *f, bool)
{
    MIDI *m;
    int c;
    short divisions=0;
    long len=0;
    
    m = (MIDI*)_AL_MALLOC(sizeof(MIDI));
    
    if(!m)
    {
        return NULL;
    }
    
    for(c=0; c<MIDI_TRACKS; c++)
    {
        m->track[c].len = 0;
        m->track[c].data = NULL;
    }
    
    p_mgetw(&divisions,f,true);
    m->divisions=divisions;
    
    for(c=0; c<MIDI_TRACKS; c++)
    {
        p_mgetl(&len,f,true);
        m->track[c].len=len;
        
        if(m->track[c].len > 0)
        {
            m->track[c].data = (byte*)read_block(f, m->track[c].len, 0, true);
            
            if(!m->track[c].data)
            {
                destroy_midi(m);
                return NULL;
            }
        }
    }
    
    LOCK_DATA(m, sizeof(MIDI));
    
    for(c=0; c<MIDI_TRACKS; c++)
    {
        if(m->track[c].data)
        {
            LOCK_DATA(m->track[c].data, m->track[c].len);
        }
    }
    
    return m;
}

void reset_tunes(zctune *tune)
{
    for(int i=0; i<MAXCUSTOMTUNES; i++)
    {
        tune[i].reset();
    }
}
const char *old_sfx_string[Z35] =
{
    "Arrow", "Sword beam", "Bomb blast", "Boomerang",  "Subscreen cursor",
    "Shield is hit", "Item chime",  "Roar (Dodongo, Gohma)", "Shutter", "Enemy dies",
    "Enemy is hit", "Low hearts warning", "Fire", "Ganon's fanfare", "Boss is hit", "Hammer",
    "Hookshot", "Message", "Link is hit", "Item fanfare", "Bomb placed", "Item pickup",
    "Refill", "Roar (Aquamentus, Gleeok, Ganon)", "Item pickup 2", "Ocean ambience",
    "Secret chime", "Link dies", "Stairs", "Sword", "Roar (Manhandla, Digdogger, Patra)",
    "Wand magic", "Whistle", "Zelda's fanfare", "Charging weapon", "Charging weapon 2",
    "Din's Fire", "Enemy falls from ceiling", "Farore's Wind", "Fireball", "Tall Grass slashed",
    "Pound pounded", "Hover Boots", "Ice magic", "Jump", "Lens of Truth off", "Lens of Truth on",
    "Nayru's Love shield", "Nayru's Love shield 2", "Push block", "Rock", "Spell rocket down",
    "Spell rocket up", "Sword spin attack", "Splash", "Summon magic", "Sword tapping",
    "Sword tapping (secret)", "Whistle whirlwind", "Cane of Byrna orbit"
};
char *sfx_string[WAV_COUNT];

int readsfx(PACKFILE *f, zquestheader *Header, bool keepdata)
{
    //these are here to bypass compiler warnings about unused arguments
    Header=Header;
    
    long dummy;
    word s_version=0, s_cversion=0;
    //int ret;
    SAMPLE temp_sample;
    temp_sample.len=0;
    temp_sample.loop_start=0;
    temp_sample.loop_end=0;
    temp_sample.param=0;
    
    //section version info
    if(!p_igetw(&s_version,f,true))
    {
        return qe_invalid;
    }
    
    //al_trace("SFX version %d\n", s_version);
    if(!p_igetw(&s_cversion,f,true))
    {
        return qe_invalid;
    }
    
    //section size
    if(!p_igetl(&dummy,f,true))
    {
        return qe_invalid;
    }
    
    /* HIGHLY UNORTHODOX UPDATING THING, by L
     * This fixes quests made before revision 411 (such as the 'Lost Isle Build'),
     * where the meaning of GOTOLESS changed. It also coincided with V_SFX
     * changing from 1 to 2.
     */
    if(s_version < 2 && keepdata)
        set_bit(quest_rules,qr_GOTOLESSNOTEQUAL,1);
        
    /* End highly unorthodox updating thing */
    
    int wavcount = WAV_COUNT;
    
    if(s_version < 6)
        wavcount = 128;
        
    unsigned char tempflag[WAV_COUNT>>3];
    
    if(s_version < 4)
    {
        memset(tempflag, 0xFF, WAV_COUNT>>3);
    }
    else
    {
        if(s_version < 6)
            memset(tempflag, 0, WAV_COUNT>>3);
            
        for(int i=0; i<(wavcount>>3); i++)
        {
            p_getc(&tempflag[i], f, true);
        }
        
    }
    
    if(keepdata)
        memcpy(customsfxflag, tempflag, WAV_COUNT>>3);
        
    if(s_version>4)
    {
        for(int i=1; i<WAV_COUNT; i++)
        {
            if(keepdata)
            {
                sprintf(sfx_string[i],"s%03d",i);
                
                if((i<Z35))
                    strcpy(sfx_string[i], old_sfx_string[i-1]);
            }
            
            if((get_bit(tempflag, i-1) == 0) || i>=wavcount)
                continue;
                
            // A name can fill all 36 bytes with no terminator (q714 "Ruins of Myths", sound 87).
            // The extra byte ends it here, and the name buffers hold 37 (zelda.cpp, zquest.cpp);
            // before, strcpy ran past both and overwrote another sound's name.
            char tempname[37];
            tempname[36] = 0;

            if(!pfread(tempname, 36, f, keepdata))
            {
                return qe_invalid;
            }
            
            if(keepdata)
            {
                strcpy(sfx_string[i], tempname);
            }
        }
    }
    else
    {
        if(keepdata)
        {
            for(int i=1; i<WAV_COUNT; i++)
            {
                sprintf(sfx_string[i],"s%03d",i);
                
                if(i<Z35)
                    strcpy(sfx_string[i], old_sfx_string[i-1]);
            }
        }
    }
    
    //finally...  section data
    for(int i=1; i<wavcount; i++)
    {
        if(get_bit(tempflag, i-1) == 0)
            continue;
            
        if(!p_igetl(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        (temp_sample.bits) = dummy;
        
        if(!p_igetl(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        (temp_sample.stereo) = dummy;
        
        if(!p_igetl(&dummy,f,keepdata))
        {
            return qe_invalid;
        }
        
        (temp_sample.freq) = dummy;
        
        if(!p_igetl(&dummy,f,keepdata))
        {
            return qe_invalid;
        }
        
        (temp_sample.priority) = dummy;
        
        if(!p_igetl(&(temp_sample.len),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetl(&(temp_sample.loop_start),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetl(&(temp_sample.loop_end),f,keepdata))
        {
            return qe_invalid;
        }
        
        if(!p_igetl(&(temp_sample.param),f,keepdata))
        {
            return qe_invalid;
        }
        
        // al_trace("F%i: L%i\n",i,temp_sample.len);
//    temp_sample.data = new byte[(temp_sample.bits==8?1:2)*temp_sample.len];
        int len = (temp_sample.bits==8?1:2)*(temp_sample.stereo==0?1:2)*temp_sample.len;
        temp_sample.data = calloc(len,1);
        
        if(s_version < 3)
            len = (temp_sample.bits==8?1:2)*temp_sample.len;
            
        //old-style, non-portable loading (Bad Allegro! Bad!!) -DD
        if(s_version < 2)
        {
            if(!pfread(temp_sample.data, len,f,keepdata))
            {
                return qe_invalid;
            }
        }
        else
        {
            //re-endianfy the data
            int wordstoread = len / sizeof(word);
            
            for(int j=0; j<wordstoread; j++)
            {
                word temp;
                
                if(!p_igetw(&temp, f, keepdata))
                {
                    return qe_invalid;
                }
                
                if(keepdata)
                    ((word *)temp_sample.data)[j] = temp;
            }
        }
        
        if(keepdata)
        {
            if(customsfxdata[i].data!=NULL)
            {
//        delete [] customsfxdata[i].data;
                zc_free(customsfxdata[i].data);
            }
            
//      customsfxdata[i].data = new byte[(temp_sample.bits==8?1:2)*temp_sample.len];
            int len2 = (temp_sample.bits==8?1:2)*(temp_sample.stereo==0?1:2)*temp_sample.len;
            customsfxdata[i].data = calloc(len2,1);
            customsfxdata[i].bits = temp_sample.bits;
            customsfxdata[i].stereo = temp_sample.stereo;
            customsfxdata[i].freq = temp_sample.freq;
            customsfxdata[i].priority = temp_sample.priority;
            customsfxdata[i].len = temp_sample.len;
            customsfxdata[i].loop_start = temp_sample.loop_start;
            customsfxdata[i].loop_end = temp_sample.loop_end;
            customsfxdata[i].param = temp_sample.param;
            int cpylen = len2;
            
            if(s_version<3)
            {
                cpylen = (temp_sample.bits==8?1:2)*temp_sample.len;
                al_trace("WARNING: Quest SFX %d is in stereo, and may be corrupt.\n",i);
            }
            
            memcpy(customsfxdata[i].data,temp_sample.data,cpylen);
            
            
        }
        
        zc_free(temp_sample.data);
    }
    
    sfxdat=0;
    return 0;
}

void setupsfx()
{
    for(int i=1; i<WAV_COUNT; i++)
    {
        sprintf(sfx_string[i],"s%03d",i);
        
        if(i<Z35)
        {
            strcpy(sfx_string[i], old_sfx_string[i-1]);
        }
        
        memset(customsfxflag, 0, WAV_COUNT>>3);
        
        int j=i;
        
        if(i>Z35)
        {
            i=Z35;
        }
        
        SAMPLE *temp_sample = (SAMPLE *)sfxdata[i].dat;
        
        if(customsfxdata[j].data!=NULL)
        {
//    delete [] customsfxdata[j].data;
            zc_free(customsfxdata[j].data);
        }
        
//    customsfxdata[j].data = new byte[(temp_sample->bits==8?1:2)*temp_sample->len];
        customsfxdata[j].data = calloc((temp_sample->bits==8?1:2)*(temp_sample->stereo == 0 ? 1 : 2)*temp_sample->len,1);
        customsfxdata[j].bits = temp_sample->bits;
        customsfxdata[j].stereo = temp_sample->stereo;
        customsfxdata[j].freq = temp_sample->freq;
        customsfxdata[j].priority = temp_sample->priority;
        customsfxdata[j].len = temp_sample->len;
        customsfxdata[j].loop_start = temp_sample->loop_start;
        customsfxdata[j].loop_end = temp_sample->loop_end;
        customsfxdata[j].param = temp_sample->param;
        memcpy(customsfxdata[j].data, (temp_sample->data), (temp_sample->bits==8?1:2)*(temp_sample->stereo==0 ? 1 : 2)*temp_sample->len);
        i=j;
    }
}

int readtunes(PACKFILE *f, zquestheader *Header, zctune *tunes /*zcmidi_ *midis*/, bool keepdata)
{
    byte *mf=midi_flags;
    long dummy;
    word dummy2;
    // zcmidi_ temp_midi;
    int tunes_to_read;
    int tune_count=0;
    word section_version=0;
    zctune temp;
    
    if(Header->zelda_version < 0x193)
    {
        //    mf=Header->data_flags+ZQ_MIDIS2;
        if((Header->zelda_version < 0x192)||((Header->zelda_version == 0x192)&&(Header->build<178)))
        {
            tunes_to_read=MAXCUSTOMMIDIS192b177;
        }
        else
        {
            tunes_to_read=MAXCUSTOMTUNES;
        }
    }
    else
    {
        //section version info
        if(!p_igetw(&section_version,f,true))
        {
            return qe_invalid;
        }
        
        //al_trace("Tunes version %d\n", section_version);
        if(!p_igetw(&dummy2,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //finally...  section data
        if(!pfread(midi_flags,sizeof(midi_flags),f,true))
        {
            return qe_invalid;
        }
        
        tunes_to_read=MAXCUSTOMTUNES;
    }
    
    for(int i=0; i<MAXCUSTOMTUNES; ++i)
    {
        if(get_bit(mf, i))
        {
            ++tune_count;
        }
    }
    
    if(keepdata==true)
    {
        reset_tunes(tunes); //reset_midis(midis);
    }
    
    for(int i=0; i<tunes_to_read; i++)
    {
        temp.clear(); //memset(&temp_midi,0,sizeof(zcmidi_));
        
        if(keepdata==true)
        {
            tunes[i].reset(); // reset_midi(midis+i);
        }
        
        if(get_bit(mf,i))
        {
            if(section_version < 4)
            {
                if(!pfread(&temp.title,sizeof(char)*20,f,true))
                {
                    return qe_invalid;
                }
            }
            else
            {
                if(!pfread(&temp.title,sizeof(temp.title),f,true))
                {
                    return qe_invalid;
                }
            }
            
            if(!p_igetl(&temp.start,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetl(&temp.loop_start,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetl(&temp.loop_end,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp.loop,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp.volume,f,true))
            {
                return qe_invalid;
            }
            
            if(Header->zelda_version < 0x193)
            {
                if(!p_igetl(&dummy,f,true))
                {
                    return qe_invalid;
                }
            }
            
            if(section_version >= 3)
            {
                if(!pfread(&temp.flags,sizeof(temp.flags),f,true))
                {
                    return qe_invalid;
                }
            }
            
            if(keepdata==true)
            {
                tunes[i].copyfrom(temp); // memcpy(&midis[i], &temp_midi, sizeof(zcmidi_));
            }
            
            if(section_version < 2) //= 1 || (Header->zelda_version < 0x211) || (Header->zelda_version == 0x211 && Header->build < 18))
            {
                // old format - a midi is a midi
                if(((keepdata==true?tunes[i].data:temp.data)=read_midi(f, true))==NULL)
                {
                    return qe_invalid;
                }
                
                //yes you can do this. Isn't the ? operator awesome? :)
                (keepdata ? tunes[i] : temp).format = MFORMAT_MIDI;
            }
            else
            {
                // 'midi' could be midi or nes, gb, ... music
                if(!pfread(&(keepdata ? tunes[i] : temp).format,sizeof((keepdata ? tunes[i] : temp).format),f,true))
                {
                    return qe_invalid;
                }
                
                zctune *ptr = (keepdata==true)?&(tunes[i]):&temp;
                
                switch(temp.format)
                {
                case MFORMAT_MIDI:
                    if((ptr->data=read_midi(f, true))==NULL)
                    {
                        return qe_invalid;
                    }
                    
                    break;
                    
                default:
                    return qe_invalid;
                    break;
                }
            }
        }
    }
    
    return 0;
}
