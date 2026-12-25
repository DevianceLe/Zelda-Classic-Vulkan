//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  qst_scripts.cpp
//
//  Loading a quest's scripts, and the check that their jumps stay inside them.
//  (part of qst.cpp until X.18)
//
//--------------------------------------------------------

#include "qst_local.h"

int readffscript(PACKFILE *f, zquestheader *Header, bool keepdata)
{
    int dummy;
    word s_version=0, s_cversion=0;
    byte numscripts=0;
    numscripts=numscripts; //to avoid unused variables warnings
    int ret;
    
    //section version info
    if(!p_igetw(&s_version,f,true))
    {
        return qe_invalid;
    }
    
    if(!p_igetw(&s_cversion,f,true))
    {
        return qe_invalid;
    }
    
    //al_trace("Scripts version %d\n", s_version);
    //section size
    if(!p_igetl(&dummy,f,true))
    {
        return qe_invalid;
    }
    
    //ZScriptVersion::setVersion(s_version); ~this ideally, but there's no ZC/ZQuest defines...
    setZScriptVersion(s_version); //Lumped in zelda.cpp and in zquest.cpp as zquest can't link ZScriptVersion
    
    //finally...  section data
    for(int i = 0; i < ((s_version < 2) ? NUMSCRIPTFFCOLD : NUMSCRIPTFFC); i++)
    {
        ret = read_one_ffscript(f, Header, keepdata, i, s_version, s_cversion, &ffscripts[i]);
        
        if(ret != 0) return qe_invalid;
    }
    
    if(s_version > 1)
    {
        for(int i = 0; i < NUMSCRIPTITEM; i++)
        {
            ret = read_one_ffscript(f, Header, keepdata, i, s_version, s_cversion, &itemscripts[i]);
            
            if(ret != 0) return qe_invalid;
        }
        
        for(int i = 0; i < NUMSCRIPTGUYS; i++)
        {
            ret = read_one_ffscript(f, Header, keepdata, i, s_version, s_cversion, &guyscripts[i]);
            
            if(ret != 0) return qe_invalid;
        }
        
        for(int i = 0; i < NUMSCRIPTWEAPONS; i++)
        {
            ret = read_one_ffscript(f, Header, keepdata, i, s_version, s_cversion, &wpnscripts[i]);
            
            if(ret != 0) return qe_invalid;
        }
        
        for(int i = 0; i < NUMSCRIPTSCREEN; i++)
        {
            ret = read_one_ffscript(f, Header, keepdata, i, s_version, s_cversion, &screenscripts[i]);
            
            if(ret != 0) return qe_invalid;
        }
        
        if(s_version > 4)
        {
            for(int i = 0; i < NUMSCRIPTGLOBAL; i++)
            {
                ret = read_one_ffscript(f, Header, keepdata, i, s_version, s_cversion, &globalscripts[i]);
                
                if(ret != 0) return qe_invalid;
            }
        }
        else
        {
            for(int i = 0; i < NUMSCRIPTGLOBALOLD; i++)
            {
                ret = read_one_ffscript(f, Header, keepdata, i, s_version, s_cversion, &globalscripts[i]);
                
                if(ret != 0) return qe_invalid;
            }
            
            if(globalscripts[GLOBAL_SCRIPT_CONTINUE] != NULL)
                delete [] globalscripts[GLOBAL_SCRIPT_CONTINUE];
                
            globalscripts[GLOBAL_SCRIPT_CONTINUE] = new ffscript[1];
            globalscripts[GLOBAL_SCRIPT_CONTINUE][0].command = 0xFFFF;
        }
        
        for(int i = 0; i < NUMSCRIPTLINK; i++)
        {
            ret = read_one_ffscript(f, Header, keepdata, i, s_version, s_cversion, &linkscripts[i]);
            
            if(ret != 0) return qe_invalid;
        }
    }
    
    if(s_version > 2)
    {
        // Size of the stored ZScript source. ZQuest always writes the real
        // length; refuse impossible values instead of allocating them.
        long bufsize;

        if(!p_igetl(&bufsize, f, true) || bufsize < 0 || bufsize > ZSCRIPT_MAX_SOURCE_SIZE)
        {
            al_trace("Invalid ZScript source size (%ld) in quest file\n", bufsize);
            return qe_invalid;
        }

        char * buf = new (std::nothrow) char[bufsize+1];

        if(!buf)
            return qe_invalid;

        if(!pfread(buf, bufsize, f, true))
        {
            delete[] buf;
            return qe_invalid;
        }

        buf[bufsize]=0;
        
        if(keepdata)
            zScript = string(buf);
            
        delete[] buf;
        word numffcbindings;
        p_igetw(&numffcbindings, f, true);
        
        for(int i=0; i<numffcbindings; i++)
        {
            word id;
            p_igetw(&id, f, true);
            p_igetl(&bufsize, f, true);
            buf = new char[bufsize+1];
            pfread(buf, bufsize, f, true);
            buf[bufsize]=0;
            
            //fix for buggy older saved quests -DD
            if(keepdata && id < NUMSCRIPTFFC-1)
                ffcmap[id].second = buf;
                
            delete[] buf;
        }
        
        word numglobalbindings;
        p_igetw(&numglobalbindings, f, true);
        
        for(int i=0; i<numglobalbindings; i++)
        {
            word id;
            p_igetw(&id, f, true);
            p_igetl(&bufsize, f, true);
            buf = new char[bufsize+1];
            pfread(buf, bufsize, f, true);
            buf[bufsize]=0;
            
			// id in principle should be valid, since slot assignment cannot assign a global script to a bogus slot.
			// However, because of a corruption bug, some 2.50.x quests contain bogus entries in the global bindings table.
			// Ignore these. -DD
            if(keepdata && id >= 0 && id < NUMSCRIPTGLOBAL)
            {
                //Disable old '~Continue's, they'd wreak havoc. Bit messy, apologies ~Joe
                if(strcmp(buf,"~Continue") == 0)
                {
                    globalmap[id].second = "";
                    
                    if(globalscripts[GLOBAL_SCRIPT_CONTINUE] != NULL)
                        globalscripts[GLOBAL_SCRIPT_CONTINUE][0].command = 0xFFFF;
                }
                else
                {
                    globalmap[id].second = buf;
                }
            }
            
            delete[] buf;
        }
        
        if(s_version > 3)
        {
            word numitembindings;
            p_igetw(&numitembindings, f, true);
            
            for(int i=0; i<numitembindings; i++)
            {
                word id;
                p_igetw(&id, f, true);
                p_igetl(&bufsize, f, true);
                buf = new char[bufsize+1];
                pfread(buf, bufsize, f, true);
                buf[bufsize]=0;
                
                //fix this too
                if(keepdata && id <NUMSCRIPTITEM-1)
                    itemmap[id].second = buf;
                    
                delete[] buf;
            }
        }
    }
    
    return 0;
}

//Eh?
bool is_string_command(int command)
{
    command = command;
    return false;
}

void reset_scripts()
{
    //OK, who spaced this? ;)
    for(int i=0; i<NUMSCRIPTFFC; i++)
    {
        if(ffscripts[i]!=NULL) delete [] ffscripts[i];
    }
    
    for(int i=0; i<NUMSCRIPTITEM; i++)
    {
        if(itemscripts[i]!=NULL) delete [] itemscripts[i];
    }
    
    for(int i=0; i<NUMSCRIPTGUYS; i++)
    {
        if(guyscripts[i]!=NULL) delete [] guyscripts[i];
    }
    
    for(int i=0; i<NUMSCRIPTWEAPONS; i++)
    {
        if(wpnscripts[i]!=NULL) delete [] wpnscripts[i];
    }
    
    for(int i=0; i<NUMSCRIPTSCREEN; i++)
    {
        if(screenscripts[i]!=NULL) delete [] screenscripts[i];
    }
    
    for(int i=0; i<NUMSCRIPTGLOBAL; i++)
    {
        if(globalscripts[i]!=NULL) delete [] globalscripts[i];
    }
    
    for(int i=0; i<NUMSCRIPTLINK; i++)
    {
        if(linkscripts[i]!=NULL) delete [] linkscripts[i];
    }
    
    
    for(int i=0; i<NUMSCRIPTFFC; i++)
    {
        ffscripts[i] = new ffscript[1];
        ffscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<NUMSCRIPTITEM; i++)
    {
        itemscripts[i] = new ffscript[1];
        itemscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<NUMSCRIPTGUYS; i++)
    {
        guyscripts[i] = new ffscript[1];
        guyscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<NUMSCRIPTWEAPONS; i++)
    {
        wpnscripts[i] = new ffscript[1];
        wpnscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<NUMSCRIPTSCREEN; i++)
    {
        screenscripts[i] = new ffscript[1];
        screenscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<NUMSCRIPTGLOBAL; i++)
    {
        globalscripts[i] = new ffscript[1];
        globalscripts[i][0].command = 0xFFFF;
    }
    
    for(int i=0; i<NUMSCRIPTLINK; i++)
    {
        linkscripts[i] = new ffscript[1];
        linkscripts[i][0].command = 0xFFFF;
    }
}

// Opcode values of the ZASM jump instructions. They are part of the quest file
// format (compiled scripts are stored in quests); ffscript.cpp checks at compile
// time that they match its ASM_DEFINE enum.
#define ZASM_GOTO       0x000B
#define ZASM_GOTOTRUE   0x0010
#define ZASM_GOTOFALSE  0x0011
#define ZASM_GOTOLESS   0x0012
#define ZASM_GOTOMORE   0x0013
#define ZASM_LOOP       0x0041

// Jump targets are absolute command indexes. ZQuest's compiler always produces
// targets inside the script, but a target outside it (a corrupt quest, or
// hand-written ZASM) made the engine read past the end of the script. Point
// such jumps at the script's terminator instead, so the script simply ends.
static void check_script_jumps(ffscript *script, long num_commands, int script_index)
{
    long len = num_commands + 1; // includes the guaranteed extra terminator

    for(long j = 0; j <= num_commands; j++)
    {
        if(script[j].command == 0xFFFF)
        {
            len = j + 1;
            break;
        }
    }

    for(long j = 0; j < len - 1; j++)
    {
        switch(script[j].command)
        {
        case ZASM_GOTO:
        case ZASM_GOTOTRUE:
        case ZASM_GOTOFALSE:
        case ZASM_GOTOLESS:
        case ZASM_GOTOMORE:
        case ZASM_LOOP:
            if(script[j].arg1 < 0 || script[j].arg1 >= len)
            {
                al_trace("Script %d: jump at command %ld targets %ld, outside the script (length %ld); it now ends the script\n",
                         script_index, j, script[j].arg1, len);
                script[j].arg1 = len - 1;
            }

            break;
        }
    }
}

int read_one_ffscript(PACKFILE *f, zquestheader *, bool keepdata, int script_index, word s_version, word , ffscript **script)
{

    //Please also update loadquest() when modifying this method -DD
    ffscript temp_script;
    temp_script.ptr=NULL;
    long num_commands=1000;
    
    if(s_version>=2)
    {
        if(!p_igetl(&num_commands,f,true))
        {
            return qe_invalid;
        }

        // ZQuest writes the script length including its 0xFFFF terminator,
        // so it is always at least 1.
        if(num_commands <= 0 || num_commands > ZSCRIPT_MAX_COMMANDS)
        {
            al_trace("Invalid script length (%ld) in quest file\n", num_commands);
            return qe_invalid;
        }
    }

    if(keepdata)
    {
        //FIXME:
        if((*script) != NULL) //Surely we want to do this regardless of keepdata?
            delete [](*script);

        // One extra entry holds a guaranteed 0xFFFF terminator, so a script
        // whose own terminator is missing stops instead of running off the end.
        (*script) = new (std::nothrow) ffscript[num_commands+1]; //memory leak

        if(!(*script))
            return qe_invalid;

        (*script)[num_commands].command = 0xFFFF;
        (*script)[num_commands].arg1 = 0;
        (*script)[num_commands].arg2 = 0;
        (*script)[num_commands].ptr = NULL;
    }
    
    for(int j=0; j<num_commands; j++)
    {
        if(!p_igetw(&(temp_script.command),f,true))
        {
            return qe_invalid;
        }
        
        if(temp_script.command == 0xFFFF)
        {
            if(keepdata)
                (*script)[j].command = 0xFFFF;
                
            break;
        }
        else
        {
            if(is_string_command(temp_script.command))
            {
            }
            else
            {
                if(!p_igetl(&(temp_script.arg1),f,keepdata))
                {
                    return qe_invalid;
                }
                
                if(!p_igetl(&(temp_script.arg2),f,keepdata))
                {
                    return qe_invalid;
                }
            }
            
            if(keepdata)
            {
                (*script)[j].command = temp_script.command;
                (*script)[j].arg1 = temp_script.arg1;
                (*script)[j].arg2 = temp_script.arg2;
                // I'll comment this out until the whole routine is finished using ptr
                //if(is_string_command(temp_script.command))
                //{
                //( *script)[j].ptr=(char *)zc_malloc(256);
                //memcpy((*script)[j].ptr, temp_script.ptr, 256);
                //}
            }
        }
    }

    if(keepdata)
        check_script_jumps(*script, num_commands, script_index);

    return 0;
}
