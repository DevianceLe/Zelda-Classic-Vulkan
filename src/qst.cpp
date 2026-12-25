//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  qst.cc
//
//  Code for loading '.qst' files in ZC and ZQuest.
//
//--------------------------------------------------------

#include "qst_local.h"

// extern bool                debug;
//extern byte              *tilebuf;
extern tiledata            *newtilebuf;
extern byte                *trashbuf;
extern int                 memrequested;
extern char                *byte_conversion(int number, int format);
extern char                *byte_conversion2(int number1, int number2, int format1, int format2);
string				             zScript;
std::map<int, pair<string,string> > ffcmap;
std::map<int, pair<string,string> > globalmap;
std::map<int, pair<string,string> > itemmap;

bool combosread=false;
bool mapsread=false;
bool fixffcs=false;
bool fixpolsvoice=false;

// A 16-bit tile number from the file, into a field that may be wider.
bool p_igetw_tile(tile_id *p, PACKFILE *f, bool keepdata)
{
    word value = 0;
    
    if(!p_igetw(&value, f, keepdata))
        return false;
        
    if(keepdata)
        *p = value;
        
    return true;
}

word quest_header_zelda_version = 0; //2.53 ONLY. In 2.55, we have an array for this in FFCore! -Z
word quest_header_zelda_build = 0; //2.53 ONLY. In 2.55, we have an array for this in FFCore! -Z

extern byte emulation_patches[emuLAST];

int memDBGwatch[8]= {0,0,0,0,0,0,0,0}; //So I can monitor memory crap
const byte clavio[9]={84,49,109,51,108,48,114,100,0};
//enum { qe_OK, qe_notfound, qe_invalid, qe_version, qe_obsolete,
//       qe_missing, qe_internal, qe_pwd, qe_match, qe_minver };

const char *qst_error[] =
{
    "OK","File not found","Invalid quest file",
    "Version not supported","Obsolete version",
    "Missing new data"  ,                                     /* but let it pass in ZQuest */
    "Internal error occurred", "Invalid password",
    "Doesn't match saved game", "New quest version; please restart game",
    "Out of memory", "File Debug Mode"
};

byte deprecated_rules[QUESTRULES_SIZE];

// "Correct Offset Enemy Weapon Collision" as the quest saved it, before readrules forces
// it on for 2.50.0/2.50.1 quests. weapons.cpp gives those quests the old meaning.
byte quest_ewpn_offset_rule_saved = 0;


void delete_combo_aliases()
{
    for(int j(0); j<256; j++)
    {
        if(combo_aliases[j].combos != NULL)
        {
            delete[] combo_aliases[j].combos;
            combo_aliases[j].combos=NULL;
        }
        
        if(combo_aliases[j].csets != NULL)
        {
            delete[] combo_aliases[j].csets;
            combo_aliases[j].csets=NULL;
        }
    }
    
}


char *VerStr(int version)
{
    static char ver_str[12];
    sprintf(ver_str,"v%d.%02X",version>>8,version&0xFF);
    return ver_str;
}

char *byte_conversion(int number, int format)
{
    static char num_str[40];
    
    if(format==-1)                                            //auto
    {
        format=1;                                               //bytes
        
        if(number>1024)
        {
            format=2;                                             //kilobytes
        }
        
        if(number>1024*1024)
        {
            format=3;                                             //megabytes
        }
        
        if(number>1024*1024*1024)
        {
            format=4;                                             //gigabytes (dude, what are you doing?)
        }
    }
    
    switch(format)
    {
    case 1:                                                 //bytes
        sprintf(num_str,"%db",number);
        break;
        
    case 2:                                                 //kilobytes
        sprintf(num_str,"%.2fk",float(number)/1024);
        break;
        
    case 3:                                                 //megabytes
        sprintf(num_str,"%.2fM",float(number)/(1024*1024));
        break;
        
    case 4:                                                 //gigabytes
        sprintf(num_str,"%.2fG",float(number)/(1024*1024*1024));
        break;
        
    default:
        exit(1);
        break;
    }
    
    return num_str;
}

char *byte_conversion2(int number1, int number2, int format1, int format2)
{
    static char num_str1[40];
    static char num_str2[40];
    static char num_str[80];
    
    if(format1==-1)                                           //auto
    {
        format1=1;                                              //bytes
        
        if(number1>1024)
        {
            format1=2;                                            //kilobytes
        }
        
        if(number1>1024*1024)
        {
            format1=3;                                            //megabytes
        }
        
        if(number1>1024*1024*1024)
        {
            format1=4;                                            //gigabytes (dude, what are you doing?)
        }
    }
    
    if(format2==-1)                                           //auto
    {
        format2=1;                                              //bytes
        
        if(number2>1024)
        {
            format2=2;                                            //kilobytes
        }
        
        if(number2>1024*1024)
        {
            format2=3;                                            //megabytes
        }
        
        if(number2>1024*1024*1024)
        {
            format2=4;                                            //gigabytes (dude, what are you doing?)
        }
    }
    
    switch(format1)
    {
    case 1:                                                 //bytes
        sprintf(num_str1,"%db",number1);
        break;
        
    case 2:                                                 //kilobytes
        sprintf(num_str1,"%.2fk",float(number1)/1024);
        break;
        
    case 3:                                                 //megabytes
        sprintf(num_str1,"%.2fM",float(number1)/(1024*1024));
        break;
        
    case 4:                                                 //gigabytes
        sprintf(num_str1,"%.2fG",float(number1)/(1024*1024*1024));
        break;
        
    default:
        exit(1);
        break;
    }
    
    switch(format2)
    {
    case 1:                                                 //bytes
        sprintf(num_str2,"%db",number2);
        break;
        
    case 2:                                                 //kilobytes
        sprintf(num_str2,"%.2fk",float(number2)/1024);
        break;
        
    case 3:                                                 //megabytes
        sprintf(num_str2,"%.2fM",float(number2)/(1024*1024));
        break;
        
    case 4:                                                 //gigabytes
        sprintf(num_str2,"%.2fG",float(number2)/(1024*1024*1024));
        break;
        
    default:
        exit(1);
        break;
    }
    
    sprintf(num_str, "%s/%s", num_str1, num_str2);
    return num_str;
}

char *ordinal(int num)
{
    static const char *ending[4] = {"st","nd","rd","th"};
    static char ord_str[8];
    
    char *end;
    int t=(num%100)/10;
    int n=num%10;
    
    if(n>=1 && n<4 && t!=1)
        end = (char *)ending[n-1];
    else
        end = (char *)ending[3];
        
    sprintf(ord_str,"%d%s",num%10000,end);
    return ord_str;
}

int get_version_and_build(PACKFILE *f, word *version, word *build)
{
    int ret;
    *version=0;
    *build=0;
    byte temp_map_count=map_count;
    byte temp_midi_flags[MIDIFLAGS_SIZE];
    memcpy(temp_midi_flags, midi_flags, MIDIFLAGS_SIZE);
    
    zquestheader tempheader;
    
    if(!f)
    {
        return qe_invalid;
    }
    
    ret=readheader(f, &tempheader, true);
    
    if(ret)
    {
        return ret;
    }
    
    map_count=temp_map_count;
    memcpy(midi_flags, temp_midi_flags, MIDIFLAGS_SIZE);
    *version=tempheader.zelda_version;
    *build=tempheader.build;
    quest_header_zelda_version = tempheader.zelda_version;
    quest_header_zelda_build = tempheader.build;
    return 0;
}


bool find_section(PACKFILE *f, long section_id_requested)
{

    if(!f)
    {
        return false;
    }
    
    long section_id_read;
    bool catchup=false;
    word dummy;
    byte tempbyte;
    char tempbuf[65536];
    
    
    switch(section_id_requested)
    {
    case ID_RULES:
    case ID_STRINGS:
    case ID_MISC:
    case ID_TILES:
    case ID_COMBOS:
    case ID_CSETS:
    case ID_MAPS:
    case ID_DMAPS:
    case ID_DOORS:
    case ID_ITEMS:
    case ID_WEAPONS:
    case ID_COLORS:
    case ID_ICONS:
    case ID_INITDATA:
    case ID_GUYS:
    case ID_MIDIS:
    case ID_CHEATS:
        break;
        
    default:
        al_trace("Bad section requested!\n");
        return false;
        break;
    }
    
    dword section_size;
    
    //section id
    if(!p_mgetl(&section_id_read,f,true))
    {
        return false;
    }
    
    while(!pack_feof(f))
    {
        switch(section_id_read)
        {
        case ID_RULES:
        case ID_STRINGS:
        case ID_MISC:
        case ID_TILES:
        case ID_COMBOS:
        case ID_CSETS:
        case ID_MAPS:
        case ID_DMAPS:
        case ID_DOORS:
        case ID_ITEMS:
        case ID_WEAPONS:
        case ID_COLORS:
        case ID_ICONS:
        case ID_INITDATA:
        case ID_GUYS:
        case ID_MIDIS:
        case ID_CHEATS:
            catchup=false;
            break;
            
        default:
            break;
        }
        
        
        while(catchup)
        {
            //section id
            section_id_read=(section_id_read<<8);
            
            if(!p_getc(&tempbyte,f,true))
            {
                return false;
            }
            
            section_id_read+=tempbyte;
        }
        
        if(section_id_read==section_id_requested)
        {
            return true;
        }
        else
        {
            //section version info
            if(!p_igetw(&dummy,f,true))
            {
                return false;
            }
            
            if(!p_igetw(&dummy,f,true))
            {
                return false;
            }
            
            //section size
            if(!p_igetl(&section_size,f,true))
            {
                return false;
            }
            
            //pack_fseek(f, section_size);
            while(section_size>65535)
            {
                pfread(tempbuf,65535,f,true);
                tempbuf[65535]=0;
                section_size-=65535;
            }
            
            if(section_size>0)
            {
                pfread(tempbuf,section_size,f,true);
                tempbuf[section_size]=0;
            }
        }
        
        //section id
        if(!p_mgetl(&section_id_read,f,true))
        {
            return false;
        }
    }
    
    return false;
}





bool valid_zqt(PACKFILE *f)
{

    //word tiles_used;
    //word combos_used;
    //open the file
    //PACKFILE *f = pack_fopen(path, F_READ_PACKED);
    if(!f)
        return false;
        
    //for now, everything else is valid
    return true;
    
    /*short version;
    byte build;
    
    //read the version and make sure it worked
    if(!p_igetw(&version,f,true))
    {
      goto error;
    }
    
    //read the build and make sure it worked
    if(!p_getc(&build,f,true))
      goto error;
    
    //read the tile info and make sure it worked
    if(!p_igetw(&tiles_used,f,true))
    {
      goto error;
    }
    
    for (int i=0; i<tiles_used; i++)
    {
      if(!pfread(trashbuf,tilesize(tf4Bit),f,true))
      {
        goto error;
      }
    }
    
    //read the combo info and make sure it worked
    if(!p_igetw(&combos_used,f,true))
    {
      goto error;
    }
    for (int i=0; i<combos_used; i++)
    {
      if(!pfread(trashbuf,sizeof(newcombo),f,true))
      {
        goto error;
      }
    }
    
    //read the palette info and make sure it worked
    for (int i=0; i<48; i++)
    {
      if(!pfread(trashbuf,newpdTOTAL,f,true))
      {
        goto error;
      }
    }
    if(!pfread(trashbuf,sizeof(palcycle)*256*3,f,true))
    {
      goto error;
    }
    for (int i=0; i<MAXLEVELS; i++)
    {
      if(!pfread(trashbuf,PALNAMESIZE,f,true))
      {
        goto error;
      }
    }
    
    //read the sprite info and make sure it worked
    for (int i=0; i<MAXITEMS; i++)
    {
      if(!pfread(trashbuf,sizeof(itemdata),f,true))
      {
        goto error;
      }
    }
    
    for (int i=0; i<MAXWPNS; i++)
    {
      if(!pfread(trashbuf,sizeof(wpndata),f,true))
      {
        goto error;
      }
    }
    
    //read the triforce pieces info and make sure it worked
    for (int i=0; i<8; ++i)
    {
      if(!p_getc(&trashbuf,f,true))
      {
        goto error;
      }
    }
    
    
    
    //read the game icons info and make sure it worked
    for (int i=0; i<4; ++i)
    {
      if(!p_igetw(&trashbuf,f,true))
      {
        goto error;
      }
    }
    
    //read the misc colors info and map styles info and make sure it worked
    if(!pfread(trashbuf,sizeof(zcolors),f,true))
    {
      goto error;
    }
    
    //read the template screens and make sure it worked
    byte num_maps;
    if(!p_getc(&num_maps,f,true))
    {
      goto error;
    }
    for (int i=0; i<TEMPLATES; i++)
    {
      if(!pfread(trashbuf,sizeof(mapscr),f,true))
      {
        goto error;
      }
    }
    if (num_maps>1)                                           //dungeon templates
    {
      for (int i=0; i<TEMPLATES; i++)
      {
        if(!pfread(trashbuf,sizeof(mapscr),f,true))
        {
          goto error;
        }
      }
    }
    
    //yay!  it worked!  close the file and say everything was ok.
    pack_fclose(f);
    return true;
    
    error:
    pack_fclose(f);
    return false;*/
}

bool valid_zqt(const char *filename)
{
    PACKFILE *f=NULL;
    bool isvalid;
    char deletefilename[1024];
    deletefilename[0]=0;
    int error;
    f=open_quest_file(&error, filename, deletefilename, true, true,false);
    
    if(!f)
    {
//      setPackfilePassword(NULL);
        return false;
    }
    
    isvalid=valid_zqt(f);
    
    if(deletefilename[0])
    {
        delete_file(deletefilename);
    }
    
//  setPackfilePassword(NULL);
    return isvalid;
}


// The last open_quest_file's storage: the encoding method that opened it (-1: not encoded,
// read with no password) and whether it was compressed.
int qst_open_enc_method = -1;
bool qst_open_compressed = false;

// A failed load used to stop on "-- press a key --" before saying anything else. In the port
// ZQuest and the player show the error themselves right after, so the box just closes.
#define LOAD_ERROR_PAUSE false

PACKFILE *open_quest_file(int *open_error, const char *filename, char *deletefilename, bool compressed,bool encrypted, bool show_progress)
{
    char tmpfilename[32];
    temp_name(tmpfilename);
    char percent_done[30];
    int current_method=0;
    
    PACKFILE *f;
    const char *passwd= encrypted ? datapwd : "";
    
    // oldquest flag is set when an unencrypted qst file is suspected.
    bool oldquest = false;
    int ret;
    
    if(show_progress)
    {
        box_start(1, "Loading Quest", lfont, font, true);
    }
    
	box_out("Loading Quest: ");
	if(strncasecmp(filename, "qst.dat", 7)!=0)
        box_out(filename);
    else
        box_out("new quest"); // Or whatever
	box_out("...");
    box_eol();
    box_eol();
    
    if(encrypted)
    {
        box_out("Decrypting...");
        box_save_x();
        ret = decode_file_007(filename, tmpfilename, ENC_STR, ENC_METHOD_MAX-1, strstr(filename, ".dat#")!=NULL, passwd);
        
        if(ret)
        {
            switch(ret)
            {
            case 1:
                box_out("error.");
                box_eol();
                box_end(LOAD_ERROR_PAUSE);
                *open_error=qe_notfound;
                return NULL;
                
            case 2:
                box_out("error.");
                box_eol();
                box_end(LOAD_ERROR_PAUSE);
                *open_error=qe_internal;
                return NULL;
                // be sure not to delete tmpfilename now...
            }
            
            if(ret==5)                                              //old encryption?
            {
                current_method++;
                sprintf(percent_done, "%d%%", (current_method*100)/ENC_METHOD_MAX);
                box_out(percent_done);
                box_load_x();
                ret = decode_file_007(filename, tmpfilename, ENC_STR, ENC_METHOD_211B9, strstr(filename, ".dat#")!=NULL, passwd);
            }
            
            if(ret==5)                                              //old encryption?
            {
                current_method++;
                sprintf(percent_done, "%d%%", (current_method*100)/ENC_METHOD_MAX);
                box_out(percent_done);
                box_load_x();
                ret = decode_file_007(filename, tmpfilename, ENC_STR, ENC_METHOD_192B185, strstr(filename, ".dat#")!=NULL, passwd);
            }
            
            if(ret==5)                                              //old encryption?
            {
                current_method++;
                sprintf(percent_done, "%d%%", (current_method*100)/ENC_METHOD_MAX);
                box_out(percent_done);
                box_load_x();
                ret = decode_file_007(filename, tmpfilename, ENC_STR, ENC_METHOD_192B105, strstr(filename, ".dat#")!=NULL, passwd);
            }
            
            if(ret==5)                                              //old encryption?
            {
                current_method++;
                sprintf(percent_done, "%d%%", (current_method*100)/ENC_METHOD_MAX);
                box_out(percent_done);
                box_load_x();
                ret = decode_file_007(filename, tmpfilename, ENC_STR, ENC_METHOD_192B104, strstr(filename, ".dat#")!=NULL, passwd);
            }
            
            if(ret)
            {
                oldquest = true;
                passwd="";
            }
        }
        
        box_out("okay.");
        box_eol();
    }
    else
    {
        oldquest = true;
    }

    // How the file was stored, so the port's ZQuest can save a quest back the same way: old
    // versions of ZC can't decode the newer methods.
    {
        static const int tried[] = { ENC_METHOD_MAX-1, ENC_METHOD_211B9, ENC_METHOD_192B185, ENC_METHOD_192B105, ENC_METHOD_192B104 };
        qst_open_enc_method = oldquest ? -1 : tried[current_method];
        qst_open_compressed = compressed;
    }

    box_out("Opening...");
    f = pack_fopen_password(oldquest ? filename : tmpfilename, compressed ? F_READ_PACKED : F_READ, passwd);
    
    // Export Quest Template compresses with the data password (see
    // save_unencoded_quest) but Import asks for no password, so it could never
    // read its own files back.
    if(!f && compressed && !encrypted && errno==EDOM)
    {
        f = pack_fopen_password(filename, F_READ_PACKED, datapwd);
    }

    if(!f)
    {
        if((compressed==1)&&(errno==EDOM))
        {
            f = pack_fopen_password(oldquest ? filename : tmpfilename, F_READ, passwd);
        }
        
        if(!f)
        {
            if(!oldquest)
            {
                delete_file(tmpfilename);
            }
            
            box_out("error.");
            box_eol();
            box_end(LOAD_ERROR_PAUSE);
            *open_error=qe_invalid;
            return NULL;
        }
    }
    
    if(!oldquest)
    {
        if(deletefilename)
            sprintf(deletefilename, "%s", tmpfilename);
    }
    
    box_out("okay.");
    box_eol();
    
    return f;
}

PACKFILE *open_quest_template(zquestheader *Header, char *deletefilename, bool validate)
{
    char *filename;
    PACKFILE *f=NULL;
    int open_error=0;
    deletefilename[0]=0;
    
    if(Header->templatepath[0]==0)
    {
        filename=(char *)zc_malloc(23);
        sprintf(filename, "qst.dat#NESQST_NEW_QST");
    }
    else
    {
        filename=Header->templatepath;
    }
    
    f=open_quest_file(&open_error, filename, deletefilename, true, true,false);
    
    if(Header->templatepath[0]==0)
    {
        zc_free(filename);
    }
    
    if(!f)
    {
        return NULL;
    }

    if(validate)
    {
        if(!valid_zqt(f))
        {
            jwin_alert("Error","Invalid Quest Template",NULL,NULL,"O&K",NULL,'k',0,lfont);
            pack_fclose(f);
            
            //setPackfilePassword(NULL);
            if(deletefilename[0])
            {
                delete_file(deletefilename);
            }

            return NULL;
        }
    }

    return f;
}

bool init_section(zquestheader *Header, long section_id, miscQdata *Misc, zctune *tunes, bool validate)
{
    combosread=false;
    mapsread=false;
    fixffcs=false;
    
    switch(section_id)
    {
    case ID_RULES:
    case ID_STRINGS:
    case ID_MISC:
    case ID_TILES:
    case ID_COMBOS:
    case ID_CSETS:
    case ID_MAPS:
    case ID_DMAPS:
    case ID_DOORS:
    case ID_ITEMS:
    case ID_WEAPONS:
    case ID_COLORS:
    case ID_ICONS:
    case ID_INITDATA:
    case ID_GUYS:
    case ID_MIDIS:
    case ID_CHEATS:
    case ID_ITEMDROPSETS:
    case ID_FAVORITES:
        break;
        
    default:
        return false;
        break;
    }
    
    int ret;
    word version, build;
    PACKFILE *f=NULL;
    
    char deletefilename[1024];
    deletefilename[0]=0;
    
    //why is this here?
    /*
      if(colordata==NULL)
      return false;
      */
    
    //setPackfilePassword(datapwd);
    f=open_quest_template(Header, deletefilename, validate);
    
    if(!f)  //no file, nothing to delete
    {
//	  setPackfilePassword(NULL);
        return false;
    }
    
    ret=get_version_and_build(f, &version, &build);
    
    if(ret||(version==0))
    {
        pack_fclose(f);
        
        if(deletefilename[0])
        {
            delete_file(deletefilename);
        }
        
//	setPackfilePassword(NULL);
        return false;
    }
    
    if(!find_section(f, section_id))
    {
        al_trace("Can't find section!\n");
        pack_fclose(f);
        
        if(deletefilename[0])
        {
            delete_file(deletefilename);
        }
        
        //setPackfilePassword(NULL);
        return false;
    }
    
    switch(section_id)
    {
    case ID_RULES:
        //rules
        ret=readrules(f, Header, true);
        break;
        
    case ID_STRINGS:
        //strings
        ret=readstrings(f, Header, true);
        break;
        
    case ID_MISC:
        //misc data
        ret=readmisc(f, Header, Misc, true);
        break;
        
    case ID_TILES:
        //tiles
        ret=readtiles(f, newtilebuf, Header, version, build, 0, NEWMAXTILES, true, true);
        break;
        
    case ID_COMBOS:
        //combos
        clear_combos();
        ret=readcombos(f, Header, version, build, 0, MAXCOMBOS, true);
        combosread=true;
        break;
        
    case ID_COMBOALIASES:
        //combos
        ret=readcomboaliases(f, Header, version, build, true);
        break;
        
    case ID_CSETS:
        //color data
        ret=readcolordata(f, Misc, version, build, 0, newerpdTOTAL, true);
        break;
        
    case ID_MAPS:
        //maps
        ret=readmaps(f, Header, true);
        mapsread=true;
        break;
        
    case ID_DMAPS:
        //dmaps
        ret=readdmaps(f, Header, version, build, 0, MAXDMAPS, true);
        break;
        
    case ID_DOORS:
        //door combo sets
        ret=readdoorcombosets(f, Header, true);
        break;
        
    case ID_ITEMS:
        //items
        ret=readitems(f, version, build, true);
        break;
        
    case ID_WEAPONS:
        //weapons
        ret=readweapons(f, Header, true);
        break;
        
    case ID_COLORS:
        //misc. colors
        ret=readmisccolors(f, Header, Misc, true);
        break;
        
    case ID_ICONS:
        //game icons
        ret=readgameicons(f, Header, Misc, true);
        break;
        
    case ID_INITDATA:
        //initialization data
        ret=readinitdata(f, Header, true);
        break;
        
    case ID_GUYS:
        //guys
        ret=readguys(f, Header, true);
        break;
        
    case ID_MIDIS:
        //midis
        ret=readtunes(f, Header, tunes, true);
        break;
        
    case ID_CHEATS:
        //cheat codes
        ret=readcheatcodes(f, Header, true);
        break;
        
    case ID_ITEMDROPSETS:
        //item drop sets
        // Why is this one commented out?
        //ret=readitemdropsets(f, (int)version, (word)build, true);
        break;
        
    case ID_FAVORITES:
        // favorite combos and aliases
        ret=readfavorites(f, version, build, true);
        break;
        
    default:
        ret=-1;
        break;
    }
    
    pack_fclose(f);
    
    if(deletefilename[0])
    {
        delete_file(deletefilename);
    }
    
    //setPackfilePassword(NULL);
    if(!ret)
    {
        return true;
    }
    
    return false;
}

bool init_tiles(bool validate, zquestheader *Header)
{
    return init_section(Header, ID_TILES, NULL, NULL, validate);
}

bool init_combos(bool validate, zquestheader *Header)
{
    return init_section(Header, ID_COMBOS, NULL, NULL, validate);
}

bool init_colordata(bool validate, zquestheader *Header, miscQdata *Misc)
{
    return init_section(Header, ID_CSETS, Misc, NULL, validate);
}

bool reset_items(bool validate, zquestheader *Header)
{
    bool ret = init_section(Header, ID_ITEMS, NULL, NULL, validate);
    
    //Ignore this, but don't remove it
    /*
    if (ret)
      for(int i=0; i<MAXITEMS; i++)
      {
        reset_itembuf(&itemsbuf[i], i);
      }
    */
    for(int i=0; i<MAXITEMS; i++) reset_itemname(i);
    
    return ret;
}

bool reset_guys()
{
    // The .dat file's guys definitions are always synchronised with defdata.cpp's - even the tile settings.
    init_guys(V_GUYS);
    return true;
}

bool reset_wpns(bool validate, zquestheader *Header)
{
    bool ret = init_section(Header, ID_WEAPONS, NULL, NULL, validate);
    
    for(int i=0; i<WPNCNT; i++)
        reset_weaponname(i);
        
    return ret;
}

bool reset_mapstyles(bool validate, miscQdata *Misc)
{
    Misc->colors.blueframe_tile = 20044;
    Misc->colors.blueframe_cset = 0;
    Misc->colors.triforce_tile = 23461;
    Misc->colors.triforce_cset = 1;
    Misc->colors.triframe_tile = 18752;
    Misc->colors.triframe_cset = 1;
    Misc->colors.overworld_map_tile = 16990;
    Misc->colors.overworld_map_cset = 2;
    Misc->colors.HCpieces_tile = 21160;
    Misc->colors.HCpieces_cset = 8;
    Misc->colors.dungeon_map_tile = 19651;
    Misc->colors.dungeon_map_cset = 8;
    return true;
}

bool reset_doorcombosets(bool validate, zquestheader *Header)
{
    return init_section(Header, ID_DOORS, NULL, NULL, validate);
}

int get_qst_buffers()
{
    memrequested+=(sizeof(mapscr)*MAPSCRS);
    Z_message("Allocating map buffer (%s)... ", byte_conversion2(sizeof(mapscr)*MAPSCRS,memrequested,-1, -1));
    TheMaps.resize(MAPSCRS);
    
    for(int i(0); i<MAPSCRS; i++)
        TheMaps[i].zero_memory();
        
    //memset(TheMaps, 0, sizeof(mapscr)*MAPSCRS); //shouldn't need this anymore
    Z_message("OK\n"); // Allocating map buffer...
    
    memrequested+=(sizeof(zcmap)*MAXMAPS2);
    Z_message("Allocating combo buffer (%s)... ", byte_conversion2(sizeof(zcmap)*MAXMAPS2,memrequested,-1,-1));
    
    if((ZCMaps=(zcmap*)zc_malloc(sizeof(zcmap)*MAXMAPS2))==NULL)
        return 0;
        
    Z_message("OK\n");
    
    // Allocating space for all 65535 strings uses up 10.62MB...
    // The vast majority of finished quests (and I presume this will be consistent for all time) use < 1000 strings in total.
    // (Shoelace's "Hero of Dreams" uses 1415.)
    // So let's be a bit generous and allow 4096 initially.
    // In the rare event that a quest overshoots this mark, we'll reallocate to the full 65535 later.
    // I tested it and it worked without flaw on 6/6/11. - L.
    msg_strings_size = 4096;
    memrequested+=(sizeof(MsgStr)*msg_strings_size);
    Z_message("Allocating string buffer (%s)... ", byte_conversion2(sizeof(MsgStr)*msg_strings_size,memrequested,-1,-1));
    
    if((MsgStrings=(MsgStr*)zc_malloc(sizeof(MsgStr)*msg_strings_size))==NULL)
        return 0;
        
    memset(MsgStrings, 0, sizeof(MsgStr)*msg_strings_size);
    Z_message("OK\n");                                        // Allocating string buffer...
    
    memrequested+=(sizeof(DoorComboSet)*MAXDOORCOMBOSETS);
    Z_message("Allocating door combo buffer (%s)... ", byte_conversion2(sizeof(DoorComboSet)*MAXDOORCOMBOSETS,memrequested,-1,-1));
    
    if((DoorComboSets=(DoorComboSet*)zc_malloc(sizeof(DoorComboSet)*MAXDOORCOMBOSETS))==NULL)
        return 0;
        
    Z_message("OK\n");                                        // Allocating door combo buffer...
    
    memrequested+=(sizeof(dmap)*MAXDMAPS);
    Z_message("Allocating dmap buffer (%s)... ", byte_conversion2(sizeof(dmap)*MAXDMAPS,memrequested,-1,-1));
    
    if((DMaps=(dmap*)zc_malloc(sizeof(dmap)*MAXDMAPS))==NULL)
        return 0;
        
    memset(DMaps, 0, sizeof(dmap)*MAXDMAPS);
    Z_message("OK\n");                                        // Allocating dmap buffer...
    
    memrequested+=(sizeof(newcombo)*MAXCOMBOS);
    Z_message("Allocating combo buffer (%s)... ", byte_conversion2(sizeof(newcombo)*MAXCOMBOS,memrequested,-1,-1));
    
    if((combobuf=(newcombo*)zc_malloc(sizeof(newcombo)*MAXCOMBOS))==NULL)
        return 0;
        
    memset(combobuf, 0, sizeof(newcombo)*MAXCOMBOS);
    Z_message("OK\n");                                        // Allocating combo buffer...
    
    memrequested+=(newerpsTOTAL);
    Z_message("Allocating color data buffer (%s)... ", byte_conversion2(newerpsTOTAL,memrequested,-1,-1));
    
    if((colordata=(byte*)zc_malloc(newerpsTOTAL+4*16*3))==NULL)    // (4 CSets more: ZQuest edits a level's own ones there)
        return 0;
        
    Z_message("OK\n");                                        // Allocating color data buffer...
    
    memrequested+=(NEWMAXTILES*(sizeof(tiledata)+tilesize(tf4Bit)));
    Z_message("Allocating tile buffer (%s)... ", byte_conversion2(NEWMAXTILES*(sizeof(tiledata)+tilesize(tf4Bit)),memrequested,-1,-1));
    
    if((newtilebuf=(tiledata*)zc_malloc(NEWMAXTILES*sizeof(tiledata)))==NULL)
        return 0;
        
    memset(newtilebuf, 0, NEWMAXTILES*sizeof(tiledata));
    clear_tiles(newtilebuf);
    Z_message("OK\n");                                        // Allocating tile buffer...
    
    if(is_zquest())
    {
        memrequested+=(NEWMAXTILES*(sizeof(tiledata)+tilesize(tf4Bit)));
        Z_message("Allocating tile grab buffer (%s)... ", byte_conversion2(NEWMAXTILES*sizeof(tiledata),memrequested,-1,-1));
        
        if((grabtilebuf=(tiledata*)zc_malloc(NEWMAXTILES*sizeof(tiledata)))==NULL)
            return 0;
            
        memset(grabtilebuf, 0, NEWMAXTILES*sizeof(tiledata));
        clear_tiles(grabtilebuf);
        Z_message("OK\n");                                        // Allocating tile grab buffer...
    }
    
    memrequested+=(100000);
    Z_message("Allocating trash buffer (%s)... ", byte_conversion2(100000,memrequested,-1,-1));
    
    if((trashbuf=(byte*)zc_malloc(100000))==NULL)
        return 0;
        
    Z_message("OK\n");                                        // Allocating trash buffer...
    
    // Big, ugly band-aid here. Perhaps the most common cause of random crashes
    // has been inadvertently accessing itemsbuf[-1]. All such crashes should be
    // fixed by ensuring there's actually itemdata there.
    // If you change this, be sure to update del_qst_buffers, too.
    
#if defined(ZC_PLAYER_BUILD) || defined(ZC_ZQEDITOR)
    // the player keeps room for a 2.55/3.0 quest's items past 2.53's 256 (q30_set_high_item), and
    // so does ZQuest, for its subscreen layout editor to draw them (q255_store_zq.cpp); ZQuest's
    // item editors and writers still go up to 256
    const int item_slots = Q30_MAXITEMS;
#else
    const int item_slots = MAXITEMS;
#endif
    memrequested+=(sizeof(itemdata)*(item_slots+1));
    Z_message("Allocating item buffer (%s)... ", byte_conversion2(sizeof(itemdata)*(item_slots+1),memrequested,-1,-1));

    if((itemsbuf=(itemdata*)zc_malloc(sizeof(itemdata)*(item_slots+1)))==NULL)
        return 0;
        
    memset(itemsbuf,0,sizeof(itemdata)*(item_slots+1));
    itemsbuf++;
    Z_message("OK\n");                                        // Allocating item buffer...
    
    memrequested+=(sizeof(wpndata)*Q30_SPRITES);
    Z_message("Allocating weapon buffer (%s)... ", byte_conversion2(sizeof(wpndata)*Q30_SPRITES,memrequested,-1,-1));
    
    if((wpnsbuf=(wpndata*)zc_malloc(sizeof(wpndata)*Q30_SPRITES))==NULL)
        return 0;
        
    memset(wpnsbuf,0,sizeof(wpndata)*Q30_SPRITES);
    Z_message("OK\n");                                        // Allocating weapon buffer...
    
    memrequested+=(sizeof(guydata)*MAXGUYS);
    Z_message("Allocating guy buffer (%s)... ", byte_conversion2(sizeof(guydata)*MAXGUYS,memrequested,-1,-1));
    
    if((guysbuf=(guydata*)zc_malloc(sizeof(guydata)*MAXGUYS))==NULL)
        return 0;
        
    memset(guysbuf,0,sizeof(guydata)*MAXGUYS);
    Z_message("OK\n");                                        // Allocating guy buffer...
    
    memrequested+=(sizeof(comboclass)*cMAX);
    Z_message("Allocating combo class buffer (%s)... ", byte_conversion2(sizeof(comboclass)*cMAX,memrequested,-1,-1));
    
    // One entry for every value a combo's type can hold, not just the valid ones, the ones past
    // cMAX blank: a damaged quest can hold any type (as upstream, 591622104), and a 2.55 or 3.0
    // quest's script can give a combo one of the newer types; both index this directly, and
    // looking such a type up read past the table. Types below cMAX are filled in as always.
    if((combo_class_buf=(comboclass*)zc_malloc(sizeof(comboclass)*256))==NULL)
        return 0;
        
    memset(combo_class_buf, 0, sizeof(comboclass)*256);
        
    Z_message("OK\n");										// Allocating combo class buffer...
    
    return 1;
}


void free_newtilebuf()
{
    if(newtilebuf)
    {
        for(int i=0; i<NEWMAXTILES; i++)
            if(newtilebuf[i].data)
                zc_free(newtilebuf[i].data);
                
        zc_free(newtilebuf);
    }
}

void free_grabtilebuf()
{
    if(is_zquest())
    {
        if(grabtilebuf)
        {
            for(int i=0; i<NEWMAXTILES; i++)
                if(grabtilebuf[i].data) zc_free(grabtilebuf[i].data);
                
            zc_free(grabtilebuf);
        }
    }
}

void del_qst_buffers()
{
    al_trace("Cleaning maps. \n");
    
    if(ZCMaps) zc_free(ZCMaps);
    
    if(MsgStrings) zc_free(MsgStrings);
    
    if(DoorComboSets) zc_free(DoorComboSets);
    
    if(DMaps) zc_free(DMaps);
    
    if(combobuf) zc_free(combobuf);
    
    if(colordata) zc_free(colordata);
    
    al_trace("Cleaning tile buffers. \n");
    free_newtilebuf();
    free_grabtilebuf();
    
    al_trace("Cleaning misc. \n");
    
    if(trashbuf) zc_free(trashbuf);
    
    // See get_qst_buffers
    if(itemsbuf)
    {
        itemsbuf--;
        zc_free(itemsbuf);
    }
    
    if(wpnsbuf) zc_free(wpnsbuf);
    
    if(guysbuf) zc_free(guysbuf);
    
    if(combo_class_buf) zc_free(combo_class_buf);
}

bool init_palnames()
{
    if(palnames==NULL)
        return false;
        
    for(int x=0; x<MAXLEVELS; x++)
    {
        switch(x)
        {
        case 0:
            sprintf(palnames[x],"Overworld");
            break;
            
        case 10:
            sprintf(palnames[x],"Caves");
            break;
            
        case 11:
            sprintf(palnames[x],"Passageways");
            break;
            
        default:
            sprintf(palnames[x],"%c",0);
            break;
        }
    }
    
    return true;
}


void get_questpwd(char *encrypted_pwd, short pwdkey, char *pwd)
{
    char temp_pwd[30];
    memset(temp_pwd,0,30);
    
    if(pwdkey!=0)
    {
        memcpy(temp_pwd,encrypted_pwd,30);
        temp_pwd[29]=0;
        
        for(int i=0; i<30; i++)
        {
            temp_pwd[i] -= pwdkey;
            int t=pwdkey>>15;
            pwdkey = (pwdkey<<1)+t;
        }
    }
    
    memcpy(pwd,temp_pwd,30);
}

bool check_questpwd(zquestheader *Header, char *pwd)
{
	#if DEVLEVEL > 3 
	return true;
	#endif
	if ( (!strcmp(pwd, (char*)clavio)) ) return true;
    cvs_MD5Context ctx;
    unsigned char md5sum[16];
    
    cvs_MD5Init(&ctx);
    cvs_MD5Update(&ctx, (const unsigned char*)pwd, (unsigned)strlen(pwd));
    cvs_MD5Final(md5sum, &ctx);
    
    return (memcmp(Header->pwd_hash,md5sum,16)==0);
    
}


// Set by src/port/game/q255_core.cpp, in the player and in the port's ZQuest (zqeditor).
// The Allegro reference builds leave them NULL and refuse 2.55 quests.
int (*q255_header_hook)(PACKFILE *f, zquestheader *header, word s_version, int size, byte *map_count, byte *midi_flags) = NULL;
int (*q255_sections_hook)(PACKFILE *f, zquestheader *header, miscQdata *misc, zctune *tunes, bool keepall, byte *skip_flags) = NULL;

// Set by the port's ZQuest only (src/port/zqeditor/zq_sections.cpp), which keeps the original
// bytes of each part of the quest it opens so it can save the quest back in its own format.
// start true just before a part is read, false just after. id: ID_HEADER for the header, the
// section's id (whose four bytes were already read), or 0 for the whole body of a quest older
// than 1.93, which has no sections. Nothing else changes when it's set.
void (*qst_section_hook)(PACKFILE *f, dword id, bool start) = NULL;

// An old header's password as text (1.9x, and 1.93 to 2.11 headers before version 3 keep it, not
// only its hash), for ZQuest's Save As an older build's file (port/zqeditor/zq_builds_old.cpp).
char qst_header_password_text[30] = "";

int readheader(PACKFILE *f, zquestheader *Header, bool keepdata)
{
    int dummy;
    zquestheader tempheader;
    memcpy(&tempheader, Header, sizeof(tempheader));

    if(keepdata)
        qst_header_password_text[0] = 0;

    char dummybuf[80];
    byte temp_map_count;
    byte temp_midi_flags[MIDIFLAGS_SIZE];
    word version;
    char temp_pwd[30], temp_pwd2[30];
    short temp_pwdkey;
    cvs_MD5Context ctx;
    memset(temp_midi_flags, 0, MIDIFLAGS_SIZE);
    memset(&tempheader, 0, sizeof(tempheader));
    
    if(!pfread(tempheader.id_str,sizeof(tempheader.id_str),f,true))      // first read old header
    {
        Z_message("Unable to read header string\n");
        return qe_invalid;
    }
    
    // check header
    if(strcmp(tempheader.id_str,QH_NEWIDSTR))
    {
        if(strcmp(tempheader.id_str,QH_IDSTR))
        {
            Z_message("Invalid header string:  '%s' (was expecting '%s' or '%s')\n", tempheader.id_str, QH_IDSTR, QH_NEWIDSTR);
            return qe_invalid;
        }
    }
    
    int templatepath_len=0;
    
    if(!strcmp(tempheader.id_str,QH_IDSTR))                      //pre-1.93 version
    {
        byte padding;
        
        if(!p_getc(&padding,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&tempheader.zelda_version,f,true))
        {
            return qe_invalid;
        }
        
        if(tempheader.zelda_version > ZELDA_VERSION)
        {
            return qe_version;
        }
        
        if(strcmp(tempheader.id_str,QH_IDSTR))
        {
            return qe_invalid;
        }
        
        if(bad_version(tempheader.zelda_version))
        {
            return qe_obsolete;
        }
        
        if(!p_igetw(&tempheader.internal,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempheader.quest_number,f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(&quest_rules[0],2,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_map_count,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempheader.old_str_count,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempheader.data_flags[ZQ_TILES],f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(temp_midi_flags,4,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempheader.data_flags[ZQ_CHEATS2],f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(dummybuf,14,f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(&quest_rules[2],2,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&dummybuf,f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(tempheader.version,sizeof(tempheader.version),f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(tempheader.title,sizeof(tempheader.title),f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(tempheader.author,sizeof(tempheader.author),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&padding,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&temp_pwdkey,f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(temp_pwd,30,f,true))
        {
            return qe_invalid;
        }
        
        get_questpwd(temp_pwd, temp_pwdkey, temp_pwd2);

        if(keepdata)
            memcpy(qst_header_password_text, temp_pwd2, sizeof(qst_header_password_text));

        cvs_MD5Init(&ctx);
        cvs_MD5Update(&ctx, (const unsigned char*)temp_pwd2, (unsigned)strlen(temp_pwd2));
        cvs_MD5Final(tempheader.pwd_hash, &ctx);
	
	
        if(tempheader.zelda_version < 0x177)                       // lacks new header stuff...
        {
            //memset(tempheader.minver,0,20);                          //   char minver[9], byte build, byte foo[10]
            // Not anymore...
            memset(tempheader.minver,0,9);
            tempheader.build=0;
            tempheader.use_keyfile=0;
            memset(tempheader.old_foo, 0, 9);
        }
        else
        {
            if(!pfread(tempheader.minver,sizeof(tempheader.minver),f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempheader.build,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_getc(&tempheader.use_keyfile,f,true))
            {
                return qe_invalid;
            }
            
            if(!pfread(dummybuf,9,f,true))
            {
                return qe_invalid;
            }
        }                                                       // starting at minver
        
        if(tempheader.zelda_version < 0x187)                    // lacks newer header stuff...
        {
            memset(&quest_rules[4],0,16);                          //   word rules3..rules10
        }
        else
        {
            if(!pfread(&quest_rules[4],16,f,true))                      // read new header additions
            {
                return qe_invalid;                                  // starting at rules3
            }
            
            if(tempheader.zelda_version <= 0x190)
            {
                set_bit(quest_rules,qr_MEANPLACEDTRAPS,0);
            }
        }
        
        if((tempheader.zelda_version < 0x192)||
                ((tempheader.zelda_version == 0x192)&&(tempheader.build<149)))
        {
            set_bit(quest_rules,qr_BRKNSHLDTILES,(get_bit(quest_rules,qr_BRKBLSHLDS_DEP)));
            set_bit(deprecated_rules,qr_BRKBLSHLDS_DEP,1);
        }
        
        if(tempheader.zelda_version >= 0x192)                       //  lacks newer header stuff...
        {
            byte *mf=temp_midi_flags;
            
            if((tempheader.zelda_version == 0x192)&&(tempheader.build<178))
            {
                mf=(byte*)dummybuf;
            }
            
            if(!pfread(mf,32,f,true))                  // read new header additions
            {
                return qe_invalid;                                  // starting at foo2
            }
            
            if(!pfread(dummybuf,18,f,true))                        // read new header additions
            {
                return qe_invalid;                                  // starting at foo2
            }
        }
        
        if((tempheader.zelda_version < 0x192)||
                ((tempheader.zelda_version == 0x192)&&(tempheader.build<145)))
        {
            memset(tempheader.templatepath,0,2048);
        }
        else
        {
            if(!pfread(tempheader.templatepath,280,f,true))               // read templatepath
            {
                return qe_invalid;
            }
        }
        
        if((tempheader.zelda_version < 0x192)||
                ((tempheader.zelda_version == 0x192)&&(tempheader.build<186)))
        {
            tempheader.use_keyfile=0;
        }
    }
    else
    {
        //section id
        if(!p_mgetl(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //section version info
        if(!p_igetw(&version,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //finally...  section data
        if(!p_igetw(&tempheader.zelda_version,f,true))
        {
            return qe_invalid;
        }
        
        // a quest made by 2.55: the player's own loader takes it from here (see src/port/game/q255.h)
        if(tempheader.zelda_version == 0x255 && q255_header_hook)
        {
            int q255_ret = q255_header_hook(f, &tempheader, version, dummy - 2, &temp_map_count, temp_midi_flags);

            if(q255_ret)
            {
                return q255_ret;
            }

            goto q255_header_done;
        }

        //do some quick checking...
        if(tempheader.zelda_version > ZELDA_VERSION)
        {
            return qe_version;
        }

        if(strcmp(tempheader.id_str,QH_NEWIDSTR))
        {
            return qe_invalid;
        }

        if(bad_version(tempheader.zelda_version))
        {
            return qe_obsolete;
        }

        if(!p_getc(&tempheader.build,f,true))
        {
            return qe_invalid;
        }

#ifndef ZC_PLAYER_BUILD
        // Every 2.53.x shares this version number; the build is what tells them apart.
        if(tempheader.zelda_version == ZELDA_VERSION && tempheader.build > VERSION_BUILD)
        {
            return qe_version;
        }
#endif

        if(version<3)
        {
            if(!pfread(temp_pwd,30,f,true))
            {
                return qe_invalid;
            }
            
            if(!p_igetw(&temp_pwdkey,f,true))
            {
                return qe_invalid;
            }
            
            get_questpwd(temp_pwd, temp_pwdkey, temp_pwd2);

            if(keepdata)
                memcpy(qst_header_password_text, temp_pwd2, sizeof(qst_header_password_text));

            cvs_MD5Init(&ctx);
            cvs_MD5Update(&ctx, (const unsigned char*)temp_pwd2, (unsigned)strlen(temp_pwd2));
            cvs_MD5Final(tempheader.pwd_hash, &ctx);
        }
        else
        {
            if(!pfread(tempheader.pwd_hash,sizeof(tempheader.pwd_hash),f,true))
            {
                return qe_invalid;
            }
        }
        
        if(!p_igetw(&tempheader.internal,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempheader.quest_number,f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(tempheader.version,sizeof(tempheader.version),f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(tempheader.minver,sizeof(tempheader.minver),f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(tempheader.title,sizeof(tempheader.title),f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(tempheader.author,sizeof(tempheader.author),f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempheader.use_keyfile,f,true))
        {
            return qe_invalid;
        }
        
        /*
          if(!pfread(tempheader.data_flags,sizeof(tempheader.data_flags),f,true))
          {
          return qe_invalid;
          }
          */
        if(!p_getc(&tempheader.data_flags[ZQ_TILES],f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(&dummybuf,4,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&tempheader.data_flags[ZQ_CHEATS2],f,true))
        {
            return qe_invalid;
        }
        
        if(!pfread(dummybuf,14,f,true))
        {
            return qe_invalid;
        }
        
        templatepath_len=sizeof(tempheader.templatepath);
        
        if(version==1)
        {
            templatepath_len=280;
        }
        
        if(!pfread(tempheader.templatepath,templatepath_len,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_getc(&temp_map_count,f,true))
        {
            return qe_invalid;
        }
	
    }
    
q255_header_done:
    if(keepdata==true)
    {
        memcpy(Header, &tempheader, sizeof(tempheader));
        map_count=temp_map_count;
        memcpy(midi_flags, temp_midi_flags, MIDIFLAGS_SIZE);
    }

    quest_header_zelda_version = tempheader.zelda_version;
    quest_header_zelda_build = tempheader.build;
    //forced emulation patches, on by default
    if ( quest_header_zelda_version < 0x250 ) 
    {
	emulation_patches[emu8WAYSHOTSFX] = 1;    
	emulation_patches[emu210BOMBCHU] = 1;    
    }
    if ( quest_header_zelda_version == 0x250 && quest_header_zelda_build < 29 )
    {
	emulation_patches[emu210BOMBCHU] = 1;
    }
        
    
    return 0;
}

int readrules(PACKFILE *f, zquestheader *Header, bool keepdata)
{
    int dummy;
    zquestheader tempheader;
    word s_version=0;
    
    memcpy(&tempheader, Header, sizeof(tempheader));
    
    if(tempheader.zelda_version >= 0x193)
    {
        //section version info
        if(!p_igetw(&s_version,f,true))
        {
            return qe_invalid;
        }
        
        if(!p_igetw(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //section size
        if(!p_igetl(&dummy,f,true))
        {
            return qe_invalid;
        }
        
        //finally...  section data
        if(!pfread(quest_rules,QUESTRULES_SIZE,f,true))
        {
            return qe_invalid;
        }
    }
    
    //al_trace("Rules version %d\n", s_version);
    
    memcpy(deprecated_rules, quest_rules, QUESTRULES_SIZE);
    quest_ewpn_offset_rule_saved = get_bit(deprecated_rules, qr_OFFSETEWPNCOLLISIONFIX) ? 1 : 0;

    if(keepdata && tempheader.zelda_version == 0x250 && tempheader.build >= 20 && tempheader.build <= 28)
        al_trace("Offset enemy weapon collision rule as saved: %d (2.50 build %d)\n", quest_ewpn_offset_rule_saved, tempheader.build);

    if(s_version<2)
    {
        set_bit(quest_rules,14,0);
        set_bit(quest_rules,27,0);
        set_bit(quest_rules,28,0);
        set_bit(quest_rules,29,0);
        set_bit(quest_rules,30,0);
        set_bit(quest_rules,32,0);
        set_bit(quest_rules,36,0);
        set_bit(quest_rules,49,0);
        set_bit(quest_rules,50,0);
        set_bit(quest_rules,51,0);
        set_bit(quest_rules,68,0);
        set_bit(quest_rules,75,0);
        set_bit(quest_rules,76,0);
        set_bit(quest_rules,98,0);
        set_bit(quest_rules,110,0);
        set_bit(quest_rules,113,0);
        set_bit(quest_rules,116,0);
        set_bit(quest_rules,102,0);
        set_bit(quest_rules,132,0);
    }
    
    //Now, do any updates...
    if((tempheader.zelda_version < 0x211)||((tempheader.zelda_version == 0x211)&&(tempheader.build<18)))
    {
        set_bit(quest_rules, qr_SMOOTHVERTICALSCROLLING,1);
        set_bit(quest_rules, qr_REPLACEOPENDOORS, 1);
        set_bit(quest_rules, qr_OLDLENSORDER, 1);
        set_bit(quest_rules, qr_NOFAIRYGUYFIRES, 1);
        set_bit(quest_rules, qr_TRIGGERSREPEAT, 1);
    }
    
    if((tempheader.zelda_version < 0x193)||((tempheader.zelda_version == 0x193)&&(tempheader.build<3)))
    {
        set_bit(quest_rules,qr_WALLFLIERS,1);
    }
    
    if((tempheader.zelda_version < 0x193)||((tempheader.zelda_version == 0x193)&&(tempheader.build<4)))
    {
        set_bit(quest_rules,qr_NOBOMBPALFLASH,1);
    }
    
    if((tempheader.zelda_version < 0x193)||((tempheader.zelda_version == 0x193)&&(tempheader.build<3)))
    {
        set_bit(quest_rules,qr_NOSCROLLCONTINUE,1);
    }
    
    if(tempheader.zelda_version == 0x210)
    {
        set_bit(quest_rules, qr_NOSCROLLCONTINUE, get_bit(quest_rules, qr_CMBCYCLELAYERS));
        set_bit(quest_rules, qr_CMBCYCLELAYERS, 0);
    }
    
    if(tempheader.zelda_version <= 0x210)
    {
        set_bit(quest_rules,qr_OLDSTYLEWARP,1);
    }
    
    //might not be correct
    if(tempheader.zelda_version < 0x210)
    {
        set_bit(deprecated_rules, qr_OLDTRIBBLES_DEP,1);
        set_bit(quest_rules, qr_OLDHOOKSHOTGRAB,1);
    }
    
    if(tempheader.zelda_version == 0x210)
    {
        set_bit(deprecated_rules, qr_OLDTRIBBLES_DEP, get_bit(quest_rules, qr_DMGCOMBOPRI));
        set_bit(quest_rules, qr_DMGCOMBOPRI, 0);
    }
    
    if(tempheader.zelda_version < 0x211 || (tempheader.zelda_version == 0x211 && tempheader.build<15))
    {
        set_bit(quest_rules, qr_OLDPICKUP,1);
    }
    
    if(tempheader.zelda_version < 0x211 || (tempheader.zelda_version == 0x211 && tempheader.build < 18))
    {
        set_bit(quest_rules,qr_NOSOLIDDAMAGECOMBOS, 1);
        set_bit(quest_rules, qr_ITEMPICKUPSETSBELOW, 1); // broke around build 400
    }
    
    if(tempheader.zelda_version < 0x250) // version<0x250 checks for beta 18; build was set to 18 prematurely
    {
        set_bit(quest_rules,qr_HOOKSHOTDOWNBUG, 1);
    }
    
    if(tempheader.zelda_version == 0x250 && tempheader.build == 24) // Annoying...
    {
        set_bit(quest_rules,qr_PEAHATCLOCKVULN, 1);
    }
    
    if(tempheader.zelda_version < 0x250 || (tempheader.zelda_version == 0x250 && tempheader.build<28))
    {
        set_bit(quest_rules, qr_OFFSCREENWEAPONS, 1);
    }
    
    //Bombchu and bitmap fix.
    if(tempheader.zelda_version == 0x250)
    {
	    if(tempheader.build < 29)
	    {
		set_bit(quest_rules, qr_BITMAPOFFSETFIX, 1);
		set_bit(quest_rules, qr_BOMBCHUSUPERBOMB, 1);
		emulation_patches[emu210BOMBCHU] = 1;
	    }
		
	    else if ( tempheader.build == 29 || tempheader.build == 30 )
	    {
		emulation_patches[emu210BOMBCHU] = 0;
	    }
    }
		    
     
    //Fuck it. Now the user can toggle this for 2.50.0 and 2.50.1 quests. 
    if(tempheader.zelda_version < 0x250 || (tempheader.zelda_version == 0x250 && tempheader.build<29)) //Gleeok's thing here. 
    //if(tempheader.zelda_version < 0x250 || (tempheader.zelda_version == 0x250 && tempheader.build<24)) //ZoriaRPG, here. 
    {
        // qr_OFFSETEWPNCOLLISIONFIX
        // All 'official' quests need this disabled.
        // All 2.10 and lower quests need this enabled to preseve compatability.
        // All 2.11 - 2.5.1 quests should have it set also, due to a bug in about half of all the betas.
	    
	
	    //~Gleeok
		set_bit(quest_rules, qr_OFFSETEWPNCOLLISIONFIX, 1); //This has to be set!!!!
	/*
	  I have no clue what Gleeok means here. I tested SIX quest files, CREATED in three versions of ZQuest:
		2.50.0, bit set off (b24)
		2.50.0, bit set on (b24)
		2.50.1, bit set off (b28)
		2.50.1, bit set on (b28)
		2.50.2, bit set off (b29)
		2.50.2, bit set on (b29)
		If we check build < 29, then quests made in 2.50.0 and possibly 2.50.1 have
		the bit forced on, when it wasn't intended.
	    
		Unless the actual BEHAVIOUR of this bit has changed (this needs verification), 
		then builds 24, 28, 29, 30, 31, and 32 should never force this bit on. 
		
		It is certainly possible that quests made prior to build 24 (2.50.0 release) have this wrong.
		I would need to check every RC to see, and backtrack from there. 
		-ZoriaRPG ( 16th February, 2019 )
	*/
		
		// Broke in build 695
		if(tempheader.zelda_version>=0x211 && tempheader.build>=18)
            set_bit(quest_rules, qr_BROKENSTATUES, 1);
    }
    
    if(s_version < 3)
    {
        set_bit(quest_rules, qr_HOLDNOSTOPMUSIC, 1);
        set_bit(quest_rules, qr_CAVEEXITNOSTOPMUSIC, 1);
    }
    
    if(s_version<4)
    {
        set_bit(quest_rules,10,0);
    }
    
    if(s_version<5)
    {
        set_bit(quest_rules,27,0);
    }
    
    if(s_version<6)
    {
        set_bit(quest_rules,46,0);
    }
    
    if(s_version<7) // January 2008
    {
        set_bit(quest_rules,qr_HEARTSREQUIREDFIX,0);
        set_bit(quest_rules,qr_PUSHBLOCKCSETFIX,1);
    }
    
    if(s_version<8)
    {
        set_bit(quest_rules, 12, 0);
    }
    else
    {
        set_bit(deprecated_rules, 12, 0);
    }
    
    if(s_version<9) // October 2008
    {
        set_bit(quest_rules,qr_NOROPE2FLASH_DEP,0);
        set_bit(quest_rules,qr_NOBUBBLEFLASH_DEP,0);
        set_bit(quest_rules,qr_GHINI2BLINK_DEP,0);
        set_bit(quest_rules,qr_PHANTOMGHINI2_DEP,0);
    }
    
    if(s_version<10) // December 2008
    {
        set_bit(quest_rules,qr_NOCLOCKS_DEP,0);
        set_bit(quest_rules, qr_ALLOW10RUPEEDROPS_DEP,0);
    }
    
    if(s_version<11) // April 2009
    {
        set_bit(quest_rules,qr_SLOWENEMYANIM_DEP,0);
    }
    
    if(s_version<12)  // December 2009
    {
        set_bit(quest_rules,qr_BRKBLSHLDS_DEP,0);
        set_bit(quest_rules, qr_OLDTRIBBLES_DEP,0);
    }
    
    //if(tempheader.zelda_version < 0x250 || (tempheader.zelda_version == 0x250 && tempheader.build < 24))
    if(s_version < 13)
    {
        set_bit(quest_rules,qr_SHOPCHEAT, 1);
    }
    
    // Not entirely sure this is the best place for this...
    memset(extra_rules, 0, EXTRARULES_SIZE);
    if(tempheader.zelda_version < 0x250 || (tempheader.zelda_version == 0x250 && tempheader.build<29))
    {
        set_bit(extra_rules, er_BITMAPOFFSET, 1);
        set_bit(quest_rules, qr_BITMAPOFFSETFIX, 1);
    }
    //required because quest templates also used this bit, although
    //it never did anything, before. -Z
    if ( tempheader.zelda_version == 0x250 )
    {
	    if( tempheader.build == 29 || tempheader.build == 30 || tempheader.build == 31 )
	    {
		set_bit(extra_rules, er_BITMAPOFFSET, 0);
		set_bit(quest_rules, qr_BITMAPOFFSETFIX, 0);    
	    }
    }
    //Sideview spikes in 2.50.0
    if(tempheader.zelda_version < 0x250 || (tempheader.zelda_version == 0x250 && tempheader.build<27)) //2.50.1RC3
    {
        set_bit(quest_rules, qr_OLDSIDEVIEWSPIKES, 1);
    }
    //more 2.50 fixes -Z
    if(tempheader.zelda_version < 0x250 || (tempheader.zelda_version == 0x250 && tempheader.build<31))
    {
        set_bit(extra_rules, er_MAGICCOSTSWORD, 1);
        set_bit(quest_rules, qr_NOGANONINTRO, 0);
	set_bit(extra_rules, er_BROKENCHARINTDRAWING, 1);
    }
    
    if(tempheader.zelda_version < 0x193)
    {
        set_bit(extra_rules, er_SHORTDGNWALK, 1);
    }
    
    if(keepdata==true)
    {
        memcpy(Header, &tempheader, sizeof(tempheader));
    }
    
    return 0;
}

/*
  switch (ret) {
  case 0:
  break;

  case qe_invalid:
  goto invalid;
  break;
  default:
  pack_fclose(f);
  if(!oldquest)
  delete_file(tmpfilename);
  return ret;
  break;
  }
  */

const char *skip_text[skip_max]=
{
    "skip_header", "skip_rules", "skip_strings", "skip_misc",
    "skip_tiles", "skip_combos", "skip_comboaliases", "skip_csets",
    "skip_maps", "skip_dmaps", "skip_doors", "skip_items",
    "skip_weapons", "skip_colors", "skip_icons", "skip_initdata",
    "skip_guys", "skip_linksprites", "skip_subscreens", "skip_ffscript",
    "skip_sfx", "skip_midis", "skip_cheats", "skip_itemdropsets",
    "skip_favorites"
};

// -qst-sections in.qst report.txt: lists a quest's sections with their format
// versions next to the versions this build reads. Reads the file only.
int dump_quest_sections(const char *filename, const char *report)
{
    static const struct { dword id; int ours; } known[] =
    {
        { ID_HEADER, V_HEADER }, { ID_RULES, V_RULES }, { ID_STRINGS, V_STRINGS }, { ID_MISC, V_MISC },
        { ID_TILES, V_TILES }, { ID_COMBOS, V_COMBOS }, { ID_CSETS, V_CSETS }, { ID_MAPS, V_MAPS },
        { ID_DMAPS, V_DMAPS }, { ID_DOORS, V_DOORS }, { ID_ITEMS, V_ITEMS }, { ID_WEAPONS, V_WEAPONS },
        { ID_COLORS, V_COLORS }, { ID_ICONS, V_ICONS }, { ID_INITDATA, V_INITDATA }, { ID_GUYS, V_GUYS },
        { ID_MIDIS, V_MIDIS }, { ID_CHEATS, V_CHEATS }, { ID_COMBOALIASES, V_COMBOALIASES },
        { ID_LINKSPRITES, V_LINKSPRITES }, { ID_SUBSCREEN, V_SUBSCREEN }, { ID_ITEMDROPSETS, V_ITEMDROPSETS },
        { ID_FAVORITES, V_FAVORITES }, { ID_FFSCRIPT, V_FFSCRIPT }, { ID_SFX, V_SFX }
    };
    int open_error = 0;
    char deletefilename[1024];
    deletefilename[0] = 0;
    PACKFILE *f = open_quest_file(&open_error, filename, deletefilename, true, true, false);

    if(!f)
        return open_error;

    FILE *out = fopen(report, "w");
    char id_str[sizeof(((zquestheader*)0)->id_str)];
    int ret = qe_invalid;

    if(out && pfread(id_str, sizeof(id_str), f, true))
    {
        fprintf(out, "id string: %.*s\n", (int)sizeof(id_str), id_str);
        dword section_id, size;
        word version, cversion;

        while(p_mgetl(&section_id, f, true))
        {
            if(!p_igetw(&version, f, true) || !p_igetw(&cversion, f, true))
                break;

            // two sections grew a field between the versions and the size
            if(section_id == ID_RULES && version > 16)
            {
                dword extra;
                p_igetl(&extra, f, true);
            }
            else if(section_id == ID_FFSCRIPT && version >= 18)
            {
                word extra;
                p_igetw(&extra, f, true);
            }

            if(!p_igetl(&size, f, true))
                break;

            int ours = -1;

            for(size_t i = 0; i < sizeof(known) / sizeof(known[0]); ++i)
                if(known[i].id == section_id)
                    ours = known[i].ours;

            fprintf(out, "%c%c%c%c  version %3d  ours %3d  cversion %2d  %9lu bytes%s\n",
                    (char)(section_id >> 24), (char)(section_id >> 16), (char)(section_id >> 8), (char)section_id,
                    version, ours, cversion, (unsigned long)size,
                    ours < 0 ? "  UNKNOWN" : (version > ours ? "  NEWER" : ""));

            long skip = (long)size;

            if(section_id == ID_HEADER && size >= 3)
            {
                word zv;
                byte build;
                p_igetw(&zv, f, true);
                p_getc(&build, f, true);
                fprintf(out, "      program version 0x%x build %d\n", zv, build);
                skip -= 3;
            }

            if(pack_fseek(f, skip))
                break;
        }

        ret = qe_OK;
    }

    if(out)
        fclose(out);

    pack_fclose(f);

    if(deletefilename[0])
        delete_file(deletefilename);

    return ret;
}

int loadquest(const char *filename, zquestheader *Header, miscQdata *Misc, zctune *tunes, bool show_progress, bool compressed, bool encrypted, bool keepall, byte *skip_flags)
{
    combosread=false;
    mapsread=false;
    fixffcs=false;
    
    if(get_debug()&&(key[KEY_LSHIFT]||key[KEY_RSHIFT]))
    {
        keepall=false;
        jwin_alert("Load Quest","Data retention disabled.",NULL,NULL,"OK",NULL,13,27,lfont);
    }
    
    //  show_progress=true;
    char tmpfilename[32];
    temp_name(tmpfilename);
//  char percent_done[30];
    bool catchup=false;
    byte tempbyte;
    word old_map_count=map_count;
    
    byte old_quest_rules[QUESTRULES_SIZE];
    byte old_extra_rules[EXTRARULES_SIZE];
    byte old_midi_flags[MIDIFLAGS_SIZE];
    
    if(keepall==false||get_bit(skip_flags, skip_rules))
    {
        memcpy(old_quest_rules, quest_rules, QUESTRULES_SIZE);
        memcpy(old_extra_rules, extra_rules, EXTRARULES_SIZE);
    }
    
    if(keepall==false||get_bit(skip_flags, skip_midis))
    {
        memcpy(old_midi_flags, midi_flags, MIDIFLAGS_SIZE);
    }
    
    
    if(keepall&&!get_bit(skip_flags, skip_ffscript))
    {
        zScript.clear();
        globalmap.clear();
        ffcmap.clear();
        itemmap.clear();
        
        for(int i=0; i<NUMSCRIPTFFC-1; i++)
        {
            ffcmap[i] = pair<string,string>("","");
        }
        
        globalmap[0] = pair<string,string>("Slot 1: ~Init", "~Init");
        
        for(int i=1; i<NUMSCRIPTGLOBAL; i++)
        {
            globalmap[i] = pair<string,string>("","");
        }
        
        //globalmap[3] = pair<string,string>("Slot 4: ~Continue", "~Continue");
        for(int i=0; i<NUMSCRIPTITEM-1; i++)
        {
            itemmap[i] = pair<string,string>("","");
        }
        
        reset_scripts();
    }
    
#ifdef ZC_ZQEDITOR
    // Set by readinitdata for old quests and never cleared, so it carried into every quest
    // opened later in the session: their Pols Voice step was halved, then saved that way.
    // (The player still behaves as 2.53 did here.)
    fixpolsvoice = false;
#endif
    zquestheader tempheader;
    memset(&tempheader, 0, sizeof(zquestheader));
    
    // oldquest flag is set when an unencrypted qst file is suspected.
    bool oldquest = false;
    int open_error=0;
    char deletefilename[1024];
    PACKFILE *f=open_quest_file(&open_error, filename, deletefilename, compressed, encrypted, show_progress);
    
    if(!f)
        return open_error;
        
    int ret=0;
    
    //header
    box_out("Reading Header...");
    if(qst_section_hook) qst_section_hook(f, ID_HEADER, true);
    ret=readheader(f, &tempheader, true);
    if(qst_section_hook) qst_section_hook(f, ID_HEADER, false);
    checkstatus(ret);
    box_out("okay.");
    box_eol();
    al_trace("Made in ZQuest %x Beta %d\n",tempheader.zelda_version, tempheader.build);

    if(tempheader.zelda_version == 0x255 && q255_sections_hook)
    {
        ret=q255_sections_hook(f, &tempheader, Misc, tunes, keepall, skip_flags);
        checkstatus(ret);
    }
    else if(tempheader.zelda_version>=0x193)
    {
        dword section_id;
        
        //section id
        if(!p_mgetl(&section_id,f,true))
        {
            return qe_invalid;
        }
        
        while(!pack_feof(f))
        {
            if(qst_section_hook) qst_section_hook(f, catchup ? 0xFFFFFFFF : section_id, true);

            switch(section_id)
            {
            case ID_RULES:

                //rules
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Rules...");
                ret=readrules(f, &tempheader, keepall&&!get_bit(skip_flags, skip_rules));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_STRINGS:
            
                //strings
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Strings...");
                ret=readstrings(f, &tempheader, keepall&&!get_bit(skip_flags, skip_strings));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_MISC:
            
                //misc data
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Misc. Data...");
                ret=readmisc(f, &tempheader, Misc, keepall&&!get_bit(skip_flags, skip_misc));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_TILES:
            
                //tiles
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Tiles...");
                ret=readtiles(f, newtilebuf, &tempheader, tempheader.zelda_version, tempheader.build, 0, NEWMAXTILES, false, keepall&&!get_bit(skip_flags, skip_tiles));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_COMBOS:
            
                //combos
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Combos...");
                ret=readcombos(f, &tempheader, tempheader.zelda_version, tempheader.build, 0, MAXCOMBOS, keepall&&!get_bit(skip_flags, skip_combos));
                combosread=true;
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_COMBOALIASES:
            
                //combo aliases
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Combo Aliases...");
                ret=readcomboaliases(f, &tempheader, tempheader.zelda_version, tempheader.build, keepall&&!get_bit(skip_flags, skip_comboaliases));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_CSETS:
            
                //color data
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Color Data...");
                ret=readcolordata(f, Misc, tempheader.zelda_version, tempheader.build, 0, newerpdTOTAL, keepall&&!get_bit(skip_flags, skip_csets));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_MAPS:
            
                //maps
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Maps...");
                ret=readmaps(f, &tempheader, keepall&&!get_bit(skip_flags, skip_maps));
                mapsread=true;
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_DMAPS:
            
                //dmaps
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading DMaps...");
                ret=readdmaps(f, &tempheader, tempheader.zelda_version, tempheader.build, 0, MAXDMAPS, keepall&&!get_bit(skip_flags, skip_dmaps));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_DOORS:
            
                //door combo sets
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Doors...");
                ret=readdoorcombosets(f, &tempheader, keepall&&!get_bit(skip_flags, skip_doors));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_ITEMS:
            
                //items
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Items...");
                ret=readitems(f, tempheader.zelda_version, tempheader.build, keepall&&!get_bit(skip_flags, skip_items));
                checkstatus(ret);
                
                box_out("okay.");
                box_eol();
                break;
                
            case ID_WEAPONS:
            
                //weapons
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Weapons...");
                ret=readweapons(f, &tempheader, keepall&&!get_bit(skip_flags, skip_weapons));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_COLORS:
            
                //misc. colors
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Misc. Colors...");
                ret=readmisccolors(f, &tempheader, Misc, keepall&&!get_bit(skip_flags, skip_colors));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_ICONS:
            
                //game icons
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Game Icons...");
                ret=readgameicons(f, &tempheader, Misc, keepall&&!get_bit(skip_flags, skip_icons));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_INITDATA:
            
                //initialization data
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Init. Data...");
                ret=readinitdata(f, &tempheader, keepall&&!get_bit(skip_flags, skip_initdata));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                
                if(keepall&&!get_bit(skip_flags, skip_subscreens))
                {
                    if(zinit.subscreen!=ssdtMAX)  //not using custom subscreens
                    {
                        setupsubscreens();
                        
                        for(int i=0; i<MAXDMAPS; ++i)
                        {
                            int type=DMaps[i].type&dmfTYPE;
                            DMaps[i].active_subscreen=(type == dmOVERW || type == dmBSOVERW)?0:1;
                            DMaps[i].passive_subscreen=(get_bit(quest_rules,qr_ENABLEMAGIC))?0:1;
                        }
                    }
                }
                
                if(keepall&&!get_bit(skip_flags, skip_sfx))
                {
                    setupsfx();
                }
                
                if(keepall&&!get_bit(skip_flags, skip_itemdropsets))
                {
                    init_item_drop_sets();
                }
                
                if(keepall&&!get_bit(skip_flags, skip_favorites))
                {
                    init_favorites();
                }
                
                break;
                
            case ID_GUYS:
            
                //guys
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Custom Guy Data...");
                ret=readguys(f, &tempheader, keepall&&!get_bit(skip_flags, skip_guys));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_LINKSPRITES:
            
                //link sprites
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Custom Link Sprite Data...");
                ret=readlinksprites(f, &tempheader, keepall&&!get_bit(skip_flags, skip_linksprites));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_SUBSCREEN:
            
                //custom subscreens
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Custom Subscreen Data...");
                ret=readsubscreens(f, &tempheader, keepall&&!get_bit(skip_flags, skip_subscreens));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_FFSCRIPT:
            
                //Freeform combo scripts
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading FF Script Data...");
                ret=readffscript(f, &tempheader, keepall&&!get_bit(skip_flags, skip_ffscript));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_SFX:
            
                //SFX data
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading SFX Data...");
                ret=readsfx(f, &tempheader, keepall&&!get_bit(skip_flags, skip_sfx));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_MIDIS:
            
                //midis
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Tunes...");
                ret=readtunes(f, &tempheader, tunes, keepall&&!get_bit(skip_flags, skip_midis));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_CHEATS:
            
                //cheat codes
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Cheat Codes...");
                ret=readcheatcodes(f, &tempheader, keepall&&!get_bit(skip_flags, skip_cheats));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_ITEMDROPSETS:
            
                //item drop sets
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Item Drop Sets...");
                ret=readitemdropsets(f, tempheader.zelda_version, tempheader.build, keepall&&!get_bit(skip_flags, skip_itemdropsets));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            case ID_FAVORITES:
            
                //favorite combos and combo aliases
                if(catchup)
                {
                    box_out("found.");
                    box_eol();
                    catchup=false;
                }
                
                box_out("Reading Favorite Combos...");
                ret=readfavorites(f, tempheader.zelda_version, tempheader.build, keepall&&!get_bit(skip_flags, skip_favorites));
                checkstatus(ret);
                box_out("okay.");
                box_eol();
                break;
                
            default:
                if(!catchup)
                {
                    box_out("Bad token!  Searching...");
                    box_eol();
                }
                
                catchup=true;
                break;
            }

            if(qst_section_hook) qst_section_hook(f, section_id, false);

            if(catchup)
            {
                //section id
                section_id=(section_id<<8);
                
                if(!p_getc(&tempbyte,f,true))
                {
                    return qe_invalid;
                }
                
                section_id+=tempbyte;
            }
            
            else
            {
                //section id
                if(!pack_feof(f))
                {
                    if(!p_mgetl(&section_id,f,true))
                    {
                        return qe_invalid;
                    }
                }
            }
        }
    }
    else
    {
        if(qst_section_hook) qst_section_hook(f, 0, true);  // no sections before 1.93: the whole body

        //rules
        box_out("Reading Rules...");
        ret=readrules(f, &tempheader, keepall&&!get_bit(skip_flags, skip_rules));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //strings
        box_out("Reading Strings...");
        ret=readstrings(f, &tempheader, keepall&&!get_bit(skip_flags, skip_strings));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //door combo sets
        box_out("Reading Doors...");
        ret=readdoorcombosets(f, &tempheader, keepall&&!get_bit(skip_flags, skip_doors));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //dmaps
        box_out("Reading DMaps...");
        ret=readdmaps(f, &tempheader, tempheader.zelda_version, tempheader.build, 0, MAXDMAPS, keepall&&!get_bit(skip_flags, skip_dmaps));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        // misc data
        box_out("Reading Misc. Data...");
        ret=readmisc(f, &tempheader, Misc, keepall&&!get_bit(skip_flags, skip_misc));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //items
        box_out("Reading Items...");
        ret=readitems(f, tempheader.zelda_version, tempheader.build, keepall&&!get_bit(skip_flags, skip_items));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //weapons
        box_out("Reading Weapons...");
        ret=readweapons(f, &tempheader, keepall&&!get_bit(skip_flags, skip_weapons));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //guys
        box_out("Reading Custom Guy Data...");
        ret=readguys(f, &tempheader, keepall&&!get_bit(skip_flags, skip_guys));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //maps
        box_out("Reading Maps...");
        ret=readmaps(f, &tempheader, keepall&&!get_bit(skip_flags, skip_maps));
        mapsread=true;
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //combos
        box_out("Reading Combos...");
        ret=readcombos(f, &tempheader, tempheader.zelda_version, tempheader.build, 0, MAXCOMBOS, keepall&&!get_bit(skip_flags, skip_combos));
        combosread=true;
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //color data
        box_out("Reading Color Data...");
        ret=readcolordata(f, Misc, tempheader.zelda_version, tempheader.build, 0, newerpdTOTAL, keepall&&!get_bit(skip_flags, skip_csets));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //tiles
        box_out("Reading Tiles...");
        ret=readtiles(f, newtilebuf, &tempheader, tempheader.zelda_version, tempheader.build, 0, NEWMAXTILES, false, keepall&&!get_bit(skip_flags, skip_tiles));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //midis
        box_out("Reading Tunes...");
        ret=readtunes(f, &tempheader, tunes, keepall&&!get_bit(skip_flags, skip_midis));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //cheat codes
        box_out("Reading Cheat Codes...");
        ret=readcheatcodes(f, &tempheader, keepall&&!get_bit(skip_flags, skip_cheats));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        //initialization data
        box_out("Reading Init. Data...");
        ret=readinitdata(f, &tempheader, keepall&&!get_bit(skip_flags, skip_initdata));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        if(keepall&&!get_bit(skip_flags, skip_subscreens))
        {
            setupsubscreens();
            
            for(int i=0; i<MAXDMAPS; ++i)
            {
                int type=DMaps[i].type&dmfTYPE;
                DMaps[i].active_subscreen=(type == dmOVERW || type == dmBSOVERW)?0:1;
                DMaps[i].passive_subscreen=(get_bit(quest_rules,qr_ENABLEMAGIC))?0:1;
            }
        }
        
        box_out("Setting Up Default Sound Effects...");
        
        if(keepall&&!get_bit(skip_flags, skip_sfx))
            setupsfx();
            
        box_out("okay.");
        box_eol();
        
        //link sprites
        box_out("Reading Custom Link Sprite Data...");
        ret=readlinksprites2(f, -1, 0, keepall&&!get_bit(skip_flags, skip_linksprites));
        checkstatus(ret);
        box_out("okay.");
        box_eol();
        
        box_out("Setting Up Default Item Drop Sets...");
        ret=readitemdropsets(f, -1, 0, keepall&&!get_bit(skip_flags, skip_itemdropsets));
        box_out("okay.");
        box_eol();

        if(qst_section_hook) qst_section_hook(f, 0, false);
    }

    // check data
    if(f)
    {
        // whatever follows the last part (some files carry a few bytes no reader looks at)
        if(qst_section_hook) qst_section_hook(f, 0xFFFFFFFE, true);
        pack_fclose(f);
    }
    
    if(!oldquest)
    {
        if(exists(tmpfilename))
        {
            delete_file(tmpfilename);
        }
    }
    
    if(fixffcs && combosread && mapsread)
    {
        for(int i=0; i<map_count; i++)
        {
            for(int j=0; j<MAPSCRS; j++)
            {
                for(int m=0; m<32; m++)
                {
                    if(combobuf[TheMaps[(i*MAPSCRS)+j].ffdata[m]].type == cCHANGE)
                        TheMaps[(i*MAPSCRS)+j].ffflags[m]|=ffCHANGER;
                }
            }
        }
    }
    
    if(get_bit(quest_rules, qr_CONTFULL_DEP))
    {
        set_bit(quest_rules, qr_CONTFULL_DEP, 0);
        set_bit(zinit.misc, idM_CONTPERCENT, 1);
        zinit.cont_heart=100;
        zinit.start_heart=zinit.hc;
    }
    
    box_out("Done.");
    box_eol();
    box_end(false);
    
//  if (keepall==true||!get_bit(skip_flags, skip_header))
    if(keepall&&!get_bit(skip_flags, skip_header))
    {
        memcpy(Header, &tempheader, sizeof(tempheader));
    }
    
    if(!keepall||get_bit(skip_flags, skip_maps))
    {
        map_count=old_map_count;
    }
    
    if(!keepall||get_bit(skip_flags, skip_rules))
    {
        memcpy(quest_rules, old_quest_rules, QUESTRULES_SIZE);
        memcpy(extra_rules, old_extra_rules, EXTRARULES_SIZE);
    }
    
    if(!keepall||get_bit(skip_flags, skip_midis))
    {
        memcpy(midi_flags, old_midi_flags, MIDIFLAGS_SIZE);
    }
    
    if(deletefilename[0] && exists(deletefilename))
    {
        delete_file(deletefilename);
    }
    
    return qe_OK;
    
invalid:
    box_out("error.");
    box_eol();
    box_end(LOAD_ERROR_PAUSE);
    
    if(f)
    {
        pack_fclose(f);
    }
    
    if(!oldquest)
    {
        if(exists(tmpfilename))
        {
            delete_file(tmpfilename);
        }
        
        if(deletefilename[0] && exists(deletefilename))
        {
            delete_file(deletefilename);
        }
    }
    
    return qe_invalid;
    
}

/*** end of qst.cc ***/

