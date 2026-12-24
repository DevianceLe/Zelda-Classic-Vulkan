#ifndef __GTHREAD_HIDE_WIN32API
#define __GTHREAD_HIDE_WIN32API 1
#endif                            //prevent indirectly including windows.h

#include "precompiled.h" //always first
#include "port/game/zc_rng.h"       // the game's random numbers (2.55/3.0: upstream's generators)
#include "port/game/q30_math.h"     // zc_sin & co.: upstream's deterministic trig for 2.55/3.0 quests

#include <deque>
#include <map>
//#include <algorithm>
#include <string>
#include <sstream>
#include <math.h>
#include <cstdio>

#include "zc_math.h"
#include "zc_array.h"
#include "ffscript.h"
FFScript FFCore;
#include "zelda.h"
#include "link.h"
#include "guys.h"
#include "gamedata.h"
#include "zc_init.h"
#include "zsys.h"
#include "title.h"
#include "mem_debug.h"
#include "zscriptversion.h"
#include "rendertarget.h"
#include "port/game/q30_scripts.h"
#include "port/game/session_replay.h"
#include "port/game/q30_regions.h"
#include "port/game/q30_scripts_defs.h"

std::string z30_printf_text(const std::string &format, const std::vector<long> &args);   // below (ZC_SCRIPT_PRINTF)
void q30_set_dmap_midi_script(int dmap, long old_id);   // q30_audio.cpp
void q30_save_at_game_end();      // q30_scripts_sys.h: Game->SaveAndQuit/SaveAndContinue save after OnExit
#include "port/game/q30_inst_over.h"
#include "port/game/q30_triggers.h"   // generic script events (ffscript_engine)

extern word quest_header_zelda_version; //2.53 ONLY. In 2.55, we have an array for this in FFCore! -Z
extern word quest_header_zelda_build; //2.53 ONLY. In 2.55, we have an array for this in FFCore! -Z

using std::string;
using std::pair;
extern std::map<int, pair<string,string> > ffcmap;
extern std::map<int, pair<string,string> > globalmap;
extern std::map<int, pair<string, string> > itemmap;

#ifdef _FFDEBUG
//#include "ffdebug.h"
#endif

#include "ffdebug.h"

#ifdef _WIN32
// ConsoleLogger.cpp: implementation of the CConsoleLogger class.
//
//////////////////////////////////////////////////////////////////////

#include "ConsoleLogger.h"

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////



// CTOR: reset everything
CConsoleLogger::CConsoleLogger()
{
	InitializeCriticalSection();
	m_name[0]=0;
	m_hPipe = INVALID_HANDLE_VALUE;
}

// DTOR: delete everything
CConsoleLogger::~CConsoleLogger()
{
	DeleteCriticalSection();
	
	// Notice: Because we want the pipe to stay alive until all data is passed,
	//         it's better to avoid closing the pipe here....
	//Close();
}



//////////////////////////////////////////////////////////////////////////
// Create: create a new console (logger) with the following OPTIONAL attributes:
//
// lpszWindowTitle : window title
// buffer_size_x   : width
// buffer_size_y   : height
// logger_name     : pipe name . the default is f(this,time)
// helper_executable: which (and where) is the EXE that will write the pipe's output
//////////////////////////////////////////////////////////////////////////
long CConsoleLogger::Create(const char	*lpszWindowTitle/*=NULL*/,
							int			buffer_size_x/*=-1*/,int buffer_size_y/*=-1*/,
							const char	*logger_name/*=NULL*/,
							const char	*helper_executable/*=NULL*/)
{
	
	// Ensure there's no pipe connected
	if (m_hPipe != INVALID_HANDLE_VALUE)
	{
		DisconnectNamedPipe(m_hPipe);
		CloseHandle(m_hPipe);
		m_hPipe=INVALID_HANDLE_VALUE;
	}
	strcpy(m_name,"\\\\.\\pipe\\");

	
	if (!logger_name)
	{	// no name was give , create name based on the current address+time
		// (you can modify it to use PID , rand() ,...
		unsigned long now = GetTickCount();
		logger_name = m_name+ strlen(m_name);
		sprintf((char*)logger_name,"logger%d_%lu",(int)(intptr_t)this,now);
	}
	else
	{	// just use the given name
		strcat(m_name,logger_name);
	}

	
	// Create the pipe
	m_hPipe = CreateNamedPipe( 
		  m_name,					// pipe name 
		  PIPE_ACCESS_OUTBOUND,		// read/write access, we're only writing...
		  PIPE_TYPE_MESSAGE |       // message type pipe 
		  PIPE_READMODE_BYTE|		// message-read mode 
		  PIPE_WAIT,                // blocking mode 
		  1,						// max. instances  
		  32768,						// output buffer size 
		  0,						// input buffer size (we don't read data, so 0 is fine)
		  1,						// client time-out 
		  NULL);                    // no security attribute 
	if (m_hPipe==INVALID_HANDLE_VALUE)
	{	// failure
		MessageBox(NULL,"CreateNamedPipe failed","ConsoleLogger failed",MB_OK);
		return -1;
	}

	// Extra console : create another process , it's role is to display the pipe's output
	STARTUPINFO si;
	PROCESS_INFORMATION pi;
	GetStartupInfo(&si);
	
	char cmdline[MAX_PATH];;
	if (!helper_executable)
		helper_executable=
			( get_config_int("CONSOLE","console_on_top",0) ) 
			? "ZConsole_OnTop.exe"
			: "ZConsole.exe"; //DEFAULT_HELPER_EXE
	sprintf(cmdline,"%s %s",helper_executable,logger_name);
	BOOL bRet = CreateProcess(NULL,cmdline,NULL,NULL,FALSE,CREATE_NEW_CONSOLE,NULL,NULL,&si,&pi);
	if (!bRet)
	{	// on failure - try to get the path from the environment
		char *path = getenv("ConsoleLoggerHelper");
		if (path)
		{
			sprintf(cmdline,"%s %s",path,logger_name);
			bRet = CreateProcess(NULL,cmdline,NULL,NULL,FALSE,CREATE_NEW_CONSOLE,NULL,NULL,&si,&pi);
		}
		if (!bRet)
		{
			MessageBox(NULL,"Helper executable not found","ConsoleLogger failed",MB_OK);
			CloseHandle(m_hPipe);
			m_hPipe = INVALID_HANDLE_VALUE;
			return -1;
		}
	}
	
	
	BOOL bConnected = ConnectNamedPipe(m_hPipe, NULL) ? 
		 TRUE : (GetLastError() == ERROR_PIPE_CONNECTED); 
	if (!bConnected)
	{
		MessageBox(NULL,"ConnectNamedPipe failed","ConsoleLogger failed",MB_OK);
		
		CloseHandle(m_hPipe);
		m_hPipe = INVALID_HANDLE_VALUE;
		return -1;
	}
	
	DWORD cbWritten;

	//////////////////////////////////////////////////////////////////////////
	// In order to easily add new future-features , i've chosen to pass the "extra"
	// parameters just the HTTP protocol - via textual "headers" .
	// the last header should end with NULL
	//////////////////////////////////////////////////////////////////////////
	

	char buffer[128];
	// Send title
	if (!lpszWindowTitle)	lpszWindowTitle=m_name+9;
	sprintf(buffer,"TITLE: %s\r\n",lpszWindowTitle);
	WriteFile(m_hPipe,buffer,(DWORD)strlen(buffer),&cbWritten,NULL);
	if (cbWritten!=strlen(buffer))
	{
		MessageBox(NULL,"WriteFile failed(1)","ConsoleLogger failed",MB_OK);
		DisconnectNamedPipe(m_hPipe);
		CloseHandle(m_hPipe);
		m_hPipe=INVALID_HANDLE_VALUE;
		return -1;
	}

	
	if (buffer_size_x!=-1 && buffer_size_y!=-1)
	{	// Send buffer-size
		sprintf(buffer,"BUFFER-SIZE: %dx%d\r\n",buffer_size_x,buffer_size_y);
		WriteFile(m_hPipe,buffer,(DWORD)strlen(buffer),&cbWritten,NULL);
		if (cbWritten!=strlen(buffer))
		{
			MessageBox(NULL,"WriteFile failed(2)","ConsoleLogger failed",MB_OK);
			DisconnectNamedPipe(m_hPipe);
			CloseHandle(m_hPipe);
			m_hPipe=INVALID_HANDLE_VALUE;
			return -1;
		}
	}

	// Send more headers. you can override the AddHeaders() function to 
	// extend this class
	if (AddHeaders())
	{	
		DisconnectNamedPipe(m_hPipe);
		CloseHandle(m_hPipe);
		m_hPipe=INVALID_HANDLE_VALUE;
		return -1;
	}



	// send NULL as "end of header"
	buffer[0]=0;
	WriteFile(m_hPipe,buffer,1,&cbWritten,NULL);
	if (cbWritten!=1)
	{
		MessageBox(NULL,"WriteFile failed(3)","ConsoleLogger failed",MB_OK);
		DisconnectNamedPipe(m_hPipe);
		CloseHandle(m_hPipe);
		m_hPipe=INVALID_HANDLE_VALUE;
		return -1;
	}
	return 0;
}


// Close and disconnect
long CConsoleLogger::Close(void)
{
	if (m_hPipe==INVALID_HANDLE_VALUE || m_hPipe==NULL)
		return -1;
	else
		return DisconnectNamedPipe( m_hPipe );
}


//////////////////////////////////////////////////////////////////////////
// print: print string lpszText with size iSize
// if iSize==-1 (default) , we'll use strlen(lpszText)
// 
// this is the fastest way to print a simple (not formatted) string
//////////////////////////////////////////////////////////////////////////
inline int CConsoleLogger::print(const char *lpszText,int iSize/*=-1*/)
{
	if (m_hPipe==INVALID_HANDLE_VALUE)
		return -1;
	return _print(lpszText,(iSize==-1) ? (int)strlen(lpszText) : iSize);
}

//////////////////////////////////////////////////////////////////////////
// printf: print a formatted string
//////////////////////////////////////////////////////////////////////////
int CConsoleLogger::printf(const char *format,...)
{
	if (m_hPipe==INVALID_HANDLE_VALUE)
		return -1;

	int ret;
	char tmp[1024];

	va_list argList;
	va_start(argList, format);
	#ifdef WIN32
	 		ret = _vsnprintf(tmp,sizeof(tmp)-1,format,argList);
	#else
	 		ret = vsnprintf(tmp,sizeof(tmp)-1,format,argList);
	#endif
	tmp[ret]=0;


	va_end(argList);


	return _print(tmp,ret);

}



//////////////////////////////////////////////////////////////////////////
// set the default (CRT) printf() to use this logger
//////////////////////////////////////////////////////////////////////////
int CConsoleLogger::SetAsDefaultOutput(void)
{
	int hConHandle = _open_osfhandle(/*lStdHandle*/ (intptr_t)m_hPipe, _O_TEXT);
	if (hConHandle==-1)
		return -2;
	FILE *fp = _fdopen( hConHandle, "w" );
	if (!fp)
		return -3;
	*stdout = *fp;
	return setvbuf( stdout, NULL, _IONBF, 0 );
}

///////////////////////////////////////////////////////////////////////////
// Reset the CRT printf() to it's default
//////////////////////////////////////////////////////////////////////////
int CConsoleLogger::ResetDefaultOutput(void)
{
	intptr_t lStdHandle = (intptr_t)GetStdHandle(STD_OUTPUT_HANDLE);
	if (lStdHandle ==  (intptr_t)INVALID_HANDLE_VALUE)
		return -1;
	int hConHandle = _open_osfhandle(lStdHandle, _O_TEXT);
	if (hConHandle==-1)
		return -2;
	FILE *fp = _fdopen( hConHandle, "w" );
	if (!fp)
		return -3;
	*stdout = *fp;
	return setvbuf( stdout, NULL, _IONBF, 0 );
}


//////////////////////////////////////////////////////////////////////////
// _print: print helper
// we use the thread-safe funtion "SafeWriteFile()" to output the data
//////////////////////////////////////////////////////////////////////////
int CConsoleLogger::_print(const char *lpszText,int iSize)
{
	DWORD dwWritten=(DWORD)-1;
	
	return (!SafeWriteFile( m_hPipe,lpszText,iSize,&dwWritten,NULL)
		|| (int)dwWritten!=iSize) ? -1 : (int)dwWritten;
}




//////////////////////////////////////////////////////////////////////////
// Implementation of the derived class: CConsoleLoggerEx
//////////////////////////////////////////////////////////////////////////

// ctor: just set the default color
CConsoleLoggerEx::CConsoleLoggerEx()
{
	m_dwCurrentAttributes = COLOR_WHITE | COLOR_BACKGROUND_BLACK;
}


	
//////////////////////////////////////////////////////////////////////////
// override the _print.
// first output the "command" (which is COMMAND_PRINT) and the size,
// and than output the string itself	
//////////////////////////////////////////////////////////////////////////
int CConsoleLoggerEx::_print(const char *lpszText,int iSize)
{
	DWORD dwWritten=(DWORD)-1;
	// we assume that in iSize < 2^24 , because we're using only 3 bytes of iSize 
	// 32BIT: send DWORD = 4bytes: one byte is the command (COMMAND_PRINT) , and 3 bytes for size
	
	DWORD command_plus_size = (COMMAND_PRINT <<24)| iSize;
	EnterCriticalSection();
	if ( !WriteFile (m_hPipe, &command_plus_size,sizeof(DWORD),&dwWritten,NULL) 
		|| dwWritten != sizeof(DWORD))
	{
		LeaveCriticalSection();
		return -1;
	}
	
	int iRet = (!WriteFile( m_hPipe,lpszText,iSize,&dwWritten,NULL)
		|| (int)dwWritten!=iSize) ? -1 : (int)dwWritten;
	LeaveCriticalSection();
	return iRet;
}

	
//////////////////////////////////////////////////////////////////////////
// cls: clear screen  (just sends the COMMAND_CLEAR_SCREEN)
//////////////////////////////////////////////////////////////////////////
void CConsoleLoggerEx::cls(void)
{
	DWORD dwWritten=(DWORD)-1;
	// we assume that in iSize < 2^24 , because we're using only 3 bytes of iSize 
	// 32BIT: send DWORD = 4bytes: one byte is the command (COMMAND_PRINT) , and 3 bytes for size
	DWORD command = COMMAND_CLEAR_SCREEN<<24;
	SafeWriteFile (m_hPipe, &command,sizeof(DWORD),&dwWritten,NULL);
}	


//////////////////////////////////////////////////////////////////////////
// cls(DWORD) : clear screen with specific color
//////////////////////////////////////////////////////////////////////////
void CConsoleLoggerEx::cls(DWORD color)
{
	DWORD dwWritten=(DWORD)-1;
	// we assume that in iSize < 2^24 , because we're using only 3 bytes of iSize 
	// 32BIT: send DWORD = 4bytes: one byte is the command (COMMAND_PRINT) , and 3 bytes for size
	DWORD command = COMMAND_COLORED_CLEAR_SCREEN<<24;
	EnterCriticalSection();
	WriteFile (m_hPipe, &command,sizeof(DWORD),&dwWritten,NULL);
	WriteFile (m_hPipe, &color,sizeof(DWORD),&dwWritten,NULL);
	LeaveCriticalSection();
}	

//////////////////////////////////////////////////////////////////////////
// clear_eol() : clear till the end of current line
//////////////////////////////////////////////////////////////////////////
void CConsoleLoggerEx::clear_eol(void)
{
	DWORD dwWritten=(DWORD)-1;
	// we assume that in iSize < 2^24 , because we're using only 3 bytes of iSize 
	// 32BIT: send DWORD = 4bytes: one byte is the command (COMMAND_PRINT) , and 3 bytes for size
	DWORD command = COMMAND_CLEAR_EOL<<24;
	SafeWriteFile (m_hPipe, &command,sizeof(DWORD),&dwWritten,NULL);
}	

//////////////////////////////////////////////////////////////////////////
// clear_eol(DWORD) : clear till the end of current line with specific color
//////////////////////////////////////////////////////////////////////////
void CConsoleLoggerEx::clear_eol(DWORD color)
{
	DWORD dwWritten=(DWORD)-1;
	// we assume that in iSize < 2^24 , because we're using only 3 bytes of iSize 
	// 32BIT: send DWORD = 4bytes: one byte is the command (COMMAND_PRINT) , and 3 bytes for size
	DWORD command = COMMAND_COLORED_CLEAR_EOL<<24;
	EnterCriticalSection();
	WriteFile (m_hPipe, &command,sizeof(DWORD),&dwWritten,NULL);
	WriteFile (m_hPipe, &color,sizeof(DWORD),&dwWritten,NULL);
	LeaveCriticalSection();
}	


//////////////////////////////////////////////////////////////////////////
// gotoxy(x,y) : sets the cursor to x,y location
//////////////////////////////////////////////////////////////////////////
void CConsoleLoggerEx::gotoxy(int x,int y)
{
	DWORD dwWritten=(DWORD)-1;
	// we assume that in iSize < 2^24 , because we're using only 3 bytes of iSize 
	// 32BIT: send DWORD = 4bytes: one byte is the command (COMMAND_PRINT) , and 3 bytes for size
	DWORD command = COMMAND_GOTOXY<<24;
	EnterCriticalSection();
	WriteFile (m_hPipe, &command,sizeof(DWORD),&dwWritten,NULL);
	command = (x<<16)  | y;
	WriteFile (m_hPipe, &command,sizeof(DWORD),&dwWritten,NULL);
	LeaveCriticalSection();
}	


//////////////////////////////////////////////////////////////////////////
// cprintf(attr,str,...) : prints a formatted string with the "attributes" color
//////////////////////////////////////////////////////////////////////////
int CConsoleLoggerEx::cprintf(int attributes,const char *format,...)
{
	if (m_hPipe==INVALID_HANDLE_VALUE)
		return -1;

	int ret;
	char tmp[1024];

	va_list argList;
	va_start(argList, format);
	#ifdef WIN32
	 		ret = _vsnprintf(tmp,sizeof(tmp)-1,format,argList);
	#else
	 		ret = vsnprintf(tmp,sizeof(tmp)-1,format,argList);
	#endif
	tmp[ret]=0;


	va_end(argList);


	return _cprint(attributes,tmp,ret);

}


//////////////////////////////////////////////////////////////////////////
// cprintf(str,...) : prints a formatted string with current color
//////////////////////////////////////////////////////////////////////////
int CConsoleLoggerEx::cprintf(const char *format,...)
{
	if (m_hPipe==INVALID_HANDLE_VALUE)
		return -1;

	int ret;
	char tmp[1024];

	va_list argList;
	va_start(argList, format);
	#ifdef WIN32
	 		ret = _vsnprintf(tmp,sizeof(tmp)-1,format,argList);
	#else
	 		ret = vsnprintf(tmp,sizeof(tmp)-1,format,argList);
	#endif
	tmp[ret]=0;


	va_end(argList);


	return _cprint(m_dwCurrentAttributes,tmp,ret);

}


//////////////////////////////////////////////////////////////////////////
// the _cprintf() helper . do the actual output
//////////////////////////////////////////////////////////////////////////
int CConsoleLoggerEx::_cprint(int attributes,const char *lpszText,int iSize)
{
	
	DWORD dwWritten=(DWORD)-1;
	// we assume that in iSize < 2^24 , because we're using only 3 bytes of iSize 
	// 32BIT: send DWORD = 4bytes: one byte is the command (COMMAND_CPRINT) , and 3 bytes for size
	DWORD command_plus_size = (COMMAND_CPRINT <<24)| iSize;
	EnterCriticalSection();
	if ( !WriteFile (m_hPipe, &command_plus_size,sizeof(DWORD),&dwWritten,NULL) 
		|| dwWritten != sizeof(DWORD))
	{
		LeaveCriticalSection();
		return -1;
	}
	
	command_plus_size = attributes;	// reuse of the prev variable
	if ( !WriteFile (m_hPipe, &command_plus_size,sizeof(DWORD),&dwWritten,NULL) 
		|| dwWritten != sizeof(DWORD))
	{
		LeaveCriticalSection();
		return -1;
	}
	
	int iRet = (!WriteFile( m_hPipe,lpszText,iSize,&dwWritten,NULL)
		|| (int)dwWritten!=iSize) ? -1 : (int)dwWritten;
	LeaveCriticalSection();
	return iRet;
}



#endif


#ifdef _WIN32
CConsoleLoggerEx coloured_console;
CConsoleLoggerEx zscript_coloured_console;
#endif


const char script_types[11][16]=
{
	"global", "ffc", "screendata", "hero", "item", "lweapon", "npc", "subscreen",
	"eweapon", "dmapdata", "itemsprite"
};

extern long sarg1;
extern long sarg2;

namespace ffdebug
{
char varToStringTemp[40];
const char * const varToString(int ID)
{
    switch(ID)
    {
    case SP:
        return "SP";
        
    case DATA:
        return "DATA";
        
    case FFSCRIPT:
        return "FFSCRIPT";
        
    case FCSET:
        return "CSET";
        
    case DELAY:
        return "DELAY";
        
    case FX:
        return "X";
        
    case FY:
        return "Y";
        
    case XD:
        return "XD";
        
    case YD:
        return "YD";
        
    case XD2:
        return "XD2";
        
    case YD2:
        return "YD2";
        
    case LINKX:
        return "LINKX";
        
    case LINKY:
        return "LINKY";
        
    case LINKZ:
        return "LINKZ";
        
    case LINKJUMP:
        return "LINKJUMP";
        
    case LINKDIR:
        return "LINKDIR";
        
    case LINKSWORDJINX:
        return "LINKSWORDJINX";
        
    case LINKITEMJINX:
        return "LINKITEMJINX";
        
    case LINKHP:
        return "LINKHP";
        
    case LINKMP:
        return "LINKMP";
        
    case LINKMAXHP:
        return "LINKMAXHP";
        
    case LINKMAXMP:
        return "LINKMAXMP";
        
    case LINKACTION:
        return "LINKACTION";
        
    case LINKHELD:
        return "LINKHELD";
        
    case LINKINVIS:
        return "LINKINVIS";
        
    case LINKINVINC:
        return "LINKINVINC";
        
    case LINKMISCD:
        return "LINKMISCD";
        
    case INPUTSTART:
        return "INPUTSTART";
        
    case INPUTMAP:
        return "INPUTMAP";
        
    case INPUTUP:
        return "INPUTUP";
        
    case INPUTDOWN:
        return "INPUTDOWN";
        
    case INPUTLEFT:
        return "INPUTLEFT";
        
    case INPUTRIGHT:
        return "INPUTRIGHT";
        
    case INPUTA:
        return "INPUTA";
        
    case INPUTB:
        return "INPUTB";
        
    case INPUTL:
        return "INPUTL";
        
    case INPUTR:
        return "INPUTR";
        
    case INPUTEX1:
        return "INPUTEX1";
        
    case INPUTEX2:
        return "INPUTEX2";
        
    case INPUTEX3:
        return "INPUTEX3";
        
    case INPUTEX4:
        return "INPUTEX4";
        
    case INPUTAXISUP:
        return "INPUTAXISUP";
        
    case INPUTAXISDOWN:
        return "INPUTAXISDOWN";
        
    case INPUTAXISLEFT:
        return "INPUTAXISLEFT";
        
    case INPUTAXISRIGHT:
        return "INPUTAXISRIGHT";
        
    case INPUTPRESSSTART:
        return "INPUTPRESSSTART";
        
    case INPUTPRESSUP:
        return "INPUTPRESSUP";
        
    case INPUTPRESSDOWN:
        return "INPUTPRESSDOWN";
        
    case INPUTPRESSLEFT:
        return "INPUTPRESSLEFT";
        
    case INPUTPRESSRIGHT:
        return "INPUTPRESSRIGHT";
        
    case INPUTPRESSA:
        return "INPUTPRESSA";
        
    case INPUTPRESSB:
        return "INPUTPRESSB";
        
    case INPUTPRESSL:
        return "INPUTPRESSL";
        
    case INPUTPRESSR:
        return "INPUTPRESSR";
        
    case INPUTPRESSEX1:
        return "INPUTPRESSEX1";
        
    case INPUTPRESSEX2:
        return "INPUTPRESSEX2";
        
    case INPUTPRESSEX3:
        return "INPUTPRESSEX3";
        
    case INPUTPRESSEX4:
        return "INPUTPRESSEX4";
        
    case INPUTPRESSAXISUP:
        return "PRESSAXISUP";
        
    case INPUTPRESSAXISDOWN:
        return "PRESSAXISDOWN";
        
    case INPUTPRESSAXISLEFT:
        return "PRESSAXISLEFT";
        
    case INPUTPRESSAXISRIGHT:
        return "PRESSAXISRIGHT";
        
    case INPUTMOUSEX:
        return "INPUTMOUSEX";
        
    case INPUTMOUSEY:
        return "INPUTMOUSEY";
        
    case INPUTMOUSEZ:
        return "INPUTMOUSEZ";
        
    case INPUTMOUSEB:
        return "INPUTMOUSEB";
        
    case SDD:
        return "SDD";
        
    case SCREENFLAGSD:
        return "SCREENFLAGSD";
        
    case SCREENEFLAGSD:
        return "SCREENEFLAGSD";
        
    case COMBODD:
        return "COMBODD";
        
    case COMBOCD:
        return "COMBOCD";
        
    case COMBOFD:
        return "COMBOFD";
        
    case COMBODDM:
        return "COMBODDM";
        
    case COMBOCDM:
        return "COMBOCDM";
        
    case COMBOFDM:
        return "COMBOFDM";
        
    case REFFFC:
        return "REFFFC";
        
    case REFITEM:
        return "REFITEM";
        
    case ITEMCOUNT:
        return "ITEMCOUNT";
        
    case ITEMX:
        return "ITEMX";
        
    case ITEMY:
        return "ITEMY";
        
    case ITEMZ:
        return "ITEMZ";
        
    case ITEMJUMP:
        return "ITEMJUMP";
        
    case ITEMDRAWTYPE:
        return "ITEMDRAWTYPE";
        
    case ITEMID:
        return "ITEMID";
        
    case ITEMTILE:
        return "ITEMTILE";
        
    case ITEMCSET:
        return "ITEMCSET";
        
    case ITEMFLASHCSET:
        return "ITEMFLASHCSET";
        
    case ITEMFRAMES:
        return "ITEMFRAMES";
        
    case ITEMFRAME:
        return "ITEMFRAME";
        
    case ITEMASPEED:
        return "ITEMASPEED";
        
    case ITEMDELAY:
        return "ITEMDELAY";
        
    case ITEMFLASH:
        return "ITEMFLASH";
        
    case ITEMFLIP:
        return "ITEMFLIP";
        
    case ITEMEXTEND:
        return "ITEMEXTEND";
        
    case ITEMPICKUP:
        return "ITEMPICKUP";
        
    case ITEMMISCD:
        return "ITEMMISCD";
        
    case IDATAFAMILY:
        return "IDATAFAMILY";
        
    case IDATALEVEL:
        return "IDATALEVEL";
        
    case IDATAAMOUNT:
        return "IDATAAMOUNT";
        
    case IDATAMAX:
        return "IDATAMAX";
        
    case IDATASETMAX:
        return "IDATAKEEP";
        
    case IDATACOUNTER:
        return "IDATACOUNTER";
        
    case IDATAUSESOUND:
        return "IDATAUSESOUND";
        
    case IDATAPOWER:
        return "IDATAPOWER";
        
    case IDATAINITDD:
        return "IDATAINITDD";
        
    case REFITEMCLASS:
        return "REFITEMCLASS";
        
    case COMBOID:
        return "COMBOID";
        
    case COMBOTD:
        return "COMBOTD";
        
    case COMBOSD:
        return "COMBOSD";
        
    case COMBOIDM:
        return "COMBOIDM";
        
    case COMBOTDM:
        return "COMBOTDM";
        
    case COMBOSDM:
        return "COMBOSDM";
        
    case GETMIDI:
        return "GETMIDI";
        
    case CURSCR:
        return "CURSCR";
        
    case CURDSCR:
        return "CURDSCR";
        
    case CURMAP:
        return "CURMAP";
        
    case CURDMAP:
        return "CURDMAP";
        
    case CURLEVEL:
        return "CURLEVEL";
        
    case GAMEDEATHS:
        return "GAMEDEATHS";
        
    case GAMECHEAT:
        return "GAMECHEAT";
        
    case GAMETIME:
        return "GAMETIME";
        
    case GAMEHASPLAYED:
        return "GAMEHASPLAYED";
        
    case GAMETIMEVALID:
        return "GAMETIMEVALID";
        
    case GAMEGUYCOUNT:
        return "GAMEGUYCOUNT";
        
    case GAMECONTSCR:
        return "GAMECONTSCR";
        
    case GAMECONTDMAP:
        return "GAMECONTDMAP";
        
    case GAMECOUNTERD:
        return "GAMECOUNTERD";
        
    case GAMEMCOUNTERD:
        return "GAMEMCOUNTERD";
        
    case GAMEDCOUNTERD:
        return "GAMEDCOUNTERD";
        
    case GAMEGENERICD:
        return "GAMEGENERICD";
        
    case GAMEITEMSD:
        return "GAMEITEMSD";
        
    case GAMELITEMSD:
        return "GAMELITEMSD";
        
    case GAMELKEYSD:
        return "GAMELKEYSD";
        
    case SCREENSTATED:
        return "SCREENSTATED";
        
    case SCREENSTATEDD:
        return "SCREENSTATEDD";
        
    case DMAPFLAGSD:
        return "DMAPFLAGSD";
        
    case DMAPLEVELD:
        return "DMAPLEVELD";
        
    case DMAPCOMPASSD:
        return "DMAPCOMPASSD";
        
    case DMAPCONTINUED:
        return "DMAPCONTINUED";
        
    case DMAPMIDID:
        return "DMAPMIDID";
        
    case DMAPOFFSET:
        return "DMAPOFFSET";
        
    case DMAPMAP:
        return "DMAPMAP";
        
    case SDDD:
        return "SDDD";
        
    case SDDDD:
        return "SDDDD";
        
    case FFFLAGSD:
        return "FFFLAGSD";
        
    case FFTWIDTH:
        return "FFTWIDTH";
        
    case FFTHEIGHT:
        return "FFTHEIGHT";
        
    case FFCWIDTH:
        return "FFCWIDTH";
        
    case FFCHEIGHT:
        return "FFCHEIGHT";
        
    case FFLINK:
        return "FFLINK";
        
    case FFMISCD:
        return "FFMISCD";
        
    case FFINITDD:
        return "FFINITDD";
        
        /*case FFDD:
        return "FFDD";*/
    case LINKITEMD:
        return "LINKITEMD";
        
    case REFNPC:
        return "REFNPC";
        
    case NPCCOUNT:
        return "NPCCOUNT";
        
    case NPCX:
        return "NPCX";
        
    case NPCY:
        return "NPCY";
        
    case NPCZ:
        return "NPCZ";
        
    case NPCJUMP:
        return "NPCJUMP";
        
    case NPCDIR:
        return "NPCDIR";
        
    case NPCRATE:
        return "NPCRATE";
        
    case NPCHOMING:
        return "NPCHOMING";
        
    case NPCFRAMERATE:
        return "NPCFRAMERATE";
        
    case NPCHALTRATE:
        return "NPCHALTRATE";
        
    case NPCDRAWTYPE:
        return "NPCDRAWTYPE";
        
    case NPCHP:
        return "NPCHP";
        
    case NPCID:
        return "NPCID";
        
    case NPCTYPE:
        return "NPCTYPE";
        
    case NPCDP:
        return "NPCDP";
        
    case NPCWDP:
        return "NPCWDP";
        
    case NPCTILE:
        return "NPCTILE";
        
    case NPCOTILE:
        return "NPCOTILE";
        
    case NPCWEAPON:
        return "NPCWEAPON";
        
    case NPCITEMSET:
        return "NPCITEMSET";
        
    case NPCCSET:
        return "NPCCSET";
        
    case NPCBOSSPAL:
        return "NPCBOSSPAL";
        
    case NPCBGSFX:
        return "NPCBGSFX";
        
    case NPCEXTEND:
        return "NPCEXTEND";
        
    case NPCSTEP:
        return "NPCSTEP";
        
    case NPCDEFENSED:
        return "NPCDEFENSED";
        
    case NPCMISCD:
        return "NPCMISCD";
        
    case NPCDD:
        return "NPCDD";
        
    case NPCMFLAGS:
        return "NPCMFLAGS";
        
    case NPCCOLLDET:
        return "NPCCOLLDET";
        
    case NPCSTUN:
        return "NPCSTUN";
        
    case NPCHUNGER:
        return "NPCHUNGER";
        
    case SCRDOORD:
        return "SCRDOORD";
        
    case LIT:
        return "LIT";
        
    case WAVY:
        return "WAVY";
        
    case QUAKE:
        return "QUAKE";
        
    case ITEMOTILE:
        return "ITEMOTILE";
        
    case REFLWPN:
        return "REFLWPN";
        
    case LWPNCOUNT:
        return "LWPNCOUNT";
        
    case LWPNX:
        return "LWPNX";
        
    case LWPNY:
        return "LWPNY";
        
    case LWPNZ:
        return "LWPNZ";
        
    case LWPNJUMP:
        return "LWPNJUMP";
        
    case LWPNDIR:
        return "LWPNDIR";
        
    case LWPNANGLE:
        return "LWPNANGLE";
        
    case LWPNSTEP:
        return "LWPNSTEP";
        
    case LWPNFRAMES:
        return "LWPNFRAMES";
        
    case LWPNFRAME:
        return "LWPNFRAME";
        
    case LWPNDRAWTYPE:
        return "LWPNDRAWTYPE";
        
    case LWPNPOWER:
        return "LWPNPOWER";
        
    case LWPNID:
        return "LWPNID";
        
    case LWPNANGULAR:
        return "LWPNANGULAR";
        
    case LWPNBEHIND:
        return "LWPNBEHIND";
        
    case LWPNASPEED:
        return "LWPNASPEED";
        
    case LWPNTILE:
        return "LWPNTILE";
        
    case LWPNFLASHCSET:
        return "LWPNFLASHCSET";
        
    case LWPNDEAD:
        return "LWPNDEAD";
        
    case LWPNCSET:
        return "LWPNCSET";
        
    case LWPNFLASH:
        return "LWPNFLASH";
        
    case LWPNFLIP:
        return "LWPNFLIP";
        
    case LWPNOTILE:
        return "LWPNOTILE";
        
    case LWPNOCSET:
        return "LWPNOCSET";
        
    case LWPNEXTEND:
        return "LWPNEXTEND";
        
    case LWPNCOLLDET:
        return "LWPNCOLLDET";
        
    case REFEWPN:
        return "REFEWPN";
        
    case EWPNCOUNT:
        return "EWPNCOUNT";
        
    case EWPNX:
        return "EWPNX";
        
    case EWPNY:
        return "EWPNY";
        
    case EWPNZ:
        return "EWPNZ";
        
    case EWPNJUMP:
        return "EWPNJUMP";
        
    case EWPNDIR:
        return "EWPNDIR";
        
    case EWPNANGLE:
        return "EWPNANGLE";
        
    case EWPNSTEP:
        return "EWPNSTEP";
        
    case EWPNFRAMES:
        return "EWPNFRAMES";
        
    case EWPNFRAME:
        return "EWPNFRAME";
        
    case EWPNDRAWTYPE:
        return "EWPNDRAWTYPE";
        
    case EWPNPOWER:
        return "EWPNPOWER";
        
    case EWPNID:
        return "EWPNID";
        
    case EWPNANGULAR:
        return "EWPNANGULAR";
        
    case EWPNBEHIND:
        return "EWPNBEHIND";
        
    case EWPNASPEED:
        return "EWPNASPEED";
        
    case EWPNTILE:
        return "EWPNTILE";
        
    case EWPNFLASHCSET:
        return "EWPNFLASHCSET";
        
    case EWPNDEAD:
        return "EWPNDEAD";
        
    case EWPNCSET:
        return "EWPNCSET";
        
    case EWPNFLASH:
        return "EWPNFLASH";
        
    case EWPNFLIP:
        return "EWPNFLIP";
        
    case EWPNOTILE:
        return "EWPNOTILE";
        
    case EWPNOCSET:
        return "EWPNOCSET";
        
    case EWPNEXTEND:
        return "EWPNEXTEND";
        
    case EWPNCOLLDET:
        return "EWPNCOLLDET";
        
    case SCRIPTRAM:
        return "SCRIPTRAM";
        
    case GLOBALRAM:
        return "GLOBALRAM";
        
    case SCRIPTRAMD:
        return "SCRIPTRAMD";
        
    case GLOBALRAMD:
        return "GLOBALRAMD";
        
    case LWPNHXOFS:
        return "LWPNHXOFS";
        
    case LWPNHYOFS:
        return "LWPNHYOFS";
        
    case LWPNXOFS:
        return "LWPNXOFS";
        
    case LWPNYOFS:
        return "LWPNYOFS";
        
    case LWPNZOFS:
        return "LWPNZOFS";
        
    case LWPNHXSZ:
        return "LWPNHXSZ";
        
    case LWPNHYSZ:
        return "LWPNHYSZ";
        
    case LWPNHZSZ:
        return "LWPNHZSZ";
        
    case LWPNTXSZ:
        return "LWPNTXSZ";
        
    case LWPNTYSZ:
        return "LWPNTYSZ";
        
    case LWPNMISCD:
        return "LWPNMISCD";
        
    case EWPNHXOFS:
        return "EWPNHXOFS";
        
    case EWPNHYOFS:
        return "EWPNHYOFS";
        
    case EWPNXOFS:
        return "EWPNXOFS";
        
    case EWPNYOFS:
        return "EWPNYOFS";
        
    case EWPNZOFS:
        return "EWPNZOFS";
        
    case EWPNHXSZ:
        return "EWPNHXSZ";
        
    case EWPNHYSZ:
        return "EWPNHYSZ";
        
    case EWPNHZSZ:
        return "EWPNHZSZ";
        
    case EWPNTXSZ:
        return "EWPNTXSZ";
        
    case EWPNTYSZ:
        return "EWPNTYSZ";
        
    case EWPNMISCD:
        return "EWPNMISCD";
        
    case NPCHXOFS:
        return "NPCHXOFS";
        
    case NPCHYOFS:
        return "NPCHYOFS";
        
    case NPCXOFS:
        return "NPCXOFS";
        
    case NPCYOFS:
        return "NPCYOFS";
        
    case NPCZOFS:
        return "NPCZOFS";
        
    case NPCHXSZ:
        return "NPCHXSZ";
        
    case NPCHYSZ:
        return "NPCHYSZ";
        
    case NPCHZSZ:
        return "NPCHZSZ";
        
    case NPCTXSZ:
        return "NPCTXSZ";
        
    case NPCTYSZ:
        return "NPCTYSZ";
        
    case ITEMHXOFS:
        return "ITEMHXOFS";
        
    case ITEMHYOFS:
        return "ITEMHYOFS";
        
    case ITEMXOFS:
        return "ITEMXOFS";
        
    case ITEMYOFS:
        return "ITEMYOFS";
        
    case ITEMZOFS:
        return "ITEMZOFS";
        
    case ITEMHXSZ:
        return "ITEMHXSZ";
        
    case ITEMHYSZ:
        return "ITEMHYSZ";
        
    case ITEMHZSZ:
        return "ITEMHZSZ";
        
    case ITEMTXSZ:
        return "ITEMTXSZ";
        
    case ITEMTYSZ:
        return "ITEMTYSZ";
        
    case LINKHXOFS:
        return "LINKHXOFS";
        
    case LINKHYOFS:
        return "LINKHYOFS";
        
    case LINKXOFS:
        return "LINKXOFS";
        
    case LINKYOFS:
        return "LINKYOFS";
        
    case LINKZOFS:
        return "LINKZOFS";
        
    case LINKHXSZ:
        return "LINKHXSZ";
        
    case LINKHYSZ:
        return "LINKHYSZ";
        
    case LINKHZSZ:
        return "LINKHZSZ";
        
    case LINKTXSZ:
        return "LINKTXSZ";
        
    case LINKTYSZ:
        return "LINKTYSZ";
        
    case LINKDRUNK:
        return "LINKDRUNK";
        
    case LINKEQUIP:
        return "LINKEQUIP";
        
    case LINKLADDERX:
        return "LINKLADDERX";
        
    case LINKLADDERY:
        return "LINKLADDERY";
        
    case ROOMTYPE:
        return "ROOMTYPE";
        
    case ROOMDATA:
        return "ROOMDATA";
        
    case LINKTILE:
        return "LINKTILE";
        
    case LINKFLIP:
        return "LINKFLIP";
        
    case INPUTPRESSMAP:
        return "INPUTPRESSMAP";
        
    case GAMESTANDALONE:
        return "GAMESTANDALONE";
        
    case GAMEENTRSCR:
        return "GAMEENTRSCREEN";
        
    case GAMEENTRDMAP:
        return "GAMEENTRDMAP";
        
    case GAMECLICKFREEZE:
        return "GAMECLICKFREEZE";
        
    case PUSHBLOCKX:
        return "PUSHBLOCKX";
        
    case PUSHBLOCKY:
        return "PUSHBLOCKY";
        
    case PUSHBLOCKCOMBO:
        return "PUSHBLOCKCOMBO";
        
    case PUSHBLOCKCSET:
        return "PUSHBLOCKCSET";
        
    case UNDERCOMBO:
        return "UNDERCOMBO";
        
    case UNDERCSET:
        return "UNDERCSET";
        
    default:
    {
        sprintf(varToStringTemp, "d%d", ID);
        return varToStringTemp;
    }
    }
}

script_command command_list[NUMCOMMANDS+1]=
{
    //name                args arg1 arg2 more
    { "SETV",                2,   0,   1,   0},
    { "SETR",                2,   0,   0,   0},
    { "ADDR",                2,   0,   0,   0},
    { "ADDV",                2,   0,   1,   0},
    { "SUBR",                2,   0,   0,   0},
    { "SUBV",                2,   0,   1,   0},
    { "MULTR",               2,   0,   0,   0},
    { "MULTV",               2,   0,   1,   0},
    { "DIVR",                2,   0,   0,   0},
    { "DIVV",                2,   0,   1,   0},
    { "WAITFRAME",           0,   0,   0,   0},
    { "GOTO",                1,   1,   0,   0},
    { "CHECKTRIG",           0,   0,   0,   0},
    { "WARP",                2,   1,   1,   0},
    { "COMPARER",            2,   0,   0,   0},
    { "COMPAREV",            2,   0,   1,   0},
    { "GOTOTRUE",            2,   0,   0,   0},
    { "GOTOFALSE",           2,   0,   0,   0},
    { "GOTOLESS",            2,   0,   0,   0},
    { "GOTOMORE",            2,   0,   0,   0},
    { "LOAD1",               2,   0,   0,   0},
    { "LOAD2",               2,   0,   0,   0},
    { "SETA1",               2,   0,   0,   0},
    { "SETA2",               2,   0,   0,   0},
    { "QUIT",                0,   0,   0,   0},
    { "SINR",                2,   0,   0,   0},
    { "SINV",                2,   0,   1,   0},
    { "COSR",                2,   0,   0,   0},
    { "COSV",                2,   0,   1,   0},
    { "TANR",                2,   0,   0,   0},
    { "TANV",                2,   0,   1,   0},
    { "MODR",                2,   0,   0,   0},
    { "MODV",                2,   0,   1,   0},
    { "ABS",                 1,   0,   0,   0},
    { "MINR",                2,   0,   0,   0},
    { "MINV",                2,   0,   1,   0},
    { "MAXR",                2,   0,   0,   0},
    { "MAXV",                2,   0,   1,   0},
    { "RNDR",                2,   0,   0,   0},
    { "RNDV",                2,   0,   1,   0},
    { "FACTORIAL",           1,   0,   0,   0},
    { "POWERR",              2,   0,   0,   0},
    { "POWERV",              2,   0,   1,   0},
    { "IPOWERR",             2,   0,   0,   0},
    { "IPOWERV",             2,   0,   1,   0},
    { "ANDR",                2,   0,   0,   0},
    { "ANDV",                2,   0,   1,   0},
    { "ORR",                 2,   0,   0,   0},
    { "ORV",                 2,   0,   1,   0},
    { "XORR",                2,   0,   0,   0},
    { "XORV",                2,   0,   1,   0},
    { "NANDR",               2,   0,   0,   0},
    { "NANDV",               2,   0,   1,   0},
    { "NORR",                2,   0,   0,   0},
    { "NORV",                2,   0,   1,   0},
    { "XNORR",               2,   0,   0,   0},
    { "XNORV",               2,   0,   1,   0},
    { "NOT",                 1,   0,   0,   0},
    { "LSHIFTR",             2,   0,   0,   0},
    { "LSHIFTV",             2,   0,   1,   0},
    { "RSHIFTR",             2,   0,   0,   0},
    { "RSHIFTV",             2,   0,   1,   0},
    { "TRACER",              1,   0,   0,   0},
    { "TRACEV",              1,   1,   0,   0},
    { "TRACE3",              0,   0,   0,   0},
    { "LOOP",                2,   1,   0,   0},
    { "PUSHR",               1,   0,   0,   0},
    { "PUSHV",               1,   1,   0,   0},
    { "POP",                 1,   0,   0,   0},
    { "ENQUEUER",            2,   0,   0,   0},
    { "ENQUEUEV",            2,   0,   1,   0},
    { "DEQUEUE",             1,   0,   0,   0},
    { "PLAYSOUNDR",          1,   0,   0,   0},
    { "PLAYSOUNDV",          1,   1,   0,   0},
    { "LOADLWEAPONR",        1,   0,   0,   0},
    { "LOADLWEAPONV",        1,   1,   0,   0},
    { "LOADITEMR",           1,   0,   0,   0},
    { "LOADITEMV",           1,   1,   0,   0},
    { "LOADNPCR",            1,   0,   0,   0},
    { "LOADNPCV",            1,   1,   0,   0},
    { "CREATELWEAPONR",      1,   0,   0,   0},
    { "CREATELWEAPONV",      1,   1,   0,   0},
    { "CREATEITEMR",         1,   0,   0,   0},
    { "CREATEITEMV",         1,   1,   0,   0},
    { "CREATENPCR",          1,   0,   0,   0},
    { "CREATENPCV",          1,   1,   0,   0},
    { "LOADI",               2,   0,   0,   0},
    { "STOREI",              2,   0,   0,   0},
    { "GOTOR",               1,   0,   0,   0},
    { "SQROOTV",             2,   0,   1,   0},
    { "SQROOTR",             2,   0,   0,   0},
    { "CREATEEWEAPONR",      1,   0,   0,   0},
    { "CREATEEWEAPONV",      1,   1,   0,   0},
    { "PITWARP",             2,   1,   1,   0},
    { "WARPR",               2,   0,   0,   0},
    { "PITWARPR",            2,   0,   0,   0},
    { "CLEARSPRITESR",       1,   0,   0,   0},
    { "CLEARSPRITESV",       1,   1,   0,   0},
    { "RECT",                0,   0,   0,   0},
    { "CIRCLE",              0,   0,   0,   0},
    { "ARC",                 0,   0,   0,   0},
    { "ELLIPSE",             0,   0,   0,   0},
    { "LINE",                0,   0,   0,   0},
    { "PUTPIXEL",            0,   0,   0,   0},
    { "DRAWTILE",            0,   0,   0,   0},
    { "DRAWCOMBO",           0,   0,   0,   0},
    { "ELLIPSE2",            0,   0,   0,   0},
    { "SPLINE",              0,   0,   0,   0},
    { "FLOODFILL",           0,   0,   0,   0},
    { "COMPOUNDR",           1,   0,   0,   0},
    { "COMPOUNDV",           1,   1,   0,   0},
    { "MSGSTRR",             1,   0,   0,   0},
    { "MSGSTRV",             1,   1,   0,   0},
    { "ISVALIDITEM",         1,   0,   0,   0},
    { "ISVALIDNPC",          1,   0,   0,   0},
    { "PLAYMIDIR",           1,   0,   0,   0},
    { "PLAYMIDIV",           1,   1,   0,   0},
    { "COPYTILEVV",          2,   1,   1,   0},
    { "COPYTILEVR",          2,   1,   0,   0},
    { "COPYTILERV",          2,   0,   1,   0},
    { "COPYTILERR",          2,   0,   0,   0},
    { "SWAPTILEVV",          2,   1,   1,   0},
    { "SWAPTILEVR",          2,   1,   0,   0},
    { "SWAPTILERV",          2,   0,   1,   0},
    { "SWAPTILERR",          2,   0,   0,   0},
    { "CLEARTILEV",          1,   1,   0,   0},
    { "CLEARTILER",          1,   0,   0,   0},
    { "OVERLAYTILEVV",       2,   1,   1,   0},
    { "OVERLAYTILEVR",       2,   1,   0,   0},
    { "OVERLAYTILERV",       2,   0,   1,   0},
    { "OVERLAYTILERR",       2,   0,   0,   0},
    { "FLIPROTTILEVV",       2,   1,   1,   0},
    { "FLIPROTTILEVR",       2,   1,   0,   0},
    { "FLIPROTTILERV",       2,   0,   1,   0},
    { "FLIPROTTILERR",       2,   0,   0,   0},
    { "GETTILEPIXELV",       1,   1,   0,   0},
    { "GETTILEPIXELR",       1,   0,   0,   0},
    { "SETTILEPIXELV",       1,   1,   0,   0},
    { "SETTILEPIXELR",       1,   0,   0,   0},
    { "SHIFTTILEVV",         2,   1,   1,   0},
    { "SHIFTTILEVR",         2,   1,   0,   0},
    { "SHIFTTILERV",         2,   0,   1,   0},
    { "SHIFTTILERR",         2,   0,   0,   0},
    { "ISVALIDLWPN",         1,   0,   0,   0},
    { "ISVALIDEWPN",         1,   0,   0,   0},
    { "LOADEWEAPONR",        1,   0,   0,   0},
    { "LOADEWEAPONV",        1,   1,   0,   0},
    { "ALLOCATEMEMR",        2,   0,   0,   0},
    { "ALLOCATEMEMV",        2,   0,   1,   0},
    { "ALLOCATEGMEM",        2,   0,   1,   0},
    { "DEALLOCATEMEMR",      1,   0,   0,   0},
    { "DEALLOCATEMEMV",      1,   1,   0,   0},
    { "WAITDRAW",			   0,   0,   0,   0},
    { "ARCTANR",		       1,   0,   0,   0},
    { "LWPNUSESPRITER",      1,   0,   0,   0},
    { "LWPNUSESPRITEV",      1,   1,   0,   0},
    { "EWPNUSESPRITER",      1,   0,   0,   0},
    { "EWPNUSESPRITEV",      1,   1,   0,   0},
    { "LOADITEMDATAR",       1,   0,   0,   0},
    { "LOADITEMDATAV",       1,   1,   0,   0},
    { "BITNOT",              1,   0,   0,   0},
    { "LOG10",               1,   0,   0,   0},
    { "LOGE",                1,   0,   0,   0},
    { "ISSOLID",             1,   0,   0,   0},
    { "LAYERSCREEN",         2,   0,   0,   0},
    { "LAYERMAP",            2,   0,   0,   0},
    { "TRACE2R",             1,   0,   0,   0},
    { "TRACE2V",             1,   1,   0,   0},
    { "TRACE4",              0,   0,   0,   0},
    { "TRACE5",              0,   0,   0,   0},
    { "SECRETS",			   0,   0,   0,   0},
    { "DRAWCHAR",            0,   0,   0,   0},
    { "GETSCREENFLAGS",      1,   0,   0,   0},
    { "QUAD",                0,   0,   0,   0},
    { "TRIANGLE",            0,   0,   0,   0},
    { "ARCSINR",             2,   0,   0,   0},
    { "ARCSINV",             2,   1,   0,   0},
    { "ARCCOSR",             2,   0,   0,   0},
    { "ARCCOSV",             2,   1,   0,   0},
    { "GAMEEND",             0,   0,   0,   0},
    { "DRAWINT",             0,   0,   0,   0},
    { "SETTRUE",             1,   0,   0,   0},
    { "SETFALSE",            1,   0,   0,   0},
    { "SETMORE",             1,   0,   0,   0},
    { "SETLESS",             1,   0,   0,   0},
    { "FASTTILE",            0,   0,   0,   0},
    { "FASTCOMBO",           0,   0,   0,   0},
    { "DRAWSTRING",          0,   0,   0,   0},
    { "SETSIDEWARP",         0,   0,   0,   0},
    { "SAVE",                0,   0,   0,   0},
    { "TRACE6",              0,   0,   0,   0},
    { "DEPRECATED",	       1,   0,   0,   0},
    { "QUAD3D",              0,   0,   0,   0},
    { "TRIANGLE3D",          0,   0,   0,   0},
    { "SETCOLORB",           0,   0,   0,   0},
    { "SETDEPTHB",           0,   0,   0,   0},
    { "GETCOLORB",           0,   0,   0,   0},
    { "GETDEPTHB",           0,   0,   0,   0},
    { "COMBOTILE",           2,   0,   0,   0},
    { "SETTILEWARP",         0,   0,   0,   0},
    { "GETSCREENEFLAGS",     1,   0,   0,   0},
    { "GETSAVENAMER",        1,   0,   0,   0},
    { "ARRAYSIZE",           1,   0,   0,   0},
    { "ITEMNAMER",           1,   0,   0,   0},
    { "SETSAVENAMER",        1,   0,   0,   0},
    { "PLAYENHMUSIC",        2,   0,   0,   0},
    { "GETMUSICFILE",        2,   0,   0,   0},
    { "GETMUSICTRACK",       1,   0,   0,   0},
    { "SETDMAPENHMUSIC",     0,   0,   0,   0},
    { "BREAKSHIELD",         1,   0,   0,   0},
    { "SAVESCREEN",          1,   0,   0,   0},
    { "SAVEQUITSCREEN",      0,   0,   0,   0},
    { "SELECTAWPNR",         1,   0,   0,   0},
    { "SELECTAWPNV",         1,   1,   0,   0},
    { "SELECTBWPNR",         1,   0,   0,   0},
    { "SELECTBWPNV",         1,   1,   0,   0},
    { "GETSIDEWARPDMAP",     1,   0,   0,   0},
    { "GETSIDEWARPSCR",      1,   0,   0,   0},
    { "GETSIDEWARPTYPE",     1,   0,   0,   0},
    { "GETTILEWARPDMAP",     1,   0,   0,   0},
    { "GETTILEWARPSCR",      1,   0,   0,   0},
    { "GETTILEWARPTYPE",     1,   0,   0,   0},
    { "",                    0,   0,   0,   0}
};


void print_disassembly(const word scommand)
{
    script_command s_c = command_list[scommand];
    
    if(s_c.args == 2)
    {
        al_trace("%14s: ", s_c.name);
        
        if(s_c.arg1_type == 0)
            al_trace("%10s (val = %9d), ", varToString(sarg1), get_register(sarg1));
        else
            al_trace("%10s (val = %9d), ", "immediate", sarg1);
            
        if(s_c.arg2_type == 0)
            al_trace("%10s (val = %9d)\n", varToString(sarg2), get_register(sarg2));
        else
            al_trace("%10s (val = %9d)\n", "immediate", sarg2);
    }
    else if(s_c.args == 1)
    {
        al_trace("%14s: ", s_c.name);
        
        if(s_c.arg1_type == 0)
            al_trace("%10s (val = %9d)\n", varToString(sarg1), get_register(sarg1));
        else
            al_trace("%10s (val = %9d)\n", "immediate", sarg1);
    }
    else
        al_trace("%14s\n", s_c.name);
        
}

}


#include "debug.h"

#define zc_max(a,b)  ((a)>(b)?(a):(b))
/*template <typename T>
T zc_max(T a, T b)
{
	return (a > b) ? a : b;
}*/

#define zc_min(a,b)  ((a)<(b)?(a):(b))

#ifdef _MSC_VER
#pragma warning ( disable : 4800 ) //int to bool town. population: lots.
#endif


using std::string;

extern sprite_list particles;
extern LinkClass Link;
extern char *guy_string[];
extern int skipcont;
extern std::map<int, std::pair<string,string> > ffcmap;

//We gain some speed by not passing as arguments
// ZASM commands from 2.55 quests, under the numbers those files store (above 2.53's NUMCOMMANDS).
enum
{
    ZASM255_LOADDMAPDATAR = 602, ZASM255_RETURN = 630, ZASM255_NOP = 723, ZASM255_CASTBOOLI = 728, ZASM255_CASTBOOLF = 729,
    ZASM255_ITOA = 747, ZASM255_FLOOR = 835, ZASM255_POPARGS = 860, ZASM255_READPODARRAYR = 862, ZASM255_READPODARRAYV = 863,
    ZASM255_WRITEPODARRAYRR = 864, ZASM255_WRITEPODARRAYRV = 865, ZASM255_WRITEPODARRAYVR = 866, ZASM255_WRITEPODARRAYVV = 867,
    ZASM255_PRINTFV = 868, ZASM255_RNGRAND3 = 892, ZASM255_RNGLRAND2 = 894, ZASM255_RADTODEG = 939,
    ZASM255_GETRTCTIMER = 671, ZASM255_SETTRUEI = 730, ZASM255_SETFALSEI = 731, ZASM255_SETMOREI = 732, ZASM255_SETLESSI = 733,
    ZASM255_SPRINTFV = 869, ZASM255_DRAWSTRINGR2 = 876,
    ZASM255_LOADCOMBODATAR = 582, ZASM255_LOADCOMBODATAV = 583, ZASM255_LOADDMAPDATAV = 603, ZASM255_ATOI = 743,
    ZASM255_ANDR32 = 790, ZASM255_ANDV32 = 791, ZASM255_ORR32 = 792, ZASM255_ORV32 = 793, ZASM255_XORR32 = 794, ZASM255_XORV32 = 795,
    ZASM255_BITNOT32 = 796, ZASM255_LSHIFTR32 = 797, ZASM255_LSHIFTV32 = 798, ZASM255_RSHIFTR32 = 799, ZASM255_RSHIFTV32 = 800,
    ZASM255_LOADTMPSCR = 825, ZASM255_CEILING = 836, ZASM255_DEGTORAD = 938, ZASM255_LOADTMPSCR2 = 1045,
    ZASM255_TRUNCATE = 1111, ZASM255_ROUND = 1112, ZASM255_ROUNDAWAY = 1113, ZASM255_ATOL = 1125
};

long sarg1 = 0;
long sarg2 = 0;
refInfo *ri = NULL;
ffscript *curscript = NULL;

static int numInstructions; // Used to detect hangs
bool replay_tour_script_looping(int slices, int type, int script); // replay.cpp
static bool scriptCanSave = true;
byte curScriptType;
word curScriptNum;

//Global script data
refInfo globalScriptData;
word g_doscript = 1;
bool global_wait = false;

//Item script data
refInfo itemScriptData;

//The stacks
//
// A script's stack is 256 entries (the stack pointer is a byte), but ZScript
// reads and writes locals at frame + offset, which can go past entry 255 when
// a script overflows its stack. Earlier builds then wrote into whatever memory
// followed; scripts that did this only kept working when that memory happened
// to be unused. Each stack therefore gets private headroom up to
// ZSCRIPT_STACK_ALLOC entries: such scripts behave exactly as before, without
// corrupting other memory. Only accesses beyond the headroom are refused.
#define ZSCRIPT_STACK_ALLOC 1024
long(*stack)[ZSCRIPT_STACK_ALLOC] = NULL;

// 2.55 and 3.0 scripts have upstream's deep stack and a 32-bit stack pointer; a 2.53 script keeps
// the byte in its refInfo. Everything that touches the stack pointer goes through SPR.
#define ZASM30_STACK_SIZE 5120
static long *zasm30_wide_sp = NULL;
static long zasm30_stack_limit = ZSCRIPT_STACK_ALLOC;
// A newer quest's script wrote below its stack, or made more nested calls than upstream allows
// (a function that calls itself for ever): run_script ends it after the command, as upstream ends
// a script on a stack overflow. Such a script used to run on, logging an error for every push.
static bool zasm30_stack_fault = false;

class ZasmStackPointer
{
public:
    operator long() const { return zasm30_wide_sp ? *zasm30_wide_sp : (long)ri->sp; }
    ZasmStackPointer &operator=(long v) { if(zasm30_wide_sp) *zasm30_wide_sp = v; else ri->sp = (byte)v; return *this; }
    ZasmStackPointer &operator+=(long v) { if(zasm30_wide_sp) *zasm30_wide_sp += v; else ri->sp += (byte)v; return *this; }
    ZasmStackPointer &operator-=(long v) { if(zasm30_wide_sp) *zasm30_wide_sp -= v; else ri->sp -= (byte)v; return *this; }
    ZasmStackPointer &operator++() { *this += 1; return *this; }
    ZasmStackPointer &operator--() { *this -= 1; return *this; }
    void operator++(int) { *this += 1; }
    void operator--(int) { *this -= 1; }
};
static ZasmStackPointer SPR;
// FFC scripts' state, one per FFC slot (2.53 uses the first 32; 2.55/3.0 screens have 128)
long ffc_stack[Q30_MAXFFCS][ZSCRIPT_STACK_ALLOC];
long global_stack[ZSCRIPT_STACK_ALLOC];
long item_stack[ZSCRIPT_STACK_ALLOC];
long ffmisc[Q30_MAXFFCS][16];
refInfo ffcScriptData[Q30_MAXFFCS];
// The slot a 3.0 script's reference to no FFC selects (NULL, or one on a screen that isn't in the
// region): past every screen's 128, so the FFC registers read it as missing, without a log line.
#define Z30_NO_FFC 255


// ---- scripts from 3.0 quests ------------------------------------------------
//
// A 3.0 quest stores all its compiled scripts as one stream with absolute jumps
// and calls, and each script is a start position in it. Each slot in ffscripts[]
// etc. gets a two-entry stub: a ZASM30_ENTER holding that position, then the end
// marker. run_script sees the stub and runs the stream instead. 2.53 and 2.55
// scripts never contain the stub command, so nothing changes for them.
enum
{
    ZASM30_ENTER = 0xFFFE,
    ZASM30_ZCLASS_CONSTRUCT = 976, ZASM30_ZCLASS_READ = 977, ZASM30_ZCLASS_WRITE = 978, ZASM30_ZCLASS_OWN = 980,
    ZASM30_ZCLASS_GLOBALIZE = 982, ZASM30_OBJ_OWN_CLASS = 991, ZASM30_ZCLASS_MARK_TYPE = 1133,
    ZASM30_SUBV2 = 949, ZASM30_DIVV2 = 950, ZASM30_WRITEPODSTRING = 974, ZASM30_WRITEPODARRAY = 975,
    ZASM30_MAXVARG = 1034, ZASM30_MINVARG = 1035, ZASM30_CHOOSEVARG = 1036, ZASM30_PUSHVARGV = 1037, ZASM30_PUSHVARGR = 1038,
    ZASM30_PRINTFVARG = 1039, ZASM30_SPRINTFVARG = 1040, ZASM30_WAITFRAMESR = 1042, ZASM30_LOAD_FFC_2 = 1048, ZASM30_COMBO_AT = 1049, ZASM30_COMBO_ADJUST = 1050,
    ZASM30_PEEK = 1064, ZASM30_PEEKATV = 1065, ZASM30_PUSHARGSR = 1099, ZASM30_PUSHARGSV = 1100, ZASM30_WRAPRADIANS = 1103,
    ZASM30_WRAPDEGREES = 1104, ZASM30_CALLFUNC = 1105, ZASM30_RETURNFUNC = 1106, ZASM30_SETCMP = 1107, ZASM30_GOTOCMP = 1108,
    ZASM30_LOAD = 1116, ZASM30_STORE = 1117, ZASM30_STOREV = 1118,
    ZASM30_REF_INC = 1126, ZASM30_REF_DEC = 1127, ZASM30_REF_AUTORELEASE = 1128, ZASM30_REF_REMOVE = 1129, ZASM30_REF_COUNT = 1130,
    ZASM30_MARK_TYPE_STACK = 1131, ZASM30_MARK_TYPE_REG = 1132, ZASM30_STORE_OBJECT = 1134, ZASM30_GC = 1135, ZASM30_SET_OBJECT = 1136,
    ZASM30_LOAD_FFC = 1143, ZASM30_MARK_TYPE_VARG = 1181, ZASM30_LOAD_INTERNAL_ARRAY = 1151, ZASM30_LOAD_INTERNAL_ARRAY_REF = 1152, ZASM30_GOTOTABLE = 1187, ZASM30_GOTORANGES = 1188,
    ZASM30_PUSHVARGSTACK = 286, ZASM30_POPVARGSTACK = 287, ZASM30_STRINGCOMPARE = 724, ZASM30_RESIZEARRAYR = 907,
    ZASM30_LOADGENERICDATA = 933, ZASM30_GETGENERICSCRIPT = 936, ZASM30_ARRAYPUSH = 1070, ZASM30_ARRAYPOP = 1071
};

enum { ZASM30_CMP_GT = 0x01, ZASM30_CMP_LT = 0x02, ZASM30_CMP_EQ = 0x04, ZASM30_CMP_SETI = 0x08, ZASM30_CMP_BOOL = 0x10, ZASM30_CMP_FLAGS = 0x07 };

// Registers that only 3.0 scripts use. The numbers are spare in 2.53.
enum { ZASM30_SP2 = 0x02ED, ZASM30_THISKEY = 0x1483, ZASM30_INST_VARS = 0x1800, ZASM30_GD_LAST = 1023 };
// Game->Generic[] from 127 on: 2.53's byte array holds the player's own state there (bottles
// 127-253, item positions 254-255), so a script's values are kept after the global variables.
enum { ZASM30_GEN_HI = 127, ZASM30_EXTRA = ZASM30_GD_LAST - 255 + 256 - ZASM30_GEN_HI };

struct Zasm30Literal
{
    std::string str;
    std::vector<long> vec;
};

// Script object references 3.0 scripts hold beside the ones 2.53's refInfo has room for.
enum
{
    Z30REF_BITMAP, Z30REF_BOTTLESHOP, Z30REF_BOTTLETYPE, Z30REF_COMBODATA, Z30REF_COMBOTRIGGER, Z30REF_DIRECTORY,
    Z30REF_DMAPDATA, Z30REF_DROPSETDATA, Z30REF_FILE, Z30REF_GENERICDATA, Z30REF_MAPDATA, Z30REF_MSGDATA, Z30REF_MUSIC,
    Z30REF_NPCDATA, Z30REF_PALDATA, Z30REF_PORTAL, Z30REF_RNG, Z30REF_SAVEMENU, Z30REF_SAVPORTAL, Z30REF_SCREEN,
    Z30REF_SHOPDATA, Z30REF_SPRITE, Z30REF_SPRITEDATA, Z30REF_STACK, Z30REF_SUBSCREENDATA, Z30REF_SUBSCREENPAGE,
    Z30REF_SUBSCREENWIDG, Z30REF_WEAPDATA, Z30REF_WEBSOCKET, Z30REF_COMBOPOS, Z30REF_COUNT
};

struct Zasm30Frame
{
    std::vector<long> ret, vargs;
    // beside `ret`, for the debugger: the caller's frame register, and the object the function is of
    std::vector<std::pair<long, long> > calls;
    std::vector<std::vector<long> > saved_vargs;
    long thiskey, thiskey2, switchkey;
    long sp;                    // the stack pointer, for 2.55+ scripts
    int waitframes;
    long inst[256];
    long refs[Z30REF_COUNT];
    std::vector<long> wstack;   // the deep stack, for 2.55+ scripts
    // Screen->DrawOrigin and DrawOriginTarget: upstream keeps them per script (raw DRAW_ORIGIN_*
    // and a sprite uid); set back to DEFAULT when the script starts.
    long draw_origin, draw_origin_target;
    // The screen of the FFC the script last named (REFFFC; ri->ffcref holds its slot): -1 for the
    // current screen, else another screen of a 3.0 scrolling region (q30_scripts_region.h).
    int ffc_screen;
    std::set<long> objpos;      // stack slots that hold objects (version 28 on: q30_scripts_arrays.h)
    std::set<long> vargpos, instpos;            // which of vargs and inst do
    std::vector<std::set<long> > saved_vargpos;
    long owner;                 // what the script owns goes by this number (0: nothing yet)

    Zasm30Frame() { sp = 0; thiskey = thiskey2 = switchkey = 0; waitframes = 0; draw_origin = draw_origin_target = 0; ffc_screen = -1; owner = 0; memset(inst, 0, sizeof(inst)); memset(refs, 0, sizeof(refs)); }
};

// Everything one running script owns, for the script types 2.53 has no storage for.
FILE *q31_enemy_trace_file();     // guys.cpp: diagnostics (ZC_ENEMY_TRACE)

struct Zasm30Instance
{
    refInfo ri;
    Zasm30Frame frame;
    bool doscript, waitdraw, initialized;
    bool dropped;   // taken out of the table while a script was running: see zasm30_retire_instance
    int type;
    long key;
    word script;

    Zasm30Instance() : doscript(true), waitdraw(false), initialized(false), dropped(false), type(0), key(0), script(0) {}
};

// Filled by the 3.0 script reader (src/port/game/q255_scripts.cpp).
ffscript *zasm30_stream = NULL;
std::map<const ffscript *, Zasm30Literal> zasm30_literals;
// The command zasm30_command runs (its third argument is in zasm30_literals).
static const ffscript *zasm30_cur_cmd = NULL;
// How many commands a newer quest's scripts hold, end marker included: the stream's, and each
// separately stored script's (0: not one the reader made). run_script ends a script whose position
// leaves its commands. The reader (q255_scripts.cpp) keeps both.
extern long zasm30_stream_len;
long q30_script_length(const ffscript *code);
std::vector<std::map<int, long> > zasm30_inst_inits;
std::vector<std::set<int> > zasm30_inst_exports;        // (beside them: the variables marked @Export)

static long zasm30_cmp_op1 = 0, zasm30_cmp_op2 = 0;
static long zasm30_extra_gd[ZASM30_EXTRA];
static long *zasm30_generic_hi(long index)
{
    return (index >= ZASM30_GEN_HI && index <= 255) ? &zasm30_extra_gd[ZASM30_GD_LAST - 255 + index - ZASM30_GEN_HI] : NULL;
}
static Zasm30Frame zasm30_frames[35];
static Zasm30Frame *zasm30_cur_frame = &zasm30_frames[33];
// The FFC scripts' frames (one per FFC slot, 128), behind a pointer so each screen of a 3.0
// scrolling region can keep its own (q30_scripts_region.h); zasm30_frames[0..31] aren't used.
static Zasm30Frame *zasm30_ffc_frames = NULL;
static Zasm30Frame &zasm30_ffc_frame(int i)
{
    if(!zasm30_ffc_frames)
        zasm30_ffc_frames = new Zasm30Frame[Q30_MAXFFCS];

    return zasm30_ffc_frames[i];
}
static Zasm30Instance *zasm30_cur_inst = NULL;
static std::map<std::pair<int,long>, Zasm30Instance*> zasm30_instances;
static long zasm30_run_key = 0;   // the sprite uid, combo position etc. the next run_script is for
// The FFC slots whose scripts called Waitdraw this frame (one bit a slot, all 128).
struct Zasm30FfcBits
{
    dword w[Q30_MAXFFCS / 32];

    Zasm30FfcBits() { clear(); }
    void clear() { memset(w, 0, sizeof(w)); }
    bool any() const { for(int n = 0; n < Q30_MAXFFCS / 32; ++n) if(w[n]) return true; return false; }
    bool has(int i) const { return ((w[i >> 5] >> (i & 31)) & 1) != 0; }
    void set(int i) { w[i >> 5] |= 1u << (i & 31); }
    void unset(int i) { w[i >> 5] &= ~(1u << (i & 31)); }
};
static Zasm30FfcBits zasm30_ffc_waitdraw;
// Upstream ignores Waitdraw() in a subscreen's own script (ScriptType::EngineSubscreen): it logs
// an error and runs on in the same frame. Steps the program counter past such commands.
static void zasm30_skip_waitdraw(byte type, word &scommand, dword &pc)
{
    while(scommand == WAITDRAW && type == SCRIPT_ENGINESUB)
    {
        static bool said = false;
        if(!said)
            Z_scripterrlog("'Waitdraw()' is invalid in subscreen scripts, will be ignored\n");
        said = true;
        ++pc;
        scommand = curscript[pc].command;
        sarg1 = curscript[pc].arg1;
        sarg2 = curscript[pc].arg2;
    }
}
// ZC_Q30_ZTRACE=from,to,path (newer quests, test runs): every command run in those replay frames, with the
// D registers before it, like upstream's -script-runtime-debug 2 -script-runtime-debug-frame.
int replay_frame_number();
extern long zasm30_ffscript_version;
static FILE *zasm30_ztrace_file()
{
    static int from = -2, to = -1;
    static FILE *f = NULL;

    if(from == -2)
    {
        static char path[512];
        const char *e = getenv("ZC_Q30_ZTRACE");
        from = -1;

        if(e && sscanf(e, "%d,%d,%511s", &from, &to, path) == 3)
            f = fopen(path, "w");
    }

    if(!f || !zasm30_ffscript_version)
        return NULL;

    const int fr = replay_frame_number();
    return (fr >= from && fr <= to) ? f : NULL;
}
// ZC_Q30_TRACE=1 logs the first time each script of each type runs, and draws.
static bool zasm30_trace_on = false;
static long zasm30_dbg_pc = 0;

// The script debugger (port/game/q30_scripts_debug.h, port/debugger30)
#define ZDBG_CALL_SLICES 100            // 100000 commands each: how long a function it calls may run
bool q30_debugger_quiet = false;        // it reads values: errors that causes are nobody's
int q30_log_print_traces = 0;           // Misc. > Log Stack Trace on Trace
static bool zdbg_data = false;          // the quest's scripts have debug data
static bool zdbg_commands = false;      // it wants to see every command
static void zdbg_command(long pc);
static void zdbg_script_starts();
static void z30_printf_out(const std::string &s);       // q30_scripts_sys.h
static void zasm30_trace_run(int type, word script, long key)
{
    static std::set<long> seen;
    if(seen.insert(type * 100000 + script).second)
        al_trace("q30: running type %d script %d key %ld pc %ld\n", type, script, key, (long)ri->pc);
}
static bool zasm30_prepare_type(byte type, word script, long key);
static void zasm30_init_type(byte type, Zasm30Instance *in);
static void zasm30_setup_frame(byte type);
static void zasm30_script_finished(byte type, word script, Zasm30Instance *in);
static bool zasm30_item_slot_run = false;   // the next SCRIPT_ITEM run uses the item's own slot
static bool zasm30_item_waitdraw_allowed();
static void zasm30_item_run_command(int id, long mode);
static bool zasm30_get_register(const long arg, long &ret);
static bool zasm30_set_register(const long arg, const long value);
static bool z30_misc32_get(const long arg, long &ret);          // (q30_scripts_regs.h: 2.55/3.0 sprites'
static bool z30_misc32_set(const long arg, const long value);   // 32 Misc[] slots)
static bool zasm30_command(word cmd);
static void zasm30_log_once(const char *kind, long id);
static bool zasm30_family_get(const long arg, long &ret);
static bool zasm30_family_set(const long arg, const long value);
void zasm30_capture_draw_origin(int j);    // q30_scripts_cmds.h: a queued command's Screen->DrawOrigin
// 3.0 scrolling regions: FFCs named across the region (q30_scripts_region.h)
static bool zasm30_region_ffc_get(const long arg, long &ret);
static bool zasm30_region_ffc_set(const long arg, long value);
static void zasm30_select_ffc(long value);
static long zasm30_selected_ffc_ref();
static long zasm30_load_ffc(long id);
static long zasm30_load_ffc_at(long screen, long index);
static void zasm30_ffc_this(int i);
static bool zasm30_ffc_from_ref(long ref, int *screen, int *index);
static long zasm30_ffc_ref(int screen, int index);
static long zasm30_selected_ffc_id();
static int zasm30_script_screen();
static bool zasm30_own_ffc_script();        // do_set: a running script's own ffc->Script,
static bool zasm30_own_screen_script();     // or its own screen's Script
static void zasm30_screen_script_ended();   // Screen->Script reads 0 then
long zasm30_ffscript_version = 0; // the quest's script format version (0 for a 2.53 quest)
extern long zasm30_zscript_version;   // q255_scripts.cpp: upstream's ZScriptVersion (gc, FFC refs, arrays as objects)
static bool zasm30_generic_get(long index, long &ret);    // Game->Generic[] (q30_scripts_light.h)
static bool zasm30_generic_set(long index, long value);
static refInfo zasm30_screen_ri;
static bool zasm30_screen_done = true;         // it ended: nothing runs on this screen until it loads again
static bool zasm30_screen_waitdraw = false;    // the screen script stopped at Waitdraw (upstream's waitdraw(ScriptType::Screen))
static long zasm30_screen_stack[ZSCRIPT_STACK_ALLOC];
// Class objects (ZCLASS_CONSTRUCT). A script holds an object by its id: from ZScript version 28
// one of the shared object pool's (as upstream's), before that Z30_OBJECT_BASE + its index.
// From ZScript version 25 upstream counts references and frees an object nobody holds;
// here zasm30_collect frees the ones it can't reach, except those a living sprite owns
// (sprite->OwnObject), a script owns (OwnObject) or that were made global (GlobalObject).
// Objects of older quests are never freed, as before.
enum { Z30_OWN_NONE, Z30_OWN_SPRITE, Z30_OWN_SCRIPT, Z30_OWN_GLOBAL };
#define Z30_OBJECT_BASE 300000001L

struct Zasm30Object
{
    std::vector<long> data;
    std::vector<byte> types;    // which fields hold objects (ZCLASS_MARK_TYPE, version 28 on)
    long nvars;     // data[nvars..] are its member arrays
    long owner;     // the owning sprite's uid (Z30_OWN_SPRITE)
    long id;        // what scripts hold (zasm30_object_ids)
    byte own;
    bool live;
    // the class's destructor (upstream's scr_func_exec): where it starts in the code that made
    // the object (0: none, or it ran already), and the script that did
    dword destructor;
    dword made_at;              // the command that made it (for the debugger: it is in the class)
    const ffscript *code;
    byte script_type;
    word script;
    long script_index;

    Zasm30Object() : made_at(0), nvars(0), owner(0), id(0), own(Z30_OWN_NONE), live(false), destructor(0), code(NULL), script_type(0), script(0), script_index(0) {}
};

static std::vector<Zasm30Object> zasm30_objects;
static std::deque<long> zasm30_free_objects;   // freed indices, reused oldest first
// 3.0 quests: an object's id is from the shared object pool, as upstream's user_objects
// (zasm30_object_id_new); older ZScript (2.55's) keeps Z30_OBJECT_BASE + its index.
static std::map<long, long> zasm30_object_ids;    // id -> index
static long zasm30_object_index(long id)
{
    std::map<long, long>::const_iterator it = zasm30_object_ids.find(id);
    return it == zasm30_object_ids.end() ? -1 : it->second;
}
static bool zasm30_gc_array[Z30_LOCALRAM_SIZE];
static bool zasm30_gc_marked[Z30_LOCALRAM_SIZE];   // zasm30_collect's marks

static Zasm30Object *zasm30_object(long id)
{
    const long n = zasm30_object_index(id);

    if(n < 0 || n >= (long)zasm30_objects.size() || !zasm30_objects[n].live)
        return NULL;

    return &zasm30_objects[n];
}

// The script instance (a 2.55 quest's npc, weapon, item sprite, item, DMap, generic... script)
// that made each local array, or NULL. Upstream frees the arrays a script owns when its sprite
// is removed or its script is reset (deallocateAllScriptOwned); without that, an enemy or
// weapon script that ends inside an array's scope keeps the array for good, and a quest that
// fires many scripted weapons runs out of the 4095 arrays (OneScreenGollab: a boss's eweapon
// script, after which every allocation fails and its global script loops on errors).
// FFC scripts keep 2.53's rule (their arrays go with the screen), arrays a 3.0 script made are
// left to zasm30_collect, and 2.53 quests run no instances, so this stays NULL for them.
static Zasm30Instance *zasm30_array_inst[Z30_LOCALRAM_SIZE];

// OwnArray() and DestroyArray() in a 2.55 quest's scripts (upstream 3.0's ArrayOwner specOwned and
// specCleared): the DEALLOCATEMEMR at the end of the array's scope then leaves the array alone, so
// an owned array lives on (until DestroyArray() or its owner's end) and a destroyed one isn't freed
// twice. Without it, Tales of Murdoch's enemy HP script lost each enemy's array as the function that
// made it returned, and made a new one every frame. Only those two commands set them, so they stay
// false for 2.53 quests; a new allocation clears them, as upstream's reown does.
static bool zasm30_array_owned[MAX_ZCARRAY_SIZE], zasm30_array_destroyed[MAX_ZCARRAY_SIZE];

// 3.0 scripts can have empty arrays (a class's `Layer list[0];`, later grown by ArrayPush or
// ResizeArray), which upstream marks valid. A local array slot of size 0 is free in 2.53's
// scheme, so the empty ones of newer quests are marked here. 2.53 quests never set it.
bool zasm30_empty_array[Z30_LOCALRAM_SIZE];

static void zasm30_free_instance_arrays(const Zasm30Instance *in)
{
    for(long p = 1; p < MAX_ZCARRAY_SIZE; ++p)
    {
        if(zasm30_array_inst[p] != in)
            continue;

        zasm30_array_inst[p] = NULL;
        zasm30_array_owned[p] = zasm30_array_destroyed[p] = false;

        if(localRAM[p].Size() != 0 || zasm30_empty_array[p])
        {
            localRAM[p].Clear();
            zasm30_empty_array[p] = false;
            arrayOwner[p] = 255;
        }
    }
}

static Zasm30Frame &zasm30_frame()
{
    return *zasm30_cur_frame;
}

static Zasm30Instance *zasm30_instance(int type, long key)
{
    Zasm30Instance *&in = zasm30_instances[std::make_pair(type, key)];

    if(!in)
    {
        in = new Zasm30Instance();
        in->type = type;
        in->key = key;
    }

    return in;
}

static int zasm30_run_depth = 0;
static std::vector<Zasm30Instance *> zasm30_retired;

// A script can end its own instance: removing its sprite, reassigning its script, or quitting its
// generic slot. run_script is still using that memory, and scripts nested inside one another may
// be using each other's. So while any script runs an instance only leaves the table; run_script
// stops the script after the current command and the memory goes when the outermost run returns.
static void zasm30_release_frame(Zasm30Frame &f);     // q30_scripts_arrays.h
static void zasm30_engine_ffc_gone(long i);

static void zasm30_retire_instance(Zasm30Instance *in)
{
    zasm30_free_instance_arrays(in);
    zasm30_release_frame(in->frame);    // (its typed stack slots let go, version 28 on)

    if(zasm30_run_depth > 0)
    {
        in->dropped = true;
        zasm30_retired.push_back(in);
    }
    else
        delete in;
}

static void zasm30_drain_pool();      // q30_scripts_arrays.h

// The scripts run_script was taken from, the outermost first (for the debugger).
struct ZdbgOuter
{
    refInfo *ri;
    Zasm30Frame *frame;
    long pc;
    int type, script;
};
static std::vector<ZdbgOuter> zdbg_outer;

struct Zasm30RunDepth
{
    Zasm30RunDepth() { ++zasm30_run_depth; }

    ~Zasm30RunDepth()
    {
        // the end of a (top-level) script run: the autorelease pool lets go, as upstream's
        if(zasm30_run_depth == 1 && zasm30_zscript_version >= 28)
            zasm30_drain_pool();

        if(--zasm30_run_depth == 0 && !zasm30_retired.empty())
        {
            for(size_t n = 0; n < zasm30_retired.size(); ++n)
                delete zasm30_retired[n];

            zasm30_retired.clear();
        }
    }
};

static void zasm30_drop_instance(int type, long key)
{
    std::map<std::pair<int,long>, Zasm30Instance*>::iterator it = zasm30_instances.find(std::make_pair(type, key));

    if(it != zasm30_instances.end())
    {
        zasm30_retire_instance(it->second);
        zasm30_instances.erase(it);
    }
}

// Run a script type that keeps its state in the instance table.
static int zasm30_run(byte type, word script, long key, bool stack_only = false);
static long zasm30_instance_values(byte type, word script, long key);
bool q30_collect_initd(int item, long *initd);     // q30_triggers.cpp: the arguments of an item's pickup script
static std::string z30_msg_get(long id);   // (2.53: MsgStrings[id].s)
void zc_input_written(int control);     // zc_sys.cpp

// The stack pointer, for GC roots and saved state.
static inline long zasm30_frame_sp(const refInfo &r, const Zasm30Frame &f) { return f.wstack.empty() ? (long)r.sp : f.sp; }

// Called with a script's stub at the start of the frame it begins on.
// over: what the quest's author set of its exported variables where it is used (q30_inst_over.h)
static void zasm30_begin(long inits, long over = 0)
{
    Zasm30Frame &f = zasm30_frame();
    f.ret.clear();
    f.calls.clear();
    zasm30_release_frame(f);        // (what it held as it last ran, with its stack still there)
    f.thiskey = f.thiskey2 = f.switchkey = 0;
    f.waitframes = 0;
    f.ffc_screen = -1;
    memset(f.inst, 0, sizeof(f.inst));
    memset(f.refs, 0, sizeof(f.refs));

    if(f.wstack.empty())
        f.wstack.resize(ZASM30_STACK_SIZE, 0);
    else
        std::fill(f.wstack.begin(), f.wstack.end(), 0);

    f.sp = ZASM30_STACK_SIZE;

    if(inits >= 0 && inits < (long)zasm30_inst_inits.size())
    {
        const std::map<int, long> &init = zasm30_inst_inits[inits];
        for(std::map<int, long>::const_iterator it = init.begin(); it != init.end(); ++it)
            if(it->first >= 0 && it->first < 256)
                f.inst[it->first] = it->second;

        // (one that is no longer exported is another variable's by now: upstream's reset_script_variables)
        const std::map<int, long> *set = q30_inst_values(over);
        const std::set<int> &exports = zasm30_inst_exports[inits];

        if(set)
            for(std::map<int, long>::const_iterator it = set->begin(); it != set->end(); ++it)
                if(it->first >= 0 && it->first < 256 && exports.count(it->first))
                    f.inst[it->first] = it->second;
    }
}

static long zasm30_start_values(byte type, word script, long i, bool collecting);
static bool zasm30_collecting = false;  // the script that starts next is an item's pickup script

// An item's pickup script, as Link takes it
void q30_run_collect_script(int item)
{
    zasm30_collecting = true;
    ZScriptVersion::RunScript(SCRIPT_ITEM, itemsbuf[item].collect_script, item & 0xFFF);
    zasm30_collecting = false;
}

// Quest load: forget what the previous 3.0 quest left behind.
static void zasm30_drop_all_state();
void zasm30_clear_heap();
static void zasm30_object_ids_reset();
void q30_sprite_destroyed(long uid);
void q30_npc_script_defenses(enemy *e, int value);     // q30_scripts_live.h: npc->Defense[NPCD_SCRIPT] for all ten
extern void (*q30_sprite_destroy_hook)(long);

void zasm30_reset()
{
    q30_sprite_destroy_hook = q30_sprite_destroyed;
    zasm30_drop_all_state();
    delete [] zasm30_stream;
    zasm30_stream = NULL;
    zasm30_literals.clear();
    zasm30_inst_inits.clear();
    zasm30_inst_exports.clear();
    zasm30_clear_heap();
    zasm30_object_ids_reset();
    memset(zasm30_extra_gd, 0, sizeof(zasm30_extra_gd));
}

// 2.55/3.0 quests' global variables past 255 (upstream saves all 1024 with the game). gamedata
// keeps 256, so a save keeps the rest in one more array at the end of its globalRAM, as the
// trigger states (q30_triggers.cpp): magic, then the variables up to the last that isn't 0.
// 2.53 quests never get it.
static const long ZASM30_GD_MAGIC = 0x51333047;    // "Q30G"

static ZScriptArray *zasm30_gd_array(gamedata *g)
{
    for(size_t i = g->globalRAM.size(); i > 0; --i)
    {
        ZScriptArray &a = g->globalRAM[i - 1];

        if(a.Size() >= 1 && a[0] == ZASM30_GD_MAGIC)
            return &a;
    }

    return NULL;
}

// init_game (zelda.cpp): a new game's (NULL) start at 0, a continued game's come from its save
void zasm30_extra_gd_load(gamedata *g)
{
    memset(zasm30_extra_gd, 0, sizeof(zasm30_extra_gd));

    if(ZScriptArray *a = g ? zasm30_gd_array(g) : NULL)
        for(dword i = 1; i < a->Size() && i <= ZASM30_EXTRA; ++i)
            zasm30_extra_gd[i - 1] = (*a)[i];
}

// q30_states_flush_for_save (2.55/3.0 quests): the game is being copied to its save slot
void zasm30_extra_gd_store(gamedata *g)
{
    int n = ZASM30_EXTRA;

    while(n > 0 && !zasm30_extra_gd[n - 1])
        --n;

    ZScriptArray *a = zasm30_gd_array(g);

    if(!a)
    {
        if(!n)
            return;

        g->globalRAM.resize(g->globalRAM.size() + 1);
        a = &g->globalRAM.back();
    }

    if(a->Size() != (dword)(1 + n))     // (only to a new size: see states_flush)
        a->Resize(1 + n);

    (*a)[0] = ZASM30_GD_MAGIC;

    for(int i = 0; i < n; ++i)
        (*a)[1 + i] = zasm30_extra_gd[i];
}

static bool zasm30_extra_register(const long arg, long **where)
{
    if(arg >= GD(256) && arg <= GD(ZASM30_GD_LAST))
    {
        *where = &zasm30_extra_gd[arg - GD(256)];
        return true;
    }

    if(arg >= ZASM30_INST_VARS && arg < ZASM30_INST_VARS + 256)
    {
        *where = &zasm30_frame().inst[arg - ZASM30_INST_VARS];
        return true;
    }

    if(arg == ZASM30_THISKEY)
    {
        *where = &zasm30_frame().thiskey;
        return true;
    }

    if(arg == Z30R_CLASS_THISKEY2)
    {
        *where = &zasm30_frame().thiskey2;
        return true;
    }

    if(arg == Z30R_SWITCHKEY)
    {
        *where = &zasm30_frame().switchkey;
        return true;
    }

    return false;
}

static bool zasm30_check_cmp(int cmp)
{
    if(cmp & ZASM30_CMP_BOOL)
    {
        switch(cmp & ZASM30_CMP_FLAGS)
        {
        case ZASM30_CMP_EQ:
            return !zasm30_cmp_op1 == !zasm30_cmp_op2;
        case ZASM30_CMP_GT | ZASM30_CMP_LT:
            return !zasm30_cmp_op1 != !zasm30_cmp_op2;
        }
        return false;
    }

    bool more = (ri->scriptflag & MOREFLAG) != 0, same = (ri->scriptflag & TRUEFLAG) != 0;

    if((cmp & ZASM30_CMP_GT) && more && !same)
        return true;
    if((cmp & ZASM30_CMP_LT) && !more)
        return true;
    if((cmp & ZASM30_CMP_EQ) && same)
        return true;

    return false;
}

static long zasm30_wrap(long v, long half)
{
    long whole = half * 2;
    v = v < 0 ? whole - ((-v) % whole) : v % whole;
    return v > half ? v - whole : v;
}

// Local arrays a class owns; the same bookkeeping as do_allocatemem.
static bool zasm30_array_live(long p)
{
    return localRAM[p].Size() != 0 || zasm30_empty_array[p];
}

// ---- upstream's script object ids (script_object.cpp get_next_script_object_id) ---------------
// The objects a 2.55/3.0 quest's scripts make (weapondata, bitmaps, paldata, RNGs) take their ids
// from one pool, 60001 up, as upstream's: a freed id is the next one given out. Upstream's arrays
// are objects too (ZScript version 28 on): here the global arrays take one id each, as upstream
// makes them at the start, so the first object reads 6.0045 after 44 global arrays. Other arrays
// keep this engine's pointers and take none (upstream frees its temporary ones before the next
// object is made, so the next id is the same).
static std::vector<long> zasm30_id_freelist;
static std::set<long> zasm30_ids_live;
static long zasm30_id_fill = 60000;

static void zasm30_object_ids_reset()
{
    zasm30_id_freelist.clear();
    for(long id = 61000; id >= 60001; --id)
        zasm30_id_freelist.push_back(id);
    zasm30_ids_live.clear();
}

static void zasm30_free_dead();     // q30_scripts_arrays.h
static void zasm30_obj_forget(long id);

static long zasm30_object_id_new()
{
    // (what reached 0 goes first, so its id is the next one, as upstream frees at once)
    zasm30_free_dead();

    if(zasm30_id_freelist.empty() && zasm30_ids_live.empty())
        zasm30_object_ids_reset();

    for(long checked = 0; zasm30_id_freelist.empty() && checked < 0x01000000; ++checked)
    {
        // as upstream: go on from where the last fill stopped (ids stay below the file handles)
        if(!zasm30_ids_live.count(zasm30_id_fill))
            zasm30_id_freelist.push_back(zasm30_id_fill);
        if(++zasm30_id_fill >= 0x7E000000)
            zasm30_id_fill = 60000;
    }

    if(zasm30_id_freelist.empty())
        return 0;

    const long id = zasm30_id_freelist.back();
    zasm30_id_freelist.pop_back();
    zasm30_ids_live.insert(id);
    return id;
}

static std::vector<long> *zasm30_ids_parked = NULL;     // zasm30_collect: the ids freed while it runs

static void zasm30_object_id_free(long id)
{
    zasm30_obj_forget(id);

    if(zasm30_ids_live.erase(id))
    {
        if(zasm30_ids_parked)
            zasm30_ids_parked->push_back(id);
        else if(zasm30_id_freelist.size() < 10000)
            zasm30_id_freelist.push_back(id);
    }
}

static inline bool zasm30_gc_arrays();     // q30_scripts_arrays.h
static void zasm30_arr_unbind(long slot);
static long zasm30_arr_new(long slot);
static void zasm30_arrays_forget();
long zasm30_aptr(long v);
long zasm30_aval(long slot);
void q30_npc_weapon_written(sprite *e, long weapon);    // q30_scripts_live.h

// ---- the 3.0 heap: arrays a 3.0 quest's scripts make (slots Z30_HEAP_FIRST and up) ----------
static long zasm30_heap_next = Z30_HEAP_FIRST;   // where the search for a free slot goes on from

static bool zasm30_heap_slot(long p)
{
    return p >= Z30_HEAP_FIRST && p < Z30_LOCALRAM_SIZE;
}

// A free heap slot, or 0 when every one is in use. The search goes round the heap, so a slot
// that was just freed is the last one to be given out again.
static long zasm30_heap_find()
{
    for(long n = Z30_HEAP_FIRST; n < Z30_LOCALRAM_SIZE; ++n)
    {
        const long p = zasm30_heap_next;

        if(++zasm30_heap_next >= Z30_LOCALRAM_SIZE)
            zasm30_heap_next = Z30_HEAP_FIRST;

        if(!zasm30_array_live(p))
            return p;
    }

    return 0;
}

static void zasm30_free_array(long p)
{
    zasm30_arr_unbind(p);
    localRAM[p].Clear();
    zasm30_empty_array[p] = false;
    arrayOwner[p] = 255;
    zasm30_gc_array[p] = false;
    zasm30_array_inst[p] = NULL;
}

// A new heap array of `size` zeros, which only the collector frees; 0 when the heap is full.
static long zasm30_new_array(long size)
{
    if(size < 0)
        return 0;

    const long ptrval = zasm30_heap_find();

    if(!ptrval)
        return 0;

    ZScriptArray &a = localRAM[ptrval];
    a.Resize(size);
    for(dword j = 0; j < (dword)size; j++)
        a[j] = 0;
    zasm30_empty_array[ptrval] = size == 0;
    arrayOwner[ptrval] = 255;
    zasm30_array_inst[ptrval] = NULL;
    zasm30_gc_array[ptrval] = true;
    return zasm30_gc_arrays() ? zasm30_arr_new(ptrval) : ptrval * 10000;
}

// A new game or quest: every heap array and class object goes.
void zasm30_clear_heap()
{
    for(long p = 1; p < Z30_LOCALRAM_SIZE; ++p)
    {
        if(p < MAX_ZCARRAY_SIZE ? zasm30_gc_array[p] : zasm30_array_live(p))
            zasm30_free_array(p);
    }

    zasm30_heap_next = Z30_HEAP_FIRST;
    zasm30_arrays_forget();
    zasm30_objects.clear();
    zasm30_free_objects.clear();
    zasm30_object_ids.clear();

    // the local arrays go too (initZScriptArrayRAM): no OwnArray()/DestroyArray() marks are left
    memset(zasm30_array_owned, 0, sizeof(zasm30_array_owned));
    memset(zasm30_array_destroyed, 0, sizeof(zasm30_array_destroyed));
}

// The local arrays an Init or onSaveLoad script leaves behind (it quit inside their scope, or owned
// them) go once it has run: upstream's deallocateAllScriptOwned. true before the script, false after it.
// Under qr_OLD_INIT_SCRIPT_TIMING, qr_DO_NOT_DEALLOCATE_INIT_AND_SAVELOAD_ARRAYS (677) keeps them.
// Version 28's arrays are counted objects, which the collector frees. Nothing for 2.53 quests.
void q30_init_arrays(bool before)
{
    static bool had[MAX_ZCARRAY_SIZE];

    if(!q30_active() || zasm30_gc_arrays())
        return;

    for(long p = 1; p < MAX_ZCARRAY_SIZE; ++p)
    {
        const bool used = localRAM[p].Size() != 0 || zasm30_empty_array[p];

        if(before)
            had[p] = used;
        else if(used && !had[p] && !zasm30_gc_array[p] && !zasm30_array_inst[p] && arrayOwner[p] == 255)
        {
            zasm30_free_array(p);
            zasm30_array_owned[p] = zasm30_array_destroyed[p] = false;
        }
    }
}

void clear_ffc_stack(const byte i)
{
    memset(ffc_stack[i], 0, sizeof(ffc_stack[i]));

    if(zasm30_ffscript_version)     // (what its script held and owned goes)
    {
        zasm30_release_frame(zasm30_ffc_frame(i));
        zasm30_engine_ffc_gone(i);
    }
}

void clear_global_stack()
{
    memset(global_stack, 0, sizeof(global_stack));
}

// Opcode values are part of the quest file format (stored compiled scripts).
// qst.cpp checks jump targets when loading scripts and keeps its own copies of
// these values so it doesn't need this header; make sure they never drift.
typedef char zasm_opcode_goto_check[(GOTO == 0x000B) ? 1 : -1];
typedef char zasm_opcode_gototrue_check[(GOTOTRUE == 0x0010) ? 1 : -1];
typedef char zasm_opcode_gotofalse_check[(GOTOFALSE == 0x0011) ? 1 : -1];
typedef char zasm_opcode_gotoless_check[(GOTOLESS == 0x0012) ? 1 : -1];
typedef char zasm_opcode_gotomore_check[(GOTOMORE == 0x0013) ? 1 : -1];
typedef char zasm_opcode_loop_check[(LOOP == 0x0041) ? 1 : -1];

//ScriptHelper
class SH
{

///-----------------------------//
//           Errors             //
///-----------------------------//

public:

    enum __Error
    {
        _NoError, //OK!
        _Overflow, //script array too small
        _InvalidPointer, //passed NULL pointer or similar
        _OutOfBounds, //library array out of bounds
        _InvalidSpriteUID //bad npc, ffc, etc.
    };
    
#define INVALIDARRAY localRAM[0]  //localRAM[0] is never used
    
    //only if the player is messing with their pointers...
    static ZScriptArray& InvalidError(const long ptr)
    {
        Z_scripterrlog("Invalid pointer (%i) passed to array (don't change the values of your array pointers)\n", ptr);

        extern word quest_header_zelda_version;

        if(quest_header_zelda_version >= 0x255 && ri)     // newer quests: which script
            al_trace("  (script type %d, number %d, at %ld; instruction %ld while ZC_Q30_TRACE is set)\n", (int)curScriptType,
                     (int)curScriptNum, (long)ri->pc, zasm30_dbg_pc);

        return INVALIDARRAY;
    }
    
    // Offset 0 has always been treated as over/underflow. Offsets past the
    // 256-entry stack land in its private headroom (see ZSCRIPT_STACK_ALLOC);
    // only negative offsets and offsets beyond the headroom are refused.
    static void write_stack(const int stackoffset, const long value)
    {
        if(stackoffset <= 0 || stackoffset >= zasm30_stack_limit)
        {
            Z_scripterrlog("Stack over or underflow, stack pointer = %ld\n", stackoffset);

            if(stackoffset < 0 && zasm30_wide_sp)   // (2.55/3.0 scripts only: see zasm30_stack_fault)
                zasm30_stack_fault = true;

            return;
        }

        (*stack)[stackoffset] = value;
    }

    static long read_stack(const int stackoffset)
    {
        if(stackoffset <= 0 || stackoffset >= zasm30_stack_limit)
        {
            Z_scripterrlog("Stack over or underflow, stack pointer = %ld\n", stackoffset);
            return -10000;
        }
        
        return (*stack)[stackoffset];
    }
    
    static INLINE long get_arg(long arg, bool v)
    {
        return v ? arg : get_register(arg);
    }
};

///----------------------------//
//           Misc.             //
///----------------------------//

//Miscellaneous Helper
class MiscH : public SH
{

public:

};

#include "port/game/q30_scripts_arrays.h"

byte flagpos;
int ornextflag(bool flag)
{
    int f = (flag?1:0)<<flagpos;
    flagpos++;
    return f;
}

// 2.55/3.0 (upstream's clear_ornextflag / ornextflag): the bits in the order written. 2.53's one
// expression below leaves the order to the compiler (MSVC builds it from the right: a sideview room
// read as bit 0), so a newer quest's Screen->Flags[] would see the bits moved.
static long q30_screenflags(mapscr *m, int flagset, bool enemy)
{
    long f = 0;
    int n = 0;
    const auto add = [&](bool b) { if(b) f |= 1L << n; ++n; };

    if(enemy)
    {
        switch(flagset)
        {
        case 0: f = m->enemyflags & 0x1F; break;
        case 1: add(m->enemyflags&32); add(m->enemyflags&64); add(m->flags3&4); add(m->enemyflags&128); add((m->flags2>>4)&4); break;
        case 2: add(m->flags3&128); add(m->flags&2); add((m->flags2>>4)&8); add(m->flags4&16); add(m->flags9&0x40); break;   // fENEMY_WAVES
        }
        return f * 10000;
    }

    switch(flagset)
    {
    case 0: add(m->flags6&1); add(m->flags6&2); add(m->flags7&8); break;   // room type
    case 1: add(m->flags3&8); add(m->flags7&16); add(m->flags3&16); add(m->flags3&64); add(m->flags7&2); add(m->flags7&1);
            add(m->flags&4); add(m->flags9&0x08); add(m->flags9&0x10); break;  // view (+ fDARK_DITHER, fDARK_TRANS)
    case 2: add(m->flags&1); add(m->flags5&16); add(m->flags6&4); add(m->flags6&32); break;   // secrets
    case 3: add(m->flags5&4); add(m->flags5&8); add(m->flags&64); add(m->flags8&64); add(m->flags3&32);
            add(m->flags9&0x20); add(m->flags10&0x01); add(m->flags10&0x02); break;  // warp (+ no mirror, maze flags)
    case 4: add(m->flags3&1); add(m->flags7&4); add(m->flags8&0x40); add(m->flags8&0x80); add(m->flags9&0x01); add(m->flags9&0x02);
            add(m->flags9&0x04); break;    // item
    case 5: add((m->flags2>>4)&2); add(m->flags3&2); add(m->flags5&2); add(m->flags6&64); break;    // combo
    case 6: add(m->flags4&64); add(m->flags4&128); add(m->flags6&8); add(m->flags6&16); break;     // save
    case 7: add(m->flags6&128); add(m->flags5&128); break;    // FFC
    case 8: add(m->flags&16); add(m->flags7&64); add(m->flags7&128); break;  // whistle
    case 9: add(m->flags&32); add(m->flags5&64); f |= (long)m->flags8<<2; break;   // misc
    }
    return f * 10000;
}

long get_screenflags(mapscr *m, int flagset)
{
    int f=0;
    flagpos = 0;
    
    if(q30_active())
        return q30_screenflags(m, flagset, false);

    switch(flagset)
    {
    case 0: // Room Type
        f = ornextflag(m->flags6&1)  | ornextflag(m->flags6&2) | ornextflag(m->flags7&8);
        break;
        
    case 1: // View
        f = ornextflag(m->flags3&8)  | ornextflag(m->flags7&16) | ornextflag(m->flags3&16)
            | ornextflag(m->flags3&64) | ornextflag(m->flags7&2)  | ornextflag(m->flags7&1)
            | ornextflag(m->flags&4);
        break;
        
    case 2: // Secrets
        f = ornextflag(m->flags&1)   | ornextflag(m->flags5&16) | ornextflag(m->flags6&4)
            | ornextflag(m->flags6&32);
        break;
        
    case 3: // Warp
        f = ornextflag(m->flags5&4)  | ornextflag(m->flags5&8)  | ornextflag(m->flags&64)
            | ornextflag(m->flags8&64) | ornextflag(m->flags3&32);
        break;
        
    case 4: // Item
        f = ornextflag(m->flags3&1)  | ornextflag(m->flags7&4);
        break;
        
    case 5: // Combo
        f = ornextflag((m->flags2>>4)&2)| ornextflag(m->flags3&2)| ornextflag(m->flags5&2)
            | ornextflag(m->flags6&64);
        break;
        
    case 6: // Save
        f = ornextflag(m->flags4&64) | ornextflag(m->flags4&128) | ornextflag(m->flags6&8)
            | ornextflag(m->flags6&16);
        break;
        
    case 7: // FFC
        f = ornextflag(m->flags6&128)| ornextflag(m->flags5&128);
        break;
        
    case 8: // Whistle
        f = ornextflag(m->flags&16)  | ornextflag(m->flags7&64)  | ornextflag(m->flags7&128);
        break;
        
    case 9: // Misc
        f = ornextflag(m->flags&32)  | ornextflag(m->flags5&64)  | m->flags8<<2;
        break;
    }
    
    return f*10000;
}

long get_screeneflags(mapscr *m, int flagset)
{
    int f=0;
    flagpos = 0;
    
    if(q30_active())
        return q30_screenflags(m, flagset, true);

    switch(flagset)
    {
    case 0:
        f = m->enemyflags&0x1F;
        break;
        
    case 1:
        f = ornextflag(m->enemyflags&32) | ornextflag(m->enemyflags&64) | ornextflag(m->flags3&4)
            | ornextflag(m->enemyflags&128)| ornextflag((m->flags2>>4)&4);
        break;
        
    case 2:
        f = ornextflag(m->flags3&128)    | ornextflag(m->flags&2)       | ornextflag((m->flags2>>4)&8)
            | ornextflag(m->flags4&16);
        break;
    }
    
    return f*10000;
}


///------------------------------------------------//
//           Bounds Checking Functions             //
///------------------------------------------------//

//Bounds Checker
class BC : public SH
{
public:

    static INLINE int checkMapID(const long ID, const char * const str)
    {
        //return checkBounds(ID, 0, map_count-1, str);
        if(ID < 0 || ID > map_count-1)
        {
            Z_scripterrlog("Invalid value (%i) passed to '%s'\n", ID+1, str);
            return _OutOfBounds;
        }
        
        return _NoError;
    }
    
    static INLINE int checkDMapID(const long ID, const char * const str)
    {
        return checkBounds(ID, 0, MAXDMAPS-1, str);
    }
    
    static INLINE int checkFFC(const long ffc, const char * const str)
    {
        // FFCs 33 to 128 exist in 2.55 and 3.0 quests (upstream's MAXFFCS is 128): every screen
        // of one has them here too (mapscr::ffc_count). Past what the screen has is no script
        // error there, so it isn't logged here either: scripts that look through all 128 every
        // frame wrote millions of lines to allegro.log, each flushed (OneScreenGollab).
        if(zasm30_ffscript_version != 0 && ffc >= 0 && ffc < tmpscr->ffc_count())
            return _NoError;

        // (nor is no FFC at all, Z30_NO_FFC)
        if(zasm30_ffscript_version != 0 && ((ffc >= MAXFFCS && ffc < Q30_MAXFFCS) || ffc == Z30_NO_FFC))
            return _OutOfBounds;

        return checkBounds(ffc, 0, MAXFFCS-1, str);
    }
    
    static INLINE int checkComboPos(const long pos, const char * const str)
    {
        return checkBounds(pos, 0, 175, str);
    }
    
    static INLINE int checkTile(const long pos, const char * const str)
    {
        return checkBounds(pos, 0, NEWMAXTILES-1, str);
    }
    
    static INLINE int checkCombo(const long pos, const char * const str)
    {
        return checkBounds(pos, 0, MAXCOMBOS-1, str);
    }
    
    static INLINE int checkMisc(const long a, const char * const str)
    {
        return checkBounds(a, 0, 15, str);
    }
    
    static INLINE int checkMessage(const long ID, const char * const str)
    {
        return checkBounds(ID, 0, msg_strings_size-1, str);
    }
    
    static INLINE int checkLayer(const long layer, const char * const str)
    {
        return checkBounds(layer, 0, 6, str);
    }
    
    static INLINE int checkGuyIndex(const long index, const char * const str)
    {
        return checkBounds(index, 0, guys.Count()-1, str);
    }
    
    static INLINE int checkItemIndex(const long index, const char * const str)
    {
        return checkBounds(index, 0, items.Count()-1, str);
    }
    
    static INLINE int checkEWeaponIndex(const long index, const char * const str)
    {
        return checkBounds(index, 0, Ewpns.Count()-1, str);
    }
    
    static INLINE int checkLWeaponIndex(const long index, const char * const str)
    {
        return checkBounds(index, 0, Lwpns.Count()-1, str);
    }
    
    static INLINE int checkGuyID(const long ID, const char * const str)
    {
        return checkBounds(ID, 0, MAXGUYS-1, str);
    }
    
    static INLINE int checkItemID(const long ID, const char * const str)
    {
        return checkBounds(ID, 0, q30_items_end()-1, str);     // (ITEMCNT, or a 2.55/3.0 quest's items past 255)
    }
    
    static INLINE int checkWeaponID(const long ID, const char * const str)
    {
        return checkBounds(ID, 0, WPNCNT-1, str);
    }
    
    static INLINE int checkWeaponMiscSprite(const long ID, const char * const str)
    {
        return checkBounds(ID, 0, (q30_active() ? Q30_SPRITES : MAXWPNS)-1, str);
    }
    
    static INLINE int checkSFXID(const long ID, const char * const str)
    {
        return checkBounds(ID, 0, WAV_COUNT-1, str);
    }
    
    static INLINE int checkBounds(const long n, const long boundlow, const long boundup, const char * const funcvar)
    {
        if(n < boundlow || n > boundup)
        {
            Z_scripterrlog("Invalid value (%i) passed to '%s'\n", n, funcvar);
            return _OutOfBounds;
        }
        
        return _NoError;
    }
    
    static INLINE int checkUserArrayIndex(const long index, const dword size)
    {
        if(index < 0 || index >= long(size))
        {
            Z_scripterrlog("Invalid index (%ld) to local array of size %ld\n", index, size);
            if(zasm30_ffscript_version && getenv("ZC_Q30_TRACE"))
            {
                static int zz40 = 0;
                if(zz40++ < 10) al_trace("q30: bad index: script type %d num %d pc %ld\n", (int)curScriptType, (int)curScriptNum, zasm30_dbg_pc);
            }
            return _OutOfBounds;
        }
        
        return _NoError;
    }
};

///------------------------------------------------//
//           Pointer Handling Functions          //
///------------------------------------------------//
//MUST call AND check load functions before trying to use other functions

//Guy Helper
class GuyH : public SH
{

public:
    static int loadNPC(const long eid, const char * const funcvar)
    {
        tempenemy = (enemy *) guys.getByUID(eid);
        
        if(tempenemy == NULL)
        {
            Z_scripterrlog("Invalid NPC with UID %ld passed to %s\nNPCs on screen have UIDs ", eid, funcvar);
            
            for(word i = 0; i < guys.Count(); i++)
                Z_scripterrlog("%ld ", guys.spr(i)->getUID());
                
            Z_scripterrlog("\n");
            return _InvalidSpriteUID;
        }
        
        return _NoError;
    }
    
    static INLINE enemy *getNPC()
    {
        return tempenemy;
    }
    
    // Currently only used in a context where the enemy is known to be valid,
    // so there's no need to print an error
    static int getNPCIndex(const long eid)
    {
        for(word i = 0; i < guys.Count(); i++)
        {
            if(guys.spr(i)->getUID() == eid)
                return i;
        }
        
        return -1;
    }
    
    static long getNPCDMisc(const byte a)
    {
        switch(a)
        {
        case 0:
            return tempenemy->dmisc1;
            
        case 1:
            return tempenemy->dmisc2;
            
        case 2:
            return tempenemy->dmisc3;
            
        case 3:
            return tempenemy->dmisc4;
            
        case 4:
            return tempenemy->dmisc5;
            
        case 5:
            return tempenemy->dmisc6;
            
        case 6:
            return tempenemy->dmisc7;
            
        case 7:
            return tempenemy->dmisc8;
            
        case 8:
            return tempenemy->dmisc9;
            
        case 9:
            return tempenemy->dmisc10;
            
        case 10:
            return tempenemy->dmisc11;
            
        case 11:
            return tempenemy->dmisc12;
	case 12:
            return tempenemy->dmisc13;
	case 13:
            return tempenemy->dmisc14;
	case 14:
            return tempenemy->dmisc15;
        }

        if(a < 32)      // (2.55/3.0: upstream's attributes[15-31])
            return tempenemy->q30_dmisc[a - 15];

        return 0;
    }
    
    static bool hasLink()
    {
        if(tempenemy->family == eeWALLM)
            return ((eWallM *) tempenemy)->haslink;
            
        if(tempenemy->family == eeWALK)
            return ((eStalfos *) tempenemy)->haslink;
            
        return false;
    }
    
    static long getMFlags()
    {
        flagpos = 5;
        // Must be in the same order as in the Enemy Editor pane
        return (tempenemy->flags&0x1F)
               | ornextflag(tempenemy->flags&(lens_only))
               | ornextflag(tempenemy->flags2&(guy_flashing))
               | ornextflag(tempenemy->flags2&(guy_blinking))
               | ornextflag(tempenemy->flags2&(guy_transparent))
               | ornextflag(tempenemy->flags&(inv_front))
               | ornextflag(tempenemy->flags&(inv_left))
               | ornextflag(tempenemy->flags&(inv_right))
               | ornextflag(tempenemy->flags&(inv_back))
               | ornextflag(tempenemy->flags&(guy_bkshield));
    }
    
    static INLINE void clearTemp()
    {
        tempenemy = NULL;
    }
    
private:

    static enemy *tempenemy;
};

enemy *GuyH::tempenemy = NULL;

//Item Helper
class ItemH : public SH
{

public:
    static int loadItem(const long iid, const char * const funcvar)
    {
        tempitem = (item *) items.getByUID(iid);
        
        if(tempitem == NULL)
        {
            Z_scripterrlog("Invalid item with UID %ld passed to %s\nItems on screen have UIDs ", iid, funcvar);
            
            for(word i = 0; i < items.Count(); i++)
                Z_scripterrlog("%ld ", items.spr(i)->getUID());
                
            Z_scripterrlog("\n");
            return _InvalidSpriteUID;
        }
        
        return _NoError;
    }
    
    static INLINE item* getItem()
    {
        return tempitem;
    }
    
    static INLINE void clearTemp()
    {
        tempitem = NULL;
    }
    
private:

    static item *tempitem;
};

item *ItemH::tempitem = NULL;

//LWeapon Helper
class LwpnH : public SH
{

public:
    static int loadWeapon(const long wid, const char * const funcvar)
    {
        tempweapon = (weapon *) Lwpns.getByUID(wid);
        
        if(tempweapon == NULL)
            tempweapon = q30_lifted_weapon(wid);    // (2.55/3.0: the one Link holds up)
            
        if(tempweapon == NULL)
        {
            Z_scripterrlog("Invalid lweapon with UID %ld passed to %s\nLWeapons on screen have UIDs ", wid, funcvar);
            
            for(word i = 0; i < Lwpns.Count(); i++)
                Z_scripterrlog("%ld ", Lwpns.spr(i)->getUID());
                
            Z_scripterrlog("\n");
            return _InvalidSpriteUID;
        }
        
        return _NoError;
    }
    
    static INLINE weapon *getWeapon()
    {
        return tempweapon;
    }
    
    static INLINE void clearTemp()
    {
        tempweapon = NULL;
    }
    
private:

    static weapon *tempweapon;
};

weapon *LwpnH::tempweapon = NULL;

//EWeapon Helper
class EwpnH : public SH
{

public:
    static int loadWeapon(const long wid, const char * const funcvar)
    {
        tempweapon = (weapon *) Ewpns.getByUID(wid);
        
        if(tempweapon == NULL)
        {
            Z_scripterrlog("Invalid eweapon with UID %ld passed to %s\nEWeapons on screen have UIDs ", wid, funcvar);
            
            for(word i = 0; i < Ewpns.Count(); i++)
                Z_scripterrlog("%ld ", Ewpns.spr(i)->getUID());
                
            Z_scripterrlog("\n");
            return _InvalidSpriteUID;
        }
        
        return _NoError;
    }
    
    static INLINE weapon *getWeapon()
    {
        return tempweapon;
    }
    
    static INLINE void clearTemp()
    {
        tempweapon = NULL;
    }
    
private:

    static weapon *tempweapon;
};

weapon *EwpnH::tempweapon = NULL;

void clearScriptHelperData()
{
    GuyH::clearTemp();
    ItemH::clearTemp();
    LwpnH::clearTemp();
    EwpnH::clearTemp();
}

///---------------------------------------------//
//           Array Helper Functions           //
///---------------------------------------------//

static void zasm30_resize_array(ZScriptArray &a, long size);
extern int q255_header_version[3];      // q255_basic.cpp: a 2.55/3.0 quest's header version

//Array Helper
class ArrayH : public SH
{
public:

    // Whether getArray would find an array for this pointer, without logging an error (newer
    // quests' IsValidArray()).
    static bool isValid(const long ptr)
    {
        if(zasm30_is_iarr_proxy(ptr))     // an internal array (q30_scripts_arrays.h)
            return zasm30_iarr_of(ptr) != NULL;

        if(ptr <= 0)
            return false;

        if(ptr >= MAX_ZCARRAY_SIZE && !(ptr >= Z30_HEAP_FIRST && ptr < Z30_LOCALRAM_SIZE))
            return (dword)(ptr - MAX_ZCARRAY_SIZE) < game->globalRAM.size();

        return localRAM[ptr].Size() != 0 || zasm30_empty_array[ptr];
    }

    // What getArray gave is no array. The comparison is by contents, so an empty array looks like
    // one too, as it always did; from ZScript version 28 on an array can be empty and valid.
    static bool invalidArray(const ZScriptArray &a)
    {
        return zasm30_gc_arrays() ? &a == &INVALIDARRAY : a == INVALIDARRAY;
    }

    //Returns a reference to the correct array based on pointer passed
    static ZScriptArray& getArray(const long ptr)
    {
        if(zasm30_is_iarr_proxy(ptr))     // an internal array: a copy of its elements
            return zasm30_iarr_copy(ptr);

        if(ptr <= 0)
            return InvalidError(ptr);
            
        // an array a 3.0 script made (zasm30_new_array); 2.53 and 2.55 scripts never have one
        if(ptr >= Z30_HEAP_FIRST && ptr < Z30_LOCALRAM_SIZE)
        {
            if(localRAM[ptr].Size() == 0 && !zasm30_empty_array[ptr])
                return InvalidError(ptr);

            return localRAM[ptr];
        }
            
        if(ptr >= MAX_ZCARRAY_SIZE) //Then it's a global
        {
            dword gptr = ptr - MAX_ZCARRAY_SIZE;

            if(gptr >= game->globalRAM.size())
                return InvalidError(ptr);
                
            return game->globalRAM[gptr];
        }
        else
        {
            if(localRAM[ptr].Size() == 0 && !zasm30_empty_array[ptr])
                return InvalidError(ptr);

            return localRAM[ptr];
        }
    }
    
    static size_t getSize(const long ptr)
    {
        if(zasm30_is_iarr_proxy(ptr))
            return size_t(zasm30_iarr_len(ptr));

        ZScriptArray& a = getArray(ptr);
        
        if(invalidArray(a))
            return size_t(-1);
            
        return a.Size();
    }
    
    //Can't you get the std::string and then check its length?
    static int strlen(const long ptr)
    {
        ZScriptArray& a = getArray(ptr);
        
        if(invalidArray(a))
            return -1;
            
        word count;
        
        for(count = 0; BC::checkUserArrayIndex(count, a.Size()) == _NoError && a[count] != '\0'; count++) ;
        
        return count;
    }
    
    //Returns values of a zscript array as an std::string.
    static void getString(const long ptr, string &str, word num_chars = 256)
    {
        ZScriptArray& a = getArray(ptr);
        
        if(invalidArray(a))
        {
            str.clear();
            return;
        }
        
        str.clear();
        
        for(word i = 0; BC::checkUserArrayIndex(i, a.Size()) == _NoError && a[i] != '\0' && num_chars != 0; i++)
        {
            str += char(a[i] / 10000);
            num_chars--;
        }
    }
    
    //Like getString but for an array of longs instead of chars. *(arrayPtr is not checked for validity)
    static void getValues(const long ptr, long* arrayPtr, word num_values)
    {
        ZScriptArray& a = getArray(ptr);
        
        if(invalidArray(a))
            return;
            
        for(word i = 0; BC::checkUserArrayIndex(i, a.Size()) == _NoError && num_values != 0; i++)
        {
            arrayPtr[i] = (a[i] / 10000);
            num_values--;
        }
    }
    
    // 2.55/3.0's array[index]: a negative index counts from the end ([-1] is the last one), unless
    // qr_ZS_NO_NEG_ARRAY. One that reaches back past the start stays negative, so it's refused.
    static long resolveIndex(const long ptr, const long offset)
    {
        if(offset >= 0 || q30_version_rule(688) || zasm30_is_iarr_proxy(ptr) || !isValid(ptr))
            return offset;

        const long size = (long)getArray(ptr).Size();
        return offset + size >= 0 ? offset + size : offset;
    }

    // What reading an array gives when there is no such element (2.55/3.0: 0, unless
    // qr_OLD_SCRIPTS_ARRAYS_NON_ZERO_DEFAULT_VALUE)
    static long noElement()
    {
        return q30_compat_rule(488) ? -10000 : 0;
    }

    //Get element from array
    static INLINE long getElement(const long ptr, const long offset)
    {
        if(zasm30_is_iarr_proxy(ptr))     // through the register, with its own bound check
            return zasm30_iarr_get(ptr, offset);

        ZScriptArray& a = getArray(ptr);
        
        if(invalidArray(a))
            return noElement();
            
        if(BC::checkUserArrayIndex(offset, a.Size()) == _NoError)
            return a[offset];
        else
            return noElement();
    }
    
    //Set element in array
    static INLINE void setElement(const long ptr, const long offset, const long value)
    {
        if(zasm30_is_iarr_proxy(ptr))
        {
            zasm30_iarr_set(ptr, offset, value);
            return;
        }

        ZScriptArray& a = getArray(ptr);
        
        if(invalidArray(a))
            return;
            
        if(BC::checkUserArrayIndex(offset, a.Size()) == _NoError)
            a[offset] = value;
    }
    
    //Puts values of a zscript array into a client <type> array. returns 0 on success. Overloaded
    template <typename T>
    static int getArray(const long ptr, T *refArray)
    {
        return getArray(ptr, getArray(ptr).Size(), 0, 0, 0, refArray);
    }
    
    template <typename T>
    static int getArray(const long ptr, const word size, T *refArray)
    {
        return getArray(ptr, size, 0, 0, 0, refArray);
    }
    
    template <typename T>
    static int getArray(const long ptr, const word size, word userOffset, const word userStride, const word refArrayOffset, T *refArray)
    {
        ZScriptArray& a = getArray(ptr);
        
        if(invalidArray(a))
            return _InvalidPointer;
            
        word j = 0, k = userStride;
        
        for(word i = 0; j < size; i++)
        {
            if(i >= a.Size())
                return _Overflow;
                
            if(userOffset-- > 0)
                continue;
                
            if(k > 0)
                k--;
            else if(BC::checkUserArrayIndex(i, a.Size()) == _NoError)
            {
                refArray[j + refArrayOffset] = T(a[i]);
                k = userStride;
                j++;
            }
        }
        
        return _NoError;
    }
    
    
    // 2.55/3.0 (upstream's can_grow): whether what an engine command writes may make the array larger.
    // Any array but an internal one, unless qr_OLD_SCRIPTS_TRUNCATE_TO_ARRAY_SIZE has it cut to fit;
    // always: for the commands that grew it before that rule came. Never in a 2.53 quest.
    static bool canGrow(const long ptr, bool always = false)
    {
        return q30_active() && !zasm30_is_iarr_proxy(ptr) && (always || !q30_version_rule(492));
    }

    static void grow(const long ptr, size_t size, bool always = false)
    {
        if(!canGrow(ptr, always) || !isValid(ptr))
            return;

        ZScriptArray &a = getArray(ptr);

        if(a.Size() < size)
            zasm30_resize_array(a, (long)zc_min(size, (size_t)65535));
    }

    static int setArray(const long ptr, const string s2, bool always_grow = false)
    {
        grow(ptr, s2.size() + 1, always_grow);

        ZScriptArray &a = getArray(ptr);
        
        if(invalidArray(a))
            return _InvalidPointer;
            
        word i;
        
        // 2.55/3.0 quests: characters outside ASCII are 0-255, the same on every platform, as
        // upstream's (3.0 cd18c9376, 2.55.19 8ff70647a); script character literals are too
        // (zscript30, upstream 3d95e8a92). 2.53 quests keep plain char's sign.
        const bool bytes = q30_active();
        
        for(i = 0; i < s2.size(); i++)
        {
            if(i >= a.Size())
            {
                a.Back() = '\0';
                return _Overflow;
            }
            
            // 2.55/3.0 quests: a character outside ASCII is 0-255 on every platform, as upstream
            // 2.55.19 gives it (8ff70647a); 2.53 quests keep 2.53's signed char
            if(BC::checkUserArrayIndex(i, a.Size()) == _NoError)
                a[i] = (bytes ? (int)(byte)s2[i] : (int)s2[i]) * 10000;
        }
        
        if(BC::checkUserArrayIndex(i, a.Size()) == _NoError)
            a[i] = '\0';
            
        return _NoError;
    }
    
    //Puts values of a client <type> array into a zscript array. returns 0 on success. Overloaded
    template <typename T>
    static int setArray(const long ptr, const word size, T *refArray)
    {
        return setArray(ptr, size, 0, 0, 0, refArray);
    }
    
    template <typename T>
    static int setArray(const long ptr, const word size, word userOffset, const word userStride, const word refArrayOffset, T *refArray)
    {
        ZScriptArray& a = getArray(ptr);
        
        if(invalidArray(a))
            return _InvalidPointer;
            
        word j = 0, k = userStride;
        
        for(word i = 0; j < size; i++)
        {
            if(i >= a.Size())
                return _Overflow; //Resize?
                
            if(userOffset-- > 0)
                continue;
                
            if(k > 0)
                k--;
            else if(BC::checkUserArrayIndex(i, a.Size()) == _NoError)
            {
                a[i] = long(refArray[j + refArrayOffset]) * 10000;
                k = userStride;
                j++;
            }
        }
        
        return _NoError;
    }
};

bool zasm30_live_array_owned(long ptr);     // q30_scripts_live.h

// Called when leaving a screen; deallocate arrays created by FFCs that aren't carried over
void deallocateArray(const long ptrval)
{
    // A heap array of a 3.0 quest (zasm30_new_array). Scripts compiled before upstream's
    // reference counting (ZScript version 28) free each local array at the end of its scope.
    if(zasm30_ffscript_version && zasm30_heap_slot(ptrval))
    {
        if(zasm30_live_array_owned(ptrval))
            return;     // a living sprite owns it (sprite->OwnArray(), q30_scripts_live.h)

        if(zasm30_array_live(ptrval))
            zasm30_free_array(ptrval);
        else
            Z_scripterrlog("Script tried to deallocate memory that was not allocated at address %ld\n", ptrval);

        return;
    }

    if(ptrval<=0 || ptrval >= MAX_ZCARRAY_SIZE)
        Z_scripterrlog("Script tried to deallocate memory at invalid address %ld\n", ptrval);
    else if(zasm30_array_owned[ptrval] || zasm30_array_destroyed[ptrval])
        return;     // 2.55 quests: OwnArray() or DestroyArray() was called on it (upstream skips it too)
    else
    {
        arrayOwner[ptrval] = 255;
        zasm30_array_inst[ptrval] = NULL;

        if(localRAM[ptrval].Size() == 0 && !zasm30_empty_array[ptrval])
            Z_scripterrlog("Script tried to deallocate memory that was not allocated at address %ld\n", ptrval);
        else
        {
            word size = localRAM[ptrval].Size();
            localRAM[ptrval].Clear();
            zasm30_empty_array[ptrval] = false;
            
            // If this happens once per frame, it can drown out every other message. -L
            //Z_eventlog("Deallocated local array with address %ld, size %d\n", ptrval, size);
            size = size;
        }
    }
}

item *checkItem(long iid)
{
    item *s = (item *)items.getByUID(iid);
    
    if(s == NULL)
    {
        Z_eventlog("Script attempted to reference a nonexistent item!\n");
        Z_eventlog("You were trying to reference an item with UID = %ld; Items on screen are UIDs ", iid);
        
        for(int i=0; i<items.Count(); i++)
        {
            Z_eventlog("%ld ", items.spr(i)->getUID());
        }
        
        Z_eventlog("\n");
        return NULL;
    }
    
    return s;
}

weapon *checkLWpn(long eid, const char *what)
{
    weapon *s = (weapon *)Lwpns.getByUID(eid);
    
    if(s == NULL)
        s = q30_lifted_weapon(eid);     // (2.55/3.0: the one Link holds up is in no list)
        
    if(s == NULL)
    {
    
        Z_eventlog("Script attempted to reference a nonexistent LWeapon!\n");
        Z_eventlog("You were trying to reference the %s of an LWeapon with UID = %ld; LWeapons on screen are UIDs ", what, eid);
        
        for(int i=0; i<Lwpns.Count(); i++)
        {
            Z_eventlog("%ld ", Lwpns.spr(i)->getUID());
        }
        
        Z_eventlog("\n");
        return NULL;
    }
    
    return s;
}

weapon *checkEWpn(long eid, const char *what)
{
    weapon *s = (weapon *)Ewpns.getByUID(eid);
    
    if(s == NULL)
    {
    
        Z_eventlog("Script attempted to reference a nonexistent EWeapon!\n");
        Z_eventlog("You were trying to reference the %s of an EWeapon with UID = %ld; EWeapons on screen are UIDs ", what, eid);
        
        for(int i=0; i<Ewpns.Count(); i++)
        {
            Z_eventlog("%ld ", Ewpns.spr(i)->getUID());
        }
        
        Z_eventlog("\n");
        return NULL;
    }
    
    return s;
}


// index1 is screen + (dmap << 7). Only the overall array range is checked, so
// any screen number that stayed inside screen_d before still reaches the same
// data (e.g. a screen >= 128 spilling into the next DMap's slots).
static bool valid_screen_d_index(long index1)
{
    if(index1 < 0 || index1 >= MAXDMAPS*MAPSCRSNORMAL)
    {
        Z_scripterrlog("You were trying to reference screen D[] data for an invalid screen/DMap combination (%ld).\n", index1);
        return false;
    }

    return true;
}

int get_screen_d(long index1, long index2)
{
    if(index2 < 0 || index2 > 7)
    {
        Z_scripterrlog("You were trying to reference an out-of-bounds array index for a screen's D[] array (%ld); valid indices are from 0 to 7.\n", index2);
        return 0;
    }

    if(!valid_screen_d_index(index1))
        return 0;

    return game->screen_d[index1][index2];
}

void zasm30_engine_slot_written(long store, long key, long index, long value);

void set_screen_d(long index1, long index2, int val)
{
    if(index2 < 0 || index2 > 7)
    {
        Z_scripterrlog("You were trying to reference an out-of-bounds array index for a screen's D[] array (%ld); valid indices are from 0 to 7.\n", index2);
        return;
    }

    if(!valid_screen_d_index(index1))
        return;

    game->screen_d[index1][index2] = val;

    if(zasm30_ffscript_version)     // (objects in it: q30_scripts_arrays.h)
        zasm30_engine_slot_written(-1, index1, index2, val);
}

// If scr is currently being used as a layer, return that layer no.
int whichlayer(long scr)
{
    for(int i = 0; i < 6; i++)
    {
        if(scr == (tmpscr->layermap[i] - 1) * MAPSCRS + tmpscr->layerscreen[i])
            return i;
    }
    
    return -1;
}

sprite *s;

// True for a quest saved by a version older than 2.50, or by 2.50 build 'build' or earlier.
// Some ZASM meanings changed between builds (2.50 betas 19-23, 2.50.0 24, 2.50.1 25-28,
// 2.50.2/2.53 29-33). 2.53.0 R2/R3 and 2.53.1 are all build 33.
static bool quest_saved_by_250_build(int build)
{
    return quest_header_zelda_version < 0x250
        || (quest_header_zelda_version == 0x250 && quest_header_zelda_build <= build);
}

// lweapon/eweapon->Jump up to build 32: -Fall/100 in 16.16 fixed point, its raw value
// multiplied by 100000 as a 32-bit integer (so anything past 32767 wraps), then rounded.
// Small jumps read 10 times too big; most real ones read as garbage.
static int old_weapon_jump(fix fall)
{
    const fix q = -fall / fix(100.0);
    const uint32_t raw = (uint32_t)q.v * 100000u;
    return fixtoi((fixed)(int32_t)raw);
}

// npc->Jump up to build 32: -Fall/100 rounded to a whole number.
static int old_npc_jump(fix fall)
{
    return fixtoi((-fall / fix(100.0)).v) * 10000;
}

// Screen->ComboD[] and the other Screen->Combo*[] arrays: in a 3.0 scrolling region the index is a
// combo position across the region (upstream's rpos), which may be on another screen of it. The
// screen it is on comes back and *pos becomes the position there; *current says whether that is
// the current screen (tmpscr). An index past the region is left as it is, for the bounds check to
// report. Anywhere else this is tmpscr and the index unchanged.
static mapscr *zasm30_combo_screen(int *pos, bool *current)
{
    *current = true;

    if(!q30_region_on())
        return tmpscr;

    int p = *pos;
    mapscr *m = q30_region_rpos_screen(*pos, 0, &p, current);

    if(!m)
    {
        *current = true;
        return tmpscr;
    }

    *pos = p;
    return m;
}

// Hero->Item[] and Game->Item[] in a 2.55/3.0 quest: an index past the quest's own items (up to
// upstream's 1024, the size of its item array) keeps a flag of its own, which is no item, instead
// of being bounded onto the quest's last item. 2.53 quests bound or index as before.
static bool zasm30_item_flag_index(long id)
{
    return zasm30_ffscript_version && id >= q30_items_end();
}

// 2.55/3.0 quests with qr_SPRITEXY_IS_FLOAT (644): a script reads and sets Link's position with
// its fraction, as upstream's Hero->X/Y/Z do; 2.53 quests and newer ones without the rule get
// whole pixels. (Positions are in 1/10000 pixel, as scripts keep numbers.)
static bool q30_link_xy_float()
{
    return q30_quest_rule(644);
}

static long q30_link_zlong(fix f)
{
    return (long)floor(double(f) * 10000.0 + 0.5);
}

// A sprite's X, Y or Z as a 2.55/3.0 script reads it (upstream's npc, weapon and item registers): with
// its fraction under qr_SPRITEXY_IS_FLOAT, else upstream's int32_t(zfix), the nearest pixel with halves
// away from 0. 2.53 quests: the whole pixel below, as always.
static long q30_sprite_get(fix f, int origin)
{
    if(!q30_active())
        return ((int)f + origin) * 10000;

    if(q30_link_xy_float())
        return q30_link_zlong(f) + origin * 10000L;

    int r = f.v / 65536, rem = f.v % 65536;

    if(rem >= 32768)
        ++r;
    else if(rem <= -32768)
        --r;

    return (long)(r + origin) * 10000;
}

// ... and as a script sets it: the fraction kept under qr_SPRITEXY_IS_FLOAT (2.55/3.0)
static fix q30_sprite_set(long value, int origin)
{
    if(q30_active() && q30_link_xy_float())
        return fix(value / 10000.0 - origin);

    return (fix)(value / 10000 - origin);
}

// What an invalid FFC's registers read: 0 in 2.55/3.0 quests (upstream 3.0's ffc_get_register),
// -1 in 2.53 quests
#define Z30_BAD_FFC_VALUE (zasm30_ffscript_version ? 0 : -10000)

bool replay_mouse_unset();      // replay.cpp
extern int q30_game_frame_base;  // zelda.cpp (upstream's global frame counter = frame - this during the frame)
bool replay_active();           // replay.cpp (upstream's dither check takes its deterministic trig in a replay)
bool q30_active();
dword q30_screen_states(int mi);        // q30_triggers.cpp: with 3.0's 17th state

// 2.55/3.0 quests: upstream's Input->Mouse[] X and Y (get_mouse_state). Upstream's replays keep the
// mouse in game coordinates, 0 until a replay step moves it; ours keep the window's, so a playback
// that never moved the mouse has it at the game's top-left corner here, as upstream's has
// (Darkside's hero faces its cursor, drawn there). Upstream's Y doesn't wind the quake clock down.
static bool q30_mouse_xy(int index, long &ret)
{
    if(!q30_active())
        return false;

    // (upstream's trig and its global frame counter, frame - q30_game_frame_base)
    const int offset = (quakeclk > 0) ? 56 + int(q30_sin(double(quakeclk * 2 - (frame - q30_game_frame_base))) * 4) : playing_field_offset;

    if(replay_mouse_unset())
    {
        ret = (index ? -offset : 0) * 10000;
        return true;
    }

    if(index)
    {
        const int topOffset = (resy / 2) - ((112 - offset) * screen_scale);
        ret = zc_session_value(SV_MOUSE_Y, (gui_mouse_y() - topOffset) / screen_scale) * 10000;
        return true;
    }

    return false;
}

long get_register(const long arg)
{
    long ret = 0;

    // 3.0: a negative index into an engine array counts from its end (q30_scripts_arrays.h),
    // before anything else reads the index
    if(ri->d[0] < 0 && zasm30_ffscript_version >= 23)
    {
        if(const long size = zasm30_neg_index_size(arg))
        {
            const long index = ri->d[0];
            ri->d[0] += size * 10000;
            ret = get_register(arg);
            ri->d[0] = index;
            return ret;
        }
    }

    // 3.0 scrolling regions: an FFC's X and Y are region pixels and its screen may be another of
    // the region (q30_scripts_region.h); not for 2.53 quests
    if(zasm30_zscript_version >= 26 && zasm30_region_ffc_get(arg, ret))
        return ret;

    // 2.55/3.0 quests: a sprite's Misc[] has 32 slots, where the 2.53 cases below keep 16
    if(zasm30_ffscript_version && z30_misc32_get(arg, ret))
        return ret;

    switch(arg)
    {
///----------------------------------------------------------------------------------------------------//
//FFC Variables
    case DATA:
	if(BC::checkFFC(ri->ffcref, "ffc->Data") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret = tmpscr->ffdata[ri->ffcref]*10000;
        break;
        
    case FFSCRIPT:
	if(BC::checkFFC(ri->ffcref, "ffc->Script") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret = tmpscr->ffscript[ri->ffcref]*10000;
        break;
        
    case FCSET:
	if(BC::checkFFC(ri->ffcref, "ffc->CSet") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret = tmpscr->ffcset[ri->ffcref]*10000;
        break;
        
    case DELAY:
	if(BC::checkFFC(ri->ffcref, "ffc->Delay") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret = tmpscr->ffdelay[ri->ffcref]*10000;
        break;
        
    case FX:
	if(BC::checkFFC(ri->ffcref, "ffc->X") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret = tmpscr->ffx[ri->ffcref];
        break;
        
    case FY:
	if(BC::checkFFC(ri->ffcref, "ffc->Y") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret = tmpscr->ffy[ri->ffcref];
        break;
        
    case XD:
	if(BC::checkFFC(ri->ffcref, "ffc->Vx") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret = tmpscr->ffxdelta[ri->ffcref];
        break;
        
    case YD:
	if(BC::checkFFC(ri->ffcref, "ffc->Vy") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret = tmpscr->ffydelta[ri->ffcref];
        break;
        
    case XD2:
	if(BC::checkFFC(ri->ffcref, "ffc->Ax") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret = tmpscr->ffxdelta2[ri->ffcref];
        break;
        
    case YD2:
	if(BC::checkFFC(ri->ffcref, "ffc->Ay") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret = tmpscr->ffydelta2[ri->ffcref];
        break;
        
    case FFFLAGSD:
	if(BC::checkFFC(ri->ffcref, "ffc->Flags") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret=((tmpscr->ffflags[ri->ffcref] >> (ri->d[0] / 10000))&1) ? 10000 : 0;
        break;
        
    case FFCWIDTH:
	if(BC::checkFFC(ri->ffcref, "ffc->EffectWidth") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret=((tmpscr->ffwidth[ri->ffcref]&0x3F)+1)*10000;
        break;
        
    case FFCHEIGHT:
	if(BC::checkFFC(ri->ffcref, "ffc->EffectHeight") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret=((tmpscr->ffheight[ri->ffcref]&0x3F)+1)*10000;
        break;
        
    case FFTWIDTH:
	if(BC::checkFFC(ri->ffcref, "ffc->TileWidth") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret=((tmpscr->ffwidth[ri->ffcref]>>6)+1)*10000;
        break;
        
    case FFTHEIGHT:
	if(BC::checkFFC(ri->ffcref, "ffc->EffectHeight") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret=((tmpscr->ffheight[ri->ffcref]>>6)+1)*10000;
        break;
        
    case FFLINK:
	if(BC::checkFFC(ri->ffcref, "ffc->Link") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
        else ret=(tmpscr->fflink[ri->ffcref])*10000;
        break;
        
    case FFMISCD:
    {
	if(BC::checkFFC(ri->ffcref, "ffc->Misc") != SH::_NoError) ret = Z30_BAD_FFC_VALUE;
	else
	{
		int a = ri->d[0] / 10000;
		
		if(BC::checkMisc(a, "ffc->Misc") != SH::_NoError)
		    ret = -10000;
		else
		    ret = ffmisc[ri->ffcref][a];
	}
    }
    break;
    
    case FFINITDD:
    {
	// (-1 in 2.55/3.0 quests too: upstream reads InitD[] as an internal array, which gives -1 for no FFC)
	if(BC::checkFFC(ri->ffcref, "ffc->InitD") != SH::_NoError) ret = -10000;
        else
	{
		int a = ri->d[0] / 10000;
        
		if(BC::checkBounds(a, 0, 7, "ffc->InitD") != SH::_NoError)
		    ret = -10000;
		else
		    ret = tmpscr->initd[ri->ffcref][a];
	}
    }
    break;
    
///----------------------------------------------------------------------------------------------------//
//Link's Variables
    // (positions in a 3.0 scrolling region are region pixels: q30_region_origin_x/y, else 0)
    case LINKX:
        if(q30_link_xy_float())
            ret = q30_link_zlong(Link.getX()) + q30_region_origin_x() * 10000L;
        else
            ret = (long(Link.getX()) + q30_region_origin_x()) * 10000;
        break;
        
    case LINKY:
        if(q30_link_xy_float())
            ret = q30_link_zlong(Link.getY()) + q30_region_origin_y() * 10000L;
        else
            ret = (long(Link.getY()) + q30_region_origin_y()) * 10000;
        break;
        
    case LINKZ:
        if(q30_link_xy_float())
            ret = q30_link_zlong(Link.getZ());
        else
            ret = long(Link.getZ()) * 10000;
        break;
        
    case LINKJUMP:
        // -fall/100*10000, but doing it that way screwed up the result
        ret = long(-Link.getFall()) * 100;
        break;
        
    case LINKDIR:
        ret=(int)(Link.dir)*10000;
        break;
        
    case LINKHITDIR:
        ret=(int)(Link.getHitDir())*10000;
        break;
        
    case LINKHP:
        ret=(int)(game->get_life())*10000;
        break;
        
    case LINKMP:
        ret=(int)(game->get_magic())*10000;
        break;
        
    case LINKMAXHP:
        ret=(int)(game->get_maxlife())*10000;
        break;
        
    case LINKMAXMP:
        ret=(int)(game->get_maxmagic())*10000;
        break;
        
    case LINKACTION:    // (a 2.55/3.0 quest: upstream's numbers, its sideview swim actions too)
        ret=(int)(zasm30_ffscript_version ? Link.q30_script_action() : Link.getAction())*10000;
        break;
        
    case LINKHELD:
        ret = (int)(Link.getHeldItem())*10000;
        break;
        
    case LINKITEMD:     // (q30_items_end: MAXITEMS, or a 2.55/3.0 quest's items past 255 too)
        if(zasm30_item_flag_index(ri->d[0]/10000))     // past them: its own flag (false past 1023)
            ret = q30_high_item_owned(ri->d[0]/10000) ? 10000 : 0;
        else
            ret = game->get_item(vbound(ri->d[0]/10000, 0, q30_items_end()-1)) ? 10000 : 0;
        break;
        
    case LINKEQUIP:
        if(quest_saved_by_250_build(24))
        {
            // 2.50.0 and older didn't mask the flag bits, and the product could wrap.
            ret = (int)(int32_t)((uint32_t)(Awpn|(Bwpn<<8)) * 10000u);
        }
        else
            ret = ((Awpn&0xFF)|((Bwpn&0xFF)<<8))*10000;
        break;
        
    case LINKINVIS:
        ret = (int)(Link.getDontDraw())*10000;
        break;
        
    case LINKINVINC:
        ret = (int)(Link.scriptcoldet)*10000;
        break;
        
    // (region pixels in a 3.0 scrolling region while a ladder is out; 0, 0 is "no ladder" in both
    // engines, so it stays 0, 0 there)
    case LINKLADDERX:
    {
        const int lx = Link.getLadderX(), ly = Link.getLadderY();
        ret = (lx || ly) ? (lx + q30_region_origin_x())*10000 : 0;
    }
    break;
        
    case LINKLADDERY:
    {
        const int lx = Link.getLadderX(), ly = Link.getLadderY();
        ret = (lx || ly) ? (ly + q30_region_origin_y())*10000 : 0;
    }
    break;
        
    case LINKSWORDJINX:
        ret = (int)(Link.getSwordClk())*10000;
        break;
        
    case LINKITEMJINX:
        ret = (int)(Link.getItemClk())*10000;
        break;
        
    case LINKDRUNK:
        ret = (int)(Link.DrunkClock())*10000;
        break;
        
    case LINKMISCD:
        ret = (int)(Link.miscellaneous[vbound(ri->d[0]/10000,0,15)]); //DO NOT multiply by 10000. Causes Incompatibility (-Z, 12Feb19) //Why was this not multiplied by 10000 before? -Z
        break;
        
    case LINKHXOFS:
        ret = (int)(Link.hxofs)*10000;
        break;
        
    case LINKHYOFS:
        ret = (int)(Link.hyofs)*10000;
        break;
        
    case LINKXOFS:
        ret = (int)(Link.xofs)*10000;
        break;
        
    case LINKYOFS:
        ret = (int)(Link.yofs-playing_field_offset)*10000;
        break;
        
    case LINKZOFS:
        ret = (int)(Link.zofs)*10000;
        break;
        
    case LINKHXSZ:
        ret = (int)(Link.hxsz)*10000;
        break;
        
    case LINKHYSZ:
        ret = (int)(Link.hysz)*10000;
        break;
        
    case LINKHZSZ:
        ret = (int)(Link.hzsz)*10000;
        break;
        
    case LINKTXSZ:
        ret = (int)(Link.txsz)*10000;
        break;
        
    case LINKTYSZ:
        ret = (int)(Link.tysz)*10000;
        break;
        
    case LINKTILE:
        ret = (int)(Link.tile)*10000;
        break;
        
    case LINKFLIP:
        ret = (int)(Link.flip)*10000;
        break;
        
///----------------------------------------------------------------------------------------------------//
//Input States
    case INPUTSTART:
        ret=control_state[6]?10000:0;
        break;
        
    case INPUTMAP:
        ret=control_state[9]?10000:0;
        break;
        
    case INPUTUP:
        ret=control_state[0]?10000:0;
        break;
        
    case INPUTDOWN:
        ret=control_state[1]?10000:0;
        break;
        
    case INPUTLEFT:
        ret=control_state[2]?10000:0;
        break;
        
    case INPUTRIGHT:
        ret=control_state[3]?10000:0;
        break;
        
    case INPUTA:
        ret=control_state[4]?10000:0;
        break;
        
    case INPUTB:
        ret=control_state[5]?10000:0;
        break;
        
    case INPUTL:
        ret=control_state[7]?10000:0;
        break;
        
    case INPUTR:
        ret=control_state[8]?10000:0;
        break;
        
    case INPUTEX1:
        ret=control_state[10]?10000:0;
        break;
        
    case INPUTEX2:
        ret=control_state[11]?10000:0;
        break;
        
    case INPUTEX3:
        ret=control_state[12]?10000:0;
        break;
        
    case INPUTEX4:
        ret=control_state[13]?10000:0;
        break;
        
    case INPUTAXISUP:
        ret=control_state[14]?10000:0;
        break;
        
    case INPUTAXISDOWN:
        ret=control_state[15]?10000:0;
        break;
        
    case INPUTAXISLEFT:
        ret=control_state[16]?10000:0;
        break;
        
    case INPUTAXISRIGHT:
        ret=control_state[17]?10000:0;
        break;
        
    case INPUTMOUSEX:
    {
        if(q30_mouse_xy(0, ret))
            break;

        int leftOffset=(resx/2)-(128*screen_scale);
        ret=zc_session_value(SV_MOUSE_X, (gui_mouse_x()-leftOffset)/screen_scale)*10000;
        break;
    }

    case INPUTMOUSEY:
    {
        if(q30_mouse_xy(1, ret))
            break;

	int mousequakeoffset = 56+((int)(sin((double)(--quakeclk*2-frame))*4));
	int tempoffset = (quakeclk > 0) ? mousequakeoffset : playing_field_offset;
        int topOffset=(resy/2)-((112-tempoffset)*screen_scale);
        ret=zc_session_value(SV_MOUSE_Y, (gui_mouse_y()-topOffset)/screen_scale)*10000;
        break;
    }
    
    case INPUTMOUSEZ:
        ret=zc_session_value(SV_MOUSE_Z, gui_mouse_z())*10000;
        break;
        
    case INPUTMOUSEB:
        ret=zc_session_value(SV_MOUSE_B, gui_mouse_b())*10000;
        break;
        
    case INPUTPRESSSTART:
        ret=button_press[6]?10000:0;
        break;
        
    case INPUTPRESSMAP:
        ret=button_press[9]?10000:0;
        break;
        
    case INPUTPRESSUP:
        ret=button_press[0]?10000:0;
        break;
        
    case INPUTPRESSDOWN:
        ret=button_press[1]?10000:0;
        break;
        
    case INPUTPRESSLEFT:
        ret=button_press[2]?10000:0;
        break;
        
    case INPUTPRESSRIGHT:
        ret=button_press[3]?10000:0;
        break;
        
    case INPUTPRESSA:
        ret=button_press[4]?10000:0;
        break;
        
    case INPUTPRESSB:
        ret=button_press[5]?10000:0;
        break;
        
    case INPUTPRESSL:
        ret=button_press[7]?10000:0;
        break;
        
    case INPUTPRESSR:
        ret=button_press[8]?10000:0;
        break;
        
    case INPUTPRESSEX1:
        ret=button_press[10]?10000:0;
        break;
        
    case INPUTPRESSEX2:
        ret=button_press[11]?10000:0;
        break;
        
    case INPUTPRESSEX3:
        ret=button_press[12]?10000:0;
        break;
        
    case INPUTPRESSEX4:
        ret=button_press[13]?10000:0;
        break;
        
    case INPUTPRESSAXISUP:
        ret=button_press[14]?10000:0;
        break;
        
    case INPUTPRESSAXISDOWN:
        ret=button_press[15]?10000:0;
        break;
        
    case INPUTPRESSAXISLEFT:
        ret=button_press[16]?10000:0;
        break;
        
    case INPUTPRESSAXISRIGHT:
        ret=button_press[17]?10000:0;
        break;
        
        
///----------------------------------------------------------------------------------------------------//
//Item Variables
    case ITEMX:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=q30_sprite_get(((item*)(s))->x, q30_region_origin_x());
        }
        
        break;
        
    case ITEMY:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=q30_sprite_get(((item*)(s))->y, q30_region_origin_y());
        }
        
        break;
        
    case ITEMZ:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=q30_sprite_get(((item*)(s))->z, 0);
        }
        
        break;
        
    case ITEMJUMP:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret = long(((item*)(s))->fall) * -100.0;
        }
        
        break;
        
    case ITEMDRAWTYPE:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((item*)(s))->drawstyle*10000;
        }
        
        break;
        
    case ITEMID:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((item*)(s))->id*10000;
        }
        
        break;
        
    case ITEMTILE:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((item*)(s))->tile*10000;
        }
        
        break;
        
    case ITEMOTILE:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((item*)(s))->o_tile*10000;
        }
        
        break;
        
    case ITEMCSET:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=(((item*)(s))->o_cset&15)*10000;
        }
        
        break;
        
    case ITEMFLASHCSET:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=(((item*)(s))->o_cset>>4)*10000;
        }
        
        break;
        
    case ITEMFRAMES:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((item*)(s))->frames*10000;
        }
        
        break;
        
    case ITEMFRAME:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((item*)(s))->aframe*10000;
        }
        
        break;
        
    case ITEMASPEED:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((item*)(s))->o_speed*10000;
        }
        
        break;
        
    case ITEMDELAY:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((item*)(s))->o_delay*10000;
        }
        
        break;
        
    case ITEMFLIP:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((item*)(s))->flip*10000;
        }
        
        break;
        
    case ITEMFLASH:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((item*)(s))->flash*10000;
        }
        
        break;
        
    case ITEMHXOFS:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=(((item*)(s))->hxofs)*10000;
        }
        
        break;
        
    case ITEMHYOFS:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=(((item*)(s))->hyofs)*10000;
        }
        
        break;
        
    case ITEMXOFS:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((int)(((item*)(s))->xofs))*10000;
        }
        
        break;
        
    case ITEMYOFS:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((int)(((item*)(s))->yofs-playing_field_offset))*10000;
        }
        
        break;
        
    case ITEMZOFS:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((int)(((item*)(s))->zofs))*10000;
        }
        
        break;
        
    case ITEMHXSZ:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=(((item*)(s))->hxsz)*10000;
        }
        
        break;
        
    case ITEMHYSZ:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=(((item*)(s))->hysz)*10000;
        }
        
        break;
        
    case ITEMHZSZ:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=(((item*)(s))->hzsz)*10000;
        }
        
        break;
        
    case ITEMTXSZ:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=(((item*)(s))->txsz)*10000;
        }
        
        break;
        
    case ITEMTYSZ:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=(((item*)(s))->tysz)*10000;
        }
        
        break;
        
    case ITEMCOUNT:
        ret=(items.Count())*10000;
        break;
        
    case GETRENDERTARGET:
        ret=(zscriptDrawingRenderTarget->GetCurrentRenderTarget())*10000;
        break;
    
    case ITEMEXTEND:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((item*)(s))->extend*10000;
        }
        
        break;
        
    case ITEMPICKUP:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ret=((item*)(s))->pickup*10000;
        }
        
        break;
        
    case ITEMMISCD:
        if(0!=(s=checkItem(ri->itemref)))
        {
            int a = vbound(ri->d[0]/10000,0,15);
            ret=(((item*)(s))->miscellaneous[a]);
            break;
        }
        
///----------------------------------------------------------------------------------------------------//
//Itemdata Variables
    case IDATAFAMILY:
        // (2.55/3.0: the classes past 254 too, which itemdata's byte can't hold)
        ret=(q30_active() ? (int)q30_item_family(ri->idata) : Q30_IDATA(ri->idata).family)*10000;
        break;
        
    case IDATALEVEL:
        ret=(Q30_IDATA(ri->idata).fam_type)*10000;
        break;
        
    case IDATAKEEP:
        ret=(Q30_IDATA(ri->idata).flags & ITEM_GAMEDATA)?10000:0;
        break;
        
    case IDATAAMOUNT:
        ret=(Q30_IDATA(ri->idata).amount)*10000;
        break;
        
    case IDATASETMAX:
        ret=(Q30_IDATA(ri->idata).setmax)*10000;
        break;
        
    case IDATAMAX:
        ret=(Q30_IDATA(ri->idata).max)*10000;
        break;
        
    case IDATACOUNTER:
        ret=(Q30_IDATA(ri->idata).count)*10000;
        break;
        
    case IDATAUSESOUND:
        ret=(Q30_IDATA(ri->idata).usesound)*10000;
        break;
        
    case IDATAPOWER:
        ret=(Q30_IDATA(ri->idata).power)*10000;
        break;
        
    case IDATAINITDD:
    {
        int a = ri->d[0] / 10000;
        
        if(BC::checkBounds(a, 0, 7, "itemdata->InitD") != SH::_NoError)
            ret = -10000;
        else
            ret = Q30_IDATA(ri->idata).initiald[a];
    }
    break;
    
///----------------------------------------------------------------------------------------------------//
//NPC Variables

//Reduces accessing integer members to one line
#define GET_NPC_VAR_INT(member, str) \
{ \
	if(GuyH::loadNPC(ri->guyref, str) != SH::_NoError) \
		ret = -10000; \
	else \
		ret = GuyH::getNPC()->member * 10000; \
}

    case NPCDIR:
        if(GuyH::loadNPC(ri->guyref, "npc->Dir") != SH::_NoError)
            ret = -10000;
        else
            ret = zc_max(GuyH::getNPC()->dir * 10000, 0);
            
        break;
        
    case NPCRATE:
        GET_NPC_VAR_INT(rate, "npc->Rate") break;
        
    case NPCHOMING:
        GET_NPC_VAR_INT(homing, "npc->Homing") break;
        
    case NPCFRAMERATE:
        GET_NPC_VAR_INT(frate, "npc->ASpeed") break;
        
    case NPCHALTRATE:
        GET_NPC_VAR_INT(hrate, "npc->HaltRate") break;
        
    case NPCDRAWTYPE:
        GET_NPC_VAR_INT(drawstyle, "npc->DrawStyle") break;
        
    case NPCHP:
        GET_NPC_VAR_INT(hp, "npc->HP") break;
        
    case NPCCOLLDET:
        GET_NPC_VAR_INT(scriptcoldet, "npc->ColDetection") break;
        
    case NPCSTUN:
        GET_NPC_VAR_INT(stunclk, "npc->Stun") break;
        
    case NPCHUNGER:
        GET_NPC_VAR_INT(grumble, "npc->Hunger") break;
        
    case NPCTYPE:
        GET_NPC_VAR_INT(family, "npc->Type") break;
        
    case NPCDP:
        GET_NPC_VAR_INT(dp, "npc->Damage") break;
        
    case NPCWDP:
        GET_NPC_VAR_INT(wdp, "npc->WeaponDamage") break;
        
    case NPCOTILE:
        GET_NPC_VAR_INT(o_tile, "npc->OriginalTile") break;
        
    case NPCTILE:
        GET_NPC_VAR_INT(tile, "npc->Tile") break;
        
    case NPCWEAPON:
        GET_NPC_VAR_INT(wpn, "npc->Weapon") break;
        
    case NPCITEMSET:
        GET_NPC_VAR_INT(item_set, "npc->ItemSet") break;
        
    case NPCCSET:
        GET_NPC_VAR_INT(cs, "npc->CSet") break;
        
    case NPCBOSSPAL:
        GET_NPC_VAR_INT(bosspal, "npc->BossPal") break;
        
    case NPCBGSFX:
        GET_NPC_VAR_INT(bgsfx, "npc->SFX") break;
        
    case NPCEXTEND:
        GET_NPC_VAR_INT(extend, "npc->Extend") break;
        
    case NPCHXOFS:
        GET_NPC_VAR_INT(hxofs, "npc->HitXOffset") break;
        
    case NPCHYOFS:
        GET_NPC_VAR_INT(hyofs, "npc->HitYOffset") break;
        
    case NPCHXSZ:
        GET_NPC_VAR_INT(hxsz, "npc->HitWidth") break;
        
    case NPCHYSZ:
        GET_NPC_VAR_INT(hysz, "npc->HitHeight") break;
        
    case NPCHZSZ:
        GET_NPC_VAR_INT(hzsz, "npc->HitZHeight") break;
        
    case NPCTXSZ:
        GET_NPC_VAR_INT(txsz, "npc->TileWidth") break;
        
    case NPCTYSZ:
        GET_NPC_VAR_INT(tysz, "npc->TileHeight") break;
        
//And fix
#define GET_NPC_VAR_FIX(member, str) \
{ \
	if(GuyH::loadNPC(ri->guyref, str) != SH::_NoError) \
		ret = -10000; \
	else \
		ret = (long(GuyH::getNPC()->member) * 10000); \
}

    // (GET_NPC_VAR_FIX, in region pixels in a 3.0 scrolling region)
    case NPCX:
        if(GuyH::loadNPC(ri->guyref, "npc->X") != SH::_NoError)
            ret = -10000;
        else
            ret = q30_sprite_get(GuyH::getNPC()->x, q30_region_origin_x());
        break;
        
    case NPCY:
        if(GuyH::loadNPC(ri->guyref, "npc->Y") != SH::_NoError)
            ret = -10000;
        else
            ret = q30_sprite_get(GuyH::getNPC()->y, q30_region_origin_y());
        break;
        
    case NPCZ:
        if(GuyH::loadNPC(ri->guyref, "npc->Z") != SH::_NoError)
            ret = -10000;
        else
            ret = q30_sprite_get(GuyH::getNPC()->z, 0);
        break;
        
    case NPCXOFS:
        GET_NPC_VAR_FIX(xofs, "npc->DrawXOffset") break;
        
    case NPCYOFS:
        GET_NPC_VAR_FIX(yofs, "npc->DrawYOffset") ret-=playing_field_offset*10000;
        break;
        
    case NPCZOFS:
        GET_NPC_VAR_FIX(zofs, "npc->DrawZOffset") break;
        
        //These variables are all different to the templates (casting for jump and step is slightly non-standard)
    case NPCJUMP:
        if(GuyH::loadNPC(ri->guyref, "npc->Jump") != SH::_NoError)
            ret = -10000;
        else if(quest_saved_by_250_build(32))
            ret = old_npc_jump(GuyH::getNPC()->fall);
        else
            ret = long(GuyH::getNPC()->fall) * -100.0;
            
        break;
        
    case NPCSTEP:
        if(GuyH::loadNPC(ri->guyref, "npc->Step") != SH::_NoError)
            ret = -10000;
        else
            ret = long(GuyH::getNPC()->step * fix(100.0)) * 10000;
            
        break;
        
    case NPCID:
        if(GuyH::loadNPC(ri->guyref, "npc->ID") != SH::_NoError)
            ret = -10000;
        else
            ret = (GuyH::getNPC()->id & 0xFFF) * 10000;
            
        break;
        
    case NPCMFLAGS:
        if(GuyH::loadNPC(ri->guyref, "npc->MiscFlags") != SH::_NoError)
            ret = -10000;
        else
            ret = GuyH::getMFlags() * 10000;
            
        break;
        
        //Indexed (two checks)
    case NPCDEFENSED:
    {
        int a = ri->d[0] / 10000;
        
        // 2.55/3.0: upstream's defenses past 2.53's (41, or counted back; q30_scripts_live.h)
        if(zasm30_ffscript_version && (a < 0 || a > edefSCRIPT) && zasm30_get_register(arg, ret))
            break;

        if(GuyH::loadNPC(ri->guyref, "npc->Defense") != SH::_NoError ||
                BC::checkBounds(a, 0, edefSCRIPT, "npc->Defense") != SH::_NoError)
            ret = -10000;
        else
            ret = GuyH::getNPC()->defense[a] * 10000;
    }
    break;
    
    case NPCMISCD:
    {
        int a = ri->d[0] / 10000;
        
        if(GuyH::loadNPC(ri->guyref, "npc->Misc") != SH::_NoError ||
                BC::checkMisc(a, "npc->Misc") != SH::_NoError)
            ret = -10000;
        else
            ret = GuyH::getNPC()->miscellaneous[a];
    }
    break;
    
    case NPCDD:
    {
        int a = ri->d[0] / 10000;
        
        if(GuyH::loadNPC(ri->guyref, "npc->Attributes") != SH::_NoError ||
                BC::checkBounds(a, 0, q30_active() ? 31 : 14, "npc->Attributes") != SH::_NoError)   // (2.55/3.0: 32)
            ret = -10000;
        else
            ret = GuyH::getNPCDMisc(a) * 10000;
    }
    break;
    
    
///----------------------------------------------------------------------------------------------------//
//LWeapon Variables
    case LWPNX:
        if(0!=(s=checkLWpn(ri->lwpn,"X")))
            ret=q30_sprite_get(((weapon*)(s))->x, q30_region_origin_x());
            
        break;
        
    case LWPNY:
        if(0!=(s=checkLWpn(ri->lwpn,"Y")))
            ret=q30_sprite_get(((weapon*)(s))->y, q30_region_origin_y());
            
        break;
        
    case LWPNZ:
        if(0!=(s=checkLWpn(ri->lwpn,"Z")))
            ret=q30_sprite_get(((weapon*)(s))->z, 0);
            
        break;
        
    case LWPNJUMP:
        if(0!=(s=checkLWpn(ri->lwpn,"Jump")))
            ret = quest_saved_by_250_build(32) ? old_weapon_jump(((weapon*)(s))->fall)
                : (int)(long(((weapon*)(s))->fall) * -100.0);
            
        break;
        
    case LWPNDIR:
        if(0!=(s=checkLWpn(ri->lwpn,"Dir")))
            ret=((weapon*)(s))->dir*10000;
            
        break;
        
    case LWPNSTEP:
        if(0!=(s=checkLWpn(ri->lwpn,"Step")))
            ret=(int)((float)((weapon*)s)->step * 1000000.0);
            
        break;
        
    case LWPNANGLE:
        if(0!=(s=checkLWpn(ri->lwpn,"Angle")))
            ret=(int)(((weapon*)(s))->angle*10000);
            
        break;
        
    case LWPNANGULAR:
        if(0!=(s=checkLWpn(ri->lwpn,"Angular")))
            ret=((weapon*)(s))->angular*10000;
            
        break;
        
    case LWPNBEHIND:
        if(0!=(s=checkLWpn(ri->lwpn,"Behind")))
            ret=((weapon*)(s))->behind*10000;
            
        break;
        
    case LWPNDRAWTYPE:
        if(0!=(s=checkLWpn(ri->lwpn,"DrawStyle")))
            ret=((weapon*)(s))->drawstyle*10000;
            
        break;
        
    case LWPNPOWER:
        if(0!=(s=checkLWpn(ri->lwpn,"Damage")))
            ret=((weapon*)(s))->power*10000;
            
        break;
        
    case LWPNDEAD:
        if(0!=(s=checkLWpn(ri->lwpn,"DeadState")))
            ret=((weapon*)(s))->dead*10000;
            
        break;
        
    case LWPNID:
        if(0!=(s=checkLWpn(ri->lwpn,"ID")))
            ret=((weapon*)(s))->id*10000;
            
        break;
        
    case LWPNTILE:
        if(0!=(s=checkLWpn(ri->lwpn,"Tile")))
            ret=((weapon*)(s))->tile*10000;
            
        break;
        
    case LWPNCSET:
        if(0!=(s=checkLWpn(ri->lwpn,"CSet")))
            ret=((weapon*)(s))->cs*10000;
            
        break;
        
    case LWPNFLASHCSET:
        if(0!=(s=checkLWpn(ri->lwpn,"FlashCSet")))
            ret=(((weapon*)(s))->o_cset>>4)*10000;
            
        break;
        
    case LWPNFRAMES:
        if(0!=(s=checkLWpn(ri->lwpn,"NumFrames")))
            ret=((weapon*)(s))->frames*10000;
            
        break;
        
    case LWPNFRAME:
        if(0!=(s=checkLWpn(ri->lwpn,"Frame")))
            ret=((weapon*)(s))->aframe*10000;
            
        break;
        
    case LWPNASPEED:
        if(0!=(s=checkLWpn(ri->lwpn,"ASpeed")))
            ret=((weapon*)(s))->o_speed*10000;
            
        break;
        
    case LWPNFLASH:
        if(0!=(s=checkLWpn(ri->lwpn,"Flash")))
            ret=((weapon*)(s))->flash*10000;
            
        break;
        
    case LWPNFLIP:
        if(0!=(s=checkLWpn(ri->lwpn,"Flip")))
            ret=((weapon*)(s))->flip*10000;
            
        break;
        
    case LWPNCOUNT:
        ret=Lwpns.Count()*10000;
        break;
        
    case LWPNEXTEND:
        if(0!=(s=checkLWpn(ri->lwpn,"Extend")))
            ret=((weapon*)(s))->extend*10000;
            
        break;
        
    case LWPNOTILE:
        if(0!=(s=checkLWpn(ri->lwpn,"OriginalTile")))
            ret=((weapon*)(s))->o_tile*10000;
            
        break;
        
    case LWPNOCSET:
        if(0!=(s=checkLWpn(ri->lwpn,"OriginalCSet")))
            ret=(((weapon*)(s))->o_cset&15)*10000;
            
        break;
        
    case LWPNHXOFS:
        if(0!=(s=checkLWpn(ri->lwpn,"HitXOffset")))
            ret=(((weapon*)(s))->hxofs)*10000;
            
        break;
        
    case LWPNHYOFS:
        if(0!=(s=checkLWpn(ri->lwpn,"HitYOffset")))
            ret=(((weapon*)(s))->hyofs)*10000;
            
        break;
        
    case LWPNXOFS:
        if(0!=(s=checkLWpn(ri->lwpn,"DrawXOffset")))
            ret=((int)(((weapon*)(s))->xofs))*10000;
            
        break;
        
    case LWPNYOFS:
        if(0!=(s=checkLWpn(ri->lwpn,"DrawYOffset")))
            ret=((int)(((weapon*)(s))->yofs-playing_field_offset))*10000;
            
        break;
        
    case LWPNZOFS:
        if(0!=(s=checkLWpn(ri->lwpn,"DrawZOffset")))
            ret=((int)(((weapon*)(s))->zofs))*10000;
            
        break;
        
    case LWPNHXSZ:
        if(0!=(s=checkLWpn(ri->lwpn,"HitWidth")))
            ret=(((weapon*)(s))->hxsz)*10000;
            
        break;
        
    case LWPNHYSZ:
        if(0!=(s=checkLWpn(ri->lwpn,"HitHeight")))
            ret=(((weapon*)(s))->hysz)*10000;
            
        break;
        
    case LWPNHZSZ:
        if(0!=(s=checkLWpn(ri->lwpn,"HitZHeight")))
            ret=(((weapon*)(s))->hzsz)*10000;
            
        break;
        
    case LWPNTXSZ:
        if(0!=(s=checkLWpn(ri->lwpn,"TileWidth")))
            ret=(((weapon*)(s))->txsz)*10000;
            
        break;
        
    case LWPNTYSZ:
        if(0!=(s=checkLWpn(ri->lwpn,"TileHeight")))
            ret=(((weapon*)(s))->tysz)*10000;
            
        break;
        
    case LWPNMISCD:
        if(0!=(s=checkLWpn(ri->lwpn,"Misc")))
        {
            int a = vbound(ri->d[0]/10000,0,15);
            ret=(((weapon*)(s))->miscellaneous[a]);
        }
        
        break;
        
    case LWPNCOLLDET:
        if(0!=(s=checkLWpn(ri->lwpn,"CollDetection")))
            ret=(((weapon*)(s))->scriptcoldet)*10000;
            
        break;
        
///----------------------------------------------------------------------------------------------------//
//EWeapon Variables
    case EWPNX:
        if(0!=(s=checkEWpn(ri->ewpn, "X")))
            ret=q30_sprite_get(((weapon*)(s))->x, q30_region_origin_x());
            
        break;
        
    case EWPNY:
        if(0!=(s=checkEWpn(ri->ewpn, "Y")))
            ret=q30_sprite_get(((weapon*)(s))->y, q30_region_origin_y());
            
        break;
        
    case EWPNZ:
        if(0!=(s=checkEWpn(ri->ewpn, "Z")))
            ret=q30_sprite_get(((weapon*)(s))->z, 0);
            
        break;
        
    case EWPNJUMP:
        if(0!=(s=checkEWpn(ri->ewpn, "Jump")))
            ret = quest_saved_by_250_build(32) ? old_weapon_jump(((weapon*)(s))->fall)
                : (int)(long(((weapon*)(s))->fall) * -100.0);
            
        break;
        
    case EWPNDIR:
        if(0!=(s=checkEWpn(ri->ewpn, "Dir")))
            ret=((weapon*)(s))->dir*10000;
            
        break;
        
    case EWPNSTEP:
        if(0!=(s=checkEWpn(ri->ewpn, "Step")))
            ret=(int)((float)((weapon*)s)->step * 1000000.0);
            
        break;
        
    case EWPNANGLE:
        if(0!=(s=checkEWpn(ri->ewpn,"Angle")))
            ret=(int)(((weapon*)(s))->angle*10000);
            
        break;
        
    case EWPNANGULAR:
        if(0!=(s=checkEWpn(ri->ewpn,"Angular")))
            ret=((weapon*)(s))->angular*10000;
            
        break;
        
    case EWPNBEHIND:
        if(0!=(s=checkEWpn(ri->ewpn,"Behind")))
            ret=((weapon*)(s))->behind*10000;
            
        break;
        
    case EWPNDRAWTYPE:
        if(0!=(s=checkEWpn(ri->ewpn,"DrawStyle")))
            ret=((weapon*)(s))->drawstyle*10000;
            
        break;
        
    case EWPNPOWER:
        if(0!=(s=checkEWpn(ri->ewpn,"Damage")))
            ret=((weapon*)(s))->power*10000;
            
        break;
        
    case EWPNDEAD:
        if(0!=(s=checkEWpn(ri->ewpn,"DeadState")))
            ret=((weapon*)(s))->dead*10000;
            
        break;
        
    case EWPNID:
        if(0!=(s=checkEWpn(ri->ewpn,"ID")))
            ret=((weapon*)(s))->id*10000;
            
        break;
        
    case EWPNTILE:
        if(0!=(s=checkEWpn(ri->ewpn,"Tile")))
            ret=((weapon*)(s))->tile*10000;
            
        break;
        
    case EWPNCSET:
        if(0!=(s=checkEWpn(ri->ewpn,"CSet")))
            ret=((weapon*)(s))->cs*10000;
            
        break;
        
    case EWPNFLASHCSET:
        if(0!=(s=checkEWpn(ri->ewpn,"FlashCSet")))
            ret=(((weapon*)(s))->o_cset>>4)*10000;
            
        break;
        
    case EWPNFRAMES:
        if(0!=(s=checkEWpn(ri->ewpn,"NumFrames")))
            ret=((weapon*)(s))->frames*10000;
            
        break;
        
    case EWPNFRAME:
        if(0!=(s=checkEWpn(ri->ewpn,"Frame")))
            ret=((weapon*)(s))->aframe*10000;
            
        break;
        
    case EWPNASPEED:
        if(0!=(s=checkEWpn(ri->ewpn,"ASpeed")))
            ret=((weapon*)(s))->o_speed*10000;
            
        break;
        
    case EWPNFLASH:
        if(0!=(s=checkEWpn(ri->ewpn,"Flash")))
            ret=((weapon*)(s))->flash*10000;
            
        break;
        
    case EWPNFLIP:
        if(0!=(s=checkEWpn(ri->ewpn,"Flip")))
            ret=((weapon*)(s))->flip*10000;
            
        break;
        
    case EWPNCOUNT:
        ret=Ewpns.Count()*10000;
        break;
        
    case EWPNEXTEND:
        if(0!=(s=checkEWpn(ri->ewpn,"Extend")))
            ret=((weapon*)(s))->extend*10000;
            
        break;
        
    case EWPNOTILE:
        if(0!=(s=checkEWpn(ri->ewpn,"OriginalTile")))
            ret=((weapon*)(s))->o_tile*10000;
            
        break;
        
    case EWPNOCSET:
        if(0!=(s=checkEWpn(ri->ewpn,"OriginalCSet")))
            ret=(((weapon*)(s))->o_cset&15)*10000;
            
        break;
        
    case EWPNHXOFS:
        if(0!=(s=checkEWpn(ri->ewpn,"HitXOffset")))
            ret=(((weapon*)(s))->hxofs)*10000;
            
        break;
        
    case EWPNHYOFS:
        if(0!=(s=checkEWpn(ri->ewpn,"HitYOffset")))
            ret=(((weapon*)(s))->hyofs)*10000;
            
        break;
        
    case EWPNXOFS:
        if(0!=(s=checkEWpn(ri->ewpn,"DrawXOffset")))
            ret=((int)(((weapon*)(s))->xofs))*10000;
            
        break;
        
    case EWPNYOFS:
        if(0!=(s=checkEWpn(ri->ewpn,"DrawYOffset")))
            ret=((int)(((weapon*)(s))->yofs-playing_field_offset))*10000;
            
        break;
        
    case EWPNZOFS:
        if(0!=(s=checkEWpn(ri->ewpn,"DrawZOffset")))
            ret=((int)(((weapon*)(s))->zofs))*10000;
            
        break;
        
    case EWPNHXSZ:
        if(0!=(s=checkEWpn(ri->ewpn,"HitWidth")))
            ret=(((weapon*)(s))->hxsz)*10000;
            
        break;
        
    case EWPNHYSZ:
        if(0!=(s=checkEWpn(ri->ewpn,"HitHeight")))
            ret=(((weapon*)(s))->hysz)*10000;
            
        break;
        
    case EWPNHZSZ:
        if(0!=(s=checkEWpn(ri->ewpn,"HitZHeight")))
            ret=(((weapon*)(s))->hzsz)*10000;
            
        break;
        
    case EWPNTXSZ:
        if(0!=(s=checkEWpn(ri->ewpn,"TileWidth")))
            ret=(((weapon*)(s))->txsz)*10000;
            
        break;
        
    case EWPNTYSZ:
        if(0!=(s=checkEWpn(ri->ewpn,"TileHeight")))
            ret=(((weapon*)(s))->tysz)*10000;
            
        break;
        
    case EWPNMISCD:
        if(0!=(s=checkEWpn(ri->ewpn,"Misc")))
        {
            int a = vbound(ri->d[0]/10000,0,15);
            ret=(((weapon*)(s))->miscellaneous[a]);
        }
        
        break;
        
    case EWPNCOLLDET:
        if(0!=(s=checkEWpn(ri->ewpn,"CollDetection")))
            ret=(((weapon*)(s))->scriptcoldet)*10000;
            
        break;
        
///----------------------------------------------------------------------------------------------------//
//Game Info
	
    case ZELDAVERSION:
        ret = ZC_VERSION; //Do *not* multiply by 10,000!
        break;
    case GAMEDEATHS:
        ret=game->get_deaths()*10000;
        break;
        
    case GAMECHEAT:
        ret=game->get_cheat()*10000;
        break;
        
    case GAMETIME:
        ret=game->get_time();
        break;// Can't multiply by 10000 or the maximum result is too big
        
    case GAMETIMEVALID:
        ret=game->get_timevalid()?10000:0;
        break;
        
    case GAMEHASPLAYED:
        ret=game->get_hasplayed()?10000:0;
        break;
        
    case GAMESTANDALONE:
        ret=standalone_mode?10000:0;
        break;
        
    case GAMEGUYCOUNT:
    {
        // Up to 2.50 RC3 (build 21) the index was ignored: always the current screen.
        int mi = (currmap*MAPSCRSNORMAL)+(quest_saved_by_250_build(21) ? currscr : (ri->d[0]/10000));
        if(mi >= 0 && mi < MAXMAPS2*MAPSCRSNORMAL)
            ret=game->guys[mi]*10000;
    }
    break;
    
    case GAMECONTSCR:
        ret=game->get_continue_scrn()*10000;
        break;
        
    case GAMECONTDMAP:
        ret=game->get_continue_dmap()*10000;
        break;
        
    case GAMEENTRSCR:
        ret=lastentrance*10000;
        break;
        
    case GAMEENTRDMAP:
        ret=lastentrance_dmap*10000;
        break;
        
    case GAMECOUNTERD:
        ret=game->get_counter((ri->d[0])/10000)*10000;
        break;
        
    case GAMEMCOUNTERD:
        ret=game->get_maxcounter((ri->d[0])/10000)*10000;
        break;
        
    case GAMEDCOUNTERD:
        ret=game->get_dcounter((ri->d[0])/10000)*10000;
        break;
        
    case GAMEGENERICD:  // (2.55/3.0: the values 2.53's byte array has no room for, from the player's own)
        if(!zasm30_ffscript_version || !zasm30_generic_get((ri->d[0])/10000, ret))
            ret=game->get_generic((ri->d[0])/10000)*10000;
        break;
        
    case GAMEITEMSD:
        if(zasm30_item_flag_index((ri->d[0])/10000))   // 2.55/3.0, past the quest's items: its own flag
            ret=(q30_high_item_owned((ri->d[0])/10000) ? 10000 : 0);
        else if(q30_items_end() > MAXITEMS)  // a 2.55/3.0 quest with items past 255
            ret=(game->get_item(vbound((ri->d[0])/10000, 0, q30_items_end()-1)) ? 10000 : 0);
        else if(zasm30_ffscript_version && (ri->d[0])/10000 < 0)    // (upstream 2.55.18: outside the item list)
        {
            Z_scripterrlog("Invalid item ID (%ld) passed to Game->Item[]\n", (long)((ri->d[0])/10000));
            ret=0;
        }
        else
            ret=(game->item[(ri->d[0])/10000] ? 10000 : 0);
        break;
        
    case GAMELITEMSD:
    {
	//int inx = (ri->d[0])/10000;
	//if ( quest_header_zelda_version == 0x250 && quest_header_zelda_build < 32 )
	//{
	//	inx = vbound(inx,0,255);
	//}
        ret=q30_level_items((ri->d[0])/10000)*10000;
    }
        break;
    
    case GAMELKEYSD:
    {
	//int inx = (ri->d[0])/10000;
	//if ( quest_header_zelda_version == 0x250 && quest_header_zelda_build < 32 )
	//{
	//	inx = vbound(inx,0,255);
	//}
        ret=game->lvlkeys[(ri->d[0])/10000]*10000;
    }
    break; 
        
    case SCREENSTATED:
    {
        int mi =(currmap*MAPSCRSNORMAL)+currscr;

        if(q30_active() && ri->d[0] / 10000 == 16)      // (3.0's 17th state)
        {
            ret = (q30_screen_states(mi) >> 16 & 1) ? 10000 : 0;
            break;
        }

        ret=((game->maps[mi]>>((ri->d[0]/10000)))&1)?10000:0;
    }
    break;
    
    case SCREENSTATEDD:
    {
        // Gah! >:(  Screen state is stored in game->maps, which uses 128 screens per map,
        // but the compiler multiplies the map number by 136, so it has to be corrected here.
        // Yeah, the compiler could be fixed, but that wouldn't cover existing quests...
        int mi = ri->d[0] / 10000;
        mi -= 8*((ri->d[0] / 10000) / MAPSCRS);
        
        if(BC::checkMapID(mi>>7, "Game->GetScreenState") == SH::_NoError)
            ret=((q30_active() && ri->d[1] / 10000 == 16 ? q30_screen_states(mi) : (dword)game->maps[mi]) >> (ri->d[1] / 10000) & 1) ? 10000 : 0;
        else
            ret=0;
            
        break;
    }
    
    case GAMEGUYCOUNTD:
        ret=game->guys[(currmap * MAPSCRSNORMAL) + (ri->d[0] / 10000)]*10000;
        break;
        
    case CURMAP:
        ret=(1+currmap)*10000;
        break;
        
    // (in a 3.0 scrolling region the region's top-left screen, as upstream's cur_screen, which
    // its scripts add region pixels to; currscr anywhere else)
    case CURSCR:
        ret=q30_region_origin()*10000;
        break;
        
    case GETMIDI:
        ret=(currmidi-(ZC_MIDI_COUNT-1))*10000;
        break;
        
    case CURDSCR:
    {
        const int cs = q30_region_origin();
        int di = (cs-DMaps[get_currdmap()].xoff);
        ret=(DMaps[get_currdmap()].type==dmOVERW ? cs : di)*10000;
    }
    break;
    
    case CURDMAP:
        ret=currdmap*10000;
        break;
        
    case CURLEVEL:
        ret=DMaps[get_currdmap()].level*10000;
        break;
        
    case GAMECLICKFREEZE:
        ret=disableClickToFreeze?0:10000;
        break;
        
        
///----------------------------------------------------------------------------------------------------//
//DMap Information

#define GET_DMAP_VAR(member, str) \
{ \
    int ID = ri->d[0] / 10000; \
    if(BC::checkDMapID(ID, str) != SH::_NoError) \
        ret = -10000; \
    else \
        ret = DMaps[ID].member * 10000; \
}

    case DMAPFLAGSD:
        GET_DMAP_VAR(flags,   "Game->DMapFlags")    break;
        
    case DMAPLEVELD:
        GET_DMAP_VAR(level,   "Game->DMapLevel")    break;
        
    case DMAPCOMPASSD:
        GET_DMAP_VAR(compass, "Game->DMapCompass")  break;
        
    case DMAPCONTINUED:
        GET_DMAP_VAR(cont,    "Game->DMapContinue") break;
        
    case DMAPOFFSET:
        GET_DMAP_VAR(xoff,    "Game->DMapOffset")   break;
        
    case DMAPMAP:
    {
        int ID = ri->d[0] / 10000;
        
        if(BC::checkDMapID(ID, "Game->DMapMap") != SH::_NoError)
            ret = -10000;
        else
            ret = (DMaps[ID].map+1) * 10000;
            
        break;
    }
    
    case DMAPMIDID:
    {
        int ID = ri->d[0] / 10000;
        
        if(BC::checkDMapID(ID, "Game->DMapMIDI") == SH::_NoError)
        {
            // Based on play_DmapMusic
            switch(DMaps[ID].midi)
            {
            case 2:
                ret = -60000;
                break; // Dungeon
                
            case 3:
                ret = -30000;
                break; // Level 9
                
            case 1:
                ret = -20000;
                break; // Overworld
                
            case 0:
                ret = 0;
                break; // None
                
            default:
                ret = (DMaps[ID].midi - 3) * 10000;
            }
        }
        else
            ret = -10000; // Which is valid, but whatever.
            
        break;
    }
    
///----------------------------------------------------------------------------------------------------//
//Screen->ComboX
// (in a 3.0 scrolling region the index is across the region: zasm30_combo_screen)
#define GET_COMBO_VAR(member, str) \
{ \
int pos = ri->d[0] / 10000; \
bool cur; \
mapscr *cs = zasm30_combo_screen(&pos, &cur); \
if(BC::checkComboPos(pos, str) != SH::_NoError) \
    ret = -10000; \
else \
    ret = cs->member[pos]*10000; \
}

    case COMBODD:
        GET_COMBO_VAR(data,  "Screen->ComboD") break;
        
    case COMBOCD:
        GET_COMBO_VAR(cset,  "Screen->ComboC") break;
        
    case COMBOFD:
        GET_COMBO_VAR(sflag, "Screen->ComboF")
        ret = q30_flag_number(ret / 10000) * 10000;
        break;
        
// (a 2.55/3.0 quest's script gets upstream's type and flag numbers: q30_script_combo_get)
#define GET_COMBO_VAR_BUF(member, str, what) \
{ \
    int pos = ri->d[0] / 10000; \
    bool cur; \
    mapscr *cs = zasm30_combo_screen(&pos, &cur); \
    if(BC::checkComboPos(pos, str) != SH::_NoError) \
        ret = -10000; \
    else if(zasm30_ffscript_version) \
        ret = q30_script_combo_get(cs->data[pos], what) * 10000; \
    else \
        ret = combobuf[cs->data[pos]].member * 10000; \
}
        
    case COMBOTD:
        GET_COMBO_VAR_BUF(type, "Screen->ComboT", 0) break;
        
    case COMBOID:
        GET_COMBO_VAR_BUF(flag, "Screen->ComboI", 1) break;
        
    case COMBOSD:
    {
        int pos = ri->d[0] / 10000;
        bool cur;
        mapscr *cs = zasm30_combo_screen(&pos, &cur);
        
        if(BC::checkComboPos(pos, "Screen->ComboS") != SH::_NoError)
            ret = -10000;
        else
            ret = (zasm30_ffscript_version ? q30_script_combo_get(cs->data[pos], 2) : (combobuf[cs->data[pos]].walk & 0xF)) * 10000;
    }
    break;
    
///----------------------------------------------------------------------------------------------------//
//Game->GetComboX
    
    case COMBODDM:
    {
        int pos = (ri->d[0])/10000;
        int sc = (ri->d[2]/10000);
        int m = zc_max((ri->d[1]/10000)-1,0);
        long scr = zc_max(m*MAPSCRS+sc,0);
        int layr = whichlayer(scr);
        
        if(pos >= 0 && pos < 176 && scr >= 0 && sc < MAPSCRS && m < map_count)
        {
            if(scr==(currmap*MAPSCRS+currscr))
                ret=tmpscr->data[pos]*10000;
            else if(layr>-1)
                ret=tmpscr2[layr].data[pos]*10000;
            else ret=TheMaps[scr].data[pos]*10000;
        }
        else
            ret = -10000;
    }
    break;
    
    case COMBOCDM:
    {
        int pos = (ri->d[0])/10000;
        int sc = (ri->d[2]/10000);
        int m = zc_max((ri->d[1]/10000)-1,0);
        long scr = zc_max(m*MAPSCRS+sc,0);
        int layr = whichlayer(scr);
        
        if(pos >= 0 && pos < 176 && scr >= 0 && sc < MAPSCRS && m < map_count)
        {
            if(scr==(currmap*MAPSCRS+currscr))
                ret=tmpscr->cset[pos]*10000;
            else if(layr>-1)
                ret=tmpscr2[layr].cset[pos]*10000;
            else ret=TheMaps[scr].cset[pos]*10000;
        }
        else
            ret = -10000;
    }
    break;
    
    case COMBOFDM:
    {
        int pos = (ri->d[0])/10000;
        int sc = (ri->d[2]/10000);
        int m = zc_max((ri->d[1]/10000)-1,0);
        long scr = zc_max(m*MAPSCRS+sc,0);
        int layr = whichlayer(scr);
        
        if(pos >= 0 && pos < 176 && scr >= 0 && sc < MAPSCRS && m < map_count)
        {
            if(scr==(currmap*MAPSCRS+currscr))
                ret=tmpscr->sflag[pos]*10000;
            else if(layr>-1)
                ret=tmpscr2[layr].sflag[pos]*10000;
            else ret=TheMaps[scr].sflag[pos]*10000;

            ret = q30_flag_number(ret / 10000) * 10000;
        }
        else
            ret = -10000;
    }
    break;
    
    case COMBOTDM:
    {
        int pos = (ri->d[0])/10000;
        int sc = (ri->d[2]/10000);
        int m = zc_max((ri->d[1]/10000)-1,0);
        long scr = zc_max(m*MAPSCRS+sc,0);
        int layr = whichlayer(scr);
        
        if(pos >= 0 && pos < 176 && scr >= 0 && sc < MAPSCRS && m < map_count)
        {
            if(scr==(currmap*MAPSCRS+currscr))
                ret=combobuf[tmpscr->data[pos]].type*10000;
            else if(layr>-1)
                ret=combobuf[tmpscr2[layr].data[pos]].type*10000;
            else ret=combobuf[
                             TheMaps[scr].data[pos]].type*10000;
        }
        else
            ret = -10000;
    }
    break;
    
    case COMBOIDM:
    {
        int pos = (ri->d[0])/10000;
        int sc = (ri->d[2]/10000);
        int m = zc_max((ri->d[1]/10000)-1,0);
        long scr = zc_max(m*MAPSCRS+sc,0);
        int layr = whichlayer(scr);
        
        if(pos >= 0 && pos < 176 && scr >= 0 && sc < MAPSCRS && m < map_count)
        {
            if(scr==(currmap*MAPSCRS+currscr))
                ret=combobuf[tmpscr->data[pos]].flag*10000;
            else if(layr>-1)
                ret=combobuf[tmpscr2[layr].data[pos]].flag*10000;
            else ret=combobuf[TheMaps[scr].data[pos]].flag*10000;

            ret = q30_flag_number(ret / 10000) * 10000;
        }
        else
            ret = -10000;
    }
    break;
    
    case COMBOSDM:
    {
        int pos = (ri->d[0])/10000;
        int sc = (ri->d[2]/10000);
        int m = zc_max((ri->d[1]/10000)-1,0);
        long scr = zc_max(m*MAPSCRS+sc,0);
        int layr = whichlayer(scr);
        
        if(pos >= 0 && pos < 176 && scr >= 0 && sc < MAPSCRS && m < map_count)
        {
            if(scr==(currmap*MAPSCRS+currscr))
                ret=(combobuf[tmpscr->data[pos]].walk&15)*10000;
            else if(layr>-1)
                ret=(combobuf[tmpscr2[layr].data[pos]].walk&15)*10000;
            else ret=(combobuf[TheMaps[scr].data[pos]].walk&15)*10000;
        }
        else
            ret = -10000;
    }
    break;
   
    
///----------------------------------------------------------------------------------------------------//
//Screen Information
    case SDD:
    {
        int di = ((get_currdmap())<<7) + get_currscr()-(DMaps[get_currdmap()].type==dmOVERW ? 0 : DMaps[get_currdmap()].xoff);
        ret=get_screen_d(di, ri->d[0]/10000);
    }
    break;
    
    case SDDD:
        ret=get_screen_d((ri->d[0])/10000 + ((get_currdmap())<<7), ri->d[1] / 10000);
        break;
        
    case SDDDD:
        ret=get_screen_d(ri->d[1] / 10000 + ((ri->d[0]/10000)<<7), ri->d[2] / 10000);
        break;
        
    case SCRDOORD:
        ret=tmpscr->door[ri->d[0]/10000]*10000;
        break;
        
    case LIT:
        if(q30_active())    // 2.55/3.0: upstream's get_lights (q30_triggers.cpp)
            ret = q30_get_lights() ? 10000 : 0;
        else
            ret= darkroom ? 0 : 10000;
        break;
        
    case WAVY:
        ret = wavy*10000;
        break;
        
    case QUAKE:
        ret = quakeclk*10000;
        break;
        
    case SCREENFLAGSD:
        ret = get_screenflags(tmpscr,vbound(ri->d[0] / 10000,0,9));
        break;
        
    case SCREENEFLAGSD:
        ret = get_screeneflags(tmpscr,vbound(ri->d[0] / 10000,0,2));
        break;
        
    case NPCCOUNT:
        ret = guys.Count()*10000;
        break;
        
    case ROOMDATA:
        ret = tmpscr->catchall*10000;
        break;
        
    case ROOMTYPE:
        ret = tmpscr->room*10000;
        break;
        
    case PUSHBLOCKX:
        ret = blockmoving ? (int(mblock2.x) + q30_region_origin_x())*10000 : -10000;
        break;
        
    case PUSHBLOCKY:
        ret = blockmoving ? (int(mblock2.y) + q30_region_origin_y())*10000 : -10000;
        break;
        
    case PUSHBLOCKCOMBO:
        ret = mblock2.bcombo*10000;
        break;
        
    case PUSHBLOCKCSET:
        ret = mblock2.cs*10000;
        break;
        
    case UNDERCOMBO:
        ret = tmpscr->undercombo*10000;
        break;
        
    case UNDERCSET:
        ret = tmpscr->undercset*10000;
        break;
        
///----------------------------------------------------------------------------------------------------//
//Misc./Internal
    case REFFFC:
        // (3.0: upstream's sprite id, across the region in a scrolling region)
        ret = zasm30_zscript_version >= 26 ? zasm30_selected_ffc_ref() : ri->ffcref * 10000;
        break;
        
    // A failed Load/Create leaves LONG_MAX here. A 3.0 script gets 0 (NULL) instead, as upstream
    // sets it, so `if(w)` sees the failure; 2.53 and 2.55 scripts keep the old value.
    case REFITEM:
        ret = ri->itemref;
        if(ret == LONG_MAX && zasm30_stream && curscript == zasm30_stream) ret = 0;
        break;
        
    case REFITEMCLASS:
        ret = ri->idata;
        break;
        
    case REFLWPN:
        ret = ri->lwpn;
        if(ret == LONG_MAX && zasm30_stream && curscript == zasm30_stream) ret = 0;
        break;
        
    case REFEWPN:
        ret = ri->ewpn;
        if(ret == LONG_MAX && zasm30_stream && curscript == zasm30_stream) ret = 0;
        break;
        
    case REFNPC:
        ret = ri->guyref;
        if(ret == LONG_MAX && zasm30_stream && curscript == zasm30_stream) ret = 0;
        break;
        
    case SP:
        ret = SPR * 10000;
        break;
        
    case SCRIPTRAM:
    case GLOBALRAM:
        ret = ArrayH::getElement(zasm30_aptr(ri->d[0]), ri->d[1] / 10000);
        break;
        
    case SCRIPTRAMD:
    case GLOBALRAMD:
        ret = ArrayH::getElement(zasm30_aptr(ri->d[0]), 0);
        break;
        
    case GDD://Doesn't work like this =(
    {
        long gdindex = ri->d[0] / 10000;

        if(gdindex < 0 || gdindex > 255)
        {
            Z_scripterrlog("Invalid index (%ld) for global D data; valid indices are from 0 to 255.\n", gdindex);
            ret = 0;
        }
        else
            ret = game->global_d[gdindex];

        break;
    }
        
///----------------------------------------------------------------------------------------------------//
//Most of this is deprecated I believe ~Joe123
    default:
    {
        if(arg >= D(0) && arg <= D(7))			ret = ri->d[arg - D(0)];
        else if(arg >= A(0) && arg <= A(1))		ret = ri->a[arg - A(0)];
        else if(arg >= GD(0) && arg <= GD(255))	ret = game->global_d[arg - GD(0)];
        else if(arg == ZASM30_SP2)				ret = SPR;
        else
        {
            long *extra;
            if(zasm30_extra_register(arg, &extra))
                ret = *extra;
            else
                zasm30_get_register(arg, ret);
        }
        
        break;
    }
    }
    
    return ret;
}



// A 2.55 or 3.0 script writing a combo number that doesn't exist: the write is refused.
// 2.53 quests keep doing what they always did.
static bool zasm30_bad_combo(const long value)
{
    bool q30_active();
    const long id = value / 10000;

    if(!q30_active() || (id >= 0 && id < MAXCOMBOS))
        return false;

    zasm30_log_once("combo number written", id);
    return true;
}

// A 3.0 quest's script (script format past 2.55's 22) writing a combo type no combo can have:
// the write is refused, as upstream 3.0, whose types run to 183; it wrapped round to some other
// type. 2.55 quests keep what upstream 2.55 does with one, and 2.53 quests what they always did.
static bool zasm30_bad_combo_type(const long value)
{
    const long type = value / 10000;

    if(zasm30_ffscript_version <= 22 || (type >= 0 && type <= 183))
        return false;

    Z_scripterrlog("Invalid combo type: %ld\n", type);
    return true;
}

void set_register(const long arg, const long value)
{
    // 3.0: a negative index into an engine array (as in get_register)
    if(ri->d[0] < 0 && zasm30_ffscript_version >= 23)
    {
        if(const long size = zasm30_neg_index_size(arg))
        {
            const long index = ri->d[0];
            ri->d[0] += size * 10000;
            set_register(arg, value);
            ri->d[0] = index;
            return;
        }
    }

    // 3.0: an object goes into an engine array, or one is overwritten there (q30_scripts_arrays.h)
    if((zasm30_store_type || zasm30_engine_regs) && zasm30_engine_reg_set(arg, value))
        return;

    // 3.0 scrolling regions (as in get_register)
    if(zasm30_zscript_version >= 26 && zasm30_region_ffc_set(arg, value))
        return;

    // 2.55/3.0 quests: 32 Misc[] slots (as in get_register)
    if(zasm30_ffscript_version && z30_misc32_set(arg, value))
        return;

    switch(arg)
    {
///----------------------------------------------------------------------------------------------------//
//FFC Variables
    case DATA:
	if(BC::checkFFC(ri->ffcref, "ffc->Data") != SH::_NoError) break;
        tmpscr->ffdata[ri->ffcref] = vbound(value/10000,0,MAXCOMBOS-1);
        q30_ffc_solidity(ri->ffcref);       // (2.55/3.0)
        break;
        
    case FFSCRIPT:
	if(BC::checkFFC(ri->ffcref, "ffc->Script") != SH::_NoError) break;
        for(long i = 1; i < MAX_ZCARRAY_SIZE; i++)
        {
            if(arrayOwner[i]==ri->ffcref)
                deallocateArray(i);
        }
        
        tmpscr->ffscript[ri->ffcref] = vbound(value/10000, 0, NUMSCRIPTFFC-1);
        tmpscr->ffinst[ri->ffcref] = 0;
        
        for(int i=0; i<16; i++)
            ffmisc[ri->ffcref][i] = 0;
            
        for(int i=0; i<2; i++)
            tmpscr->inita[ri->ffcref][i] = 0;
            
        for(int i=0; i<8; i++)
            tmpscr->initd[ri->ffcref][i] = 0;
            
        ffcScriptData[ri->ffcref].Clear();
        tmpscr->initialized[ri->ffcref] = false;
        break;
        
    case FCSET:
	if(BC::checkFFC(ri->ffcref, "ffc->CSet") != SH::_NoError) break;
        tmpscr->ffcset[ri->ffcref] = (value/10000)&15;
        break;
        
    case DELAY:
	if(BC::checkFFC(ri->ffcref, "ffc->Delay") != SH::_NoError) break;
        tmpscr->ffdelay[ri->ffcref] = value/10000;
        break;
        
    case FX:
	if(BC::checkFFC(ri->ffcref, "ffc->X") != SH::_NoError) break;
        tmpscr->ffx[ri->ffcref] = value;
        break;
        
    case FY:
	if(BC::checkFFC(ri->ffcref, "ffc->Y") != SH::_NoError) break;
        tmpscr->ffy[ri->ffcref]=value;
        break;
        
    case XD:
	if(BC::checkFFC(ri->ffcref, "ffc->Vx") != SH::_NoError) break;
        tmpscr->ffxdelta[ri->ffcref]=value;
        break;
        
    case YD:
	if(BC::checkFFC(ri->ffcref, "ffc->Vy") != SH::_NoError) break;
        tmpscr->ffydelta[ri->ffcref]=value;
        break;
        
    case XD2:
	if(BC::checkFFC(ri->ffcref, "ffc->Ax") != SH::_NoError) break;
        tmpscr->ffxdelta2[ri->ffcref]=value;
        break;
        
    case YD2:
	if(BC::checkFFC(ri->ffcref, "ffc->Ay") != SH::_NoError) break;
        tmpscr->ffydelta2[ri->ffcref]=value;
        break;
        
    case FFFLAGSD:
	if(BC::checkFFC(ri->ffcref, "ffc->Flags") != SH::_NoError) break;
        static const bool q30_trace_flags = getenv("ZC_Q30_TRACE") != NULL;
        if(zasm30_ffscript_version && q30_trace_flags)
        {
            static std::set<int> seen;  // each FFC and flag once
            if(seen.insert(ri->ffcref * 64 + (ri->d[0] / 10000)).second)
                al_trace("q30: ffc %d Flags[%ld] = %ld (screen %d)\n", ri->ffcref + 1, ri->d[0] / 10000, value / 10000, currscr);
        }
        value ? tmpscr->ffflags[ri->ffcref] |=   1<<((ri->d[0])/10000)
                : tmpscr->ffflags[ri->ffcref] &= ~(1<<((ri->d[0])/10000));
        q30_ffc_solidity(ri->ffcref);       // (2.55/3.0)
        break;
        
    case FFCWIDTH:
	if(BC::checkFFC(ri->ffcref, "ffc->EffectWidth") != SH::_NoError) break;
        tmpscr->ffwidth[ri->ffcref]= (tmpscr->ffwidth[ri->ffcref] & ~63) | (((value/10000)-1)&63);
        break;
        
    case FFCHEIGHT:
	if(BC::checkFFC(ri->ffcref, "ffc->EffectHeight") != SH::_NoError) break;
        tmpscr->ffheight[ri->ffcref]= (tmpscr->ffheight[ri->ffcref] & ~63) | (((value/10000)-1)&63);
        break;
        
    case FFTWIDTH:
	if(BC::checkFFC(ri->ffcref, "ffc->TileWidth") != SH::_NoError) break;
        tmpscr->ffwidth[ri->ffcref]= (tmpscr->ffwidth[ri->ffcref]&63) | ((((value/10000)-1)&3)<<6);
        break;
        
    case FFTHEIGHT:
	if(BC::checkFFC(ri->ffcref, "ffc->TileHeight") != SH::_NoError) break;
        tmpscr->ffheight[ri->ffcref]=(tmpscr->ffheight[ri->ffcref]&63) | ((((value/10000)-1)&3)<<6);
        break;
        
    case FFLINK:
	if(BC::checkFFC(ri->ffcref, "ffc->Link") != SH::_NoError) break;
        // (a 2.55/3.0 screen's FFCs can link to any of its 128, as upstream)
        (tmpscr->fflink[ri->ffcref])=vbound(value/10000, 0, zasm30_ffscript_version ? tmpscr->ffc_count() : 32); //Needs to be 0 to be able to clear it.
        break;
        
    case FFMISCD:
    {
	if(BC::checkFFC(ri->ffcref, "ffc->Misc[]") != SH::_NoError) break;
        int a = vbound(ri->d[0]/10000,0,15);
        ffmisc[ri->ffcref][a]=value;
        break;
    }
    
    case FFINITDD:
	if(BC::checkFFC(ri->ffcref, "ffc->InitD[]") != SH::_NoError) break;
        (tmpscr->initd[ri->ffcref][vbound(ri->d[0]/10000,0,7)])=value;
        break;
        
        
///----------------------------------------------------------------------------------------------------//
//Link's Variables
    // (positions in a 3.0 scrolling region are region pixels: the current screen's offset comes off)
    case LINKX:
        if(q30_link_xy_float())
            Link.setXfix(fix(value / 10000.0 - q30_region_origin_x()));
        else
            Link.setX(value/10000 - q30_region_origin_x());
        break;
        
    case LINKY:
        if(q30_link_xy_float())
            Link.setYfix(fix(value / 10000.0 - q30_region_origin_y()));
        else
            Link.setY(value/10000 - q30_region_origin_y());
        break;
        
    case LINKZ:
        if(q30_link_xy_float())
            Link.setZfix(fix(value / 10000.0));
        else
            Link.setZ(value/10000);
        break;
        
    case LINKJUMP:
        Link.setFall(fix((-value * (100.0)) / 10000.0));
        break;
        
    case LINKDIR:
    {
        // 2.55/3.0 quests: the Hero's tiles only have the four cardinal directions and are indexed
        // by it, so any other direction is refused (upstream 2.55.18). 2.53 quests set what they set.
        if(zasm30_ffscript_version && (value/10000 < 0 || value/10000 > 3))
        {
            Z_scripterrlog("Invalid Hero->Dir: %ld - must be >= 0 and <= 3\n", (long)(value/10000));
            break;
        }

        //Link.setDir() calls reset_hookshot(), which removes the sword sprite.. O_o
        if(Link.getAction() == attacking) Link.dir = (value/10000);
        else Link.setDir(value/10000);
        
        break;
    }
    
    case LINKHITDIR:
        Link.setHitDir(value / 10000);
        break;
        
    case LINKHP:
        game->set_life(zc_max(0, zc_min(value/10000,game->get_maxlife())));
        break;
        
    case LINKMP:
        game->set_magic(zc_max(0, zc_min(value/10000,game->get_maxmagic())));
        break;
        
    case LINKMAXHP:
        game->set_maxlife(value/10000);
        break;
        
    case LINKMAXMP:
        game->set_maxmagic(value/10000);
        break;
        
    case LINKACTION:
        if(zasm30_ffscript_version)
            Link.q30_set_script_action(value/10000);
        else
            Link.setAction((actiontype)(value/10000));
        break;
        
    case LINKHELD:
        Link.setHeldItem(vbound(value/10000,0,q30_items_end()-1));
        break;
        
    case LINKITEMD:
        if(zasm30_item_flag_index(ri->d[0]/10000))     // 2.55/3.0, past the quest's items: its own flag
        {
            q30_set_high_item_owned(ri->d[0]/10000, value != 0);
            break;
        }
        {
           int itemID=vbound(ri->d[0]/10000,0,q30_items_end()-1);    // (a 2.55/3.0 quest's items past 255 too)
            
            // If the Cane of Byrna is being removed, cancel its effect.
            if(value==0 && itemID==current_item_id(itype_cbyrna))
                stopCaneOfByrna();
            
            bool settrue = ( value != 0 );
		    
	    //Sanity check to prevent setting the item if the value would be the same. -Z
	    if ( game->get_item(itemID) != settrue ) game->set_item(itemID,(value != 0));
                    
            //resetItems(game); - Is this really necessary? ~Joe123
            if((get_bit(quest_rules,qr_OVERWORLDTUNIC) != 0) || (currscr<128 || dlevel)) ringcolor(false);
        }
        break;
	
        case LINKEQUIP:
	{
		if ( quest_header_zelda_version == 0x250 && quest_header_zelda_build < 33 )
		{
			break;
		}
		  //int seta = (value/10000) >> 8; int setb = value/10000) & 0xFF;
        	int setb = ((value/10000)&0xFF00)>>8, seta = (value/10000)&0xFF;
		//Z_scripterrlog("A is: %d\n", seta);
		//Z_scripterrlog("A is: %d\n", setb);

			// 2.55/3.0 with the newer subscreens: as upstream, forced items with no slot (link.cpp)
			if(q30_set_equipment(seta, setb))
				break;

			Awpn = seta;
			game->awpn = seta;
			game->items_off[seta] = 0;
			//directItemA = directItem;
        	
			Bwpn = setb;
			game->bwpn = setb;
			game->items_off[setb] = 0;
			//directItemB = directItem;
        	
	}
	break;
	  
    case LINKINVIS:
        Link.setDontDraw(value/10000);
        break;
        
    case LINKINVINC:
        Link.scriptcoldet=(value/10000);
        break;
        
    case LINKSWORDJINX:
        Link.setSwordClk(value/10000);
        break;
        
    case LINKITEMJINX:
        Link.setItemClk(value/10000);
        break;
        
    case LINKDRUNK:
        Link.setDrunkClock(value/10000);
        break;
        
    case LINKMISCD:
        Link.miscellaneous[vbound(ri->d[0]/10000,0,15)] = value; //DO NOT multiply by 10000. Causes Incompatibility (-Z, 12Feb19)  //Why was this not divided by 10000 before>
        break;
        
    case LINKHXOFS:
        (Link.hxofs)=(fix)(value/10000);
        break;
        
    case LINKHYOFS:
        (Link.hyofs)=(fix)(value/10000);
        break;
        
    case LINKXOFS:
        (Link.xofs)=(fix)(value/10000);
        break;
        
    case LINKYOFS:
        (Link.yofs)=(fix)(value/10000)+playing_field_offset;
        break;
        
    case LINKZOFS:
        (Link.zofs)=(fix)(value/10000);
        break;
        
    case LINKHXSZ:
        (Link.hxsz)=(fix)(value/10000);
        break;
        
    case LINKHYSZ:
        (Link.hysz)=(fix)(value/10000);
        break;
        
    case LINKHZSZ:
        (Link.hzsz)=(fix)(value/10000);
        break;
        
    case LINKTXSZ:
        (Link.txsz)=(fix)(value/10000);
        break;
        
    case LINKTYSZ:
        (Link.tysz)=(fix)(value/10000);
        break;
        
    case LINKTILE:
        (Link.tile)=(fix)(value/10000);
        break;
        
    case LINKFLIP:
        (Link.flip)=(fix)(value/10000);
        break;
        
///----------------------------------------------------------------------------------------------------//
//Input States
    case INPUTSTART:
        control_state[6]=((value/10000)!=0)?true:false;
        zc_input_written(6);
        break;
        
    case INPUTMAP:
        control_state[9]=((value/10000)!=0)?true:false;
        zc_input_written(9);
        break;
        
    case INPUTUP:
        control_state[0]=((value/10000)!=0)?true:false;
        zc_input_written(0);
        break;
        
    case INPUTDOWN:
        control_state[1]=((value/10000)!=0)?true:false;
        zc_input_written(1);
        break;
        
    case INPUTLEFT:
        control_state[2]=((value/10000)!=0)?true:false;
        zc_input_written(2);
        break;
        
    case INPUTRIGHT:
        control_state[3]=((value/10000)!=0)?true:false;
        zc_input_written(3);
        break;
        
    case INPUTA:
        control_state[4]=((value/10000)!=0)?true:false;
        zc_input_written(4);
        break;
        
    case INPUTB:
        control_state[5]=((value/10000)!=0)?true:false;
        zc_input_written(5);
        break;
        
    case INPUTL:
        control_state[7]=((value/10000)!=0)?true:false;
        zc_input_written(7);
        break;
        
    case INPUTR:
        control_state[8]=((value/10000)!=0)?true:false;
        zc_input_written(8);
        break;
        
    case INPUTEX1:
        control_state[10]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTEX2:
        control_state[11]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTEX3:
        control_state[12]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTEX4:
        control_state[13]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTAXISUP:
        control_state[14]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTAXISDOWN:
        control_state[15]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTAXISLEFT:
        control_state[16]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTAXISRIGHT:
        control_state[17]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSSTART:
        button_press[6]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSMAP:
        button_press[9]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSUP:
        button_press[0]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSDOWN:
        button_press[1]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSLEFT:
        button_press[2]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSRIGHT:
        button_press[3]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSA:
        button_press[4]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSB:
        button_press[5]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSL:
        button_press[7]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSR:
        button_press[8]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSEX1:
        button_press[10]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSEX2:
        button_press[11]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSEX3:
        button_press[12]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSEX4:
        button_press[13]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSAXISUP:
        button_press[14]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSAXISDOWN:
        button_press[15]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSAXISLEFT:
        button_press[16]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTPRESSAXISRIGHT:
        button_press[17]=((value/10000)!=0)?true:false;
        break;
        
    case INPUTMOUSEX:
    {
        int leftOffset=(resx/2)-(128*screen_scale);
        if(!zc_session_playing())   // (what scripts read there is in the replay)
            position_mouse((value/10000)*screen_scale+leftOffset, gui_mouse_y());
        break;
    }
    
    case INPUTMOUSEY:
    {
	int mousequakeoffset = 56+((int)(sin((double)(--quakeclk*2-frame))*4));
	int tempoffset = (quakeclk > 0) ? mousequakeoffset : playing_field_offset;
        int topOffset=(resy/2)-((112-tempoffset)*screen_scale);
        if(!zc_session_playing())
            position_mouse(gui_mouse_x(), (value/10000)*screen_scale+topOffset);
        break;
    }
    
    case INPUTMOUSEZ:
        if(!zc_session_playing())
            position_mouse_z(value/10000);
        break;
        
///----------------------------------------------------------------------------------------------------//
//Item Variables
    case ITEMX:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (s->x)=q30_sprite_set(value, q30_region_origin_x());
            
            // Move the Fairy enemy as well.
            if(itemsbuf[((item*)(s))->id].family==itype_fairy && itemsbuf[((item*)(s))->id].misc3)
                movefairy2(((item*)(s))->x,((item*)(s))->y,((item*)(s))->misc);
        }
        
        break;
        
    case ITEMY:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (s->y)=q30_sprite_set(value, q30_region_origin_y());
            
            // Move the Fairy enemy as well.
            if(itemsbuf[((item*)(s))->id].family==itype_fairy && itemsbuf[((item*)(s))->id].misc3)
                movefairy2(((item*)(s))->x,((item*)(s))->y,((item*)(s))->misc);
        }
        
        break;
        
    case ITEMZ:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (s->z)=(fix)(value/10000);
            
            if(s->z < 0)
                s->z = 0;
        }
        
        break;
        
    case ITEMJUMP:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->fall)=-value*100.0/10000.0;
        }
        
        break;
        
    case ITEMDRAWTYPE:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->drawstyle)=value/10000;
        }
        
        break;
        
    case ITEMID:
        if(0!=(s=checkItem(ri->itemref)))
        {
            // (2.55/3.0: an ID outside the item list is refused, as upstream; the item's data
            // was then read from outside the items)
            if(zasm30_ffscript_version && (value/10000 < 0 || value/10000 >= Q30_MAXITEMS))
            {
                Z_scripterrlog("Invalid item ID: %ld\n", (long)(value/10000));
                break;
            }

            (((item *)s)->id)=value/10000;
            flushItemCache();
        }
        
        break;
        
    case ITEMTILE:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->tile)=vbound(value/10000,0,NEWMAXTILES-1);
        }
        
        break;
        
    case ITEMOTILE:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->o_tile)=vbound(value/10000,0,NEWMAXTILES-1);
        }
        
        break;
        
    case ITEMCSET:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->o_cset) = (((item *)s)->o_cset & ~15) | ((value/10000)&15);
            (((item *)s)->cs) = (((item *)s)->o_cset & 15);
        }
        
        break;
        
    case ITEMFLASHCSET:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->o_cset) = ((value/10000)<<4) | (((item *)s)->o_cset & 15);
        }
        
        break;
        
    case ITEMFRAMES:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->frames)=value/10000;
        }
        
        break;
        
    case ITEMFRAME:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->aframe)=value/10000;
        }
        
        break;
        
    case ITEMASPEED:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->o_speed)=value/10000;
        }
        
        break;
        
    case ITEMDELAY:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->o_delay)=value/10000;
        }
        
        break;
        
    case ITEMFLIP:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->flip)=value/10000;
        }
        
        break;
        
    case ITEMFLASH:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->flash)= (value/10000)?1:0;
        }
        
        break;
        
    case ITEMEXTEND:
        if(0!=(s=checkItem(ri->itemref)))
        {
            (((item *)s)->extend)=value/10000;
        }
        
        break;
        
    case ITEMHXOFS:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ((item*)(s))->hxofs=value/10000;
        }
        
        break;
        
    case ITEMHYOFS:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ((item*)(s))->hyofs=value/10000;
        }
        
        break;
        
    case ITEMXOFS:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ((item*)(s))->xofs=(fix)(value/10000);
        }
        
        break;
        
    case ITEMYOFS:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ((item*)(s))->yofs=(fix)(value/10000)+playing_field_offset;
        }
        
        break;
        
    case ITEMZOFS:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ((item*)(s))->zofs=(fix)(value/10000);
        }
        
        break;
        
    case ITEMHXSZ:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ((item*)(s))->hxsz=value/10000;
        }
        
        break;
        
    case ITEMHYSZ:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ((item*)(s))->hysz=value/10000;
        }
        
        break;
        
    case ITEMHZSZ:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ((item*)(s))->hzsz=value/10000;
        }
        
        break;
        
    case ITEMTXSZ:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ((item*)(s))->txsz=vbound((value/10000),1,20);
        }
        
        break;
        
    case ITEMTYSZ:
        if(0!=(s=checkItem(ri->itemref)))
        {
            ((item*)(s))->tysz=vbound((value/10000),1,20);
        }
        
        break;
        
    case ITEMPICKUP:
        if(0!=(s=checkItem(ri->itemref)))
        {
            int newpickup = value/10000;
            // Values that the questmaker should not use, ever
            if(!q30_active())   // (2.55/3.0 scripts may)
                newpickup &= ~(ipBIGRANGE | ipCHECK | ipMONEY | ipBIGTRI | ipNODRAW | ipFADE);
            
            // If making an item timeout, set its timer
            if(newpickup & ipFADE)
            {
                (((item*)(s))->clk2) = q30_item_timeout_dur();
            }
            
            // If making it a carried item,
            // alter hasitem and set an itemguy.
            if((((item*)(s))->pickup & ipENEMY) < (newpickup & ipENEMY))
            {
                hasitem |= 2;
                bool hasitemguy = false;
                
                for(int i=0; i<guys.Count(); i++)
                {
                    if(((enemy*)guys.spr(i))->itemguy)
                    {
                        hasitemguy = true;
                    }
                }
                
                if(!hasitemguy && guys.Count()>0)
                {
                    ((enemy*)guys.spr(guys.Count()-1))->itemguy = true;
                }
            }
            // If unmaking it a carried item,
            // alter hasitem if there are no more carried items.
            else if((((item*)(s))->pickup & ipENEMY) > (newpickup & ipENEMY))
            {
                // Move it back onscreen!
                if(get_bit(quest_rules,qr_HIDECARRIEDITEMS))
                {
                    for(int i=0; i<guys.Count(); i++)
                    {
                        if(((enemy*)guys.spr(i))->itemguy)
                        {
                            ((item*)(s))->x = ((enemy*)guys.spr(i))->x;
                            ((item*)(s))->y = ((enemy*)guys.spr(i))->y;
                            ((item*)(s))->z = ((enemy*)guys.spr(i))->z;
                            break;
                        }
                    }
                }
                
                if(more_carried_items()<=1)  // 1 includes this own item.
                {
                    hasitem &= ~2;
                }
            }
            
            ((item*)(s))->pickup=value/10000;
        }
        
        break;
        
    case ITEMMISCD:
        if(0!=(s=checkItem(ri->itemref)))
        {
            int a = vbound(ri->d[0]/10000,0,15);
            (((item*)(s))->miscellaneous[a])=value;
        }
        
        break;
        
///----------------------------------------------------------------------------------------------------//
//Itemdata Variables
    case IDATAFAMILY:
        if(q30_active())
            q30_script_item_family(ri->idata, value/10000);
        else
            (Q30_IDATA(ri->idata).family)=value/10000;

        flushItemCache();
        break;
        
    case IDATALEVEL:
        (Q30_IDATA(ri->idata).fam_type)=value/10000;
        flushItemCache();
        break;
        
    case IDATAKEEP:
        (Q30_IDATA(ri->idata).flags)|=(value/10000)?ITEM_GAMEDATA:0;
        break;
        
    case IDATAAMOUNT:
        (Q30_IDATA(ri->idata).amount)=value/10000;
        break;
        
    case IDATASETMAX:
        (Q30_IDATA(ri->idata).setmax)=value/10000;
        break;
        
    case IDATAMAX:
        (Q30_IDATA(ri->idata).max)=value/10000;
        break;
        
    case IDATAPOWER:
        (Q30_IDATA(ri->idata).power)=value/10000;
        break;
        
    case IDATACOUNTER:
        (Q30_IDATA(ri->idata).count)=value/10000;
        break;
        
    case IDATAUSESOUND:
        (Q30_IDATA(ri->idata).usesound)=value/10000;
        break;
        
    case IDATAINITDD:
    {
        int a = ri->d[0] / 10000;
        
        if(BC::checkBounds(a, 0, 7, "itemdata->InitD") == SH::_NoError)
            Q30_IDATA(ri->idata).initiald[a] = value;
    }
    break;
    
///----------------------------------------------------------------------------------------------------//
//LWeapon Variables
    case LWPNX:
        if(0!=(s=checkLWpn(ri->lwpn,"X")))
            ((weapon*)s)->x=q30_sprite_set(value, q30_region_origin_x());
            
        break;
        
    case LWPNY:
        if(0!=(s=checkLWpn(ri->lwpn,"Y")))
            ((weapon*)s)->y=q30_sprite_set(value, q30_region_origin_y());
            
        break;
        
    case LWPNZ:
        if(0!=(s=checkLWpn(ri->lwpn,"Z")))
            ((weapon*)s)->z=zc_max(q30_sprite_set(value, 0),(fix)0);
            
        break;
        
    case LWPNJUMP:
        if(0!=(s=checkLWpn(ri->lwpn,"Jump")))
            ((weapon*)s)->fall=((-value*100.0)/10000.0);
            
        break;
        
    case LWPNDIR:
        if(0!=(s=checkLWpn(ri->lwpn,"Dir")))
        {
            ((weapon*)s)->dir=(value/10000);
            q30_weapon_turn((weapon*)s, true, false);     // 2.55/3.0: AutoRotate
        }
            
        break;
        
    case LWPNSTEP:
        if(0!=(s=checkLWpn(ri->lwpn,"Step")))
            ((weapon*)s)->step=(value/10000)/100.0;
            
        break;
        
    case LWPNANGLE:
        if(0!=(s=checkLWpn(ri->lwpn,"Angle")))
        {
            ((weapon*)s)->angle=zc_script_num(value);
            q30_weapon_turn((weapon*)s, false, false);     // 2.55/3.0: AutoRotate
        }
            
        break;
        
    case LWPNANGULAR:
        if(0!=(s=checkLWpn(ri->lwpn,"Angular")))
        {
            ((weapon*)s)->angular=(value/10000) != 0;
            q30_weapon_turn((weapon*)s, false, true);     // 2.55/3.0: AutoRotate
        }
            
        break;
        
    case LWPNBEHIND:
        if(0!=(s=checkLWpn(ri->lwpn,"Behind")))
            ((weapon*)s)->behind=(value/10000) != 0;
            
        break;
        
    case LWPNDRAWTYPE:
        if(0!=(s=checkLWpn(ri->lwpn,"DrawStyle")))
            ((weapon*)s)->drawstyle=(value/10000);
            
        break;
        
    case LWPNPOWER:
        if(0!=(s=checkLWpn(ri->lwpn,"Damage")))
            ((weapon*)s)->power=(value/10000);
            
        break;
        
    case LWPNDEAD:
        if(0!=(s=checkLWpn(ri->lwpn,"DeadState")))
            ((weapon*)s)->dead=(value/10000);
            
        break;
        
    case LWPNID:
        if(0!=(s=checkLWpn(ri->lwpn,"ID")))
            ((weapon*)s)->id=(value/10000);
            
        break;
        
    case LWPNTILE:
        if(0!=(s=checkLWpn(ri->lwpn,"Tile")))
            ((weapon*)s)->tile=(value/10000);
            
        break;
        
    case LWPNCSET:
        if(0!=(s=checkLWpn(ri->lwpn,"CSet")))
            ((weapon*)s)->cs=(value/10000)&15;
            
        break;
        
    case LWPNFLASHCSET:
        if(0!=(s=checkLWpn(ri->lwpn,"FlashCSet")))
            (((weapon*)s)->o_cset)|=(value/10000)<<4;
            
        break;
        
    case LWPNFRAMES:
        if(0!=(s=checkLWpn(ri->lwpn,"NumFrames")))
            ((weapon*)s)->frames=(value/10000);
            
        break;
        
    case LWPNFRAME:
        if(0!=(s=checkLWpn(ri->lwpn,"Frame")))
            ((weapon*)s)->aframe=(value/10000);
            
        break;
        
    case LWPNASPEED:
        if(0!=(s=checkLWpn(ri->lwpn,"ASpeed")))
            ((weapon*)s)->o_speed=(value/10000);
            
        break;
        
    case LWPNFLASH:
        if(0!=(s=checkLWpn(ri->lwpn,"Flash")))
            ((weapon*)s)->flash=(value/10000);
            
        break;
        
    case LWPNFLIP:
        if(0!=(s=checkLWpn(ri->lwpn,"Flip")))
            ((weapon*)s)->flip=(value/10000);
            
        break;
        
    case LWPNEXTEND:
        if(0!=(s=checkLWpn(ri->lwpn,"Extend")))
            ((weapon*)s)->extend=(value/10000);
            
        break;
        
    case LWPNOTILE:
        if(0!=(s=checkLWpn(ri->lwpn,"OriginalTile")))
            ((weapon*)s)->o_tile=(value/10000);
            
        break;
        
    case LWPNOCSET:
        if(0!=(s=checkLWpn(ri->lwpn,"OriginalCSet")))
            (((weapon*)s)->o_cset)|=(value/10000)&15;
            
        break;
        
    case LWPNHXOFS:
        if(0!=(s=checkLWpn(ri->lwpn,"HitXOffset")))
            (((weapon*)s)->hxofs)=(value/10000);
            
        break;
        
    case LWPNHYOFS:
        if(0!=(s=checkLWpn(ri->lwpn,"HitYOffset")))
            (((weapon*)s)->hyofs)=(value/10000);
            
        break;
        
    case LWPNXOFS:
        if(0!=(s=checkLWpn(ri->lwpn,"DrawXOffset")))
            (((weapon*)s)->xofs)=(fix)(value/10000);
            
        break;
        
    case LWPNYOFS:
        if(0!=(s=checkLWpn(ri->lwpn,"DrawYOffset")))
            (((weapon*)s)->yofs)=(fix)(value/10000)+playing_field_offset;
            
        break;
        
    case LWPNZOFS:
        if(0!=(s=checkLWpn(ri->lwpn,"DrawZOffset")))
            (((weapon*)s)->zofs)=(fix)(value/10000);
            
        break;
        
    case LWPNHXSZ:
        if(0!=(s=checkLWpn(ri->lwpn,"HitWidth")))
            (((weapon*)s)->hxsz)=(value/10000);
            
        break;
        
    case LWPNHYSZ:
        if(0!=(s=checkLWpn(ri->lwpn,"HitHeight")))
            (((weapon*)s)->hysz)=(value/10000);
            
        break;
        
    case LWPNHZSZ:
        if(0!=(s=checkLWpn(ri->lwpn,"HitZHeight")))
            (((weapon*)s)->hzsz)=(value/10000);
            
        break;
        
    case LWPNTXSZ:
        if(0!=(s=checkLWpn(ri->lwpn,"TileWidth")))
            (((weapon*)s)->txsz)=vbound((value/10000),1,20);
            
        break;
        
    case LWPNTYSZ:
        if(0!=(s=checkLWpn(ri->lwpn,"TileHeight")))
            (((weapon*)s)->tysz)=vbound((value/10000),1,20);
            
        break;
        
    case LWPNMISCD:
        if(0!=(s=checkLWpn(ri->lwpn,"Misc")))
        {
            int a = vbound(ri->d[0]/10000,0,15);
            (((weapon*)(s))->miscellaneous[a])=value;
        }
        
        break;
        
    case LWPNCOLLDET:
        if(0!=(s=checkLWpn(ri->lwpn,"CollDetection")))
            (((weapon*)(s))->scriptcoldet)=value/10000;
            
        break;
        
///----------------------------------------------------------------------------------------------------//
//EWeapon Variables
    case EWPNX:
        if(0!=(s=checkEWpn(ri->ewpn,"X")))
            ((weapon*)s)->x=q30_sprite_set(value, q30_region_origin_x());
            
        break;
        
    case EWPNY:
        if(0!=(s=checkEWpn(ri->ewpn,"Y")))
            ((weapon*)s)->y=q30_sprite_set(value, q30_region_origin_y());
            
        break;
        
    case EWPNZ:
        if(0!=(s=checkEWpn(ri->ewpn,"Z")))
            ((weapon*)s)->z=zc_max(q30_sprite_set(value, 0),(fix)0);
            
        break;
        
    case EWPNJUMP:
        if(0!=(s=checkEWpn(ri->ewpn,"Jump")))
            ((weapon*)s)->fall=(-value*100.0/10000.0);
            
        break;
        
    case EWPNDIR:
        if(0!=(s=checkEWpn(ri->ewpn,"Dir")))
        {
            ((weapon*)s)->dir=(value/10000);
            q30_weapon_turn((weapon*)s, true, false);     // 2.55/3.0: AutoRotate
        }
            
        break;
        
    case EWPNSTEP:
        if(0!=(s=checkEWpn(ri->ewpn,"Step")))
            ((weapon*)s)->step=(value/10000)/100.0;
            
        break;
        
    case EWPNANGLE:
        if(0!=(s=checkEWpn(ri->ewpn,"Angle")))
        {
            ((weapon*)s)->angle=zc_script_num(value);
            q30_weapon_turn((weapon*)s, false, false);     // 2.55/3.0: AutoRotate
        }
            
        break;
        
    case EWPNANGULAR:
        if(0!=(s=checkEWpn(ri->ewpn,"Angular")))
        {
            ((weapon*)s)->angular=(value/10000) != 0;
            q30_weapon_turn((weapon*)s, false, true);     // 2.55/3.0: AutoRotate
        }
            
        break;
        
    case EWPNBEHIND:
        if(0!=(s=checkEWpn(ri->ewpn,"Behind")))
            ((weapon*)s)->behind=(value/10000) != 0;
            
        break;
        
    case EWPNDRAWTYPE:
        if(0!=(s=checkEWpn(ri->ewpn,"DrawStyle")))
            ((weapon*)s)->drawstyle=(value/10000);
            
        break;
        
    case EWPNPOWER:
        if(0!=(s=checkEWpn(ri->ewpn,"Damage")))
            ((weapon*)s)->power=(value/10000);
            
        break;
        
    case EWPNDEAD:
        if(0!=(s=checkEWpn(ri->ewpn,"DeadState")))
            ((weapon*)s)->dead=(value/10000);
            
        break;
        
    case EWPNID:
        if(0!=(s=checkEWpn(ri->ewpn,"ID")))
            ((weapon*)s)->id=(value/10000);
            
        break;
        
    case EWPNTILE:
        if(0!=(s=checkEWpn(ri->ewpn,"Tile")))
            ((weapon*)s)->tile=(value/10000);
            
        break;
        
    case EWPNCSET:
        if(0!=(s=checkEWpn(ri->ewpn,"CSet")))
            ((weapon*)s)->cs=(value/10000)&15;
            
        break;
        
    case EWPNFLASHCSET:
        if(0!=(s=checkEWpn(ri->ewpn,"FlashCSet")))
            (((weapon*)s)->o_cset)|=(value/10000)<<4;
            
        break;
        
    case EWPNFRAMES:
        if(0!=(s=checkEWpn(ri->ewpn,"NumFrames")))
            ((weapon*)s)->frames=(value/10000);
            
        break;
        
    case EWPNFRAME:
        if(0!=(s=checkEWpn(ri->ewpn,"Frame")))
            ((weapon*)s)->aframe=(value/10000);
            
        break;
        
    case EWPNASPEED:
        if(0!=(s=checkEWpn(ri->ewpn,"ASpeed")))
            ((weapon*)s)->o_speed=(value/10000);
            
        break;
        
    case EWPNFLASH:
        if(0!=(s=checkEWpn(ri->ewpn,"Flash")))
            ((weapon*)s)->flash=(value/10000);
            
        break;
        
    case EWPNFLIP:
        if(0!=(s=checkEWpn(ri->ewpn,"Flip")))
            ((weapon*)s)->flip=(value/10000);
            
        break;
        
    case EWPNEXTEND:
        if(0!=(s=checkEWpn(ri->ewpn,"Extend")))
            ((weapon*)s)->extend=(value/10000);
            
        break;
        
    case EWPNOTILE:
        if(0!=(s=checkEWpn(ri->ewpn,"OriginalTile")))
            ((weapon*)s)->o_tile=(value/10000);
            
        break;
        
    case EWPNOCSET:
        if(0!=(s=checkEWpn(ri->ewpn,"OriginalCSet")))
            (((weapon*)s)->o_cset)|=(value/10000)&15;
            
        break;
        
    case EWPNHXOFS:
        if(0!=(s=checkEWpn(ri->ewpn,"HitXOffset")))
            (((weapon*)s)->hxofs)=(value/10000);
            
        break;
        
    case EWPNHYOFS:
        if(0!=(s=checkEWpn(ri->ewpn,"HitYOffset")))
            (((weapon*)s)->hyofs)=(value/10000);
            
        break;
        
    case EWPNXOFS:
        if(0!=(s=checkEWpn(ri->ewpn,"DrawXOffset")))
            (((weapon*)s)->xofs)=(fix)(value/10000);
            
        break;
        
    case EWPNYOFS:
        if(0!=(s=checkEWpn(ri->ewpn,"DrawYOffset")))
            (((weapon*)s)->yofs)=(fix)(value/10000)+playing_field_offset;
            
        break;
        
    case EWPNZOFS:
        if(0!=(s=checkEWpn(ri->ewpn,"DrawZOffset")))
            (((weapon*)s)->zofs)=(fix)(value/10000);
            
        break;
        
    case EWPNHXSZ:
        if(0!=(s=checkEWpn(ri->ewpn,"HitWidth")))
            (((weapon*)s)->hxsz)=(value/10000);
            
        break;
        
    case EWPNHYSZ:
        if(0!=(s=checkEWpn(ri->ewpn,"HitHeight")))
            (((weapon*)s)->hysz)=(value/10000);
            
        break;
        
    case EWPNHZSZ:
        if(0!=(s=checkEWpn(ri->ewpn,"HitZHeight")))
            (((weapon*)s)->hzsz)=(value/10000);
            
        break;
        
    case EWPNTXSZ:
        if(0!=(s=checkEWpn(ri->ewpn,"TileWidth")))
            (((weapon*)s)->txsz)=vbound((value/10000),1,20);
            
        break;
        
    case EWPNTYSZ:
        if(0!=(s=checkEWpn(ri->ewpn,"TileHeight")))
            (((weapon*)s)->tysz)=vbound((value/10000),1,20);
            
        break;
        
    case EWPNMISCD:
        if(0!=(s=checkEWpn(ri->ewpn,"Misc")))
        {
            int a = vbound(ri->d[0]/10000,0,15);
            (((weapon*)(s))->miscellaneous[a])=value;
        }
        
        break;
        
    case EWPNCOLLDET:
        if(0!=(s=checkEWpn(ri->ewpn,"CollDetection")))
            (((weapon*)(s))->scriptcoldet)=value/10000;
            
        break;
        
///----------------------------------------------------------------------------------------------------//
//NPC Variables

//Fixs are all a bit different
    case NPCX:
    {
        if(GuyH::loadNPC(ri->guyref, "npc->X") == SH::_NoError)
        {
            // (region pixels in a 3.0 scrolling region: the current screen's offset comes off)
            const long nx = value / 10000 - q30_region_origin_x();
            GuyH::getNPC()->x = q30_sprite_set(value, q30_region_origin_x());   // (2.55/3.0: its fraction, see above)
            
            if(GuyH::hasLink())
            {
                if(q30_active() && q30_link_xy_float())
                    Link.setXfix(GuyH::getNPC()->x);
                else
                    Link.setX(fix(nx));
            }
        }
    }
    break;
    
    case NPCY:
    {
        if(GuyH::loadNPC(ri->guyref, "npc->Y") == SH::_NoError)
        {
            const long ny = value / 10000 - q30_region_origin_y();
            fix oldy = GuyH::getNPC()->y;

            if(FILE *tf = q31_enemy_trace_file())   // diagnostics (ZC_ENEMY_TRACE): who moves an enemy
                fprintf(tf, "%d npc->Y %ld by type %d script %d\n", frame, ny, int(curScriptType), int(curScriptNum));
            GuyH::getNPC()->y = q30_sprite_set(value, q30_region_origin_y());   // (2.55/3.0: its fraction, see above)
            GuyH::getNPC()->floor_y += (GuyH::getNPC()->y - oldy);
            
            if(GuyH::hasLink())
            {
                if(q30_active() && q30_link_xy_float())
                    Link.setYfix(GuyH::getNPC()->y);
                else
                    Link.setY(fix(ny));
            }
        }
    }
    break;
    
    case NPCZ:
    {
        if(GuyH::loadNPC(ri->guyref, "npc->Z") == SH::_NoError)
        {
            if(!never_in_air(GuyH::getNPC()->id))
            {
                if(value < 0)
                    GuyH::getNPC()->z = fix(0);
                else
                    GuyH::getNPC()->z = q30_sprite_set(value, 0);
                    
                if(GuyH::hasLink())
                {
                    if(q30_active() && q30_link_xy_float())
                        Link.setZfix(q30_sprite_set(value, 0));
                    else
                        Link.setZ(fix(value / 10000));
                }
            }
        }
    }
    break;
    
    case NPCJUMP:
    {
        if(GuyH::loadNPC(ri->guyref, "npc->Jump") == SH::_NoError)
        {
            if(canfall(GuyH::getNPC()->id))
                GuyH::getNPC()->fall = -fix(value * 100.0 / 10000.0);
                
            if(GuyH::hasLink())
                Link.setFall(value / fix(10000.0));
        }
    }
    break;
    
    case NPCSTEP:
    {
        if(GuyH::loadNPC(ri->guyref, "npc->Step") == SH::_NoError)
            GuyH::getNPC()->step = fix(value / 10000) / fix(100.0);
    }
    break;
    
    case NPCXOFS:
    {
        if(GuyH::loadNPC(ri->guyref, "npc->DrawXOffset") == SH::_NoError)
            GuyH::getNPC()->xofs = fix(value / 10000);
    }
    break;
    
    case NPCYOFS:
    {
        if(GuyH::loadNPC(ri->guyref, "npc->DrawYOffset") == SH::_NoError)
            GuyH::getNPC()->yofs = fix(value / 10000) + playing_field_offset;
    }
    break;
    
    case NPCZOFS:
    {
        if(GuyH::loadNPC(ri->guyref, "npc->DrawZOffset") == SH::_NoError)
            GuyH::getNPC()->zofs = fix(value / 10000);
    }
    break;
    
#define SET_NPC_VAR_INT(member, str) \
{ \
if(GuyH::loadNPC(ri->guyref, str) == SH::_NoError) \
    GuyH::getNPC()->member = value / 10000; \
}
    
    case NPCDIR:
        if(FILE *tf = q31_enemy_trace_file())   // diagnostics (ZC_ENEMY_TRACE): who turns an enemy
            fprintf(tf, "%d npc->Dir %ld by type %d script %d\n", frame, value / 10000, int(curScriptType), int(curScriptNum));
        SET_NPC_VAR_INT(dir, "npc->Dir") break;
        
    case NPCRATE:
        SET_NPC_VAR_INT(rate, "npc->Rate") break;
        
    case NPCHOMING:
        SET_NPC_VAR_INT(homing, "npc->Homing") break;
        
    case NPCFRAMERATE:
        SET_NPC_VAR_INT(frate, "npc->ASpeed") break;
        
    case NPCHALTRATE:
        SET_NPC_VAR_INT(hrate, "npc->HaltRate") break;
        
    case NPCDRAWTYPE:
        SET_NPC_VAR_INT(drawstyle, "npc->DrawStyle") break;
        
    case NPCHP:
        SET_NPC_VAR_INT(hp, "npc->HP") break;
        
        //case NPCID:        SET_NPC_VAR_INT(id, "npc->ID") break; ~Disallowed
    case NPCDP:
        SET_NPC_VAR_INT(dp, "npc->Damage") break;
        
    case NPCWDP:
        SET_NPC_VAR_INT(wdp, "npc->WeaponDamage") break;
        
    case NPCITEMSET:
        SET_NPC_VAR_INT(item_set, "npc->ItemSet") break;
        
    case NPCBOSSPAL:
        SET_NPC_VAR_INT(bosspal, "npc->BossPal") break;
        
    case NPCBGSFX:
        if(GuyH::loadNPC(ri->guyref, "npc->SFX") == SH::_NoError)
        {
            enemy *en=GuyH::getNPC();
            int newSFX = value / 10000;
            
            // Stop the old sound and start the new one
            if(en->bgsfx != newSFX)
            {
                en->stop_bgsfx(GuyH::getNPCIndex(ri->guyref));
                cont_sfx(newSFX);
                en->bgsfx = newSFX;
            }
        }
        
        break;
        
    case NPCEXTEND:
        SET_NPC_VAR_INT(extend, "npc->Extend") break;
        
    case NPCHXOFS:
        SET_NPC_VAR_INT(hxofs, "npc->HitXOffset") break;
        
    case NPCHYOFS:
        SET_NPC_VAR_INT(hyofs, "npc->HitYOffset") break;
        
    case NPCHXSZ:
        SET_NPC_VAR_INT(hxsz, "npc->HitWidth") break;
        
    case NPCHYSZ:
        SET_NPC_VAR_INT(hysz, "npc->HitHeight") break;
        
    case NPCHZSZ:
        SET_NPC_VAR_INT(hzsz, "npc->HitZHeight") break;
        
    case NPCCOLLDET:
        SET_NPC_VAR_INT(scriptcoldet, "npc->CollDetection") break;
        
    case NPCSTUN:
        SET_NPC_VAR_INT(stunclk, "npc->Stun") break;
        
    case NPCHUNGER:
        SET_NPC_VAR_INT(grumble, "npc->Hunger") break;
        
    case NPCCSET:
    {
        if(GuyH::loadNPC(ri->guyref, "npc->CSet") == SH::_NoError)
            GuyH::getNPC()->cs = (value / 10000) & 0xF;
    }
    break;
    
//Bounds on value
    case NPCTXSZ:
    {
        long height = value / 10000;
        
        if(GuyH::loadNPC(ri->guyref, "npc->TileWidth") == SH::_NoError &&
                BC::checkBounds(height, 0, 20, "npc->TileWidth") == SH::_NoError)
            GuyH::getNPC()->txsz = height;
    }
    break;
    
    case NPCTYSZ:
    {
        long width = value / 10000;
        
        if(GuyH::loadNPC(ri->guyref, "npc->TileHeight") == SH::_NoError &&
                BC::checkBounds(width, 0, 20, "npc->TileHeight") == SH::_NoError)
            GuyH::getNPC()->tysz = width;
    }
    break;
    
    case NPCOTILE:
    {
        long tile = value / 10000;
        
        if(GuyH::loadNPC(ri->guyref, "npc->OriginalTile") == SH::_NoError &&
                BC::checkTile(tile, "npc->OriginalTile") == SH::_NoError)
            GuyH::getNPC()->o_tile = tile;
    }
    break;
    
    case NPCTILE:
    {
        long tile = value / 10000;
        
        if(GuyH::loadNPC(ri->guyref, "npc->Tile") == SH::_NoError &&
                BC::checkTile(tile, "npc->Tile") == SH::_NoError)
            GuyH::getNPC()->tile = tile;
    }
    break;
    
    case NPCWEAPON:
    {
        long weapon = value / 10000;
        
        if(GuyH::loadNPC(ri->guyref, "npc->Weapon") == SH::_NoError &&
                BC::checkBounds(weapon, 0, MAXWPNS-1, "npc->Weapon") == SH::_NoError)
        {
            GuyH::getNPC()->wpn = weapon;
            q30_npc_weapon_written(GuyH::getNPC(), weapon);
        }
    }
    break;
    
//Indexed
    case NPCDEFENSED:
    {
        long a = ri->d[0] / 10000;
        
        // 2.55/3.0: upstream's defenses past 2.53's (q30_scripts_live.h)
        if(zasm30_ffscript_version && (a < 0 || a > edefSCRIPT) && zasm30_set_register(arg, value))
            break;

        if(GuyH::loadNPC(ri->guyref, "npc->Defense") == SH::_NoError &&
                BC::checkBounds(a, 0, edefSCRIPT, "npc->Defense") == SH::_NoError)
        {
            GuyH::getNPC()->defense[a] = value / 10000;

            if(a == edefSCRIPT)
                q30_npc_script_defenses(GuyH::getNPC(), value / 10000);     // (2.55/3.0, by its rule)
        }
    }
    break;
    
    case NPCMISCD:
    {
        long a = ri->d[0] / 10000;
        
        if(GuyH::loadNPC(ri->guyref, "npc->Misc") == SH::_NoError &&
                BC::checkMisc(a, "npc->Misc") == SH::_NoError)
            GuyH::getNPC()->miscellaneous[a] = value;
            
    }
    
    break;
    
    //npc->Attributes[] setter -Z
    case NPCDD:
    {
        long a = ri->d[0] / 10000;
        
        if(GuyH::loadNPC(ri->guyref, "npc->Attributes") == SH::_NoError &&
                BC::checkBounds(a, 0, q30_active() ? 31 : 14, "npc->Attributes") == SH::_NoError)   // (2.55/3.0: 32)

	switch(a){
		case 0: GuyH::getNPC()->dmisc1 = value / 10000; break;
		case 1: GuyH::getNPC()->dmisc2 = value / 10000; break;
		case 2: GuyH::getNPC()->dmisc3 = value / 10000; break;
		case 3: GuyH::getNPC()->dmisc4 = value / 10000; break;
		case 4: GuyH::getNPC()->dmisc5 = value / 10000; break;
		case 5: GuyH::getNPC()->dmisc6 = value / 10000; break;
		case 6: GuyH::getNPC()->dmisc7 = value / 10000; break;
		case 7: GuyH::getNPC()->dmisc8 = value / 10000; break;
		case 8: GuyH::getNPC()->dmisc9 = value / 10000; break;
		case 9: GuyH::getNPC()->dmisc10 = value / 10000; break;
		case 10: GuyH::getNPC()->dmisc11 = value / 10000; break;
		case 11: GuyH::getNPC()->dmisc12 = value / 10000; break;
		case 12: GuyH::getNPC()->dmisc13 = value / 10000; break;
		case 13: GuyH::getNPC()->dmisc14 = value / 10000; break;
		case 14: GuyH::getNPC()->dmisc15 = value / 10000; break;

		default:
			if(a < 32)      // (2.55/3.0: upstream's attributes[15-31])
				GuyH::getNPC()->q30_dmisc[a - 15] = value / 10000;
			break;
	}

    }
    break;
    
///----------------------------------------------------------------------------------------------------//
//Game Information
    case GAMEDEATHS:
        game->set_deaths(value/10000);
        break;
        
    case GAMECHEAT:
        game->set_cheat(value/10000);
        cheat=(value/10000);
        break;
        
    case GAMETIME:
        game->set_time(value);
        break; // Can't multiply by 10000 or the maximum result is too big
        
    case GAMETIMEVALID:
        game->set_timevalid((value/10000)?1:0);
        break;
        
    case GAMEHASPLAYED:
        game->set_hasplayed((value/10000)?1:0);
        break;
        
    case GAMEGUYCOUNT:
    {
        int mi2 = (currmap*MAPSCRSNORMAL)+(quest_saved_by_250_build(21) ? currscr : (ri->d[0]/10000));
        if(mi2 >= 0 && mi2 < MAXMAPS2*MAPSCRSNORMAL)
            game->guys[mi2]=value/10000;
    }
    break;
    
    case GAMECONTSCR:
        game->set_continue_scrn(value/10000);
        break;
        
    case GAMECONTDMAP:
        game->set_continue_dmap(value/10000);
        break;
        
    case GAMEENTRSCR:
        lastentrance=value/10000;
        break;
        
    case GAMEENTRDMAP:
        lastentrance_dmap=value/10000;
        break;
        
    case GAMECOUNTERD:
        game->set_counter(value/10000, (ri->d[0])/10000);
        break;
        
    case GAMEMCOUNTERD:
        game->set_maxcounter(value/10000, (ri->d[0])/10000);
        break;
        
    case GAMEDCOUNTERD:
        game->set_dcounter(value/10000, (ri->d[0])/10000);
        break;
        
    case GAMEGENERICD:
        if(!zasm30_ffscript_version || !zasm30_generic_set((ri->d[0])/10000, value/10000))
            game->set_generic(value/10000, (ri->d[0])/10000);
        break;
        
    case GAMEITEMSD:
        // A 2.55/3.0 quest's script naming an item outside the item list: refused, as upstream
        // 2.55.18 (a negative one wrote before the Hero's items).
        if(zasm30_ffscript_version && ((ri->d[0])/10000 < 0 || (ri->d[0])/10000 >= Q30_MAXITEMS))
        {
            Z_scripterrlog("Invalid item ID (%ld) passed to Game->Item[]\n", (long)((ri->d[0])/10000));
            break;
        }

        game->set_item((ri->d[0])/10000,(value!=0));
        break;
        
    // LItems is a size of byte. -Z
    case GAMELITEMSD:
    {
	//int inx = (ri->d[0])/10000;
	//if ( quest_header_zelda_version == 0x250 && quest_header_zelda_build < 32 )
	//{
	//	inx = vbound(inx,0,255);
	//}    
        //game->lvlitems[inx]= quest_header_zelda_build < 32 ? (value/10000) :  vbound(value/10000, 0, 255);
        if(q30_active())
            q30_set_level_items((ri->d[0])/10000, value/10000);
        else
            game->lvlitems[(ri->d[0])/10000]= vbound(value/10000, 0, 255);
        //let older quests roll over?
    }
    break;
        
    // LKeys is a size of byte. -Z
    case GAMELKEYSD:
    {
	//int inx = (ri->d[0])/10000;
	//if ( quest_header_zelda_version == 0x250 && quest_header_zelda_build < 32 )
	//{
	//	inx = vbound(inx,0,255);
	//}  
	//game->lvlkeys[inx]= quest_header_zelda_build < 32 ? (value/10000) :  vbound(value/10000, 0, 255);
	game->lvlkeys[(ri->d[0])/10000]= vbound(value/10000, 0, 255);
        //let older quests roll over?
    }	    break;
    
    case SCREENSTATED:
    {
        int mi2 = (currmap*MAPSCRSNORMAL)+currscr;
        (value)?setmapflag(mi2, 1<<((ri->d[0])/10000)) : unsetmapflag(mi2, 1 << ((ri->d[0]) / 10000));
    }
    break;
    
    case SCREENSTATEDD:
    {
        int mi2 = ri->d[0]/10000;
        mi2 -= 8*(mi2/MAPSCRS);
        
        if(BC::checkMapID(mi2>>7, "Game->SetScreenState") == SH::_NoError)
            (value)?setmapflag(mi2, 1<<(ri->d[1]/10000)) : unsetmapflag(mi2, 1 << (ri->d[1] / 10000), true);
    }
    break;
    
    case GAMEGUYCOUNTD:
        game->guys[(currmap*MAPSCRSNORMAL)+(ri->d[0]/10000)] = value / 10000;
        break;
        
    case GAMECLICKFREEZE:
        disableClickToFreeze=value==0;
        break;
        
///----------------------------------------------------------------------------------------------------//
//DMap Information

#define SET_DMAP_VAR(member, str) \
{ \
    int ID = ri->d[0] / 10000; \
    if(BC::checkDMapID(ID, str) == SH::_NoError) \
        DMaps[ID].member = value / 10000; \
}

    case DMAPFLAGSD:
        SET_DMAP_VAR(flags, "Game->DMapFlags") break;
        
    case DMAPLEVELD:
        SET_DMAP_VAR(level, "Game->DMapLevel") break;
        
    case DMAPCOMPASSD:
        SET_DMAP_VAR(compass, "Game->DMapCompass") break;
        
    case DMAPCONTINUED:
        SET_DMAP_VAR(cont, "Game->DMapContinue") break;
        
    case DMAPMIDID:
    {
        int ID = ri->d[0] / 10000;
        
        if(BC::checkDMapID(ID, "Game->DMapMIDI") == SH::_NoError)
        {
            if(q30_active())    // 2.55/3.0: the same numbers, on the DMap's music object
            {
                const long v = value / 10000;
                q30_set_dmap_midi_script(ID, v == -6 ? -1 : v == -3 ? 0 : v == 0 ? -3 : v);
                break;
            }

            // Based on play_DmapMusic
            switch(value / 10000)
            {
            case -6:
                DMaps[ID].midi = 2;
                break; // Dungeon
                
            case -3:
                DMaps[ID].midi = 3;
                break; // Level 9
                
            case -2:
                DMaps[ID].midi = 1;
                break; // Overworld
                
            case 0:
                DMaps[ID].midi = 0;
                break; // None
                
            default:
                DMaps[ID].midi = value / 10000 + 3;
            }
        }
        
        break;
    }
    
///----------------------------------------------------------------------------------------------------//
//Screen->ComboX
    // (in a 3.0 scrolling region the index is across the region: zasm30_combo_screen. Another
    // screen of the region changes as it is drawn and walked on; the enemies 2.53 starts or stops
    // with a combo, fireball statues and spinning tiles, only come from the current screen)
    case COMBODD:
    {
        int pos = (ri->d[0])/10000;
        bool cur;
        mapscr *cs = zasm30_combo_screen(&pos, &cur);
        
        if(pos >= 0 && pos < 176 && !zasm30_bad_combo(value))
        {
            if(cur) screen_combo_modify_preroutine(tmpscr,pos);
            cs->data[pos]=(value/10000);
            if(cur) screen_combo_modify_postroutine(tmpscr,pos);
        }
    }
    break;
    
    case COMBOCD:
    {
        int pos = (ri->d[0])/10000;
        bool cur;
        mapscr *cs = zasm30_combo_screen(&pos, &cur);
        
        if(pos >= 0 && pos < 176)
        {
            if(cur) screen_combo_modify_preroutine(tmpscr,pos);
            cs->cset[pos]=(value/10000)&15;
            if(cur) screen_combo_modify_postroutine(tmpscr,pos);
        }
    }
    break;
    
    case COMBOFD:
    {
        int pos = (ri->d[0])/10000;
        bool cur;
        mapscr *cs = zasm30_combo_screen(&pos, &cur);
        
        if(pos >= 0 && pos < 176)
            cs->sflag[pos]=q30_flag_number((byte)(value/10000));
    }
    break;
    
    case COMBOTD:
    {
        int pos = (ri->d[0])/10000;
        bool cur;
        mapscr *cs = zasm30_combo_screen(&pos, &cur);
        
        if(pos >= 0 && pos < 176)
        {
            // (the combo at pos, which in a scrolling region may be on another screen of it; the
            // type is the combo's, so the current screen's instances of it are pre/post-processed
            // either way, as upstream's screen_combo_modify_pre/post(cid). cs is tmpscr for 2.53)
            const word cid = cs->data[pos];

            if(zasm30_bad_combo_type(value))    // (3.0: not a type a combo can have)
                break;

            // Preprocess each instance of the combo on the screen
            for(int i = 0; i < 176; i++)
            {
                if(tmpscr->data[i] == cid)
                {
                    screen_combo_modify_preroutine(tmpscr,i);
                }
            }
            
            combobuf[cid].type=value/10000;

            if(zasm30_ffscript_version)     // (the combo's 3.0 copy too; a type 2.53 lacks lives there)
                q30_script_combo_set(cid, 0, value / 10000);
            
            for(int i = 0; i < 176; i++)
            {
                if(tmpscr->data[i] == cid)
                {
                    screen_combo_modify_postroutine(tmpscr,i);
                }
            }
        }
    }
    break;
    
    case COMBOID:
    {
        int pos = (ri->d[0])/10000;
        bool cur;
        mapscr *cs = zasm30_combo_screen(&pos, &cur);
        
        if(pos >= 0 && pos < 176 && zasm30_ffscript_version)
            q30_script_combo_set(cs->data[pos], 1, value / 10000);
        else if(pos >= 0 && pos < 176)
            combobuf[cs->data[pos]].flag=value/10000;
    }
    break;
    
    case COMBOSD:
    {
        int pos = (ri->d[0])/10000;
        bool cur;
        mapscr *cs = zasm30_combo_screen(&pos, &cur);
        
        if(pos >= 0 && pos < 176 && zasm30_ffscript_version)
            q30_script_combo_set(cs->data[pos], 2, value / 10000);
        else if(pos >= 0 && pos < 176)
            combobuf[cs->data[pos]].walk=(value/10000)&15;
    }
    break;
    
///----------------------------------------------------------------------------------------------------//
//Game->SetComboX
case COMBODDM:
    {
        int pos = (ri->d[0])/10000;
        int sc = (ri->d[2]/10000);
        int m = zc_max((ri->d[1]/10000)-1,0);
        long scr = zc_max(m*MAPSCRS+sc,0);
        
        if(!(pos >= 0 && pos < 176 && scr >= 0 && sc < MAPSCRS && m < map_count)) break;
        
        if(zasm30_bad_combo(value))
            break;

        if(scr==(currmap*MAPSCRS+currscr))
            screen_combo_modify_preroutine(tmpscr,pos);

        TheMaps[scr].data[pos]=value/10000;
        
        if(scr==(currmap*MAPSCRS+currscr))
        {
            tmpscr->data[pos] = value/10000;
            screen_combo_modify_postroutine(tmpscr,pos);
        }
        
        int layr = whichlayer(scr);
        
        if(layr>-1)
        {
            //if (layr==(currmap*MAPSCRS+currscr))
            //  screen_combo_modify_preroutine(tmpscr,pos);
            tmpscr2[layr].data[pos]=value/10000;
            //if (layr==(currmap*MAPSCRS+currscr))
            //  screen_combo_modify_postroutine(tmpscr,pos);
        }
    }
    break;
    
    case COMBOCDM:
    {
        int pos = (ri->d[0])/10000;
        int sc = (ri->d[2]/10000);
        int m = zc_max((ri->d[1]/10000)-1,0);
        long scr = zc_max(m*MAPSCRS+sc,0);
        
        if(!(pos >= 0 && pos < 176 && scr >= 0 && sc < MAPSCRS && m < map_count)) break;
        
        TheMaps[scr].cset[pos]=(value/10000)&15;
        
        if(scr==(currmap*MAPSCRS+currscr))
            tmpscr->cset[pos] = value/10000;
            
        int layr = whichlayer(scr);
        
        if(layr>-1)
            tmpscr2[layr].cset[pos]=(value/10000)&15;
    }
    break;
    
    case COMBOFDM:
    {
        int pos = (ri->d[0])/10000;
        int sc = (ri->d[2]/10000);
        int m = zc_max((ri->d[1]/10000)-1,0);
        long scr = zc_max(m*MAPSCRS+sc,0);
        
        if(!(pos >= 0 && pos < 176 && scr >= 0 && sc < MAPSCRS && m < map_count)) break;
        
        const byte fl = (byte)q30_flag_number((byte)(value/10000));
        TheMaps[scr].sflag[pos]=fl;
        
        if(scr==(currmap*MAPSCRS+currscr))
            tmpscr->sflag[pos] = fl;
            
        int layr = whichlayer(scr);
        
        if(layr>-1)
            tmpscr2[layr].sflag[pos]=fl;
    }
    break;
    
    case COMBOTDM:
    {
        int pos = (ri->d[0])/10000;
        int sc = (ri->d[2]/10000);
        int m = zc_max((ri->d[1]/10000)-1,0);
        long scr = zc_max(m*MAPSCRS+sc,0);
        
        if(!(pos >= 0 && pos < 176 && scr >= 0 && sc < MAPSCRS && m < map_count))
            break;
            
        int cdata = TheMaps[scr].data[pos];
        
        if(zasm30_bad_combo_type(value))    // (3.0: not a type a combo can have)
            break;

        // Preprocess the screen's combos in case the combo changed is present on the screen. -L
        for(int i = 0; i < 176; i++)
        {
            if(tmpscr->data[i] == cdata)
            {
                screen_combo_modify_preroutine(tmpscr,i);
            }
        }
        
        combobuf[cdata].type=value/10000;
        
        for(int i = 0; i < 176; i++)
        {
            if(tmpscr->data[i] == cdata)
            {
                screen_combo_modify_postroutine(tmpscr,i);
            }
        }
    }
    break;
    
    case COMBOIDM:
    {
        int pos = (ri->d[0])/10000;
        int sc = (ri->d[2]/10000);
        int m = zc_max((ri->d[1]/10000)-1,0);
        long scr = zc_max(m*MAPSCRS+sc,0);
        
        if(!(pos >= 0 && pos < 176 && scr >= 0 && sc < MAPSCRS && m < map_count))
            break;
            
        if(zasm30_ffscript_version)
            q30_script_combo_set(TheMaps[scr].data[pos], 1, value / 10000);
        else
            combobuf[TheMaps[scr].data[pos]].flag=value/10000;
    }
    break;
    
    case COMBOSDM:
    {
	    //This is how it was in 2.50.1-2
		int pos = (ri->d[0])/10000;
		long scr = (ri->d[1]/10000)*MAPSCRS+(ri->d[2]/10000);
		//This (below) us the precise code from 2.50.1 (?)
		//long scr = zc_max((ri->d[1]/10000)*MAPSCRS+(ri->d[2]/10000),0); //Not below 0. 

		if(pos < 0 || pos >= 176 || scr < 0) break;

		// The map+1 pick is kept, but a map or screen past the end of TheMaps is ignored.
		if((size_t)scr >= TheMaps.size() || TheMaps[scr].data[pos] >= MAXCOMBOS) break;

		combobuf[TheMaps[scr].data[pos]].walk=(value/10000)&15;
    }
    break;
    
///----------------------------------------------------------------------------------------------------//
//Screen Variables
    case SDD:
    {
        {
            int di2 = ((get_currdmap())<<7) + get_currscr()-(DMaps[get_currdmap()].type==dmOVERW ? 0 : DMaps[get_currdmap()].xoff);
            set_screen_d(di2, ri->d[0]/10000, value);
            break;
        }
    }
    
    case GDD:
    {
        al_trace("GDD");
        long gdindex = ri->d[0] / 10000;

        if(gdindex < 0 || gdindex > 255)
            Z_scripterrlog("Invalid index (%ld) for global D data; valid indices are from 0 to 255.\n", gdindex);
        else
            game->global_d[gdindex]=value;

        break;
    }
        
    case SDDD:
        set_screen_d((ri->d[0])/10000 + ((get_currdmap())<<7), ri->d[1]/10000, value);
        break;
        
    case SDDDD:
        set_screen_d(ri->d[1]/10000 + ((ri->d[0]/10000)<<7), ri->d[2]/10000, value);
        break;
        
    case SCRDOORD:
        tmpscr->door[ri->d[0]/10000]=value/10000;
        putdoor(scrollbuf,0,ri->d[0]/10000,value/10000,true,true);
        break;
        
    case LIT:
        if(q30_active())    // 2.55/3.0: upstream's set_lights (q30_triggers.cpp)
        {
            q30_set_lights(value != 0);
            break;
        }
        naturaldark = !value;
        lighting(false, false);
        break;
        
    case WAVY:
        wavy=value/10000;
        break;
        
    case QUAKE:
        quakeclk=value/10000;
        break;
        
        case ROOMTYPE:
          tmpscr->room=value/10000; break; //this probably doesn't work too well...
    case ROOMDATA:
        tmpscr->catchall=value/10000;
        break;
        
    case PUSHBLOCKCOMBO:
        mblock2.bcombo=value/10000;
        break;
        
    case PUSHBLOCKCSET:
        mblock2.cs=value/10000;
        mblock2.oldcset=value/10000;
        break;
        
    case UNDERCOMBO:
        if(zasm30_bad_combo(value))     // (2.55/3.0: a combo that doesn't exist is refused)
            break;

        tmpscr->undercombo=value/10000;
        break;
        
    case UNDERCSET:
        tmpscr->undercset=value/10000;
        break;
        
///----------------------------------------------------------------------------------------------------//
//Misc./Internal
    case SP:
        SPR = value / 10000;
        break;
        
    case SCRIPTRAM:
    case GLOBALRAM:
        ArrayH::setElement(zasm30_aptr(ri->d[0]), ri->d[1] / 10000, value);
        break;
        
    case SCRIPTRAMD:
    case GLOBALRAMD:
        ArrayH::setElement(zasm30_aptr(ri->d[0]), 0, value);
        break;
        
    case REFFFC:
        // a 3.0 script names an FFC by its sprite id, which in a scrolling region can be one of
        // another screen of it; NULL (0) is no FFC there, as upstream (q30_scripts_region.h)
        if(zasm30_zscript_version >= 26)
            zasm30_select_ffc(value);
        else
            ri->ffcref = (value >= 0x7FF00000L) ? (byte)(value - 0x7FF00000L) : (byte)(value / 10000);
        break;
        
    case REFITEM:
        ri->itemref = value;
        break;
        
    case REFITEMCLASS:
        ri->idata = zasm30_ffscript_version ? (word)value : (byte)value;  // (2.53: a byte, as before)
        break;
        
    case REFLWPN:
        ri->lwpn = value;
        break;
        
    case REFEWPN:
        ri->ewpn = value;
        break;
        
    case REFNPC:
        ri->guyref = value;
        break;
        
    default:
    {
        if(arg >= D(0) && arg <= D(7))			ri->d[arg - D(0)] = value;
        else if(arg >= A(0) && arg <= A(1))		ri->a[arg - A(0)] = value;
        else if(arg >= GD(0) && arg <= GD(255))	game->global_d[arg-GD(0)] = value;
        else if(arg == ZASM30_SP2)				SPR = value;
        else
        {
            long *extra;
            if(zasm30_extra_register(arg, &extra))
                *extra = value;
            else
                zasm30_set_register(arg, value);
        }
        
        break;
    }
    }
}

///----------------------------------------------------------------------------------------------------//
//                                       ASM Functions                                                 //
///----------------------------------------------------------------------------------------------------//


///----------------------------------------------------------------------------------------------------//
//Internal (to ZScript)

void do_set(const bool v, byte whichFFC)
{
    // Trying to change the current script?
    if(sarg1==FFSCRIPT && ri->ffcref==whichFFC && zasm30_own_ffc_script())
        return;
        
    long temp = SH::get_arg(sarg2, v);
    set_register(sarg1, temp);
}

void do_push(const bool v)
{
    const long value = SH::get_arg(sarg1, v);
    SPR--;
    SH::write_stack(SPR, value);
}

void do_pop()
{
    const long value = SH::read_stack(SPR);
    SPR++;
    set_register(sarg1, value);
}

void do_loadi()
{
    const long stackoffset = get_register(sarg2) / 10000;
    const long value = SH::read_stack(stackoffset);
    set_register(sarg1, value);
}

void do_storei()
{
    const long stackoffset = get_register(sarg2) / 10000;
    const long value = get_register(sarg1);
    SH::write_stack(stackoffset, value);
}

void do_enqueue(const bool)
{
}
void do_dequeue(const bool)
{
}

void do_comp(const bool v)
{
    long temp = SH::get_arg(sarg2, v);
    long temp2 = get_register(sarg1);
    zasm30_cmp_op1 = temp2;
    zasm30_cmp_op2 = temp;
    
    if(temp2 >= temp)   ri->scriptflag |= MOREFLAG;
    else                ri->scriptflag &= ~MOREFLAG;
    
    if(temp2 == temp)   ri->scriptflag |= TRUEFLAG;
    else                ri->scriptflag &= ~TRUEFLAG;
}

void do_allocatemem(const bool v, const bool local, const byte i)
{
    const long size = SH::get_arg(sarg2, v) / 10000;
    dword ptrval;
    
    if(size <= 0)
    {
        Z_scripterrlog("Array initialized to invalid size of %d\n", size);
        set_register(sarg1, 0); //Pass back NULL
        return;
    }
    
    if(local)
    {
        //localRAM[0] is used as an invalid container, so 0 can be the NULL pointer in ZScript
        for(ptrval = 1; ptrval < MAX_ZCARRAY_SIZE && (localRAM[ptrval].Size() != 0 || zasm30_empty_array[ptrval]); ptrval++) ;

        if(ptrval >= MAX_ZCARRAY_SIZE)
        {
            Z_scripterrlog("%d local arrays already in use, no more can be allocated\n", MAX_ZCARRAY_SIZE-1);
            ptrval = 0;
        }
        else
        {
            ZScriptArray &a = localRAM[ptrval]; //marginally faster for large arrays if we use a reference
            
            a.Resize(size);
            
            for(dword j = 0; j < (dword)size; j++)
                a[j] = 0; //initialize array
                
            // Keep track of which FFC created the array so we know which to deallocate when changing screens
            arrayOwner[ptrval]=i;
            // A 2.55 sprite, item, DMap or generic script's array goes when its instance does.
            zasm30_array_inst[ptrval] = (zasm30_cur_inst && curscript != zasm30_stream) ? zasm30_cur_inst : NULL;
            zasm30_array_owned[ptrval] = zasm30_array_destroyed[ptrval] = false;
        }
    }
    else
    {
        //Globals are only allocated here at first play, otherwise in init_game
        for(ptrval = 0; ptrval < game->globalRAM.size() && game->globalRAM[ptrval].Size() != 0; ptrval++) ;

        if(ptrval >= game->globalRAM.size())
        {
            al_trace("Invalid pointer value of %ld passed to global allocate\n", ptrval);
            //this shouldn't happen, unless people are putting ALLOCATEGMEM in their ZASM scripts where they shouldn't be
            // There is no free slot: pass back NULL rather than index past the end.
            set_register(sarg1, 0);
            return;
        }
        
        ZScriptArray &a = game->globalRAM[ptrval];

        a.Resize(size);

        // upstream's global arrays are objects (version 28 on): the game's first one starts the
        // ids again (init_script_objects), each takes one
        if(zasm30_zscript_version >= 28)
        {
            if(ptrval == 0)
            {
                zasm30_object_ids_reset();
                zasm30_arrays_forget();
            }
            zasm30_arr_bind(MAX_ZCARRAY_SIZE + ptrval, zasm30_object_id_new());
        }

        for(dword j = 0; j < (dword)size; j++)
            a[j] = 0;
            
        ptrval += MAX_ZCARRAY_SIZE; //so each pointer has a unique value
    }
    
    
    set_register(sarg1, zasm30_aval(ptrval));
    
    // If this happens once per frame, it can drown out every other message. -L
    /*Z_eventlog("Allocated %s array of size %d, pointer address %ld\n",
                local ? "local": "global", size, ptrval);*/
}

void do_deallocatemem()
{
    const long ptrval = get_register(sarg1) / 10000;
    
    deallocateArray(ptrval);
}

void do_loada(const byte a)
{
    if(ri->a[a] == 0)
    {
        Z_eventlog("Global scripts currently have no A registers\n");
        return;
    }
    
    long ffcref = (ri->a[a] / 10000) - 1; //FFC 2
    
    if(BC::checkFFC(ffcref, "LOAD%i") != SH::_NoError)
        return;
        
    long reg = get_register(sarg2); //Register in FFC 2
    
    // This used to be ||, which is always true, so every register indexed d[].
    // D0-D7 behave the same; A0/A1 now use a[] directly, which is the same
    // memory d[8]/d[9] reached before; anything else no longer reads out of bounds.
    if(reg >= D(0) && reg <= D(7))
        set_register(sarg1, ffcScriptData[ffcref].d[reg - D(0)]); //get back the info into *sarg1
    else if(reg == A(0) || reg == A(1))
        set_register(sarg1, ffcScriptData[ffcref].a[reg - A(0)]);
    else if(reg == SP)
        set_register(sarg1, ffcScriptData[ffcref].sp * 10000);
        
    //Can get everything else using REFFFC
}

void do_seta(const byte a)
{
    if(ri->a[a] == 0)
    {
        Z_eventlog("Global scripts currently have no A registers\n");
        return;
    }
    
    long ffcref = (ri->a[a] / 10000) - 1; //FFC 2
    
    if(BC::checkFFC(ffcref, "SETA%i") != SH::_NoError)
        return;
        
    long reg = get_register(sarg2); //Register in FFC 2
    
    // Was ||, always true (see do_loada).
    if(reg >= D(0) && reg <= D(7))
        ffcScriptData[ffcref].d[reg - D(0)] = get_register(sarg1); //Set it to *sarg1
    else if(reg == A(0) || reg == A(1))
        ffcScriptData[ffcref].a[reg - A(0)] = get_register(sarg1);
    else if(reg == SP)
        ffcScriptData[ffcref].sp = get_register(sarg1) / 10000;
}

///----------------------------------------------------------------------------------------------------//
//Mathematical

void do_add(const bool v)
{
    long temp = SH::get_arg(sarg2, v);
    long temp2 = get_register(sarg1);
    
    set_register(sarg1, temp2 + temp);
}

void do_sub(const bool v)
{
    long temp = SH::get_arg(sarg2, v);
    long temp2 = get_register(sarg1);
    
    set_register(sarg1, temp2 - temp);
}

void do_mult(const bool v)
{
    int64_t temp = SH::get_arg(sarg2, v);
    long temp2 = get_register(sarg1);
    
    set_register(sarg1, long((temp * temp2) / 10000));
}

void do_div(const bool v)
{
    int64_t temp = SH::get_arg(sarg2, v);
    int64_t temp2 = get_register(sarg1);
    
    if(temp == 0)
    {
        Z_scripterrlog("Script attempted to divide %ld by zero!\n", temp2);
        set_register(sarg1, long(sign(temp2) * LONG_MAX));
    }
    else
    {
        set_register(sarg1, long((temp2 * 10000) / temp));
    }
}

void do_mod(const bool v)
{
    long temp = SH::get_arg(sarg2, v);
    long temp2 = get_register(sarg1);
    
    if(temp == 0)
    {
        Z_scripterrlog("Script attempted to modulo %ld by zero!\n",temp2);
        temp = 1;
    }

    // x % -1 is always 0, but LONG_MIN % -1 traps (crashes) on x86, so give
    // the result directly. Every value that didn't crash already produced 0.
    set_register(sarg1, (temp == -1) ? 0 : temp2 % temp);
}

void do_trig(const bool v, const byte type)
{
    double rangle = zc_script_radians(SH::get_arg(sarg2, v));
    
    switch(type)
    {
    case 0:
        set_register(sarg1, long(zc_sin(rangle) * 10000.0));
        break;
        
    case 1:
        set_register(sarg1, long(zc_cos(rangle) * 10000.0));
        break;
        
    case 2:
        set_register(sarg1, long(zc_tan(rangle) * 10000.0));
        break;
    }
}

void do_asin(const bool v)
{
    double temp = zc_script_num(SH::get_arg(sarg2, v));
    
    if(temp >= -1 && temp <= 1)
        set_register(sarg1, long(zc_asin(temp) * 10000.0));
    else
    {
        Z_scripterrlog("Script attempted to pass %ld into ArcSin!\n",temp);
        set_register(sarg1, -10000);
    }
}

void do_acos(const bool v)
{
    double temp = zc_script_num(SH::get_arg(sarg2, v));
    
    if(temp >= -1 && temp <= 1)
        set_register(sarg1, long(zc_acos(temp) * 10000.0));
    else
    {
        Z_scripterrlog("Script attempted to pass %ld into ArcCos!\n",temp);
        set_register(sarg1, -10000);
    }
}

void do_arctan()
{
    double xpos = zc_script_num(ri->d[0]);
    double ypos = zc_script_num(ri->d[1]);
    
    set_register(sarg1, long(zc_atan2(ypos, xpos) * 10000.0));
}

void do_abs(const bool v)
{
    long temp = SH::get_arg(sarg1, v);
    set_register(sarg1, abs(temp));
}

void do_log10(const bool v)
{
    double temp = zc_script_num(SH::get_arg(sarg1, v));
    
    if(temp > 0)
        set_register(sarg1, long(zc_log10(temp) * 10000.0));
    else if(temp == 0)
    {
        Z_eventlog("Script tried to calculate log of 0\n");
        set_register(sarg1, -LONG_MAX);
    }
    else
    {
        Z_eventlog("Script tried to calculate log of %f\n", temp / 10000.0);
        set_register(sarg1, 0);
    }
}

void do_naturallog(const bool v)
{
    double temp = zc_script_num(SH::get_arg(sarg1, v));
    
    if(temp > 0)
        set_register(sarg1, long(zc_log(temp) * 10000.0));
    else if(temp == 0)
    {
        Z_eventlog("Script tried to calculate ln of 0\n");
        set_register(sarg1, -LONG_MAX);
    }
    else
    {
        Z_eventlog("Script tried to calculate ln of %f\n", temp / 10000.0);
        set_register(sarg1, 0);
    }
}

void do_min(const bool v)
{
    long temp = SH::get_arg(sarg2, v);
    long temp2 = get_register(sarg1);
    set_register(sarg1, zc_min(temp2, temp));
}

void do_max(const bool v)
{
    long temp = SH::get_arg(sarg2, v);
    long temp2 = get_register(sarg1);
    
    set_register(sarg1, zc_max(temp2, temp));
}


void do_rnd(const bool v)
{
	long temp = SH::get_arg(sarg2, v) / 10000;

	if(temp > 0)
		set_register(sarg1, (zc_game_rand() % temp) * 10000);
	else if(quest_saved_by_250_build(21))
	{
		// The early 2.50 betas took rand() % n as it came: 0 to |n|-1 for a negative n
		// (and a crash for 0, which returns 0 here).
		set_register(sarg1, temp ? (zc_game_rand() % temp) * 10000 : 0);
	}
	else if(quest_saved_by_250_build(27))
		set_register(sarg1, 0); // 2.50 RC4 to 2.50.1 RC3: 0 for any n <= 0
	else if(temp < 0)
		set_register(sarg1, (zc_game_rand() % (-temp)) * -10000);
	else
		set_register(sarg1, 0); // Just return 0. (Do not log an error)
}

void do_factorial(const bool v)
{
    long temp;
    
    if(v)
        return;  //must factorial a register, not a value (why is this exactly? ~Joe123)
    else
    {
        temp = get_register(sarg1) / 10000;
        
        if(temp < 2)
        {
            set_register(sarg1, temp >= 0 ? 10000 : 00000);
            return;
        }
    }
    
    long temp2 = 1;
    
    for(long temp3 = temp; temp > 1; temp--)
        temp2 *= temp3;
        
    set_register(sarg1, temp2 * 10000);
}

void do_power(const bool v)
{
    double temp = zc_script_num(SH::get_arg(sarg2, v));
    double temp2 = zc_script_num(get_register(sarg1));
    
    if(temp == 0 && temp2 == 0)
    {
        Z_scripterrlog("Script attempted to calculate 0 to the power 0!\n");
        set_register(sarg1, 1);
        return;
    }
    
    set_register(sarg1, long(zc_pow(temp2, temp) * 10000.0));
}

void do_ipower(const bool v)
{
    double temp = 10000.0 / double(SH::get_arg(sarg2, v));
    double temp2 = zc_script_num(get_register(sarg1));
    
    if(temp == 0 && temp2 == 0)
    {
        Z_scripterrlog("Script attempted to calculate 0 to the power 0!\n");
        set_register(sarg1, 1);
        return;
    }
    
    set_register(sarg1, long(zc_pow(temp2, temp) * 10000.0));
}

void do_sqroot(const bool v)
{
    double temp = zc_script_num(SH::get_arg(sarg2, v));
    
    if(temp < 0)
    {
        Z_scripterrlog("Script attempted to calculate square root of %ld!\n", temp);
        set_register(sarg1, -10000);
        return;
    }
    
    set_register(sarg1, long(sqrt(temp) * 10000.0));
}

///----------------------------------------------------------------------------------------------------//
//Bitwise

void do_and(const bool v)
{
    long temp = SH::get_arg(sarg2, v) / 10000;
    long temp2 = get_register(sarg1) / 10000;
    set_register(sarg1, (temp2 & temp) * 10000);
}

void do_or(const bool v)
{
    long temp = SH::get_arg(sarg2, v) / 10000;
    long temp2 = get_register(sarg1) / 10000;
    set_register(sarg1, (temp2 | temp) * 10000);
}

void do_xor(const bool v)
{
    long temp = SH::get_arg(sarg2, v) / 10000;
    long temp2 = get_register(sarg1) / 10000;
    set_register(sarg1, (temp2 ^ temp) * 10000);
}

void do_nand(const bool v)
{
    long temp = SH::get_arg(sarg2, v) / 10000;
    long temp2 = get_register(sarg1) / 10000;
    set_register(sarg1, (~(temp2 & temp)) * 10000);
}

void do_nor(const bool v)
{
    long temp = SH::get_arg(sarg2, v) / 10000;
    long temp2 = get_register(sarg1) / 10000;
    set_register(sarg1, (~(temp2 | temp)) * 10000);
}

void do_xnor(const bool v)
{
    long temp = SH::get_arg(sarg2, v) / 10000;
    long temp2 = get_register(sarg1) / 10000;
    set_register(sarg1, (~(temp2 ^ temp)) * 10000);
}

void do_not(const bool v)
{
    long temp = SH::get_arg(sarg2, v);
    set_register(sarg1, !temp);
}

void do_bitwisenot(const bool v)
{
    long temp = SH::get_arg(sarg1, v) / 10000;
    set_register(sarg1, (~temp) * 10000);
}

void do_lshift(const bool v)
{
    long temp = SH::get_arg(sarg2, v) / 10000;
    long temp2 = get_register(sarg1) / 10000;
    set_register(sarg1, (temp2 << temp) * 10000);
}

void do_rshift(const bool v)
{
    long temp = SH::get_arg(sarg2, v) / 10000;
    long temp2 = get_register(sarg1) / 10000;
    set_register(sarg1, (temp2 >> temp) * 10000);
}

///----------------------------------------------------------------------------------------------------//
//Gameplay functions

// 2.55/3.0: a script's warp to a DMap or screen there is none of does nothing.
static bool q30_warp_refused(bool v, const char *name)
{
    if(!q30_active())
        return false;

    const long dmap = SH::get_arg(sarg1, v) / 10000, screen = SH::get_arg(sarg2, v) / 10000;

    if(dmap >= 0 && dmap < MAXDMAPS && screen >= 0 && screen < MAPSCRS
            && DMaps[dmap].map * MAPSCRS + screen + DMaps[dmap].xoff < map_count * MAPSCRS)
        return false;

    Z_scripterrlog("Invalid destination (DMap %d, screen %d) passed to %s(). Aborting.\n", dmap, screen, name);
    return true;
}

// 2.55/3.0, unless qr_OLD_HERO_WARP_RETSQUARE: the script's warp arrives at return square A, and
// without side warp A's own overlay and square (those are the screen's).
static void q30_warp_retsquare(mapscr *hero_scr)
{
    if(q30_version_rule(441))
        return;

    hero_scr->warpreturnc &= ~(3 << 8);
    set_bit(&hero_scr->sidewarpoverlayflags, 0, 0);
}

// Link->Warp and PitWarp write side warp A of the screen Link is on, which LinkClass::animate
// then takes. In a 3.0 scrolling region an FFC or screen script of another screen of it can be
// running, with that screen standing in for the current one (tmpscr): q30_region_hero_scr is
// then Link's own screen, as upstream's hero_scr. Anywhere else, and in 2.53 quests, it is tmpscr.
void do_warp(bool v)
{
    if(q30_warp_refused(v, "Warp"))
        return;

    mapscr *hero_scr = q30_region_hero_scr();
    hero_scr->sidewarpdmap[0] = SH::get_arg(sarg1, v) / 10000;
    hero_scr->sidewarpscr[0]  = SH::get_arg(sarg2, v) / 10000;
    hero_scr->sidewarptype[0] = wtIWARP;
    q30_warp_retsquare(hero_scr);
    Link.ffwarp = true;
}

void do_pitwarp(bool v)
{
    if(q30_warp_refused(v, "PitWarp"))
        return;

    mapscr *hero_scr = q30_region_hero_scr();
    hero_scr->sidewarpdmap[0] = SH::get_arg(sarg1, v) / 10000;
    hero_scr->sidewarpscr[0]  = SH::get_arg(sarg2, v) / 10000;
    hero_scr->sidewarptype[0] = wtIWARP;
    q30_warp_retsquare(hero_scr);
    Link.ffwarp = true;
    Link.ffpit = true;
}

void do_breakshield()
{
    long UID = get_register(sarg1);
    
    for(int j = 0; j < guys.Count(); j++)
        if(guys.spr(j)->getUID() == UID)
        {
            ((enemy*)guys.spr(j))->break_shield();
            return;
        }
}

void do_showsavescreen()
{
    bool saved = save_game(false, 0);
    set_register(sarg1, saved ? 10000 : 0);
}

void do_selectweapon(bool v, bool Abtn)
{
    if(Abtn && !get_bit(quest_rules,qr_SELECTAWPN))
        return;
        
    byte dir=(byte)(SH::get_arg(sarg1, v)/10000);
    
    // Selection directions don't match the normal ones...
    switch(dir)
    {
    case 0:
        dir=SEL_UP;
        break;
        
    case 1:
        dir=SEL_DOWN;
        break;
        
    case 2:
        dir=SEL_LEFT;
        break;
        
    case 3:
        dir=SEL_RIGHT;
        break;
        
    default:
        return;
    }
    
    if(Abtn)
        selectNextAWpn(dir);
    else
        selectNextBWpn(dir);
}

///----------------------------------------------------------------------------------------------------//
//Screen Information

void do_issolid()
{
    // (region pixels in a 3.0 scrolling region; _walkflag looks into the screen they are on)
    int x = int(ri->d[0] / 10000) - q30_region_origin_x();
    int y = int(ri->d[1] / 10000) - q30_region_origin_y();
    
    set_register(sarg1, (_walkflag(x, y, 1) ? 10000 : 0));
}

void do_setsidewarp()
{
    long warp   = SH::read_stack(SPR + 3) / 10000;
    long scrn = SH::read_stack(SPR + 2) / 10000;
    long dmap   = SH::read_stack(SPR + 1) / 10000;
    long type   = SH::read_stack(SPR + 0) / 10000;
    
    if(BC::checkBounds(warp, zasm30_ffscript_version ? 0 : -1, 3, "Screen->SetSideWarp") != SH::_NoError ||
            BC::checkBounds(scrn, -1, 0x87, "Screen->SetSideWarp") != SH::_NoError ||
            BC::checkBounds(dmap, -1, MAXDMAPS - 1, "Screen->SetSideWarp") != SH::_NoError ||
            BC::checkBounds(type, -1, wtMAX - 1, "Screen->SetSideWarp") != SH::_NoError)
        return;
        
    if(scrn > -1)
        tmpscr->sidewarpscr[warp] = scrn;
        
    if(dmap > -1)
        tmpscr->sidewarpdmap[warp] = dmap;
        
    if(type > -1)
        tmpscr->sidewarptype[warp] = type;
}

void do_settilewarp()
{
    long warp   = SH::read_stack(SPR + 3) / 10000;
    long scrn = SH::read_stack(SPR + 2) / 10000;
    long dmap   = SH::read_stack(SPR + 1) / 10000;
    long type   = SH::read_stack(SPR + 0) / 10000;
    
    if(BC::checkBounds(warp, zasm30_ffscript_version ? 0 : -1, 3, "Screen->SetTileWarp") != SH::_NoError ||
            BC::checkBounds(scrn, -1, 0x87, "Screen->SetTileWarp") != SH::_NoError ||
            BC::checkBounds(dmap, -1, MAXDMAPS - 1, "Screen->SetTileWarp") != SH::_NoError ||
            BC::checkBounds(type, -1, wtMAX - 1, "Screen->SetTileWarp") != SH::_NoError)
        return;
        
    if(scrn > -1)
        tmpscr->tilewarpscr[warp] = scrn;
        
    if(dmap > -1)
        tmpscr->tilewarpdmap[warp] = dmap;
        
    if(type > -1)
        tmpscr->tilewarptype[warp] = type;
}

void do_getsidewarpdmap(const bool v)
{
    long warp = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkBounds(warp, zasm30_ffscript_version ? 0 : -1, 3, "Screen->GetSideWarpDMap") != SH::_NoError)
    {
        set_register(sarg1, -10000);
        return;
    }
    
    set_register(sarg1, tmpscr->sidewarpdmap[warp]*10000);
}

void do_getsidewarpscr(const bool v)
{
    long warp = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkBounds(warp, zasm30_ffscript_version ? 0 : -1, 3, "Screen->GetSideWarpScreen") != SH::_NoError)
    {
        set_register(sarg1, -10000);
        return;
    }
    
    set_register(sarg1, tmpscr->sidewarpscr[warp]*10000);
}

void do_getsidewarptype(const bool v)
{
    long warp = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkBounds(warp, zasm30_ffscript_version ? 0 : -1, 3, "Screen->GetSideWarpType") != SH::_NoError)
    {
        set_register(sarg1, -10000);
        return;
    }
    
    set_register(sarg1, tmpscr->sidewarptype[warp]*10000);
}

void do_gettilewarpdmap(const bool v)
{
    long warp = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkBounds(warp, zasm30_ffscript_version ? 0 : -1, 3, "Screen->GetTileWarpDMap") != SH::_NoError)
    {
        set_register(sarg1, -10000);
        return;
    }
    
    set_register(sarg1, tmpscr->tilewarpdmap[warp]*10000);
}

void do_gettilewarpscr(const bool v)
{
    long warp = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkBounds(warp, zasm30_ffscript_version ? 0 : -1, 3, "Screen->GetTileWarpScreen") != SH::_NoError)
    {
        set_register(sarg1, -10000);
        return;
    }
    
    set_register(sarg1, tmpscr->tilewarpscr[warp]*10000);
}

void do_gettilewarptype(const bool v)
{
    long warp = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkBounds(warp, zasm30_ffscript_version ? 0 : -1, 3, "Screen->GetTileWarpType") != SH::_NoError)
    {
        set_register(sarg1, -10000);
        return;
    }
    
    set_register(sarg1, tmpscr->tilewarptype[warp]*10000);
}

void do_layerscreen()
{
    long layer = (get_register(sarg2) / 10000) - 1;
    
    if(BC::checkBounds(layer, 0, 5, "Screen->LayerScreen") != SH::_NoError ||
            tmpscr->layermap[layer] == 0)
        set_register(sarg1, -10000);
    else
        set_register(sarg1, tmpscr->layerscreen[layer] * 10000);
}

void do_layermap()
{
    long layer = (get_register(sarg2) / 10000) - 1;
    
    if(BC::checkBounds(layer, 0, 5, "Screen->LayerMap") != SH::_NoError ||
            tmpscr->layermap[layer] == 0)
        set_register(sarg1, -10000);
    else
        set_register(sarg1, tmpscr->layermap[layer] * 10000);
}

void do_triggersecrets()
{
    hidden_entrance(0, true, false, -4);
}

void do_getscreenflags()
{
    // Up to 2.50 RC3 (build 21) the map was 0-based.
    long map     = (ri->d[2] / 10000) - (quest_saved_by_250_build(21) ? 0 : 1);
    long scrn  = ri->d[1] / 10000;
    long flagset = ri->d[0] / 10000;
    
    if(BC::checkMapID(map, "Game->GetScreenFlags") != SH::_NoError ||
            BC::checkBounds(scrn, 0, 0x87, "Game->GetScreenFlags") != SH::_NoError ||
            BC::checkBounds(flagset, 0, 9, "Game->GetScreenFlags") != SH::_NoError)
        return;
        
    set_register(sarg1, get_screenflags(&TheMaps[map * MAPSCRS + scrn], flagset));
}

void do_getscreeneflags()
{
    long map     = (ri->d[2] / 10000) - (quest_saved_by_250_build(21) ? 0 : 1);
    long scrn  = ri->d[1] / 10000;
    long flagset = ri->d[0] / 10000;
    
    if(BC::checkMapID(map, "Game->GetScreenEFlags") != SH::_NoError ||
            BC::checkBounds(scrn, 0, 0x87, "Game->GetScreenEFlags") != SH::_NoError ||
            BC::checkBounds(flagset, 0, 9, "Game->GetScreenEFlags") != SH::_NoError)
        return;
        
    set_register(sarg1, get_screeneflags(&TheMaps[map * MAPSCRS + scrn], flagset));
}

///----------------------------------------------------------------------------------------------------//
//Pointer handling

void do_isvaliditem()
{
    long IID = get_register(sarg1);
    
    for(int j = 0; j < items.Count(); j++)
        if(items.spr(j)->getUID() == IID)
        {
            set_register(sarg1, 10000);
            return;
        }
        
    set_register(sarg1, 0);
}

void do_isvalidnpc()
{
    long UID = get_register(sarg1);
    
    for(int j = 0; j < guys.Count(); j++)
        if(guys.spr(j)->getUID() == UID)
        {
            set_register(sarg1, 10000);
            return;
        }
        
    set_register(sarg1, 0);
}

void do_isvalidlwpn()
{
    long WID = get_register(sarg1);
    
    for(int j = 0; j < Lwpns.Count(); j++)
        if(Lwpns.spr(j)->getUID() == WID)
        {
            set_register(sarg1, 10000);
            return;
        }
        
    set_register(sarg1, q30_lifted_weapon(WID) ? 10000 : 0);     // (2.55/3.0: the one Link holds)
}

void do_isvalidewpn()
{
    long WID = get_register(sarg1);
    
    for(int j = 0; j < Ewpns.Count(); j++)
        if(Ewpns.spr(j)->getUID() == WID)
        {
            set_register(sarg1, 10000);
            return;
        }
        
    set_register(sarg1, 0);
}

void do_lwpnusesprite(const bool v)
{
    long ID = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkWeaponMiscSprite(ID, "lweapon->UseSprite") != SH::_NoError)
        return;
        
    if(LwpnH::loadWeapon(ri->lwpn, "lweapon->UseSprite") == SH::_NoError)
        LwpnH::getWeapon()->LOADGFX(ID);
}

void do_ewpnusesprite(const bool v)
{
    long ID = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkWeaponMiscSprite(ID, "eweapon->UseSprite") != SH::_NoError)
        return;
        
    if(EwpnH::loadWeapon(ri->ewpn, "eweapon->UseSprite") == SH::_NoError)
        EwpnH::getWeapon()->LOADGFX(ID);
}

void do_clearsprites(const bool v)
{
    long spritelist = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkBounds(spritelist, 0, 5, "Screen->ClearSprites") != SH::_NoError)
        return;
        
    switch(spritelist)
    {
    case 0:
        guys.clear();
        break;
        
    case 1:
        items.clear();
        break;
        
    case 2:
        Ewpns.clear();
        break;
        
    case 3:
        Lwpns.clear();
        Link.reset_hookshot();
        break;
        
    case 4:
        decorations.clear();
        break;
        
    case 5:
        particles.clear();
        break;
    }
}

void do_loadlweapon(const bool v)
{
    long index = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkLWeaponIndex(index, "Screen->LoadLWeapon") != SH::_NoError)
        ri->lwpn = LONG_MAX;
    else
    {
        ri->lwpn = Lwpns.spr(index)->getUID();
        // This is too trivial to log. -L
        //Z_eventlog("Script loaded lweapon with UID = %ld\n", ri->lwpn);
    }
}

void do_loadeweapon(const bool v)
{
    long index = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkEWeaponIndex(index, "Screen->LoadEWeapon") != SH::_NoError)
        ri->ewpn = LONG_MAX;
    else
    {
        ri->ewpn = Ewpns.spr(index)->getUID();
        //Z_eventlog("Script loaded eweapon with UID = %ld\n", ri->ewpn);
    }
}

void do_loaditem(const bool v)
{
    long index = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkItemIndex(index, "Screen->LoadItem") != SH::_NoError)
        ri->itemref = LONG_MAX;
    else
    {
        ri->itemref = items.spr(index)->getUID();
        //Z_eventlog("Script loaded item with UID = %ld\n", ri->itemref);
    }
}

void do_loaditemdata(const bool v)
{
    long ID = SH::get_arg(sarg1, v) / 10000;
    
    // 2.55/3.0 quests: items 256 and up are in their own table (q30_high_item)
    if(zasm30_ffscript_version && ID >= MAXITEMS && ID < Q30_MAX_ITEMS && q30_high_item((int)ID))
    {
        ri->idata = (word)ID;
        return;
    }

    //I *think* this is the right check ~Joe
    if(BC::checkItemID(ID, "Game->LoadItemData") != SH::_NoError)
        return;
        
    ri->idata = ID;
    //Z_eventlog("Script loaded itemdata with ID = %ld\n", ri->idata);
}

void do_loadnpc(const bool v)
{
    long index = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkGuyIndex(index, "Screen->LoadNPC") != SH::_NoError)
        ri->guyref = LONG_MAX;
    else
    {
        ri->guyref = guys.spr(index)->getUID();
        //Z_eventlog("Script loaded NPC with UID = %ld\n", ri->guyref);
    }
}

// What a script makes in a 3.0 scrolling region belongs to the screen its Screen-> means (upstream's
// screen_spawned = ri->screenref()), not to the one Link is on. Nothing outside regions.
static int zasm30_script_screen();

static void q30_script_made(sprite *s)
{
    q30_region_sprite_set_screen(s->getUID(), zasm30_script_screen());
}

void do_createlweapon(const bool v)
{
    const long ID = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkWeaponID(ID, "Screen->CreateLWeapon") != SH::_NoError)
        return;
        
    addLwpn(0, 0, 0, ID, 0, 0, 0, Link.getUID());
    
    if(Lwpns.Count() < 1)
    {
        ri->lwpn = LONG_MAX;
        Z_scripterrlog("Couldn't create lweapon %ld, screen lweapon limit reached\n", ID);
    }
    else
    {
        ri->lwpn = Lwpns.spr(Lwpns.Count() - 1)->getUID();
        q30_script_made(Lwpns.spr(Lwpns.Count() - 1));
        ((weapon*)Lwpns.spr(Lwpns.Count() - 1))->q30_wind_ends = true;     // (upstream: a script's whirlwind ends at the arrival point)
        Z_eventlog("Script created lweapon %ld with UID = %ld\n", ID, ri->lwpn);
    }
}

void do_createeweapon(const bool v)
{
    const long ID = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkWeaponID(ID, "Screen->CreateEWeapon") != SH::_NoError)
        return;
        
    addEwpn(0, 0, 0, ID, 0, 0, 0, -1);
    
    if(Ewpns.Count() < 1)
    {
        ri->ewpn = LONG_MAX;
        Z_scripterrlog("Couldn't create eweapon %ld, screen eweapon limit reached\n", ID);
    }
    else
    {
        ri->ewpn = Ewpns.spr(Ewpns.Count() - 1)->getUID();
        q30_script_made(Ewpns.spr(Ewpns.Count() - 1));
        Z_eventlog("Script created eweapon %ld with UID = %ld\n", ID, ri->ewpn);
    }
}

void do_createitem(const bool v)
{
    const long ID = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkItemID(ID, "Screen->CreateItem") != SH::_NoError)
        return;
        
    additem(0, (get_bit(quest_rules, qr_NOITEMOFFSET) ? 1: 0), ID, ipBIGRANGE);
    
    if(items.Count() < 1)
    {
        ri->itemref = LONG_MAX;
        Z_scripterrlog("Couldn't create item \"%s\", screen item limit reached\n", q30_item_name(ID));
    }
    else
    {
        ri->itemref = items.spr(items.Count() - 1)->getUID();
        q30_script_made(items.spr(items.Count() - 1));
        Z_eventlog("Script created item \"%s\" with UID = %ld\n", q30_item_name(ID), ri->itemref);
    }
}

void do_createnpc(const bool v)
{
    const long ID = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkGuyID(ID, "Screen->CreateNPC") != SH::_NoError)
        return;
        
    //If we make a segmented enemy there'll be more than one sprite created
    word numcreated = addenemy(0, 0, ID, -10);
    
    if(numcreated == 0)
    {
        ri->guyref = LONG_MAX;
        Z_scripterrlog("Couldn't create NPC \"%s\", screen NPC limit reached\n", guy_string[ID]);
    }
    else
    {
        word index = guys.Count() - numcreated; //Get the main enemy, not a segment
        ri->guyref = guys.spr(index)->getUID();
        
        for(; index<guys.Count(); index++)
        {
            ((enemy*)guys.spr(index))->script_spawned=true;
            q30_script_made(guys.spr(index));
        }
            
        Z_eventlog("Script created NPC \"%s\" with UID = %ld\n", guy_string[ID], ri->guyref);
    }
}

///----------------------------------------------------------------------------------------------------//
//Drawing & Sound

void do_message(const bool v)
{
    const long ID = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkMessage(ID, "Screen->Message") != SH::_NoError)
        return;
        
    if(ID == 0)
    {
        dismissmsg();
        msgfont = zfont;
        blockpath = false;
        Link.finishedmsg();
    }
    else
        donewmsg(ID);
}

INLINE void set_drawing_command_args(const int j, const word numargs)
{
    for(int k = 1; k <= numargs; k++)
        script_drawing_commands[j][k] = SH::read_stack(SPR + (numargs - k));
}

// 2.55/3.0 (upstream's FFCore.skipscriptdraws): while a message freezes the game and
// qr_SCRIPTDRAWSFROZENMSG is off, scripts that still run queue no drawing. Never set for 2.53.
bool q30_skip_script_draws = false;

void do_drawing_command(const int script_command)
{
    if(q30_skip_script_draws)
        return;

    int j = script_drawing_commands.GetNext();
    
    if(j == -1)  //out of drawing command space
    {
        Z_scripterrlog("Max draw primitive limit reached\n");
        return;
    }
    
    script_drawing_commands[j][0] = script_command;
    script_drawing_commands[j][18] = zscriptDrawingRenderTarget->GetCurrentRenderTarget(); // no fixed bs.
    
    switch(script_command)
    {
    case RECTR:
        set_drawing_command_args(j, 12);
        break;
        
    case CIRCLER:
        set_drawing_command_args(j, 11);
        break;
        
    case ARCR:
        set_drawing_command_args(j, 14);
        break;
        
    case ELLIPSER:
        set_drawing_command_args(j, 12);
        break;
        
    case LINER:
        set_drawing_command_args(j, 11);
        break;
        
    case PUTPIXELR:
        set_drawing_command_args(j, 8);
        break;
        
    case DRAWTILER:
        set_drawing_command_args(j, 15);
        break;
        
    case DRAWCOMBOR:
        set_drawing_command_args(j, 16);
        break;
        
    case FASTTILER:
        set_drawing_command_args(j, 6);
        break;
        
    case FASTCOMBOR:
        set_drawing_command_args(j, 6);
        break;
        
    case DRAWCHARR:
        set_drawing_command_args(j, 10);
        break;
        
    case DRAWINTR:
        set_drawing_command_args(j, 11);
        break;
        
    case SPLINER:
        set_drawing_command_args(j, 11);
        break;
        
    case QUADR:
        set_drawing_command_args(j, 15);
        break;
        
    case TRIANGLER:
        set_drawing_command_args(j, 13);
        break;
        
    case BITMAPR:
        set_drawing_command_args(j, 12);
        break;
        
    case DRAWLAYERR:
        set_drawing_command_args(j, 8);
        break;
        
    case DRAWSCREENR:
        set_drawing_command_args(j, 6);
        break;
        
    case QUAD3DR:
    {
        std::vector<long> *v = script_drawing_commands.GetVector();
        v->resize(26, 0);
        
        long* pos = &v->at(0);
        long* uv = &v->at(12);
        long* col = &v->at(20);
        long* size = &v->at(24);
        
        set_drawing_command_args(j, 8);
        ArrayH::getValues(zasm30_aptr(script_drawing_commands[j][2]), pos, 12);
        ArrayH::getValues(zasm30_aptr(script_drawing_commands[j][3]), uv, 8);
        ArrayH::getValues(zasm30_aptr(script_drawing_commands[j][4]), col, 4);
        ArrayH::getValues(zasm30_aptr(script_drawing_commands[j][5]), size, 2);
        
        script_drawing_commands[j].SetVector(v);
    }
    break;
    
    case TRIANGLE3DR:
    {
        std::vector<long> *v = script_drawing_commands.GetVector();
        v->resize(20, 0);
        
        long* pos = &v->at(0);
        long* uv = &v->at(9);
        long* col = &v->at(15);
        long* size = &v->at(18);
        
        set_drawing_command_args(j, 8);
        ArrayH::getValues(zasm30_aptr(script_drawing_commands[j][2]), pos, q30_active() ? 9 : 8);    // (2.53 left out the last z)
        ArrayH::getValues(zasm30_aptr(script_drawing_commands[j][3]), uv, 6);
        ArrayH::getValues(zasm30_aptr(script_drawing_commands[j][4]), col, 3);
        ArrayH::getValues(zasm30_aptr(script_drawing_commands[j][5]), size, 2);
        
        script_drawing_commands[j].SetVector(v);
    }
    break;
    
    case DRAWSTRINGR:
    {
        set_drawing_command_args(j, 9);
        // Unused
        //const int index = script_drawing_commands[j][19] = j;
        
        string *str = script_drawing_commands.GetString();
        ArrayH::getString(zasm30_aptr(script_drawing_commands[j][8]), *str);
        script_drawing_commands[j].SetString(str);
    }
    break;
    }

    zasm30_capture_draw_origin(j);  // 2.55/3.0 scripts only (does nothing for 2.53 quests)
}

void do_set_rendertarget(bool)
{
    int target = int(SH::read_stack(SPR) / 10000);
    zscriptDrawingRenderTarget->SetCurrentRenderTarget(target);
}

void do_sfx(const bool v)
{
    long ID = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkSFXID(ID, "Game->PlaySound") != SH::_NoError)
        return;
        
    sfx(ID);
}

void do_midi(bool v)
{
    long MIDI = SH::get_arg(sarg1, v) / 10000;
    
    if(MIDI == 0)
        music_stop();
    else
        jukebox(MIDI + (ZC_MIDI_COUNT - 1));
}

void do_enh_music(bool v)
{
    long arrayptr = zasm30_aptr(SH::get_arg(sarg1, v));
    long track = (SH::get_arg(sarg2, v) / 10000)-1;
    
    if(arrayptr == 0)
        music_stop();
    else // Pointer to a string..
    {
        string filename_str;
        char filename_char[256];
        bool ret;
        ArrayH::getString(arrayptr, filename_str, 256);
        strncpy(filename_char, filename_str.c_str(), 255);
        filename_char[255]='\0';

        // A 2.55/3.0 quest looks for the file the way upstream does (the quest's
        // "music" and "<quest>_music" folders too) and plays it at the enhanced
        // music volume. 2.53 quests keep the old exe-then-quest folder search.
        bool q30_active();
        bool q30_play_enhanced(const char *filename, int track);

        if(q30_active())
            ret=q30_play_enhanced(filename_char, track);
        else
            ret=try_zcmusic(filename_char, track, -1000);

        set_register(sarg2, ret ? 10000 : 0);
    }
}

void do_get_enh_music_filename(const bool v)
{
    long ID = SH::get_arg(sarg1, v) / 10000;
    long arrayptr = zasm30_aptr(get_register(sarg2));
    
    if(BC::checkDMapID(ID, "Game->GetDMapMusicFilename") != SH::_NoError)
        return;
        
    if(ArrayH::setArray(arrayptr, string(DMaps[ID].tmusic)) == SH::_Overflow)
        Z_scripterrlog("Array supplied to 'Game->GetDMapMusicFilename' not large enough\n");
}

void do_get_enh_music_track(const bool v)
{
    long ID = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkDMapID(ID, "Game->GetDMapMusicTrack") != SH::_NoError)
        return;
        
    set_register(sarg1, (DMaps[ID].tmusictrack+1)*10000);
}

void do_set_dmap_enh_music(const bool v)
{
    long ID   = SH::read_stack(SPR + 2) / 10000;
    long arrayptr = zasm30_aptr(SH::read_stack(SPR + 1));
    long track = (SH::read_stack(SPR + 0) / 10000)-1;
    string filename_str;
    
    if(BC::checkDMapID(ID, "Game->SetDMapEnhancedMusic") != SH::_NoError)
        return;
        
        
    ArrayH::getString(arrayptr, filename_str, 56);
    strncpy(DMaps[ID].tmusic, filename_str.c_str(), 55);
    DMaps[ID].tmusic[55]='\0';
    DMaps[ID].tmusictrack=track;
}

///----------------------------------------------------------------------------------------------------//
//Tracing

void TraceScriptIDs()
{
	switch(curScriptType)
	{
		case SCRIPT_GLOBAL:
		    al_trace("Global script %u (%s): ", curScriptNum+1, globalmap[curScriptNum].second.c_str());
			#ifdef _WIN32
			if ( zscript_debugger ) {zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_GREEN | CConsoleLoggerEx::COLOR_INTENSITY | 
				CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"Global script %u (%s): ", 
				curScriptNum+1, globalmap[curScriptNum].second.c_str()); }
			#endif
		    break;
		    
		case SCRIPT_FFC:
		    al_trace("FFC script %u (%s): ", curScriptNum, ffcmap[curScriptNum-1].second.c_str());
		    
			#ifdef _WIN32
			if ( zscript_debugger ) {zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_GREEN | CConsoleLoggerEx::COLOR_INTENSITY | 
				CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"FFC script %u (%s): ", curScriptNum, ffcmap[curScriptNum-1].second.c_str());}
			#endif
		break;
		    
		case SCRIPT_ITEM:
		    al_trace("Item script %u (%s): ", curScriptNum, itemmap[curScriptNum-1].second.c_str());
			#ifdef _WIN32
			if ( zscript_debugger ) {zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_GREEN | CConsoleLoggerEx::COLOR_INTENSITY | 
				CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"Item script %u (%s): ", curScriptNum, itemmap[curScriptNum-1].second.c_str());}
			#endif
		break;
		
	}
}



void do_trace(bool v)
{
    long temp = SH::get_arg(sarg1, v);
    
    char tmp[100];
    sprintf(tmp, (temp < 0 ? "%06d" : "%05d"), (int)temp);
    string s2(tmp);
    s2 = s2.substr(0, s2.size() - 4) + "." + s2.substr(s2.size() - 4, 4);
    TraceScriptIDs();
    al_trace("%s\n", s2.c_str());
    q30_script_printed(s2 + "\n", false);
    
    if(zconsole)
        printf("%s\n", s2.c_str());
    if ( zscript_debugger ) 
	{
		#ifdef _WIN32
		zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_WHITE | 
			CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"%s\n", s2.c_str());
		#endif
	}
}

void do_tracebool(const bool v)
{
    long temp = SH::get_arg(sarg1, v);
    TraceScriptIDs();
    al_trace("%s\n", temp ? "true": "false");
    q30_script_printed(temp ? "true\n" : "false\n", false);
    
    if(zconsole)
        printf("%s\n", temp ? "true": "false");
    if ( zscript_debugger ) 
	{
		#ifdef _WIN32
		zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_WHITE | 
			CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"%s\n", temp ? "true": "false");
		#endif
	}
}

void do_tracestring()
{
    long arrayptr = zasm30_aptr(get_register(sarg1));
    string str;
    ArrayH::getString(arrayptr, str, 512);
    TraceScriptIDs();
    al_trace("%s", str.c_str());
    q30_script_printed(str, false);
    
    if(zconsole)
        printf("%s", str.c_str());
    if ( zscript_debugger ) 
    {
	#ifdef _WIN32
	zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_WHITE | 
			CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"%s", str.c_str());

	#endif
    }
}

void do_tracenl()
{
    al_trace("\n");
    q30_script_printed("\n", false);
    
    if(zconsole)
        printf("\n");
    if ( zscript_debugger ) 
	{
		#ifdef _WIN32
		zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_WHITE | 
			CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"\n");
		#endif
	}
}

void do_cleartrace()
{
    zc_trace_clear();
}

string inttobase(word base, long x, word mindigits)
{
    static const char coeff[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    
    string s2;
    word digits = zc_max(mindigits - 1, word(floor(zc_log(double(x)) / zc_log(double(base)))));
    
    for(int i = digits; i >= 0; i--)
    {
        s2 += coeff[word(floor(x / zc_pow(double(base), i))) % base];
    }
    
    return s2;
}

void do_tracetobase()
{
    long x = SH::read_stack(SPR + 2) / 10000;
    unsigned long base = vbound(SH::read_stack(SPR + 1) / 10000, 2, 36);
    unsigned long mindigits = zc_max(1, SH::read_stack(SPR) / 10000);
    
    string s2 = x < 0 ? "-": "";
    
    switch(base)
    {
    case 8:
        s2 += '0';
        break;
        
    case 16:
        s2 += "0x";
        break;
    }
    
    s2 += inttobase(base, int(fabs(double(x))), mindigits);
    
    switch(base)
    {
    case 8:
    case 10:
    case 16:
        break;
        
    case 2:
        s2 += 'b';
        break;
        
    default:
        std::stringstream ss;
        ss << " (Base " << base << ')';
        s2 += ss.str();
        break;
    }
    TraceScriptIDs();
    al_trace("%s\n", s2.c_str());
    q30_script_printed(s2 + "\n", false);
    
    if(zconsole)
        printf("%s\n", s2.c_str());
    {
		#ifdef _WIN32
		zscript_coloured_console.cprintf((CConsoleLoggerEx::COLOR_WHITE | 
			CConsoleLoggerEx::COLOR_BACKGROUND_BLACK),"%s\n", s2.c_str());
		#endif
	}
}

///----------------------------------------------------------------------------------------------------//
//Array & string related

void do_arraysize()
{
    long arrayptr = zasm30_aptr(get_register(sarg1));

    // 2.55 and 3.0 put the size in EXP1 (a range for passes the array in INDEX); 2.53 in the argument
    if(zasm30_ffscript_version > 0)
        ri->d[2] = (long)(ArrayH::getSize(arrayptr) * 10000);
    else
        set_register(sarg1, (long)(ArrayH::getSize(arrayptr) * 10000));
}

void do_getsavename()
{
    long arrayptr = zasm30_aptr(get_register(sarg1));
    
    // ZC_TEST_NAME (test runs only): the name a 2.55/3.0 quest's scripts get, as upstream's test
    // replays name their save after the test its TestRunner script should run.
    static const char *test_name = getenv("ZC_TEST_NAME");

    if(test_name && q30_active())
    {
        if(ArrayH::setArray(arrayptr, string(test_name)) == SH::_Overflow)
            Z_scripterrlog("Array supplied to 'Game->GetSaveName' not large enough\n");

        return;
    }

    if(ArrayH::setArray(arrayptr, string(game->get_name())) == SH::_Overflow)
        Z_scripterrlog("Array supplied to 'Game->GetSaveName' not large enough\n");
}

void do_setsavename()
{
    long arrayptr = zasm30_aptr(get_register(sarg1));
    
    string str;
    ArrayH::getString(arrayptr, str);
    byte j;
    
    for(j = 0; str[j] != '\0'; j++)
    {
        if(j >= 8)
        {
            Z_scripterrlog("String supplied to 'Game->GetSaveName' too large\n");
            break;
        }
        
        game->get_name()[j] = str[j];
    }
    
    game->get_name()[j] = '\0';
}

void do_getmessage(const bool v)
{
    long ID = SH::get_arg(sarg1, v) / 10000;
    long arrayptr = zasm30_aptr(get_register(sarg2));
    
    if(BC::checkMessage(ID, "Game->GetMessage") != SH::_NoError)
        return;
        
    // (upstream: 3.0 grew the array here before every command did, 2.55 didn't)
    if(ArrayH::setArray(arrayptr, z30_msg_get(ID), q255_header_version[0] >= 3) == SH::_Overflow)
        Z_scripterrlog("Array supplied to 'Game->GetMessage' not large enough\n");
}

void do_getdmapname(const bool v)
{
    long ID = SH::get_arg(sarg1, v) / 10000;
    long arrayptr = zasm30_aptr(get_register(sarg2));
    
    if(BC::checkDMapID(ID, "Game->GetDMapName") != SH::_NoError)
        return;
        
    if(ArrayH::setArray(arrayptr, string(DMaps[ID].name)) == SH::_Overflow)
        Z_scripterrlog("Array supplied to 'Game->GetDMapName' not large enough\n");
}

void do_getdmaptitle(const bool v)
{
    long ID = SH::get_arg(sarg1, v) / 10000;
    long arrayptr = zasm30_aptr(get_register(sarg2));
    
    if(BC::checkDMapID(ID, "Game->GetDMapTitle") != SH::_NoError)
        return;
        
    if(ArrayH::setArray(arrayptr, string(DMaps[ID].title), !q30_compat_rule(561)) == SH::_Overflow)   // qr_OLD_DMAP_INTRO_STRINGS
        Z_scripterrlog("Array supplied to 'Game->GetDMapTitle' not large enough\n");
}

void do_getdmapintro(const bool v)
{
    long ID = SH::get_arg(sarg1, v) / 10000;
    long arrayptr = zasm30_aptr(get_register(sarg2));
    
    if(BC::checkDMapID(ID, "Game->GetDMapIntro") != SH::_NoError)
        return;
        
    if(ArrayH::setArray(arrayptr, string(DMaps[ID].intro)) == SH::_Overflow)
        Z_scripterrlog("Array supplied to 'Game->GetDMapIntro' not large enough\n");
}

void do_getitemname()
{
    long arrayptr = zasm30_aptr(get_register(sarg1));
    
    if(ArrayH::setArray(arrayptr, q30_item_name(ri->idata)) == SH::_Overflow)    // (any item of a 2.55/3.0 quest)
        Z_scripterrlog("Array supplied to 'itemdata->GetName' not large enough\n");
}

void do_getnpcname()
{
    long arrayptr = zasm30_aptr(get_register(sarg1));
    
    if(GuyH::loadNPC(ri->guyref, "npc->GetName") != SH::_NoError)
        return;
        
    word ID = (GuyH::getNPC()->id & 0xFFF);
    
    if(ArrayH::setArray(arrayptr, guy_string[ID]) == SH::_Overflow)
        Z_scripterrlog("Array supplied to 'npc->GetName' not large enough\n");
}

void do_getffcscript()
{
    long arrayptr = zasm30_aptr(get_register(sarg1));
    string name;
    int num=-1;
    ArrayH::getString(arrayptr, name, 256); // What's the limit on name length?
    
    for(int i=0; i<512; i++)
    {
        if(strcmp(name.c_str(), ffcmap[i].second.c_str())==0)
        {
            num=i+1;
            break;
        }
    }
    
    set_register(sarg1, num * 10000);
}

///----------------------------------------------------------------------------------------------------//
//Tile Manipulation

void do_copytile(const bool v, const bool v2)
{
    long tile = SH::get_arg(sarg1, v) / 10000;
    long tile2 = SH::get_arg(sarg2, v2) / 10000;
    
    if(tile < 0 || tile >= NEWMAXTILES || tile2 < 0 || tile2 >= NEWMAXTILES)
        return;
    copy_tile(newtilebuf, tile, tile2, false);

    if(q30_active())    // 2.55/3.0: upstream's copy_tile carries the blank mark over (else a copy onto a blank tile never draws)
        blank_tile_table[tile2] = blank_tile_table[tile];
}

void do_swaptile(const bool v, const bool v2)
{
    long tile = SH::get_arg(sarg1, v) / 10000;
    long tile2 = SH::get_arg(sarg2, v2) / 10000;
    
    if(tile < 0 || tile >= NEWMAXTILES || tile2 < 0 || tile2 >= NEWMAXTILES)
        return;
    copy_tile(newtilebuf, tile, tile2, true);

    if(q30_active() && tile != tile2)   // 2.55/3.0: upstream's copy_tile swaps the blank marks too
    {
        const bool b = blank_tile_table[tile2];
        blank_tile_table[tile2] = blank_tile_table[tile];
        blank_tile_table[tile] = b;
    }
}

void do_overlaytile(const bool v, const bool v2)
{
    long tile = SH::get_arg(sarg1, v) / 10000;
    long tile2 = SH::get_arg(sarg2, v2) / 10000;
    
    if(BC::checkTile(tile, "OverlayTile") != SH::_NoError ||
            BC::checkTile(tile2, "OverlayTile") != SH::_NoError)
        return;
        
    //Could add an arg for the CSet or something instead of just passing 0, currently only 8-bit is supported
    overlay_tile(newtilebuf, tile, tile2, 0, false);
}

void do_fliprotatetile(const bool v, const bool v2)
{
    long tile = SH::get_arg(sarg1, v) / 10000;
    long tile2 = SH::get_arg(sarg2, v2) / 10000;
    
    if(BC::checkTile(tile, "FlipRotateTile") != SH::_NoError ||
            BC::checkTile(tile2, "FlipRotateTile") != SH::_NoError)
        return;
        
    //fliprotatetile
}

void do_settilepixel(const bool v)
{
    if(q30_active())    // 2.55/3.0: Graphics->SetTilePixel(tile, x, y, value), on the stack
    {
        const long tile = SH::read_stack(SPR + 3) / 10000;
        const int x = vbound(SH::read_stack(SPR + 2) / 10000, 0, 15), y = vbound(SH::read_stack(SPR + 1) / 10000, 0, 15);
        const long val = SH::read_stack(SPR) / 10000;

        if(BC::checkTile(tile, "Graphics->SetTilePixel()") != SH::_NoError)
            return;

        unpack_tile(newtilebuf, tile, 0, true);
        unpackbuf[y * 16 + x] = (byte)(newtilebuf[tile].format == tf4Bit ? val & 15 : val);
        pack_tile(newtilebuf, unpackbuf, tile);
        register_blank_tile(tile);      // (drawing skips a tile marked blank)
        return;
    }

    long tile = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkTile(tile, "SetTilePixel") != SH::_NoError)
        return;
        
    //settilepixel
}

void do_gettilepixel(const bool v)
{
    if(q30_active())    // 2.55/3.0: Graphics->GetTilePixel(tile, x, y, cset)
    {
        const long tile = SH::read_stack(SPR + 3) / 10000;
        const int x = vbound(SH::read_stack(SPR + 2) / 10000, 0, 15), y = vbound(SH::read_stack(SPR + 1) / 10000, 0, 15);
        const long cs = SH::read_stack(SPR) / 10000;

        if(BC::checkTile(tile, "Graphics->GetTilePixel()") != SH::_NoError)
            return;

        unpack_tile(newtilebuf, tile, 0, true);
        ri->d[2] = 10000 * (unpackbuf[y * 16 + x] + (newtilebuf[tile].format == tf8Bit ? 0 : cs * 16));
        return;
    }

    long tile = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkTile(tile, "GetTilePixel") != SH::_NoError)
        return;
        
    //gettilepixel
}

void do_shifttile(const bool v, const bool v2)
{
    long tile = SH::get_arg(sarg1, v) / 10000;
    long tile2 = SH::get_arg(sarg2, v2) / 10000;
    
    if(BC::checkTile(tile, "ShiftTile") != SH::_NoError ||
            BC::checkTile(tile2, "ShiftTile") != SH::_NoError)
        return;
        
    //shifttile
}

void do_cleartile(const bool v)
{
    long tile = SH::get_arg(sarg1, v) / 10000;
    
    if(BC::checkTile(tile, "ClearTile") != SH::_NoError)
        return;
        
    reset_tile(newtilebuf, tile, newtilebuf[tile].format);

    if(q30_active())
    {
        register_blank_tile(tile);
        unpack_tile(newtilebuf, tile, 0, true);     // the cached copy follows
    }
}

void do_combotile(const bool v)
{
    long combo = SH::get_arg(sarg2, v) / 10000;
    
    if(BC::checkCombo(combo, "Game->ComboTile") != SH::_NoError)
        return;
        
    set_register(sarg1, combobuf[combo].tile * 10000);
}


///----------------------------------------------------------------------------------------------------//
//                                       Run the script                                                //
///----------------------------------------------------------------------------------------------------//

// Let's do this
// 2.55's Game->GetRTC(): year, month, day of month, day of week, hour, minute,
// second, day of year, daylight saving.
static long zasm255_clock(long type)
{
    time_t now = zc_session_time(time(NULL));
    struct tm *t = localtime(&now);

    if(!t)
        return -1;

    switch(type)
    {
    case 0: return t->tm_year + 1900;
    case 1: return t->tm_mon + 1;
    case 2: return t->tm_mday;
    case 3: return t->tm_wday;
    case 4: return t->tm_hour;
    case 5: return t->tm_min;
    case 6: return t->tm_sec;
    case 7: return t->tm_yday;
    case 8: return t->tm_isdst;
    }

    return -1;
}

// 2.55's sprintf. The arguments sit on the stack, the first one deepest.
static string zasm255_format(const string &format, long num_args)
{
    std::vector<long> args;

    for(long next = 0; next < num_args; ++next)
        args.push_back(SH::read_stack(SPR + num_args - 1 - next));

    return z30_printf_text(format, args);
}

static void zasm255_sprintf(long num_args)
{
    const long dest = zasm30_aptr(SH::read_stack(SPR + num_args + 1));
    string format;
    ArrayH::getString(zasm30_aptr(SH::read_stack(SPR + num_args)), format, 4096);
    const string output = zasm255_format(format, num_args);

    if(ArrayH::setArray(dest, output, true) == SH::_Overflow)
    {
        string kept;
        ArrayH::getString(dest, kept, 4096);
        ri->d[2] = (long)kept.size() * 10000L;
    }
    else
        ri->d[2] = (long)output.size() * 10000L;
}

// 3.0 scripts create arrays and class objects freely and never free them: upstream counts
// references. This engine finds the live ones when it needs room, by following every value
// that could be a heap array pointer or an object id: what running scripts hold, the globals,
// sprites' Misc[] and the engine's other script storage, and from there every array and object
// those reach. Whatever that leaves is freed. A false match only keeps an array a little
// longer. Only arrays and objects a 3.0 script made are ever freed here.
static std::vector<bool> zasm30_obj_marked;
static long zasm30_allocs_since_collect = 0;
static bool zasm30_mark_bitmap(long v);     // q30_scripts_cmds.h: bitmaps a script made
static void zasm30_stacks_unreached_held(std::vector<long> &held);  // q30_scripts_cmds.h
static byte z30_object_type_arg(long v);    // q30_scripts_cmds.h
static long zasm30_frame_owner();
static void zasm30_own_object(Zasm30Object *o, byte own, long owner);
static void zasm30_sweep_bitmaps(bool sweep);
static bool zasm30_mark_handle(long v);     // q30_scripts_cmds.h: files, directories, stacks
static void zasm30_sweep_handles(bool sweep);

static bool zasm30_mark_exactly = false;    // zasm30_collect_mark: by what is counted alone (below)

// `work` gets each newly reached array slot, and each object as -(index + 1).
static void zasm30_mark(long v, std::vector<long> &work)
{
    if(zasm30_mark_exactly)
        return;

    const long n = zasm30_object_index(v);

    if(n >= 0 && n < (long)zasm30_obj_marked.size())
    {

        if(zasm30_objects[n].live && !zasm30_obj_marked[n])
        {
            zasm30_obj_marked[n] = true;
            work.push_back(-(n + 1));
        }

        return;
    }

    if(zasm30_mark_bitmap(v) || zasm30_mark_handle(v))
        return;

    long p;

    if(zasm30_gc_arrays())          // (version 28 on: array ids, q30_scripts_arrays.h)
    {
        if(v <= 0 || (p = zasm30_aptr(v)) <= 0)      // (an internal array's proxy is below 0)
            return;
    }
    else
    {
        if(v <= 0 || v % 10000)
            return;

        p = v / 10000;
    }

    if(!(p < MAX_ZCARRAY_SIZE || zasm30_heap_slot(p)) || zasm30_gc_marked[p] || !zasm30_array_live(p))
        return;

    zasm30_gc_marked[p] = true;
    work.push_back(p);
}

// ---- class destructors (upstream's run_destructor and scr_func_exec) -----------------------------
// ~MyClass() runs once, as its object goes: with a stack and variables of its own, inside whatever
// script is running, as the script that made the object would run it. It can't wait: a Waitframe()
// there does nothing.
struct Zasm30DestructorRun
{
    long id;
    refInfo ri;
    Zasm30Frame frame;
    const ffscript *code;
    int type, script;
    // a function the debugger calls runs the same way:
    bool call, waited, returned;
    int slices;
    long this_reg, this_value;

    Zasm30DestructorRun() : id(0), code(NULL), type(0), script(0), call(false), waited(false), returned(false), slices(0), this_reg(0), this_value(0) {}
};

static std::map<long, byte> zasm30_global_types;    // the global variables that hold objects (MARK_TYPE_REG)
static std::vector<Zasm30DestructorRun *> zasm30_destructor_runs;   // those running now, the innermost last
static Zasm30DestructorRun *zasm30_destructor_next = NULL;          // run_script: run this one

// ZCLASS_CONSTRUCT's D2 names the first command after the class's STARTDESTRUCTOR (0: it has none).
static void zasm30_set_destructor(long id, long start, dword commands, byte type, word script, long index)
{
    Zasm30Object *o = zasm30_object(id);

    if(!o)
        return;

    // quests from before counting (ZScript version 25): the script that makes an object owns it
    if(zasm30_zscript_version < 25)
        zasm30_own_object(o, Z30_OWN_SCRIPT, zasm30_frame_owner());

    if(start <= 0 || (commands && (dword)start >= commands) || curscript[start - 1].command != Z30C_STARTDESTRUCTOR)
        return;

    o->destructor = (dword)start;
    o->code = curscript;
    o->script_type = type;
    o->script = script;
    o->script_index = index;
    zasm30_exact = zasm30_gc_arrays();
}

static bool zasm30_run_destructor(long id)
{
    Zasm30Object *o = zasm30_object(id);

    if(!o || !o->destructor || Quit == qRESET || Quit == qEXIT || zasm30_destructor_runs.size() >= 256)
        return false;

    Zasm30DestructorRun *run = new Zasm30DestructorRun();
    run->id = id;
    run->ri.Clear();
    run->ri.pc = o->destructor;
    run->frame.thiskey = id;
    run->frame.wstack.resize(ZASM30_STACK_SIZE, 0);
    run->frame.sp = ZASM30_STACK_SIZE;
    run->code = o->code;
    o->destructor = 0;      // (once, whatever comes of it)

    const byte type = o->script_type;
    const word script = o->script;
    const byte index = (byte)o->script_index;
    const bool dropping = zasm30_dropping;
    run->type = type;
    run->script = script;

    zasm30_ref_bump(id, 1);
    zasm30_destructor_runs.push_back(run);
    zasm30_dropping = false;        // (what goes while it runs goes at once)
    zasm30_destructor_next = run;
    run_script(type, script, index);
    zasm30_destructor_next = NULL;
    zasm30_dropping = dropping;
    zasm30_release_frame(run->frame);
    zasm30_destructor_runs.pop_back();
    zasm30_ref_bump(id, -1);
    delete run;
    return true;
}

// ---- who owns a class object (upstream's own_script_object; version 28 on the owner's reference counts)
static long zasm30_frame_owner()
{
    Zasm30Frame &f = zasm30_frame();

    if(!f.owner)
        f.owner = ++zasm30_owner_next;

    return f.owner;
}

static void zasm30_own_object(Zasm30Object *o, byte own, long owner)
{
    const long id = o->id;
    const bool was = o->own == Z30_OWN_SPRITE || o->own == Z30_OWN_SCRIPT, now = own == Z30_OWN_SPRITE || own == Z30_OWN_SCRIPT;
    o->own = own;
    o->owner = owner;

    if(now && !was)
        zasm30_ref_inc(id);
    else if(was && !now)
        zasm30_ref_dec(id);
}

// Its owner is gone.
static void zasm30_object_disowned(long id)
{
    Zasm30Object *o = zasm30_object(id);

    if(!o)
        return;

    if(zasm30_zscript_version >= 25)        // (25 to 27: the collector finds whether anything still refers to it)
    {
        zasm30_own_object(o, Z30_OWN_NONE, 0);
        return;
    }

    // before that it goes with its owner, and its member arrays with it
    zasm30_run_destructor(id);

    if((o = zasm30_object(id)) != NULL)
    {
        std::vector<long> arrays(o->data.begin() + o->nvars, o->data.end());

        for(size_t n = 0; n < arrays.size(); ++n)
            if(zasm30_heap_slot(arrays[n] / 10000) && zasm30_array_live(arrays[n] / 10000))
                zasm30_free_array(arrays[n] / 10000);

        zasm30_erase(id);
    }
}

static void zasm30_owner_gone(byte own, long owner)
{
    std::vector<long> ids;

    for(size_t n = 0; n < zasm30_objects.size(); ++n)
        if(zasm30_objects[n].live && zasm30_objects[n].own == own && zasm30_objects[n].owner == owner)
            ids.push_back(zasm30_objects[n].id);

    for(size_t n = 0; n < ids.size(); ++n)
        zasm30_object_disowned(ids[n]);
}

static void zasm30_script_objects_end(long owner)
{
    zasm30_owner_gone(Z30_OWN_SCRIPT, owner);
}

// ---- a variable that holds an object (SET_OBJECT, MARK_TYPE_REG) ----------------------------------
static void zasm30_mark_type_reg(long arg, long type)
{
    if(arg >= GD(0) && arg <= GD(ZASM30_GD_LAST))
        zasm30_global_types[arg - GD(0)] = (byte)type;
    else if(!zasm30_gc_arrays())
        return;
    else if(arg >= ZASM30_INST_VARS && arg < ZASM30_INST_VARS + 256)
    {
        if(type)
            zasm30_frame().instpos.insert(arg - ZASM30_INST_VARS);
        else
            zasm30_frame().instpos.erase(arg - ZASM30_INST_VARS);
    }
}

static void zasm30_set_object(long arg, long value, long type)
{
    if((arg >= GD(0) && arg <= GD(ZASM30_GD_LAST)) || (arg >= ZASM30_INST_VARS && arg < ZASM30_INST_VARS + 256))
    {
        const long old = get_register(arg);
        zasm30_ref_inc(value);
        set_register(arg, value);
        zasm30_ref_dec(old);
        return;
    }

    zasm30_store_type = z30_object_type_arg(type);
    set_register(arg, value);
    zasm30_store_type = 0;
}

// ---- marking by the counted references alone -------------------------------------------------------
// Once a quest has made an object with a destructor, what a collection frees must be what upstream's
// does (run_mark_and_sweep): it starts at what the engine and the scripts hold as objects, and goes
// on through what each object holds. A number that only looks like one keeps nothing.
static std::set<long> zasm30_exact_live;
static std::vector<long> zasm30_exact_work;

static void zasm30_exact_reach(long id)
{
    if(id && !zasm30_exact_live.count(id) && zasm30_obj_refcount(id) >= 0)
    {
        zasm30_exact_live.insert(id);
        zasm30_exact_work.push_back(id);
    }
}

static void zasm30_exact_reach_frame(const Zasm30Frame &f)
{
    for(std::set<long>::const_iterator it = f.objpos.begin(); it != f.objpos.end(); ++it)
        if(*it >= 0 && *it < (long)f.wstack.size())
            zasm30_exact_reach(f.wstack[*it]);

    for(std::set<long>::const_iterator it = f.instpos.begin(); it != f.instpos.end(); ++it)
        zasm30_exact_reach(f.inst[*it]);

    for(std::set<long>::const_iterator it = f.vargpos.begin(); it != f.vargpos.end(); ++it)
        if(*it < (long)f.vargs.size())
            zasm30_exact_reach(f.vargs[*it]);

    for(size_t s = 0; s < f.saved_vargs.size() && s < f.saved_vargpos.size(); ++s)
        for(std::set<long>::const_iterator it = f.saved_vargpos[s].begin(); it != f.saved_vargpos[s].end(); ++it)
            if(*it < (long)f.saved_vargs[s].size())
                zasm30_exact_reach(f.saved_vargs[s][*it]);
}

static void zasm30_owned_ids(std::vector<long> &ids);      // q30_scripts_live.h: what sprites own

static void zasm30_exact_roots()
{
    std::vector<long> ids;

    for(size_t n = 0; n < zasm30_objects.size(); ++n)
        if(zasm30_objects[n].live && zasm30_objects[n].own != Z30_OWN_NONE)
            zasm30_exact_reach(zasm30_objects[n].id);

    for(std::map<long, byte>::const_iterator it = zasm30_global_types.begin(); it != zasm30_global_types.end(); ++it)
        if(it->second)
            zasm30_exact_reach(get_register(GD(it->first)));

    for(std::map<long, byte>::const_iterator it = zasm30_slot_type.begin(); it != zasm30_slot_type.end(); ++it)
        if(!zasm30_heap_slot(it->first))        // (the global arrays)
            if(const ZScriptArray *a = zasm30_slot_array(it->first))
                for(dword n = 0; n < a->Size(); ++n)
                    if(zasm30_elem_type(it->first, it->second, (long)n))
                        zasm30_exact_reach((*a)[n]);

    for(Zasm30EngineSlots::const_iterator it = zasm30_engine_slots.begin(); it != zasm30_engine_slots.end(); ++it)
        zasm30_exact_reach(it->second.id);

    for(std::map<long, long>::const_iterator it = zasm30_script_owned.begin(); it != zasm30_script_owned.end(); ++it)
        zasm30_exact_reach(it->first);

    zasm30_owned_ids(ids);
    ids.insert(ids.end(), zasm30_pool.begin(), zasm30_pool.end());
    ids.insert(ids.end(), zasm30_drop_ids.begin(), zasm30_drop_ids.end());

    for(size_t n = 0; n < zasm30_destructor_runs.size(); ++n)
        ids.push_back(zasm30_destructor_runs[n]->id);

    for(size_t n = 0; n < ids.size(); ++n)
        zasm30_exact_reach(ids[n]);
}

// Follow them, then set the marks for all that was reached.
static void zasm30_exact_finish()
{
    std::vector<long> held;

    while(!zasm30_exact_work.empty())
    {
        const long id = zasm30_exact_work.back();
        zasm30_exact_work.pop_back();
        held.clear();
        zasm30_held(id, held);

        for(size_t n = 0; n < held.size(); ++n)
            zasm30_exact_reach(held[n]);
    }

    zasm30_mark_exactly = false;
    std::vector<long> work;

    for(std::set<long>::const_iterator it = zasm30_exact_live.begin(); it != zasm30_exact_live.end(); ++it)
        zasm30_mark(*it, work);

    zasm30_exact_live.clear();
}

static void zasm30_mark_script(const refInfo &r, const long *stack_base, const Zasm30Frame &frame, std::vector<long> &work)
{
    if(zasm30_mark_exactly)
    {
        zasm30_exact_reach_frame(frame);
        return;
    }

    for(int n = 0; n < 8 && !zasm30_mark_no_regs; ++n)
        zasm30_mark(r.d[n], work);

    for(int n = 0; n < 2 && !zasm30_mark_no_regs; ++n)
        zasm30_mark(r.a[n], work);

    if(!frame.wstack.empty() && zasm30_mark_no_regs)
    {
        // (only the slots typed as objects: a variable that left scope leaves its id behind)
        for(std::set<long>::const_iterator it = frame.objpos.begin(); it != frame.objpos.end(); ++it)
            if(*it >= 0 && *it < (long)frame.wstack.size())
                zasm30_mark(frame.wstack[*it], work);
    }
    else if(!frame.wstack.empty())
    {
        // (a script can leave its stack pointer anywhere: below the stack there is nothing to mark)
        for(long n = frame.sp < 0 ? 0 : frame.sp; n < ZASM30_STACK_SIZE && n < (long)frame.wstack.size(); ++n)
            zasm30_mark(frame.wstack[n], work);
    }
    else
    {
        for(int n = r.sp; stack_base && n < ZSCRIPT_STACK_ALLOC; ++n)
            zasm30_mark(stack_base[n], work);
    }

    for(int n = 0; n < 256 && !zasm30_mark_held; ++n)       // (an object one holds is counted: SET_OBJECT)
        zasm30_mark(frame.inst[n], work);

    for(size_t n = 0; n < frame.vargs.size(); ++n)
        zasm30_mark(frame.vargs[n], work);

    for(size_t s = 0; s < frame.saved_vargs.size(); ++s)
        for(size_t n = 0; n < frame.saved_vargs[s].size(); ++n)
            zasm30_mark(frame.saved_vargs[s][n], work);

    // a class function's `this`, and the objects (bitmaps...) its registers refer to
    zasm30_mark(frame.thiskey, work);
    zasm30_mark(frame.thiskey2, work);

    // (the file, directory and stack a script last used: only the running script's count, in
    // zasm30_collect; the others would keep a file open that nothing can reach)
    for(int n = 0; n < Z30REF_COUNT && !zasm30_mark_no_regs; ++n)
        if(n != Z30REF_FILE && n != Z30REF_DIRECTORY && n != Z30REF_STACK)
            zasm30_mark(frame.refs[n], work);
}

static void zasm30_mark_stacks(std::vector<long> &work);
static void zasm30_mark_engine(std::vector<long> &work);   // q30_scripts_cmds.h
static void zasm30_mark_region_states(std::vector<long> &work);    // q30_scripts_region.h
static long zasm30_own_sprite_uid(long type);              // q30_scripts_cmds.h

static void zasm30_collect_mark()
{
    memset(zasm30_gc_marked, 0, sizeof(zasm30_gc_marked));
    zasm30_obj_marked.assign(zasm30_objects.size(), false);
    zasm30_sweep_bitmaps(false);    // clears the marks
    zasm30_sweep_handles(false);
    std::vector<long> work;

    zasm30_mark_script(globalScriptData, global_stack, zasm30_frames[33], work);
    zasm30_mark_script(zasm30_screen_ri, zasm30_screen_stack, zasm30_frames[34], work);
    zasm30_mark_script(itemScriptData, item_stack, zasm30_frames[32], work);

    for(std::map<std::pair<int,long>, Zasm30Instance*>::iterator it = zasm30_instances.begin(); it != zasm30_instances.end(); ++it)
        zasm30_mark_script(it->second->ri, NULL, it->second->frame, work);

    // scripts that ended their own instance while a script was running (zasm30_retire_instance)
    for(size_t n = 0; n < zasm30_retired.size(); ++n)
        zasm30_mark_script(zasm30_retired[n]->ri, NULL, zasm30_retired[n]->frame, work);

    // destructors running now, and their objects
    for(size_t n = 0; n < zasm30_destructor_runs.size(); ++n)
    {
        zasm30_mark(zasm30_destructor_runs[n]->id, work);
        zasm30_mark_script(zasm30_destructor_runs[n]->ri, NULL, zasm30_destructor_runs[n]->frame, work);
    }

    for(int i = 0; i < tmpscr->ffc_count(); ++i)
    {
        if(tmpscr->ffscript[i])
            zasm30_mark_script(ffcScriptData[i], ffc_stack[i], zasm30_ffc_frame(i), work);

        for(int n = 0; n < 16; ++n)
            zasm30_mark(ffmisc[i][n], work);

        for(int n = 0; n < 8; ++n)
            zasm30_mark(tmpscr->initd[i][n], work);
    }

    // (zasm30_mark_held: the objects these hold are counted, SET_OBJECT)
    for(int n = 0; n < 256 && !zasm30_mark_held; ++n)
        zasm30_mark(game->global_d[n], work);

    for(int n = 0; n < ZASM30_GD_LAST - 255 && !zasm30_mark_held; ++n)
        zasm30_mark(zasm30_extra_gd[n], work);

    // Objects of quests from before reference counting (ZScript version 25) live for good.
    // From then on only owned and global objects are roots; the rest live while reached.
    const bool counted = zasm30_zscript_version >= 25;

    for(size_t n = 0; n < zasm30_objects.size(); ++n)
        if(zasm30_objects[n].live && (!counted || zasm30_objects[n].own != Z30_OWN_NONE))
            zasm30_mark(zasm30_objects[n].id, work);

    if(zasm30_mark_held)
        zasm30_object_array_elements(0, &work);

    for(size_t n = 0; n < game->globalRAM.size() && !zasm30_mark_held; ++n)
        for(dword m = 0; m < game->globalRAM[n].Size(); ++m)
            zasm30_mark(game->globalRAM[n][m], work);

    // Screen->D[]
    for(int n = 0; n < MAXDMAPS * MAPSCRSNORMAL; ++n)
        for(int m = 0; m < 8; ++m)
            if(game->screen_d[n][m])
                zasm30_mark(game->screen_d[n][m], work);

    if(zasm30_cur_frame && !zasm30_mark_no_regs)    // the running script's file, directory and stack registers
    {
        zasm30_mark(zasm30_cur_frame->refs[Z30REF_FILE], work);
        zasm30_mark(zasm30_cur_frame->refs[Z30REF_DIRECTORY], work);
        zasm30_mark(zasm30_cur_frame->refs[Z30REF_STACK], work);
    }

    zasm30_mark_stacks(work);
    zasm30_mark_engine(work);
    zasm30_mark_region_states(work);    // the scripts of a scrolling region's other screens

    if(zasm30_mark_exactly)
    {
        zasm30_exact_roots();
        zasm30_exact_finish();
        return;
    }

    while(!work.empty())
    {
        long p = work.back();
        work.pop_back();

        if(zasm30_mark_held && (p < 0 || !zasm30_object_arrays.count(p)))
            continue;       // (an object's typed fields and its arrays are counted)

        if(p < 0)
        {
            const std::vector<long> &data = zasm30_objects[-p - 1].data;

            for(size_t m = 0; m < data.size(); ++m)
                zasm30_mark(data[m], work);

            continue;
        }

        ZScriptArray &a = localRAM[p];

        for(dword m = 0; m < a.Size(); ++m)
            zasm30_mark(a[m], work);
    }
}

static bool zasm30_handle_marked(long id);     // q30_scripts_cmds.h
static void zasm30_unreached_let_go();         // (below)

// Did the last mark reach this object? (zasm30_free_dead)
static bool zasm30_reached(long id)
{
    if(const long p = zasm30_counted_slot(id))
        return zasm30_gc_marked[p];

    const long n = zasm30_object_index(id);

    if(n >= 0)
        return n < (long)zasm30_obj_marked.size() && zasm30_obj_marked[n];

    return zasm30_handle_marked(id);
}

// What nothing reaches, destructors first: they can change what is reached, so that is found again
// after them (upstream's run_gc).
static void zasm30_collect()
{
    const bool counted = zasm30_zscript_version >= 25;
    std::vector<long> parked;
    const bool outer = !zasm30_ids_parked;

    if(outer)       // (an id freed on the way must not name something new before the end)
        zasm30_ids_parked = &parked;

    zasm30_mark_exactly = zasm30_exact;
    zasm30_collect_mark();

    if(counted)
    {
        std::vector<long> ids;

        for(std::map<long, long>::const_iterator it = zasm30_object_ids.begin(); it != zasm30_object_ids.end(); ++it)
            if(zasm30_objects[it->second].live && !zasm30_obj_marked[it->second] && zasm30_objects[it->second].destructor)
                ids.push_back(it->first);

        bool ran = false;

        for(size_t n = 0; n < ids.size(); ++n)
            if(zasm30_run_destructor(ids[n]))
                ran = true;

        if(ran)
        {
            zasm30_mark_exactly = zasm30_exact;
            zasm30_collect_mark();
        }
    }

    if(zasm30_gc_arrays())
        zasm30_unreached_let_go();

    for(long p = 1; p < Z30_LOCALRAM_SIZE; ++p)
    {
        if(p == MAX_ZCARRAY_SIZE)
            p = Z30_HEAP_FIRST;

        if(zasm30_gc_array[p] && !zasm30_gc_marked[p] && zasm30_array_live(p))
            zasm30_free_array(p);
    }

    for(size_t n = 0; n < zasm30_objects.size(); ++n)
    {
        Zasm30Object &o = zasm30_objects[n];

        // (one a destructor made just now has its own to run first: next time)
        if(o.live && !zasm30_obj_marked[n] && !(counted && o.destructor))
        {
            const long id = o.id;
            o = Zasm30Object();
            zasm30_free_objects.push_back((long)n);
            zasm30_object_ids.erase(id);
            if(id != Z30_OBJECT_BASE + (long)n)
                zasm30_object_id_free(id);
        }
    }

    // From version 25 a bitmap nothing refers to goes too, as upstream's reference counting
    // frees it (ParallaxLayer makes two for every layer of every screen it shows).
    zasm30_sweep_bitmaps(counted);
    zasm30_sweep_handles(counted);
    zasm30_allocs_since_collect = 0;

    if(outer)
    {
        zasm30_ids_parked = NULL;

        for(size_t n = 0; n < parked.size() && zasm30_id_freelist.size() < 10000; ++n)
            zasm30_id_freelist.push_back(parked[n]);
    }
}

// What nothing reached is about to go: what it holds and something still reaches has a reference less.
static void zasm30_unreached_let_go()
{
    std::vector<long> held;

    for(std::map<long, byte>::const_iterator it = zasm30_slot_type.begin(); it != zasm30_slot_type.end(); ++it)
        if(zasm30_heap_slot(it->first) && !zasm30_gc_marked[it->first] && zasm30_array_live(it->first))
            zasm30_held(zasm30_slot_aid[it->first], held);

    for(size_t n = 0; n < zasm30_objects.size(); ++n)
        if(zasm30_objects[n].live && !zasm30_obj_marked[n])
            zasm30_held(zasm30_objects[n].id, held);

    zasm30_stacks_unreached_held(held);

    for(size_t n = 0; n < held.size(); ++n)
        if(zasm30_obj_refcount(held[n]) > 0 && zasm30_reached(held[n]))
            zasm30_ref_bump(held[n], -1);
}

// Collects after every 1000 arrays or objects made. Only called at the start of a command that
// makes one, when nothing but the scripts' own registers and stacks holds a new one.
static void zasm30_collect_if_due()
{
    if(++zasm30_allocs_since_collect >= 1000)
        zasm30_collect();
}

// A new heap array, collecting once first if the heap is full; 0 if it stays full.
static long zasm30_new_array_or_collect(long size)
{
    long ptr = zasm30_new_array(size);

    if(!ptr && size >= 0)
    {
        zasm30_collect();
        ptr = zasm30_new_array(size);

        if(!ptr)
            Z_scripterrlog("%d local arrays already in use, no more can be allocated\n", Z30_LOCALRAM_SIZE - Z30_HEAP_FIRST);
    }

    return ptr;
}

// The third argument of a command that keeps it (q255_scripts.cpp's keeps_arg3); 0 if it has none.
static long zasm30_arg3(const ffscript *cmd)
{
    std::map<const ffscript *, Zasm30Literal>::const_iterator it = zasm30_literals.find(cmd);
    return it == zasm30_literals.end() || it->second.vec.empty() ? 0 : it->second.vec[0];
}

// ALLOCATEMEMR/V from a 3.0 script: a heap array, which only the collector frees. From ZScript
// version 28 (upstream's gc_arrays) an empty array is valid.
static void zasm30_allocate(bool v)
{
    const long size = SH::get_arg(sarg2, v) / 10000;

    zasm30_collect_if_due();

    if(size < 0 || (size == 0 && zasm30_zscript_version < 28))
    {
        Z_scripterrlog("Array initialized to invalid size of %d\n", size);
        set_register(sarg1, 0);
        return;
    }

    set_register(sarg1, zasm30_new_array_or_collect(size));
}

// ALLOCATEMEMR/V from a 3.0 quest's script compiled before ZScript version 28 (upstream's
// allocatemem_old): a local array in the slots below MAX_ZCARRAY_SIZE, the lowest free one, as
// upstream's localRAM, owned by the running script (freed by DEALLOCATEMEMR or its end) and never
// collected. Its pointer is a small number then, as upstream's: ghost.zh keeps one or'ed with
// 65536 in an enemy's Misc[], which a heap slot's pointer (100000 up) did not survive.
static void zasm30_allocate_old(bool v, byte ffc)
{
    const long size = SH::get_arg(sarg2, v) / 10000;

    if(size <= 0)
    {
        Z_scripterrlog("Array initialized to invalid size of %d\n", size);
        set_register(sarg1, 0);
        return;
    }

    do_allocatemem(v, true, ffc);

    const long p = get_register(sarg1) / 10000;

    if(p > 0 && p < MAX_ZCARRAY_SIZE)
        zasm30_array_inst[p] = zasm30_cur_inst;
}

// ZCLASS_CONSTRUCT: a new object of `layout[0]` fields, then one heap array per further entry
// of the layout (its member arrays, of those sizes). Returns its id.
static long zasm30_construct(const std::vector<long> &layout)
{
    zasm30_collect_if_due();

    long n;

    if(!zasm30_free_objects.empty())
    {
        n = zasm30_free_objects.front();
        zasm30_free_objects.pop_front();
    }
    else
    {
        n = (long)zasm30_objects.size();
        zasm30_objects.push_back(Zasm30Object());
    }

    // (the object's id comes before its member arrays', as upstream's do_constructclass)
    const long id = zasm30_gc_arrays() ? zasm30_object_id_new() : Z30_OBJECT_BASE + n;

    if(!id)
    {
        zasm30_free_objects.push_front(n);
        return 0;
    }

    {
        Zasm30Object &o = zasm30_objects[n];
        o = Zasm30Object();
        o.live = true;
        o.id = id;
        zasm30_object_ids[id] = n;
        o.own = Z30_OWN_GLOBAL;     // nothing holds it yet: a collection for its arrays must keep it
        o.data.assign((size_t)vbound(layout[0], 0, 214748), 0);
        o.nvars = (long)o.data.size();
    }

    // version 28 on: one reference, in the autorelease pool; the object holds its member arrays
    zasm30_obj_new(id);

    for(size_t k = 1; k < layout.size(); ++k)
    {
        const long a = zasm30_new_array_or_collect(layout[k]);
        zasm30_objects[n].data.push_back(a);
        zasm30_ref_inc(a);
    }

    zasm30_objects[n].own = Z30_OWN_NONE;
    return id;
}

// A sprite that owned objects (sprite->OwnObject) is gone: they live on only while reached.
void zasm30_sprite_released(long uid)
{
    zasm30_engine_sprite_gone(uid);

    if(!zasm30_objects.empty())
        zasm30_owner_gone(Z30_OWN_SPRITE, uid);
}

static void zasm30_resize_array(ZScriptArray &a, long size)
{
    std::vector<long> keep;

    for(dword n = 0; n < a.Size(); ++n)
        keep.push_back(a[n]);

    a.Resize(size);

    for(long n = 0; n < size; ++n)
        a[n] = n < (long)keep.size() ? keep[n] : 0;

    // a local array shrunk to nothing stays allocated (3.0 keeps empty arrays valid)
    if(&a >= &localRAM[1] && &a < &localRAM[0] + Z30_LOCALRAM_SIZE)
        zasm30_empty_array[&a - &localRAM[0]] = size == 0;
}

// A script that runs on without a Waitframe freezes the game for good: nothing else runs
// until it waits. (DragonDream's FFC script 24 loops without waiting while Link can't walk
// where it wants him to.) After 30 million commands, a script that comes back next frame
// is paused there instead, and from then on that script gets 100000 commands a frame.
// Scripts that run only once (the init, end and continue global scripts, item scripts
// without a slot of their own) are left alone: a pause would end them. `slices` counts
// blocks of 100000 commands. Only games that would otherwise hang are affected.
//
// runaway_scripts: each script that was paused, with the code it was running then (a
// quest loaded later has its own scripts under the same numbers).
static std::map<int, const ffscript *> runaway_scripts;

static bool script_runs_away(int slices, byte type, word script)
{
    const int key = (type << 16) | script;
    std::map<int, const ffscript *>::const_iterator it = runaway_scripts.find(key);
    const bool known = it != runaway_scripts.end() && it->second == curscript;

    if(slices < (known ? 1 : 300))
        return false;

    if(!(type == SCRIPT_FFC || type == SCRIPT_SCREEN || zasm30_cur_inst != NULL ||
         (type == SCRIPT_GLOBAL && script == GLOBAL_SCRIPT_GAME)))
        return false;

    if(!known)
    {
        runaway_scripts[key] = curscript;
        const char *kind = type == SCRIPT_FFC ? "FFC" : type == SCRIPT_GLOBAL ? "Global" : type == SCRIPT_SCREEN ? "Screen" : NULL;

        if(kind)
            al_trace("%s script %d ran 30 million commands without waiting: it is paused until the next frame whenever it runs on\n", kind, script);
        else
            al_trace("Script %d (type %d) ran 30 million commands without waiting: it is paused until the next frame whenever it runs on\n", script, type);
    }

    return true;
}

int run_script(const byte type, const word script, const byte i)
{
    Zasm30RunDepth run_depth;

    // A script can run inside another script's command (a generic script an event wakes, a frozen
    // generic script, whatever else the command sets off). The outer script goes on afterwards,
    // so what it was running with is put back: left alone, it went on with this script's
    // registers, stack and stack pointer. A top-level run leaves its state behind as before, and
    // 2.53 quests are left alone.
    struct Zasm30NestedRun
    {
        bool on;
        refInfo *s_ri;
        ffscript *s_script;
        long (*s_stack)[ZSCRIPT_STACK_ALLOC];
        Zasm30Frame *s_frame;
        Zasm30Instance *s_inst;
        long *s_sp;
        long s_limit, s_arg1, s_arg2, s_cmp1, s_cmp2;
        bool s_fault;
        byte s_type;
        word s_num;
        long s_pc;

        Zasm30NestedRun() : on((zasm30_run_depth > 1 || zasm30_destructor_next) && zasm30_ffscript_version != 0)
        {
            if(!on)
                return;

            s_ri = ri;
            s_script = curscript;
            s_stack = stack;
            s_frame = zasm30_cur_frame;
            s_inst = zasm30_cur_inst;
            s_sp = zasm30_wide_sp;
            s_limit = zasm30_stack_limit;
            s_arg1 = sarg1;
            s_arg2 = sarg2;
            s_cmp1 = zasm30_cmp_op1;
            s_cmp2 = zasm30_cmp_op2;
            s_fault = zasm30_stack_fault;
            s_type = curScriptType;
            s_num = curScriptNum;
            s_pc = zasm30_dbg_pc;
            ZdbgOuter outer;
            outer.ri = zasm30_run_depth > 1 ? ri : NULL;
            outer.frame = zasm30_cur_frame;
            outer.pc = zasm30_dbg_pc;
            outer.type = curScriptType;
            outer.script = curScriptNum;
            zdbg_outer.push_back(outer);
        }

        ~Zasm30NestedRun()
        {
            if(!on)
                return;

            ri = s_ri;
            curscript = s_script;
            stack = s_stack;
            zasm30_cur_frame = s_frame;
            zasm30_cur_inst = s_inst;
            zasm30_wide_sp = s_sp;
            zasm30_stack_limit = s_limit;
            sarg1 = s_arg1;
            sarg2 = s_arg2;
            zasm30_cmp_op1 = s_cmp1;
            zasm30_cmp_op2 = s_cmp2;
            zasm30_stack_fault = s_fault;
            curScriptType = s_type;
            curScriptNum = s_num;
            zasm30_dbg_pc = s_pc;
            zdbg_outer.pop_back();
        }
    } nested_run;

    if(Quit==qRESET || Quit==qEXIT) // In case an earlier script hung
        return 1;

    curScriptType=type;
    curScriptNum=script;
    numInstructions=0;
    const bool collecting = zasm30_collecting;
    zasm30_collecting = false;
#ifdef _SCRIPT_COUNTER
    dword script_timer[NUMCOMMANDS];
    dword script_execount[NUMCOMMANDS];
    
    for(int j = 0; j < NUMCOMMANDS; j++)
    {
        script_timer[j]=0;
        script_execount[j]=0;
    }
    
    dword start_time, end_time;
    
    script_counter = 0;
#endif
    
    zasm30_cur_inst = NULL;

    // A class's destructor, with a state of its own (zasm30_run_destructor).
    Zasm30DestructorRun *const destructor = zasm30_destructor_next;
    zasm30_destructor_next = NULL;

    if(destructor)
    {
        ri = &destructor->ri;
        zasm30_cur_frame = &destructor->frame;
        curscript = const_cast<ffscript *>(destructor->code);
    }
    else switch(type)
    {
    case SCRIPT_FFC:
    {
        // A newer quest's screens can name any script number, which isn't checked as the quest
        // loads: nothing runs for one outside the script list (upstream 2.55.18).
        if(zasm30_ffscript_version && script >= NUMSCRIPTFFC)
            return 0;

        ri = &(ffcScriptData[i]);
        zasm30_cur_frame = &zasm30_ffc_frame(i);

        curscript = ffscripts[script];
        stack = &(ffc_stack[i]);
        
        if(!tmpscr->initialized[i])
        {
            if(q30_active())    // (from its start again: mapdata->FFCRunning[] set off)
            {
                ri->Clear();
                *zasm30_cur_frame = Zasm30Frame();
                tmpscr->initialized[i] = true;  // (as it starts, in the Waitdraw pass too, as upstream)
            }

            memcpy(ri->d, tmpscr->initd[i], 8 * sizeof(long));
            memcpy(ri->a, tmpscr->inita[i], 2 * sizeof(long));

            if(zasm30_trace_on)     // diagnostics (newer quests): which FFC starts, with what
                al_trace("q30: ffc %d script %d starts at %ld,%ld with InitD %ld %ld %ld %ld %ld %ld %ld %ld\n", (int)i, (int)script,
                         (long)(tmpscr->ffx[i] / 10000), (long)(tmpscr->ffy[i] / 10000), (long)ri->d[0], (long)ri->d[1], (long)ri->d[2],
                         (long)ri->d[3], (long)ri->d[4], (long)ri->d[5], (long)ri->d[6], (long)ri->d[7]);
        }
        
        ri->ffcref = i; //'this' pointer
    }
    break;
    
    case SCRIPT_ITEM:
    {
        // An item script that keeps running across frames has a slot of its own (quest rule 162).
        if(zasm30_item_slot_run)
        {
            zasm30_item_slot_run = false;

            if(!zasm30_prepare_type(type, script, zasm30_run_key))
                return 0;

            break;
        }

        ri = &itemScriptData;
        zasm30_cur_frame = &zasm30_frames[32];
        ri->Clear(); //Only runs for one frame so we just zero it out
        
        curscript = script < NUMSCRIPTITEM ? itemscripts[script] : NULL;
        stack = &item_stack;
        memset(stack, 0, sizeof(*stack)); //zero here too
        
        memcpy(ri->d, itemsbuf[i].initiald, 8 * sizeof(long));
        memcpy(ri->a, itemsbuf[i].initiala, 2 * sizeof(long));

        if(collecting && q30_active())      // (the pickup script has arguments of its own: upstream's collect_scrconfig)
            q30_collect_initd(i, ri->d);
        
        ri->idata = i; //'this' pointer
        
    }
    break;
    
    case SCRIPT_GLOBAL:
    {
        if(script >= NUMSCRIPTGLOBAL)
        {
            if(script >= Q30_GLOBAL_SLOTS || !q30_global_scripts[script])
                return 0;

            Zasm30Instance *in = zasm30_instance(SCRIPT_GLOBAL, script);
            if(!in->doscript)
                return 0;
            zasm30_cur_inst = in;
            zasm30_cur_frame = &in->frame;
            ri = &in->ri;
            curscript = q30_global_scripts[script];
            in->script = script;
            break;
        }

        ri = &globalScriptData;
        zasm30_cur_frame = &zasm30_frames[33];

        curscript = globalscripts[script];
        stack = &global_stack;
    }
    break;

    case SCRIPT_SCREEN:
    {
        if(script >= NUMSCRIPTSCREEN)   // (as for FFC scripts)
            return 0;

        ri = &zasm30_screen_ri;
        zasm30_cur_frame = &zasm30_frames[34];
        curscript = screenscripts[script];
        stack = &zasm30_screen_stack;
    }
    break;

    case SCRIPT_LINK:
    case SCRIPT_LWPN:
    case SCRIPT_EWPN:
    case SCRIPT_NPC:
    case SCRIPT_DMAP:
    case SCRIPT_ITEMSPRITE:
    case SCRIPT_ACTIVESUB:
    case SCRIPT_PASSIVESUB:
    case SCRIPT_COMBO:
    case SCRIPT_ONMAP:
    case SCRIPT_GENERIC:
    case SCRIPT_GENERICFROZEN:
    case SCRIPT_ENGINESUB:
    {
        if(!zasm30_prepare_type(type, script, zasm30_run_key))
            return 0;
    }
    break;
    
    default:
        al_trace("No other scripts are currently supported\n");
        return 1;
        break;
    }
    
    // A newer quest can name a script slot that holds nothing (an item's collect script past
    // the item scripts it has, say); there is nothing to run then.
    if(!curscript)
    {
        zasm30_log_once("run of a script slot with no script, type", type);
        return 0;
    }

    // Read once: a getenv on every script run took longer than many of the scripts.
    static const bool zasm30_trace_env = getenv("ZC_Q30_TRACE") != NULL;

    if(!zasm30_trace_on && zasm30_trace_env)
        zasm30_trace_on = true;

    // Every script from a 2.55 or 3.0 quest gets the deep stack: their code expects the stack
    // pointer to start at the top, where 2.53's starts at 0 and wraps. 2.53 quests never do.
    bool zasm30_wide = zasm30_cur_inst != NULL || zasm30_ffscript_version != 0;
    bool zasm30_first_run = false;

    if(curscript[0].command == ZASM30_ENTER)
    {
        const long start = curscript[0].arg1, inits = curscript[0].arg2;

        if(ri->pc == 0)
        {
            zasm30_begin(inits, zasm30_start_values(type, script, i, collecting));
            ri->pc = start;
            zasm30_first_run = true;
        }

        curscript = zasm30_stream;
        zasm30_wide = true;
    }
    else if(ri->pc == 0 && (zasm30_cur_inst ? !zasm30_cur_inst->initialized : zasm30_ffscript_version != 0))
    {
        // A script from a 2.55 quest: no stream, but the deep stack.
        zasm30_begin(-1);
        zasm30_first_run = true;
    }

    if(zasm30_cur_inst && !zasm30_cur_inst->initialized)
    {
        zasm30_cur_inst->initialized = true;
        zasm30_init_type(type, zasm30_cur_inst);
    }

    if(zasm30_first_run)    // a script starting draws from the default origin again
        zasm30_frame().draw_origin = zasm30_frame().draw_origin_target = 0;

    zasm30_setup_frame(destructor ? SCRIPT_GLOBAL : type);

    if(destructor && destructor->call && destructor->this_reg)
        set_register(destructor->this_reg, destructor->this_value);

    if(zasm30_first_run && zdbg_commands)
        zdbg_script_starts();

    // A 3.0 FFC script's `this` (instance variable 0, SCR0) is its FFC, set on every run as
    // upstream's set_script_this_ref does; it was left 0, which named FFC 1, so every script's
    // this->X, this->Flags[] and so on went to the screen's first FFC (Mystical Harps' KeyFFC
    // never hid the key it later drops, and its Red Koopas stood still). Scripts compiled before
    // version 26 name FFCs by index * 10000. (Not for 2.53 quests.)
    if(destructor)
        ;       // (its object is its `this`)
    else if(type == SCRIPT_FFC && zasm30_zscript_version >= 26)
        zasm30_ffc_this(i);
    else if(type == SCRIPT_FFC && zasm30_wide)
    {
        zasm30_frame().inst[0] = i * 10000L;
        q30_ffc_uid(tmpscr, i);     // (upstream's FFC script takes its sprite's uid as it starts)
    }

    if(zasm30_trace_on)
        zasm30_trace_run(type, script, (long)i);

    if(zasm30_wide)
    {
        Zasm30Frame &frame = zasm30_frame();

        if(frame.wstack.empty())
        {
            frame.wstack.resize(ZASM30_STACK_SIZE, 0);
            frame.sp = ZASM30_STACK_SIZE;
        }

        stack = (long(*)[ZSCRIPT_STACK_ALLOC])&frame.wstack[0];
        zasm30_wide_sp = &frame.sp;
        zasm30_stack_limit = ZASM30_STACK_SIZE;

        if(frame.waitframes > 0)
        {
            --frame.waitframes;
            zasm30_wide_sp = NULL;
            zasm30_stack_limit = ZSCRIPT_STACK_ALLOC;
            return 0;
        }
    }
    else
    {
        zasm30_wide_sp = NULL;
        zasm30_stack_limit = ZSCRIPT_STACK_ALLOC;
    }

    dword pc = ri->pc; //this is (marginally) quicker than dereferencing ri each time

    // Newer quests: the number of commands in this script (0: not known, as for every 2.53 quest).
    // A jump, a return or a start position from the quest file that leaves them ends the script
    // with an error; it used to run whatever memory was there as commands.
    const dword zasm30_pc_limit = !zasm30_ffscript_version ? 0
                                  : (dword)(curscript == zasm30_stream ? zasm30_stream_len : q30_script_length(curscript));

    if(zasm30_pc_limit && pc >= zasm30_pc_limit)
    {
        Z_scripterrlog("A script's position (%ld) is outside the script, which has %ld commands; stopping it.\n",
                       (long)(int32_t)pc, (long)zasm30_pc_limit);
        pc = zasm30_pc_limit - 1;   // the end marker
    }

    word scommand = curscript[pc].command;
    sarg1 = curscript[pc].arg1;
    sarg2 = curscript[pc].arg2;
    zasm30_skip_waitdraw(type, scommand, pc);
    
    
#ifdef _FFDISSASSEMBLY
    
    if(scommand != 0xFFFF)
    {
#ifdef _FFONESCRIPTDISSASSEMBLY
        zc_trace_clear();
#endif
        
        switch(type)
        {
        case SCRIPT_FFC:
            al_trace("\nStart of FFC script %i processing on FFC %i:\n", script, i);
            break;
            
        case SCRIPT_ITEM:
            al_trace("\nStart of item script %i processing:\n", script);
            break;
            
        case SCRIPT_GLOBAL:
            al_trace("\nStart of global script %I processing:\n", script);
            break;
        }
    }
    
#endif
    
    bool increment = true;
    int tour_slices = 0;
    zasm30_stack_fault = false;

    FILE *const ztrace = zasm30_ztrace_file();

    if(ztrace)
        fprintf(ztrace, "=== frame %d type %d script %d i %d pc %ld\n", replay_frame_number(), (int)type, (int)script, (int)i, (long)pc);

    while(scommand != 0xFFFF && (destructor || (scommand != WAITFRAME && scommand != WAITDRAW)))
    {
        // (a destructor can't wait: such a command does nothing, as upstream's)
        if(destructor && (scommand == WAITFRAME || scommand == WAITDRAW || scommand == Z30C_WAITTO || scommand == Z30C_WAITEVENT
                          || scommand == ZASM30_WAITFRAMESR))
        {
            scommand = Z30C_STARTDESTRUCTOR;

            if(destructor->call)
            {
                destructor->waited = true;
                scommand = QUIT;
            }
        }

        zasm30_dbg_pc = pc;

        if(zdbg_commands && curscript == zasm30_stream && !(destructor && destructor->call))
            zdbg_command(pc);

        if(ztrace)
            fprintf(ztrace, "pc %ld %d %ld %ld | %ld %ld %ld %ld %ld %ld %ld %ld\n", (long)pc, (int)scommand, (long)sarg1, (long)sarg2,
                    (long)ri->d[0], (long)ri->d[1], (long)ri->d[2], (long)ri->d[3], (long)ri->d[4], (long)ri->d[5], (long)ri->d[6], (long)ri->d[7]);

        if(zasm30_trace_on)
        {
            // ZC_Q30_PCWATCH=pc,pc,... (with ZC_Q30_TRACE): the first 5 times each runs
            static std::map<long, int> *watch = NULL;

            if(!watch)
            {
                watch = new std::map<long, int>();

                if(const char *w = getenv("ZC_Q30_PCWATCH"))
                    for(const char *c = w; *c; )
                    {
                        (*watch)[atol(c)] = 5;
                        while(*c && *c != ',') ++c;
                        if(*c) ++c;
                    }
            }

            std::map<long, int>::iterator wi = watch->empty() ? watch->end() : watch->find((long)pc);

            if(wi != watch->end() && wi->second > 0)
            {
                --wi->second;
                al_trace("q30: pc %ld reached (script type %d, %d) frame %d\n", (long)pc, (int)curScriptType, (int)curScriptNum, frame);
            }
        }
        numInstructions++;
        if(numInstructions==100000) // No need to check frequently
        {
            numInstructions=0;
            checkQuitKeys();
            if(Quit)
                scommand=0xFFFF;
            else if(destructor && destructor->call)
            {
                if(++destructor->slices > ZDBG_CALL_SLICES)
                    scommand = QUIT;
            }
            else
            {
                ++tour_slices;
                const bool tour_pause = replay_tour_script_looping(tour_slices, type, script);

                // Not at command 0: a saved pc of 0 means "not started yet".
                if((script_runs_away(tour_slices, type, script) || tour_pause) && pc > 0)
                {
                    pc--;       // the wait below steps forward; this command hasn't run yet
                    scommand = WAITFRAME;
                    goto zasm30_wait;
                }
            }
        }
        
#ifdef _FFDEBUG
#ifdef _FFDISSASSEMBLY
        if ( key[KEY_M] ) ffdebug::print_disassembly(scommand);
#endif
#ifdef _SCRIPT_COUNTER
        start_time = script_counter;
#endif
#endif
        
        switch(scommand)
        {
        case QUIT:
        case Z30C_QUIT_NO_DEALLOC:  // (3.0: nothing a script owns is freed as it quits here; the collector keeps what is held)
            scommand = 0xFFFF;
            break;
            
        case GOTO:
            pc = sarg1;
            increment = false;
            break;
            
        case GOTOR:
        {
            pc = (get_register(sarg1) / 10000) - 1;
            increment = false;
        }
        break;
        
        case GOTOTRUE:
            if(ri->scriptflag & TRUEFLAG)
            {
                pc = sarg1;
                increment = false;
            }
            
            break;
            
        case GOTOFALSE:
            if(!(ri->scriptflag & TRUEFLAG))
            {
                pc = sarg1;
                increment = false;
            }
            
            break;
            
        case GOTOMORE:
            if(ri->scriptflag & MOREFLAG)
            {
                pc = sarg1;
                increment = false;
            }
            
            break;
            
        case GOTOLESS:
            if(!(ri->scriptflag & MOREFLAG) || (!get_bit(quest_rules,qr_GOTOLESSNOTEQUAL) && (ri->scriptflag & TRUEFLAG)))
            {
                pc = sarg1;
                increment = false;
            }
            
            break;
            
        case LOOP:
        {
            if(get_register(sarg2) > 0)
            {
                pc = sarg1;
                increment = false;
            }
            else
            {
                set_register(sarg1, sarg1 - 1);
            }
        }
        break;
        
        case SETTRUE:
            set_register(sarg1, (ri->scriptflag & TRUEFLAG) ? 1 : 0);
            break;
            
        case SETFALSE:
            set_register(sarg1, (ri->scriptflag & TRUEFLAG) ? 0 : 1);
            break;
            
        case SETMORE:
            set_register(sarg1, (ri->scriptflag & MOREFLAG) ? 1 : 0);
            break;
            
        case SETLESS:
            set_register(sarg1, (!(ri->scriptflag & MOREFLAG)
                                 || (ri->scriptflag & TRUEFLAG)) ? 1 : 0);
            break;
            
        case NOT:
            do_not(false);
            break;
            
        case COMPAREV:
            do_comp(true);
            break;
            
        case COMPARER:
            do_comp(false);
            break;
            
        case SETV:
            if(type==SCRIPT_SCREEN && zasm30_own_screen_script())
                break;

            do_set(true, type==SCRIPT_FFC ? i : -1);
            break;
            
        case SETR:
            if(type==SCRIPT_SCREEN && zasm30_own_screen_script())
                break;

            do_set(false, type==SCRIPT_FFC ? i : -1);
            break;
            
        case PUSHR:
            do_push(false);
            break;
            
        case PUSHV:
            do_push(true);
            break;
            
        case POP:
            do_pop();
            break;
            
        case LOADI:
            do_loadi();
            break;
            
        case STOREI:
            do_storei();
            break;
            
        case LOAD1:
            do_loada(0);
            break;
            
        case LOAD2:
            do_loada(1);
            break;
            
        case SETA1:
            do_seta(0);
            break;
            
        case SETA2:
            do_seta(1);
            break;
            
        case ALLOCATEGMEMR:
            if(type == SCRIPT_GLOBAL) do_allocatemem(false, false, type==SCRIPT_FFC?i:255);
            if(curscript == zasm30_stream) zasm30_array_type(get_register(sarg1), zasm30_arg3(&curscript[pc]));
            
            break;
            
        case ALLOCATEGMEMV:
            if(type == SCRIPT_GLOBAL) do_allocatemem(true, false, type==SCRIPT_FFC?i:255);
            if(curscript == zasm30_stream) zasm30_array_type(get_register(sarg1), zasm30_arg3(&curscript[pc]));
            
            break;
            
        case ALLOCATEMEMR:
            if(curscript == zasm30_stream && zasm30_zscript_version >= 28)
            {
                zasm30_allocate(false);
                zasm30_array_type(get_register(sarg1), zasm30_arg3(&curscript[pc]));
            }
            else if(curscript == zasm30_stream)
                zasm30_allocate_old(false, type==SCRIPT_FFC?i:255);
            else
                do_allocatemem(false, true, type==SCRIPT_FFC?i:255);
            break;
            
        case ALLOCATEMEMV:
            if(curscript == zasm30_stream && zasm30_zscript_version >= 28)
            {
                zasm30_allocate(true);
                zasm30_array_type(get_register(sarg1), zasm30_arg3(&curscript[pc]));
            }
            else if(curscript == zasm30_stream)
                zasm30_allocate_old(true, type==SCRIPT_FFC?i:255);
            else
                do_allocatemem(true, true, type==SCRIPT_FFC?i:255);
            break;
            
        case DEALLOCATEMEMR:
            do_deallocatemem();
            break;
            
        case ARRAYSIZE:
            do_arraysize();
            break;
            
        case GETFFCSCRIPT:
            do_getffcscript();
            break;
            
            
        case ADDV:
            do_add(true);
            break;
            
        case ADDR:
            do_add(false);
            break;
            
        case SUBV:
            do_sub(true);
            break;
            
        case SUBR:
            do_sub(false);
            break;
            
        case MULTV:
            do_mult(true);
            break;
            
        case MULTR:
            do_mult(false);
            break;
            
        case DIVV:
            do_div(true);
            break;
            
        case DIVR:
            do_div(false);
            break;
            
        case MODV:
            do_mod(true);
            break;
            
        case MODR:
            do_mod(false);
            break;
            
        case SINV:
            do_trig(true, 0);
            break;
            
        case SINR:
            do_trig(false, 0);
            break;
            
        case COSV:
            do_trig(true, 1);
            break;
            
        case COSR:
            do_trig(false, 1);
            break;
            
        case TANV:
            do_trig(true, 2);
            break;
            
        case TANR:
            do_trig(false, 2);
            break;
            
        case ARCSINR:
            do_asin(false);
            break;
            
        case ARCCOSR:
            do_acos(false);
            break;
            
        case ARCTANR:
            do_arctan();
            break;
            
        case ABSR:
            do_abs(false);
            break;
            
        case MINR:
            do_min(false);
            break;
            
        case MINV:
            do_min(true);
            break;
            
        case MAXR:
            do_max(false);
            break;
            
        case MAXV:
            do_max(true);
            break;
            
        case RNDR:
            do_rnd(false);
            break;
            
        case RNDV:
            do_rnd(true);
            break;
            
        case FACTORIAL:
            do_factorial(false);
            break;
            
        case SQROOTV:
            do_sqroot(true);
            break;
            
        case SQROOTR:
            do_sqroot(false);
            break;
            
        case POWERR:
            do_power(false);
            break;
            
        case POWERV:
            do_power(true);
            break;
            
        case IPOWERR:
            do_ipower(false);
            break;
            
        case IPOWERV:
            do_ipower(true);
            break;
            
        case LOG10:
            do_log10(false);
            break;
            
        case LOGE:
            do_naturallog(false);
            break;
            
        case ANDR:
            do_and(false);
            break;
            
        case ANDV:
            do_and(true);
            break;
            
        case ORR:
            do_or(false);
            break;
            
        case ORV:
            do_or(true);
            break;
            
        case XORR:
            do_xor(false);
            break;
            
        case XORV:
            do_xor(true);
            break;
            
        case NANDR:
            do_nand(false);
            break;
            
        case NANDV:
            do_nand(true);
            break;
            
        case NORR:
            do_nor(false);
            break;
            
        case NORV:
            do_nor(true);
            break;
            
        case XNORR:
            do_xnor(false);
            break;
            
        case XNORV:
            do_xnor(true);
            break;
            
        case BITNOT:
            do_bitwisenot(false);
            break;
            
        case LSHIFTR:
            do_lshift(false);
            break;
            
        case LSHIFTV:
            do_lshift(true);
            break;
            
        case RSHIFTR:
            do_rshift(false);
            break;
            
        case RSHIFTV:
            do_rshift(true);
            break;
            
        case TRACER:
            do_trace(false);
            break;
            
        case TRACEV:
            do_trace(true);
            break;
            
        case TRACE2R:
            do_tracebool(false);
            break;
            
        case TRACE2V:
            do_tracebool(true);
            break;
            
        case TRACE3:
            do_tracenl();
            break;
            
        case TRACE4:
            do_cleartrace();
            break;
            
        case TRACE5:
            do_tracetobase();
            break;
            
        case TRACE6:
            do_tracestring();
            break;
            
        case WARP:
            do_warp(true);
            break;
            
        case WARPR:
            do_warp(false);
            break;
            
        case PITWARP:
            do_pitwarp(true);
            break;
            
        case PITWARPR:
            do_pitwarp(false);
            break;
            
        case BREAKSHIELD:
            do_breakshield();
            break;
            
        case SELECTAWPNV:
            do_selectweapon(true, true);
            break;
            
        case SELECTAWPNR:
            do_selectweapon(false, true);
            break;
            
        case SELECTBWPNV:
            do_selectweapon(true, false);
            break;
            
        case SELECTBWPNR:
            do_selectweapon(false, false);
            break;
            
        case PLAYSOUNDR:
            do_sfx(false);
            break;
            
        case PLAYSOUNDV:
            do_sfx(true);
            break;
            
        case PLAYMIDIR:
            do_midi(false);
            break;
            
        case PLAYMIDIV:
            do_midi(true);
            break;
            
        case PLAYENHMUSIC:
            do_enh_music(false);
            break;
            
        case GETMUSICFILE:
            do_get_enh_music_filename(false);
            break;
            
        case GETMUSICTRACK:
            do_get_enh_music_track(false);
            break;
            
        case SETDMAPENHMUSIC:
            do_set_dmap_enh_music(false);
            break;
            
        case MSGSTRR:
            do_message(false);
            break;
            
        case MSGSTRV:
            do_message(true);
            break;
            
        case ITEMNAME:
            do_getitemname();
            break;
            
        case NPCNAME:
            do_getnpcname();
            break;
            
        case GETSAVENAME:
            do_getsavename();
            break;
            
        case SETSAVENAME:
            do_setsavename();
            break;
            
        case GETMESSAGE:
            do_getmessage(false);
            break;
            
        case GETDMAPNAME:
            do_getdmapname(false);
            break;
            
        case GETDMAPTITLE:
            do_getdmaptitle(false);
            break;
            
        case GETDMAPINTRO:
            do_getdmapintro(false);
            break;
            
        case LOADLWEAPONR:
            do_loadlweapon(false);
            break;
            
        case LOADLWEAPONV:
            do_loadlweapon(true);
            break;
            
        case LOADEWEAPONR:
            do_loadeweapon(false);
            break;
            
        case LOADEWEAPONV:
            do_loadeweapon(true);
            break;
            
        case LOADITEMR:
            do_loaditem(false);
            break;
            
        case LOADITEMV:
            do_loaditem(true);
            break;
            
        case LOADITEMDATAR:
            do_loaditemdata(false);
            break;
            
        case LOADITEMDATAV:
            do_loaditemdata(true);
            break;
            
        case LOADNPCR:
            do_loadnpc(false);
            break;
            
        case LOADNPCV:
            do_loadnpc(true);
            break;
            
        case CREATELWEAPONR:
            do_createlweapon(false);
            break;
            
        case CREATELWEAPONV:
            do_createlweapon(true);
            break;
            
        case CREATEEWEAPONR:
            do_createeweapon(false);
            break;
            
        case CREATEEWEAPONV:
            do_createeweapon(true);
            break;
            
        case CREATEITEMR:
            do_createitem(false);
            break;
            
        case CREATEITEMV:
            do_createitem(true);
            break;
            
        case CREATENPCR:
            do_createnpc(false);
            break;
            
        case CREATENPCV:
            do_createnpc(true);
            break;
            
        case ISVALIDITEM:
            do_isvaliditem();
            break;
            
        case ISVALIDNPC:
            do_isvalidnpc();
            break;
            
        case ISVALIDLWPN:
            do_isvalidlwpn();
            break;
            
        case ISVALIDEWPN:
            do_isvalidewpn();
            break;
            
        case LWPNUSESPRITER:
            do_lwpnusesprite(false);
            break;
            
        case LWPNUSESPRITEV:
            do_lwpnusesprite(true);
            break;
            
        case EWPNUSESPRITER:
            do_ewpnusesprite(false);
            break;
            
        case EWPNUSESPRITEV:
            do_ewpnusesprite(true);
            break;
            
        case CLEARSPRITESR:
            do_clearsprites(false);
            break;
            
        case CLEARSPRITESV:
            do_clearsprites(true);
            break;
            
        case ISSOLID:
            do_issolid();
            break;
            
        case SETSIDEWARP:
            do_setsidewarp();
            break;
            
        case SETTILEWARP:
            do_settilewarp();
            break;
            
        case GETSIDEWARPDMAP:
            do_getsidewarpdmap(false);
            break;
            
        case GETSIDEWARPSCR:
            do_getsidewarpscr(false);
            break;
            
        case GETSIDEWARPTYPE:
            do_getsidewarptype(false);
            break;
            
        case GETTILEWARPDMAP:
            do_gettilewarpdmap(false);
            break;
            
        case GETTILEWARPSCR:
            do_gettilewarpscr(false);
            break;
            
        case GETTILEWARPTYPE:
            do_gettilewarptype(false);
            break;
            
        case LAYERSCREEN:
            do_layerscreen();
            break;
            
        case LAYERMAP:
            do_layermap();
            break;
            
        case SECRETS:
            do_triggersecrets();
            break;
            
        case GETSCREENFLAGS:
            do_getscreenflags();
            break;
            
        case GETSCREENEFLAGS:
            do_getscreeneflags();
            break;
            
        case COMBOTILE:
            do_combotile(false);
            break;
            
        case RECTR:
        case CIRCLER:
        case ARCR:
        case ELLIPSER:
        case LINER:
        case PUTPIXELR:
        case DRAWTILER:
        case DRAWCOMBOR:
        case DRAWCHARR:
        case DRAWINTR:
        case QUADR:
        case TRIANGLER:
        case QUAD3DR:
        case TRIANGLE3DR:
        case FASTTILER:
        case FASTCOMBOR:
        case DRAWSTRINGR:
        case SPLINER:
        case BITMAPR:
        case DRAWLAYERR:
        case DRAWSCREENR:
            do_drawing_command(scommand);
            break;
            
        case COPYTILEVV:
            do_copytile(true, true);
            break;
            
        case COPYTILEVR:
            do_copytile(true, false);
            break;
            
        case COPYTILERV:
            do_copytile(false, true);
            break;
            
        case COPYTILERR:
            do_copytile(false, false);
            break;
            
        case SWAPTILEVV:
            do_swaptile(true, true);
            break;
            
        case SWAPTILEVR:
            do_swaptile(true, false);
            break;
            
        case SWAPTILERV:
            do_swaptile(false, true);
            break;
            
        case SWAPTILERR:
            do_swaptile(false, false);
            break;
            
        case CLEARTILEV:
            do_cleartile(true);
            break;
            
        case CLEARTILER:
            do_cleartile(false);
            break;
            
        case OVERLAYTILEVV:
            do_overlaytile(true, true);
            break;
            
        case OVERLAYTILEVR:
            do_overlaytile(true, false);
            break;
            
        case OVERLAYTILERV:
            do_overlaytile(false, true);
            break;
            
        case OVERLAYTILERR:
            do_overlaytile(false, false);
            break;
            
        case FLIPROTTILEVV:
            do_fliprotatetile(true, true);
            break;
            
        case FLIPROTTILEVR:
            do_fliprotatetile(true, false);
            break;
            
        case FLIPROTTILERV:
            do_fliprotatetile(false, true);
            break;
            
        case FLIPROTTILERR:
            do_fliprotatetile(false, false);
            break;
            
        case GETTILEPIXELV:
            do_gettilepixel(true);
            break;
            
        case GETTILEPIXELR:
            if(zasm30_ffscript_version)     // (this number is npc->isFlickerFrame() in 2.55/3.0)
                zasm30_command(Z30C_NPCISFLICKERFRAME);
            else
                do_gettilepixel(false);
            break;
            
        case SETTILEPIXELV:
            do_settilepixel(true);
            break;
            
        case SETTILEPIXELR:
            if(zasm30_ffscript_version)     // (Hero->isFlickerFrame() in 2.55/3.0)
                zasm30_command(Z30C_HEROISFLICKERFRAME);
            else
                do_settilepixel(false);
            break;
            
        case SHIFTTILEVV:
            do_shifttile(true, true);
            break;
            
        case SHIFTTILEVR:
            do_shifttile(true, false);
            break;
            
        case SHIFTTILERV:
            do_shifttile(false, true);
            break;
            
        case SHIFTTILERR:
            do_shifttile(false, false);
            break;
            
        case SETRENDERTARGET:
            do_set_rendertarget(true);
            break;
            
        case GAMEEND:
            Quit = qQUIT;
            skipcont = 1;
            scommand = 0xFFFF;
            break;

        // Game->Exit() (newer quests): the program quits, as upstream's qEXIT.
        case Z30C_GAMEEXIT:
            Quit = qEXIT;
            skipcont = 1;
            scommand = 0xFFFF;
            break;

        // Game->Reload(): the game ends without saving and the last save is loaded again in place,
        // with no title screen (upstream's qRELOAD; title.cpp's titlescreen).
        case Z30C_GAMERELOAD:
            Quit = qRELOAD;
            skipcont = 1;
            scommand = 0xFFFF;
            break;

        case Z30C_GAMECONTINUE:
            Quit = qCONT;
            skipcont = 1;
            scommand = 0xFFFF;
            break;

        // Game->SaveAndQuit() / SaveAndContinue(): the save waits for the end of the game, after
        // the OnExit script (upstream's qSAVE / qSAVECONT, zelda.cpp).
        case Z30C_GAMESAVEQUIT:
            q30_save_at_game_end();
            Quit = qQUIT;
            skipcont = 1;
            scommand = 0xFFFF;
            break;

        case Z30C_GAMESAVECONTINUE:
            q30_save_at_game_end();
            Quit = qCONT;
            skipcont = 1;
            scommand = 0xFFFF;
            break;

        case SAVE:
            if(scriptCanSave)
            {
                save_game(false);
                scriptCanSave=false;
            }
            break;
            
        case SAVESCREEN:
            do_showsavescreen();
            break;
            
        case SAVEQUITSCREEN:
            save_game(false, 1);
            break;
            
            //Not Implemented
        case ELLIPSE2:
        case FLOODFILL:
            break;
            
        case SETCOLORB:
        case SETDEPTHB:
        case GETCOLORB:
        case GETDEPTHB:
            break;
            
        case ENQUEUER:
            do_enqueue(false);
            break;
            
        case ENQUEUEV:
            do_enqueue(true);
            break;
            
        case DEQUEUE:
            do_dequeue(false);
            break;
            
        // Commands that 2.55 quests use, under the numbers those files store.
        case ZASM255_NOP:
            break;

        case ZASM255_PRINTFV:
        {
            const long num_args = sarg1 / 10000;
            string format;
            ArrayH::getString(zasm30_aptr(SH::read_stack(SPR + num_args)), format, 65535);
            z30_printf_out(zasm255_format(format, num_args));
            break;
        }

        case ZASM255_RETURN:
            pc = SH::read_stack(SPR) - 1;
            SPR++;
            increment = false;
            break;

        case ZASM255_CASTBOOLI:
            set_register(sarg1, get_register(sarg1) ? 10000 : 0);
            break;

        case ZASM255_CASTBOOLF:
            set_register(sarg1, get_register(sarg1) ? 1 : 0);
            break;

        case ZASM255_READPODARRAYR:
        case ZASM255_READPODARRAYV:
        {
            const long at = (scommand == ZASM255_READPODARRAYV ? sarg2 : get_register(sarg2)) / 10000;
            const long ptr = zasm30_aptr(ri->d[0]);
            set_register(sarg1, ArrayH::getElement(ptr, ArrayH::resolveIndex(ptr, at)));
            break;
        }

        case ZASM255_WRITEPODARRAYRR:
        case ZASM255_WRITEPODARRAYRV:
        case ZASM255_WRITEPODARRAYVR:
        case ZASM255_WRITEPODARRAYVV:
        {
            const bool at_v = scommand == ZASM255_WRITEPODARRAYVR || scommand == ZASM255_WRITEPODARRAYVV;
            const bool value_v = scommand == ZASM255_WRITEPODARRAYRV || scommand == ZASM255_WRITEPODARRAYVV;
            const long index = (at_v ? sarg1 : get_register(sarg1)) / 10000;
            const long ptr = zasm30_aptr(ri->d[0]), at = ArrayH::resolveIndex(ptr, index);
            const long value = value_v ? sarg2 : get_register(sarg2);

            if(zasm30_is_iarr_proxy(ptr))   // (an engine array)
                zasm30_iarr_type = z30_object_type_arg(zasm30_arg3(&curscript[pc]));
            else if(zasm30_array_holds(ptr))    // (one made to hold objects: q30_scripts_arrays.h)
                zasm30_elem_write(ptr, at, value, z30_object_type_arg(zasm30_arg3(&curscript[pc])));

            ArrayH::setElement(ptr, at, value);
            break;
        }

        case ZASM255_POPARGS:
            SPR += sarg2;
            set_register(sarg1, SH::read_stack(SPR - 1));
            break;

        case ZASM255_FLOOR:
            set_register(sarg1, (long)(floor(get_register(sarg1) / 10000.0) * 10000.0));
            break;

        case ZASM255_RADTODEG:
            set_register(sarg1, (long)(get_register(sarg2) * (180.0 / 3.14159265358979323846)));
            break;

        case ZASM255_ITOA:
        {
            char itoa_buf[16];
            sprintf(itoa_buf, "%ld", (intptr_t)(get_register(sarg2) / 10000));

            if(ArrayH::setArray(zasm30_aptr(get_register(sarg1)), string(itoa_buf)) == SH::_Overflow)
                set_register(sarg1, -1);
            else
                set_register(sarg1, (long)strlen(itoa_buf) * 10000L);

            break;
        }

        case ZASM255_GETRTCTIMER:
            set_register(sarg1, zasm255_clock(get_register(sarg1) / 10000) * 10000L);
            break;

        case ZASM255_SETTRUEI:
            set_register(sarg1, (ri->scriptflag & TRUEFLAG) ? 10000 : 0);
            break;

        case ZASM255_SETFALSEI:
            set_register(sarg1, (ri->scriptflag & TRUEFLAG) ? 0 : 10000);
            break;

        case ZASM255_SETMOREI:
            set_register(sarg1, (ri->scriptflag & MOREFLAG) ? 10000 : 0);
            break;

        case ZASM255_SETLESSI:
            set_register(sarg1, (!(ri->scriptflag & MOREFLAG) || (ri->scriptflag & TRUEFLAG)) ? 10000 : 0);
            break;

        case ZASM255_SPRINTFV:
            zasm255_sprintf(sarg1 / 10000);
            break;

        // As DrawString, with two more arguments: the text style (shadow / outline) and its colour,
        // drawn as upstream's do_drawstringr2 ([17] = 2 marks them in [10] and [11]).
        case ZASM255_DRAWSTRINGR2:
        {
            if(q30_skip_script_draws)
                break;

            const int j = script_drawing_commands.GetNext();

            if(j == -1)
            {
                Z_scripterrlog("Max draw primitive limit reached\n");
                break;
            }

            script_drawing_commands[j][0] = DRAWSTRINGR;
            if(zasm30_trace_on) al_trace("q30: DRAWSTRINGR2 layer %ld font %ld color %ld\n", SH::read_stack(SPR + 10) / 10000, SH::read_stack(SPR + 7) / 10000, SH::read_stack(SPR + 6) / 10000);
            script_drawing_commands[j][18] = zscriptDrawingRenderTarget->GetCurrentRenderTarget();

            for(int k = 1; k <= 11; k++)
                script_drawing_commands[j][k] = SH::read_stack(SPR + (11 - k));

            script_drawing_commands[j][17] = 2;

            string *str = script_drawing_commands.GetString();
            ArrayH::getString(zasm30_aptr(script_drawing_commands[j][8]), *str);
            script_drawing_commands[j].SetString(str);
            zasm30_capture_draw_origin(j);
            break;
        }

        case ZASM255_ANDR32:
        case ZASM255_ANDV32:
            set_register(sarg1, get_register(sarg1) & SH::get_arg(sarg2, scommand == ZASM255_ANDV32));
            break;

        case ZASM255_ORR32:
        case ZASM255_ORV32:
            set_register(sarg1, get_register(sarg1) | SH::get_arg(sarg2, scommand == ZASM255_ORV32));
            break;

        case ZASM255_XORR32:
        case ZASM255_XORV32:
            set_register(sarg1, get_register(sarg1) ^ SH::get_arg(sarg2, scommand == ZASM255_XORV32));
            break;

        case ZASM255_BITNOT32:
            set_register(sarg1, ~get_register(sarg1));
            break;

        case ZASM255_LSHIFTR32:
        case ZASM255_LSHIFTV32:
            set_register(sarg1, get_register(sarg1) << (SH::get_arg(sarg2, scommand == ZASM255_LSHIFTV32) / 10000));
            break;

        case ZASM255_RSHIFTR32:
        case ZASM255_RSHIFTV32:
            set_register(sarg1, get_register(sarg1) >> (SH::get_arg(sarg2, scommand == ZASM255_RSHIFTV32) / 10000));
            break;

        case ZASM255_CEILING:
            set_register(sarg1, (long)(ceil(get_register(sarg1) / 10000.0) * 10000.0));
            break;

        case ZASM255_TRUNCATE:
            set_register(sarg1, (get_register(sarg1) / 10000) * 10000);
            break;

        case ZASM255_ROUND:
            set_register(sarg1, (long)(floor(get_register(sarg1) / 10000.0 + 0.5) * 10000.0));
            break;

        case ZASM255_ROUNDAWAY:
        {
            const double value = get_register(sarg1) / 10000.0;
            set_register(sarg1, (long)((value < 0 ? ceil(value - 0.5) : floor(value + 0.5)) * 10000.0));
            break;
        }

        case ZASM255_DEGTORAD:
        {
            double radians = zc_script_radians(get_register(sarg2));
            radians += radians < 0 ? -0.00005 : 0.00005;
            set_register(sarg1, (long)(radians * 10000.0));
            break;
        }

        case ZASM255_ATOI:
        case ZASM255_ATOL:
        {
            string number;
            ArrayH::getString(zasm30_aptr(get_register(sarg2)), number);
            set_register(sarg1, atoi(number.c_str()) * (scommand == ZASM255_ATOI ? 10000 : 1));
            break;
        }

        // ---- 3.0 scripts: see ZASM30_ENTER ----
        case ZASM30_GOTOTABLE:
        {
            std::map<const ffscript *, Zasm30Literal>::iterator it = zasm30_literals.find(&curscript[pc]);

            if(it == zasm30_literals.end() || it->second.vec.size() < 2)
            {
                scommand = 0xFFFF;
                break;
            }

            const std::vector<long> &table = it->second.vec;
            long d = get_register(sarg1) - table[0];
            size_t targets = table.size() - 2;
            long target = (d >= 0 && (dword)d < targets * 10000 && d % 10000 == 0) ? table[2 + d / 10000] : table[1];

            if(target < 0)
                scommand = 0xFFFF;
            else
            {
                pc = target;
                increment = false;
            }
            break;
        }

        case ZASM30_GOTORANGES:
        {
            std::map<const ffscript *, Zasm30Literal>::iterator it = zasm30_literals.find(&curscript[pc]);

            if(it == zasm30_literals.end() || it->second.vec.empty() || (it->second.vec.size() - 1) % 3 != 0)
            {
                scommand = 0xFFFF;
                break;
            }

            const std::vector<long> &table = it->second.vec;
            long key = get_register(sarg1), target = table[0];
            size_t lo = 0, hi = (table.size() - 1) / 3;

            while(lo < hi)
            {
                size_t mid = (lo + hi) / 2;

                if(key < table[1 + mid * 3])
                    hi = mid;
                else if(key > table[2 + mid * 3])
                    lo = mid + 1;
                else
                {
                    target = table[3 + mid * 3];
                    break;
                }
            }

            if(target < 0)
                scommand = 0xFFFF;
            else
            {
                pc = target;
                increment = false;
            }
            break;
        }

        case ZASM30_PUSHVARGSTACK:
        {
            Zasm30Frame &frame = zasm30_frame();

            if(frame.saved_vargs.size() < 128)
            {
                frame.saved_vargs.push_back(frame.vargs);
                frame.vargs.clear();
                frame.saved_vargpos.push_back(frame.vargpos);
                frame.vargpos.clear();
            }
            break;
        }

        case ZASM30_POPVARGSTACK:
        {
            Zasm30Frame &frame = zasm30_frame();

            if(!frame.saved_vargs.empty())
            {
                frame.vargs = frame.saved_vargs.back();
                frame.saved_vargs.pop_back();
                frame.vargpos = frame.saved_vargpos.back();
                frame.saved_vargpos.pop_back();
            }
            break;
        }

        case ZASM30_STRINGCOMPARE:
        {
            string a, b;
            ArrayH::getString(zasm30_aptr(ri->d[0]), a);
            ArrayH::getString(zasm30_aptr(ri->d[1]), b);
            set_register(sarg1, vbound(strcmp(a.c_str(), b.c_str()), -1, 1) * 10000);
            break;
        }

        case ZASM30_ARRAYPUSH:
        {
            long ptr = zasm30_aptr(SH::read_stack(SPR + 2)), value = SH::read_stack(SPR + 1), at = SH::read_stack(SPR) / 10000;
            ZScriptArray &a = ArrayH::getArray(ptr);

            if(&a == &INVALIDARRAY || a.Size() >= 65535)
            {
                ri->d[2] = 0;
                break;
            }

            long size = a.Size();
            if(at < 0 || at > size)
                at = size;

            zasm30_resize_array(a, size + 1);
            for(long n = size; n > at; --n)
                a[n] = a[n - 1];
            a[at] = value;
            zasm30_elem_pushed(ptr, at, value, z30_object_type_arg(sarg1));
            ri->d[2] = 10000;
            break;
        }

        case ZASM30_ARRAYPOP:
        {
            long ptr = zasm30_aptr(SH::read_stack(SPR + 1)), at = SH::read_stack(SPR) / 10000;
            ZScriptArray &a = ArrayH::getArray(ptr);
            long size = a.Size();

            if(&a == &INVALIDARRAY || size == 0)
            {
                ri->d[2] = -10000;
                break;
            }

            if(at < 0 || at >= size)
                at = size - 1;

            const long value = a[at];
            for(long n = at; n + 1 < size; ++n)
                a[n] = a[n + 1];
            zasm30_resize_array(a, size - 1);
            zasm30_elem_popped(ptr, at, value);
            ri->d[2] = value;
            break;
        }

        case ZASM30_RESIZEARRAYR:
        {
            const long ptr = zasm30_aptr(get_register(sarg1)), size = vbound(get_register(sarg2) / 10000, 0, 65535);

            if(zasm30_is_iarr_proxy(ptr))       // an engine array keeps its size
            {
                Z_scripterrlog("Special internal array not valid for operation 'ResizeArray()'\n");
                break;
            }

            zasm30_elems_cut(ptr, size);
            ZScriptArray &a = ArrayH::getArray(ptr);

            if(&a != &INVALIDARRAY)
                zasm30_resize_array(a, size);     // 0: empty, as upstream
            break;
        }

        case ZASM30_MARK_TYPE_VARG:     // the last argument is an object
            if(zasm30_gc_arrays())
                zasm30_mark_type_varg(sarg1);
            break;

        case ZASM30_LOAD:
            set_register(sarg1, SH::read_stack(get_register(D(4)) + sarg2));
            break;

        case ZASM30_STORE_OBJECT:
            if(zasm30_gc_arrays())
            {
                zasm30_store_object(get_register(D(4)) + sarg2, get_register(sarg1));
                break;
            }
            // fall through
        case ZASM30_STORE:
            SH::write_stack(get_register(D(4)) + sarg2, get_register(sarg1));
            break;

        case ZASM30_STOREV:
            SH::write_stack(get_register(D(4)) + sarg2, sarg1);
            break;

        case ZASM30_SET_OBJECT:
            if(zasm30_gc_arrays())      // a global or instance variable that holds an object
            {
                zasm30_set_object(sarg1, get_register(sarg2), zasm30_arg3(&curscript[pc]));
                break;
            }
            set_register(sarg1, get_register(sarg2));
            break;

        case ZASM30_PEEK:
            set_register(sarg1, SH::read_stack(SPR));
            break;

        case ZASM30_PEEKATV:
            set_register(sarg1, SH::read_stack(SPR + sarg2));
            break;

        // The condition is the command's third argument, which the quest reader leaves in the
        // literal table. Without one the condition can't be known, so nothing is written.
        case Z30C_STACKWRITEATVV_IF:
        {
            std::map<const ffscript *, Zasm30Literal>::iterator it = zasm30_literals.find(&curscript[pc]);

            if(it == zasm30_literals.end() || it->second.vec.empty())
            {
                zasm30_log_once("command", scommand);
                break;
            }

            if(zasm30_check_cmp((int)it->second.vec[0]))
                SH::write_stack(SPR + sarg2, sarg1);
            break;
        }

        case Z30C_STACKWRITEATVV:
            SH::write_stack(SPR + sarg2, sarg1);
            break;

        case ZASM30_PUSHARGSR:
        case ZASM30_PUSHARGSV:
        {
            // A count below 1 pushes nothing. The pushes fill the slots from sp - count to sp - 1,
            // so a count above sp can't fit (nor can anything with sp past the empty stack):
            // that is one stack error and the end of the script, as upstream, where each push
            // used to log its own error, a count in the millions of them.
            if(sarg2 < 1)
                break;

            if(sarg2 > SPR || SPR > zasm30_stack_limit)
            {
                Z_scripterrlog("Stack over or underflow, stack pointer = %ld\n", (long)SPR - sarg2);
                scommand = 0xFFFF;
                break;
            }

            long value = scommand == ZASM30_PUSHARGSV ? sarg1 : get_register(sarg1);

            for(long n = 0; n < sarg2; ++n)
            {
                SPR--;
                SH::write_stack(SPR, value);
            }
            break;
        }

        case ZASM30_GOTOCMP:
            if(zasm30_check_cmp(sarg2))
            {
                pc = sarg1;
                increment = false;
            }
            break;

        case ZASM30_SETCMP:
            set_register(sarg1, zasm30_check_cmp(sarg2) ? ((sarg2 & ZASM30_CMP_SETI) ? 10000 : 1) : 0);
            break;

        case ZASM30_CALLFUNC:
            // (upstream's MAX_CALL_FRAMES: a function calling itself for ever ends the script)
            if(zasm30_frame().ret.size() >= 1024)
            {
                Z_scripterrlog("Function call limit reached! Too much recursion. Max nested function calls is %d\n", 1024);
                scommand = 0xFFFF;
                break;
            }

            zasm30_frame().ret.push_back(pc + 1);

            if(zdbg_data)
                zasm30_frame().calls.push_back(std::make_pair((long)ri->d[4], zasm30_frame().thiskey));

            pc = sarg1;
            increment = false;
            break;

        case ZASM30_RETURNFUNC:
        {
            Zasm30Frame &frame = zasm30_frame();

            if(frame.ret.empty())
            {
                scommand = 0xFFFF; // returned from run()

                if(destructor)
                    destructor->returned = true;
            }
            else
            {
                pc = frame.ret.back();
                frame.ret.pop_back();

                if(frame.calls.size() > frame.ret.size())
                    frame.calls.pop_back();
                increment = false;
            }
            break;
        }

        case ZASM30_SUBV2:
            set_register(sarg2, sarg1 - get_register(sarg2));
            break;

        case ZASM30_DIVV2:
        {
            int64_t bottom = get_register(sarg2), top = sarg1;
            set_register(sarg2, bottom ? long((top * 10000) / bottom) : long(sign(top) * LONG_MAX));
            break;
        }

        case Z30C_WAITTO:
        {
            if(type == SCRIPT_GENERICFROZEN)
                break;

            if(type != SCRIPT_GENERIC)
            {
                Z_scripterrlog("'WaitTo()' is only valid in 'generic' scripts!\n");
                break;
            }

            long target = get_register(sarg1) / 10000;
            bool atleast = get_register(sarg2) != 0;

            if((dword)target > Z30T_END_FRAME)
            {
                Z_scripterrlog("Invalid value '%d' provided to 'WaitTo()'\n", target);
                break;
            }

            if(zasm30_genscript_timing == target || (atleast && zasm30_genscript_timing < target))
                break;

            zasm30_generic[script].waituntil = target;
            zasm30_generic[script].atleast = atleast;
            scommand = WAITFRAME;
            goto zasm30_wait;
        }

        case Z30C_WAITEVENT:
        {
            if(type == SCRIPT_GENERICFROZEN)
            {
                scommand = WAITFRAME;
                ri->d[0] = -10000; // no event
                goto zasm30_wait;
            }

            if(type != SCRIPT_GENERIC)
            {
                Z_scripterrlog("'WaitEvent()' is only valid in 'generic' scripts!\n");
                break;
            }

            zasm30_generic[script].waitevent = true;
            scommand = WAITFRAME;
            goto zasm30_wait;
        }

        case ZASM30_WAITFRAMESR:
        {
            long count = get_register(sarg1);

            if(count <= 0)
                break;

            long frames = count / 10000 + (count % 10000 ? 1 : 0);
            zasm30_frame().waitframes = frames - 1; // this frame counts as one

            if(type == SCRIPT_GENERIC)
            {
                zasm30_generic[script].waituntil = Z30T_START_FRAME;
                zasm30_generic[script].atleast = false;
            }

            scommand = WAITFRAME;
            goto zasm30_wait;
        }

        case ZASM30_WRITEPODSTRING:
        {
            std::map<const ffscript *, Zasm30Literal>::iterator it = zasm30_literals.find(&curscript[pc]);

            if(it != zasm30_literals.end())
                ArrayH::setArray(zasm30_aptr(get_register(sarg1)), it->second.str);
            break;
        }

        case ZASM30_WRITEPODARRAY:
        {
            std::map<const ffscript *, Zasm30Literal>::iterator it = zasm30_literals.find(&curscript[pc]);

            if(it != zasm30_literals.end())
            {
                long ptr = zasm30_aptr(get_register(sarg1));
                for(size_t n = 0; n < it->second.vec.size(); ++n)
                    ArrayH::setElement(ptr, (long)n, it->second.vec[n]);
            }
            break;
        }

        case ZASM30_PUSHVARGR:
            zasm30_frame().vargs.push_back(get_register(sarg1));
            break;

        case ZASM30_PUSHVARGV:
            zasm30_frame().vargs.push_back(sarg1);
            break;

        case Z30C_PUSHVARGSR:
        case Z30C_PUSHVARGSV:
            if(sarg2 > 0)
                zasm30_frame().vargs.insert(zasm30_frame().vargs.end(), (size_t)sarg2, scommand == Z30C_PUSHVARGSV ? sarg1 : get_register(sarg1));
            break;

        case ZASM30_MAXVARG:
        case ZASM30_MINVARG:
        case ZASM30_CHOOSEVARG:
        {
            std::vector<long> args;
            zasm30_take_vargs(args);
            long value = 0;

            if(scommand == ZASM30_CHOOSEVARG)
            {
                if(!args.empty())
                    value = args[zc_rng_upstream ? zc_rand_range((int)args.size() - 1)     // upstream's zc_rand(n - 1)
                                                 : zc_game_rand() % args.size()];
            }
            else if(!args.empty())
            {
                value = args[0];
                for(size_t n = 1; n < args.size(); ++n)
                    if(scommand == ZASM30_MAXVARG ? args[n] > value : args[n] < value)
                        value = args[n];
            }

            ri->d[2] = value;
            break;
        }

        // A function's `args...` parameter: its arguments as a new array (upstream's do_varg_makearray)
        case Z30C_MAKEVARGARRAY:
        {
            zasm30_collect_if_due();    // (the arguments are still marked)
            const long id = zasm30_new_array_or_collect((long)zasm30_frame().vargs.size());
            std::vector<long> args;
            std::set<long> objects;
            zasm30_take_vargs(args, &objects);
            ri->d[2] = id;

            if(id)
            {
                zasm30_array_type(id, sarg1);
                const long ptr = zasm30_aptr(id);

                for(size_t n = 0; n < args.size(); ++n)
                {
                    zasm30_elem_write(ptr, (long)n, args[n], objects.count((long)n) ? Z30O_OBJECT : Z30O_NONE);
                    ArrayH::setElement(ptr, (long)n, args[n]);
                }
            }
            break;
        }

        case ZASM30_PRINTFVARG:
        {
            std::string format;
            ArrayH::getString(zasm30_aptr(SH::read_stack(SPR)), format, 65535);
            z30_printf_out(z30_printf_text(format, zasm30_frame().vargs));

            std::vector<long> args;
            zasm30_take_vargs(args);
            break;   // (SPRINTFVARG: zasm30_command, q30_scripts_cmds.h)
        }

        case ZASM30_WRAPRADIANS:
            ri->d[2] = zasm30_wrap(get_register(sarg1), 31416);
            break;

        case ZASM30_WRAPDEGREES:
            ri->d[2] = zasm30_wrap(get_register(sarg1), 1800000);
            break;

        case ZASM30_LOAD_FFC:
        {
            long id = get_register(sarg1) / 10000 - 1;

            // (in a 3.0 scrolling region the IDs go across it: q30_scripts_region.h)
            if(zasm30_zscript_version >= 26)
                set_register(sarg1, zasm30_load_ffc(id));
            else
                set_register(sarg1, get_register(sarg1) - 10000);
            break;
        }

        case ZASM30_LOAD_FFC_2:
        {
            // Screen->LoadFFC(screen, index): upstream's index is 0-based, on a screen of the
            // region (the current screen outside one)
            if(zasm30_zscript_version >= 26)
                set_register(sarg1, zasm30_load_ffc_at(get_register(sarg1) / 10000, get_register(sarg2) / 10000));
            else
                set_register(sarg1, get_register(sarg2) - 10000);
            break;
        }

        case ZASM30_COMBO_AT:
        {
            // ComboAt(x, y): in a scrolling region x, y are region pixels and the answer is a
            // combo position across the region (upstream's COMBOPOS_REGION, clamped into it)
            if(q30_region_on())
            {
                set_register(sarg1, q30_region_rpos_at(get_register(sarg1) / 10000, get_register(sarg2) / 10000) * 10000);
                break;
            }

            long x = vbound(get_register(sarg1) / 10000, 0, 255);
            long y = vbound(get_register(sarg2) / 10000, 0, 175);
            set_register(sarg1, COMBOPOS(x, y) * 10000);
            break;
        }

        case ZASM30_COMBO_ADJUST:
        {
            // ComboAdjust(pos, x, y): the combo position x, y pixels from pos, clamped into the
            // region (the screen outside one); -1 for a pos that isn't one (upstream's COMBO_ADJUST)
            const long rpos = get_register(sarg1) / 10000;

            if(rpos < 0 || rpos >= q30_region_num_rpos())
            {
                set_register(sarg1, -1);
                break;
            }

            // (its third argument isn't kept with the instruction; the binding always passes it
            // in D0: "COMBO_ADJUST D2 D1 D0")
            int x, y;
            q30_region_rpos_xy(rpos, &x, &y);
            x += get_register(sarg2) / 10000;
            y += ri->d[0] / 10000;
            set_register(sarg1, q30_region_rpos_at(x, y) * 10000);
            break;
        }

        case ZASM30_ZCLASS_CONSTRUCT:
        {
            std::map<const ffscript *, Zasm30Literal>::iterator it = zasm30_literals.find(&curscript[pc]);

            if(it == zasm30_literals.end() || it->second.vec.empty())
                break;

            // The number of variables, then the size of each member array: a compiler never gives
            // a negative one or one past a script number (upstream stops the script on those; a
            // size in the billions was allocated here).
            bool bad_layout = false;

            for(size_t k = 0; k < it->second.vec.size(); ++k)
                if(it->second.vec[k] < 0 || it->second.vec[k] > 214748)
                    bad_layout = true;

            if(bad_layout)
            {
                Z_scripterrlog("Invalid ZASM: a class object with an impossible number of variables or array size; stopping the script.\n");
                scommand = 0xFFFF;
                break;
            }

            const long destructor = ri->d[2];
            long id = zasm30_construct(it->second.vec);
            set_register(sarg1, id);
            zasm30_frame().thiskey = id;
            zasm30_set_destructor(id, destructor, zasm30_pc_limit, type, script, i);

            if(Zasm30Object *made = zasm30_object(id))
                made->made_at = pc;

            break;
        }

        case ZASM30_ZCLASS_READ:
        {
            Zasm30Object *o = zasm30_object(get_register(sarg1));

            if(o && sarg2 >= 0 && sarg2 < (long)o->data.size())
                ri->d[2] = o->data[sarg2];
            else
                ri->d[2] = 0;
            break;
        }

        case ZASM30_ZCLASS_WRITE:
        {
            Zasm30Object *o = zasm30_object(get_register(sarg1));

            if(o && sarg2 >= 0 && sarg2 < (long)o->data.size())
            {
                // a field typed as an object holds a reference, and one for an array always does
                // (upstream's writeclass_impl and isMemberObjectType)
                if(sarg2 >= o->nvars || (sarg2 < (long)o->types.size() && o->types[sarg2]))
                {
                    zasm30_ref_inc(ri->d[2]);
                    zasm30_ref_dec(o->data[sarg2]);
                }

                o->data[sarg2] = ri->d[2];
            }
            break;
        }

        // OwnObject(): the running script owns it, until it ends (zasm30_release_frame); it also
        // stops being global, as upstream.
        case ZASM30_ZCLASS_OWN:
            if(Zasm30Object *o = zasm30_object(get_register(sarg1)))
                zasm30_own_object(o, Z30_OWN_SCRIPT, zasm30_frame_owner());
            break;

        // GlobalObject(): never freed.
        case ZASM30_ZCLASS_GLOBALIZE:
            if(Zasm30Object *o = zasm30_object(get_register(sarg1)))
                zasm30_own_object(o, Z30_OWN_GLOBAL, 0);
            break;

        // sprite->OwnObject(): kept while that sprite lives (zasm30_sprite_released), unless global.
        case ZASM30_OBJ_OWN_CLASS:
            if(Zasm30Object *o = zasm30_object(get_register(sarg1)))
            {
                const long uid = zasm30_own_sprite_uid(sarg2);

                if(uid && o->own != Z30_OWN_GLOBAL)
                    zasm30_own_object(o, Z30_OWN_SPRITE, uid);
            }
            break;

        // Version 28 on: arrays are counted as upstream's (q30_scripts_arrays.h). Other objects:
        // the collector finds what is still referenced (zasm30_collect).
        case ZASM30_REF_INC:
        case ZASM30_REF_DEC:
            if(zasm30_gc_arrays())
                zasm30_ref_change(sarg1, scommand == ZASM30_REF_INC);
            break;

        case ZASM30_REF_AUTORELEASE:
            if(zasm30_gc_arrays())
                zasm30_autorelease(get_register(sarg1));
            break;

        case ZASM30_REF_REMOVE:
            if(zasm30_gc_arrays())
                zasm30_ref_remove(sarg1);
            break;

        case ZASM30_MARK_TYPE_STACK:
            if(zasm30_gc_arrays())
                zasm30_mark_type_stack(sarg1, sarg2);
            break;

        // (index, type) pairs: which of `this`'s fields hold objects (upstream's var_types)
        case ZASM30_ZCLASS_MARK_TYPE:
            if(zasm30_gc_arrays())
            {
                std::map<const ffscript *, Zasm30Literal>::iterator it = zasm30_literals.find(&curscript[pc]);
                Zasm30Object *o = zasm30_object(zasm30_frame().thiskey);

                if(it != zasm30_literals.end() && o)
                {
                    const std::vector<long> &vec = it->second.vec;

                    for(size_t k = 0; k + 1 < vec.size(); k += 2)
                    {
                        if(vec[k] >= o->nvars && vec[k] < (long)o->data.size())     // (a member array)
                            zasm30_array_type(o->data[vec[k]], vec[k + 1]);

                        if(vec[k] < 0 || vec[k] >= o->nvars || vec[k + 1] <= 0)
                            continue;

                        if((long)o->types.size() <= vec[k])
                            o->types.resize(vec[k] + 1, 0);
                        o->types[vec[k]] = (byte)vec[k + 1];
                    }
                }
            }
            break;

        case ZASM30_LOAD_INTERNAL_ARRAY:
        case ZASM30_LOAD_INTERNAL_ARRAY_REF:
            zasm30_load_internal_array(scommand == ZASM30_LOAD_INTERNAL_ARRAY_REF, &curscript[pc]);
            break;

        case ZASM30_REF_COUNT:      // RefCount(): -1 for what isn't an object
            if(zasm30_zscript_version >= 25)
                set_register(sarg1, zasm30_obj_refcount(get_register(sarg1)));
            break;

        case ZASM30_MARK_TYPE_REG:  // (register, type): a global or instance variable that holds objects
            zasm30_mark_type_reg(sarg1, sarg2);
            break;

        case ZASM30_GC:             // GC(), for test scripts
            if(zasm30_gc_arrays())
                zasm30_collect();
            break;

        default:
            zasm30_cur_cmd = &curscript[pc];
            if(!zasm30_command(scommand))
                zasm30_log_once("command", scommand);
            break;
        }

        zasm30_iarr_write_back();   // an engine array a command wrote as a whole (q30_scripts_arrays.h)

#ifdef _SCRIPT_COUNTER
        end_time = script_counter;
        script_timer[*command] += end_time - start_time;
        ++script_execount[*command];
#endif
        
        // A jump to a negative command (corrupt or overflowed ZASM) stops the script
        // instead of reading before its first command.
        if(!increment && (int32_t)pc < 0)
        {
            Z_scripterrlog("A script jumped to command %d; stopping it.\n", (int)(int32_t)pc);
            scommand = 0xFFFF;
        }

        if(increment)	pc++;
        else			increment = true;

        if(zasm30_cur_inst && zasm30_cur_inst->dropped)
        {
            scommand = WAITFRAME;   // nothing will resume it, and its sprite may be gone
            goto zasm30_wait;
        }

        if(zasm30_stack_fault)      // it wrote below its stack: the script ends here
        {
            zasm30_stack_fault = false;
            Z_scripterrlog("Stack overflow! The script is stopped.\n");
            scommand = 0xFFFF;
        }

        if(scommand != 0xFFFF)
        {
            if(zasm30_pc_limit && pc >= zasm30_pc_limit)
            {
                Z_scripterrlog("A script jumped or returned to command %ld, outside the script (%ld commands); stopping it.\n",
                               (long)(int32_t)pc, (long)zasm30_pc_limit);
                pc = zasm30_pc_limit - 1;   // the end marker
            }

            scommand = curscript[pc].command;
            sarg1 = curscript[pc].arg1;
            sarg2 = curscript[pc].arg2;
            zasm30_skip_waitdraw(type, scommand, pc);
        }
    }
    
zasm30_wait:
    if(destructor)      // (the script it interrupted goes on: zasm30_run_destructor)
    {
        zasm30_wide_sp = NULL;
        zasm30_stack_limit = ZSCRIPT_STACK_ALLOC;
        return 0;
    }

    if(!scriptCanSave)
        scriptCanSave=true;

    // A generic script's own Waitframe() resumes at the start of the next frame, whatever WaitTo()
    // asked before (upstream WAITFRAME). WaitTo/WaitEvent also stop here, but not at a WAITFRAME.
    if(scommand == WAITFRAME && type == SCRIPT_GENERIC && !zasm30_generic[script].waitevent
       && !(zasm30_cur_inst && zasm30_cur_inst->dropped) && curscript[pc].command == WAITFRAME)
    {
        zasm30_generic[script].waituntil = Z30T_START_FRAME;
        zasm30_generic[script].atleast = false;
    }

    zasm30_wide_sp = NULL;
    zasm30_stack_limit = ZSCRIPT_STACK_ALLOC;

    if(scommand == WAITDRAW)
    {
        switch(type)
        {
        case SCRIPT_GLOBAL:
            if(script == GLOBAL_SCRIPT_GAME)
                global_wait = true;
            break;

        case SCRIPT_FFC:
            if(q30_quest_rule(656))     // qr_NOFFCWAITDRAW: it goes on in the next frame, as after Waitframe
                Z_scripterrlog("Waitdraw cannot be used in an FFC script with the 'No FFC Waitdraw' rule\n");
            else if(zasm30_ffscript_version)
                zasm30_ffc_waitdraw.set(i);
            else
                Z_scripterrlog("Waitdraw can only be used in the active global script\n");
            break;

        case SCRIPT_SCREEN:     // 2.55/3.0: the rest runs in this frame's Waitdraw phase (q30_run_screen_waitdraw)
            if(zasm30_ffscript_version)
                zasm30_screen_waitdraw = true;
            break;

        default:
            if(zasm30_cur_inst)
            {
                if(type != SCRIPT_ITEM || zasm30_item_waitdraw_allowed())
                    zasm30_cur_inst->waitdraw = true;
            }
            else if(!zasm30_ffscript_version)
                Z_scripterrlog("Waitdraw can only be used in the active global script\n");
            break;
        }
    }

    if(scommand == 0xFFFF) //Quit/command list end reached/bad command
    {
        switch(type)
        {
        case SCRIPT_FFC:
            tmpscr->ffscript[i] = 0;

            if(q30_active())    // (a script put in the slot later starts from the beginning)
                tmpscr->initialized[i] = false;
            break;

        case SCRIPT_GLOBAL:
            if(script == GLOBAL_SCRIPT_GAME)
                g_doscript = 0;
            else if(zasm30_cur_inst)
                zasm30_cur_inst->doscript = false;
            break;

        case SCRIPT_ITEM:
            if(zasm30_cur_inst)     // only a script that keeps running has one
                zasm30_script_finished(type, script, zasm30_cur_inst);
            break; //item scripts aren't gonna go again anyway

        case SCRIPT_SCREEN:
            zasm30_screen_done = true;
            zasm30_screen_script_ended();
            break;

        default:
            if(zasm30_cur_inst)
                zasm30_script_finished(type, script, zasm30_cur_inst);
            break;
        }

        // (what it held and owned goes now; one that dropped its own instance has let go already)
        if(zasm30_ffscript_version && !(zasm30_cur_inst && zasm30_cur_inst->dropped))
            zasm30_release_frame(zasm30_frame());
    }
    else
        pc++;
        
    ri->pc = pc; //Put it back where we got it from
    
#ifdef _SCRIPT_COUNTER
    
    for(int j = 0; j < NUMCOMMANDS; j++)
    {
        if(script_execount[j] != 0)
            al_trace("Command %s took %ld ticks in all to complete in %ld executions.\n",
                     command_list[j].name, script_timer[j], script_execount[j]);
    }
    
    remove_int(update_script_counter);
#endif
    
    return 0;
}

// Screen scripts, which 2.55 and 3.0 quests use and 2.53 quests can't have. One runs at
// a time, restarted whenever the player arrives on a different screen.
struct Zasm30ScreenScript
{
    word script;
    long initd[8];
    long inst;          // (q30_inst_over.h)
};

static std::map<int, Zasm30ScreenScript> zasm30_screen_scripts;     // the quest's, by map*MAPSCRS+screen
static std::map<int, Zasm30ScreenScript> zasm30_loaded_scripts;     // the loaded screens' own (zasm30_screen_script)
static std::set<int> zasm30_screen_preload;     // screens with "run script on screen init" (preloadscript)
static int zasm30_screen_index = -1;

void zasm30_clear_screen_scripts()
{
    zasm30_screen_scripts.clear();
    zasm30_loaded_scripts.clear();
    zasm30_screen_preload.clear();
    zasm30_screen_index = -1;
    zasm30_screen_done = true;
    zasm30_screen_waitdraw = false;
}

void zasm30_set_screen_script(int index, word script, const long *initd)
{
    Zasm30ScreenScript entry;
    entry.script = script;
    memcpy(entry.initd, initd, sizeof(entry.initd));
    entry.inst = q30_inst_get(Q30IV_SCREEN, index);
    zasm30_screen_scripts[index] = entry;
}

// The script and InitD of screen `index`: as the loaded screen has them, which is what runs, or as
// the quest does (Game->LoadMapData). As upstream, a script changes one or the other: a loaded
// screen gets a copy of its own with the first change, gone when the screen loads again. NULL: none.
static const Zasm30ScreenScript *zasm30_screen_script(int index, bool loaded)
{
    std::map<int, Zasm30ScreenScript>::const_iterator it;

    if(loaded && (it = zasm30_loaded_scripts.find(index)) != zasm30_loaded_scripts.end())
        return &it->second;

    it = zasm30_screen_scripts.find(index);
    return it == zasm30_screen_scripts.end() ? NULL : &it->second;
}

static Zasm30ScreenScript &zasm30_screen_script_to_set(int index, bool loaded)
{
    // (a loaded screen keeps what it has while the quest's changes)
    if(!loaded && index / MAPSCRS == currmap && q30_region_screen_index(index % MAPSCRS) >= 0)
        zasm30_screen_script_to_set(index, true);

    std::map<int, Zasm30ScreenScript> &to = loaded ? zasm30_loaded_scripts : zasm30_screen_scripts;
    std::map<int, Zasm30ScreenScript>::iterator it = to.find(index);

    if(it == to.end())
    {
        const Zasm30ScreenScript *s = zasm30_screen_script(index, loaded);
        it = to.insert(std::make_pair(index, s ? *s : Zasm30ScreenScript())).first;
    }

    return it->second;
}

static void zasm30_screen_script_ended()
{
    zasm30_screen_script_to_set(currmap * MAPSCRS + currscr, true).script = 0;
}

// loadscr: the screens' scripts are the quest's again, and the current screen's starts (upstream
// clears every screen script's state there)
void zasm30_screens_load()
{
    zasm30_loaded_scripts.clear();
    zasm30_screen_index = -1;
    zasm30_screen_waitdraw = false;
}

// What the script starting now is given of its exported variables: 0 for nothing
static long zasm30_start_values(byte type, word script, long i, bool collecting)
{
    const long key = zasm30_cur_inst ? zasm30_cur_inst->key : i;

    switch(type)
    {
    case SCRIPT_FFC: return tmpscr->ffinst[i];
    case SCRIPT_ITEM: return q30_inst_get(collecting ? Q30IV_ITEM_COLLECT : Q30IV_ITEM, key);
    case SCRIPT_GLOBAL: return q30_inst_get(Q30IV_GLOBAL, script);
    case SCRIPT_LINK: return q30_inst_get(Q30IV_HERO, script);

    case SCRIPT_SCREEN:
    {
        const Zasm30ScreenScript *s = zasm30_screen_script(currmap * MAPSCRS + currscr, true);
        return s ? s->inst : 0;
    }

    default:
        return zasm30_instance_values(type, script, key);     // q30_scripts_engine.h
    }
}

static void zasm30_run_screen_script()
{
    if((zasm30_screen_scripts.empty() && zasm30_loaded_scripts.empty()) || quest_header_zelda_version < 0x255)
        return;

    const int index = currmap * MAPSCRS + currscr;
    const Zasm30ScreenScript *s = zasm30_screen_script(index, true);

    if(index != zasm30_screen_index)
    {
        zasm30_screen_index = index;
        zasm30_screen_done = false;
        zasm30_screen_waitdraw = false;
        zasm30_screen_ri.Clear();
        memset(zasm30_screen_stack, 0, sizeof(zasm30_screen_stack));

        if(s)
            memcpy(zasm30_screen_ri.d, s->initd, sizeof(s->initd));
    }

    if(zasm30_screen_done || !s || !s->script || s->script >= 256 || !screenscripts[s->script])
        return;     // (an entry with InitD and no script only answers Screen->InitD)

    run_script(SCRIPT_SCREEN, s->script, 0);
}

static void zasm30_apply_pending_warp();

// The current screen's FFC scripts (ffscript_engine: in a 3.0 scrolling region, each screen of it
// in turn).
static void zasm30_run_ffc_scripts(int preload)
{
    for(int i = 0; i < tmpscr->ffc_count(); i++)   // (all 128 on a 2.55/3.0 screen)
    {
        if(tmpscr->ffscript[i] == 0)
            continue;
            
        if(preload && !(tmpscr->ffflags[i]&ffPRELOAD))
            continue;
            
        if((tmpscr->ffflags[i]&ffIGNOREHOLDUP)==0 && Link.getHoldClk()>0)
            continue;

        // (a 3.0 FFC past its viewport suspend range: its script waits too)
        if(q30_vp_ffc_beyond(i, false))
            continue;

        ZScriptVersion::RunScript(SCRIPT_FFC, tmpscr->ffscript[i], i);

        if(!q30_active())   // (2.55/3.0: set as the script started; it may have cleared it since)
            tmpscr->initialized[i] = true;
    }
}

static void zasm30_run_screen_script_here(int)
{
    zasm30_run_screen_script();
}

void zasm30_set_screen_preload(int index)
{
    zasm30_screen_preload.insert(index);
}

// Upstream's ffscript_engine(true): a screen whose script runs on screen init runs it at the screen's
// load too, before its preload FFC scripts (Pacman's menu reads the press of the game's first frame).
static void zasm30_run_screen_preload(int)
{
    if(zasm30_screen_preload.count(currmap * MAPSCRS + currscr))
        zasm30_run_screen_script();
}

int ffscript_engine(const bool preload)
{
    if(preload)
    {
        q30_throw_generic_event(Z30EV_FFC_PRELOAD);    // newer quests' generic scripts (upstream)
        q30_trig_screen_load_flush();                   // the screen-load triggers init_game deferred
    }

    // Game->Suspend[]: with qr_ZS_OLD_SUSPEND_FFC the screen scripts stop with the FFCs' and not by their own kind
    const bool ffcs_held = q30_game_suspended(Z30SUS_FFCSCRIPTS);
    const bool screens_held = q30_version_rule(693) ? ffcs_held : q30_game_suspended(Z30SUS_SCREENSCRIPTS);

    // In a 3.0 scrolling region every screen of it runs its screen script, then every screen its
    // FFC scripts, as upstream (q30_regions.h); anywhere else, the current screen as before.
    if(!preload)
    {
        zasm30_apply_pending_warp();

        if(!screens_held && !q30_region_each_screen(Q30_EACH_SCREEN_SCRIPT, zasm30_run_screen_script_here, 0))
            zasm30_run_screen_script();
    }
    else if(!zasm30_screen_preload.empty() && !screens_held)
    {
        if(!q30_region_each_screen(Q30_EACH_SCREEN_SCRIPT, zasm30_run_screen_preload, 0))
            zasm30_run_screen_preload(0);
    }

    if(!ffcs_held && !q30_region_each_screen(preload ? Q30_EACH_FFC_PRELOAD : Q30_EACH_FFC_SCRIPTS, zasm30_run_ffc_scripts, preload))
        zasm30_run_ffc_scripts(preload);
    
    return 0;
}


///----------------------------------------------------------------------------------------------------


///----------------------------------------------------------------------------------------------------//
//Debugger and Logging Consoles


void FFScript::ZScriptConsole(bool open)
{
	al_trace("Opening ZScript Console");
	#ifdef _WIN32
	if ( open )
	{
		zscript_coloured_console.Create("ZScript Debug Console", 600, 200);
		zscript_coloured_console.cls(CConsoleLoggerEx::COLOR_BACKGROUND_BLACK);
		zscript_coloured_console.gotoxy(0,0);
		zscript_coloured_console.cprintf( CConsoleLoggerEx::COLOR_BLUE | CConsoleLoggerEx::COLOR_INTENSITY |
		CConsoleLoggerEx::COLOR_BACKGROUND_BLACK,"ZScript Debug Console\n");
		zscript_coloured_console.cprintf( CConsoleLoggerEx::COLOR_BLUE |CConsoleLoggerEx::COLOR_GREEN | CConsoleLoggerEx::COLOR_INTENSITY |
		CConsoleLoggerEx::COLOR_BACKGROUND_BLACK,"Quest Made in ZC Version %x, Build %d\n", quest_header_zelda_version, quest_header_zelda_build);
		//coloured_console.SetAsDefaultOutput();
		zscript_debugger = 1;
	}
	else
	{
		//close
		zscript_coloured_console.Close();
		zscript_debugger = 0;
	}
	#endif	
}


void FFScript::ZScriptConsolePrint(int attributes,const char *format,...)
{
	#ifdef _WIN32
	
	coloured_console.cprintf( attributes,format);
	//coloured_console.print();
	#endif	
}

#include "port/game/q30_scripts_engine.h"
#include "port/game/q30_scripts_regs.h"
#include "port/game/q30_scripts_cmds.h"
#include "port/game/q30_scripts_region.h"
#include "port/game/q30_scripts_live.h"
#include "port/game/q30_weapon_fx.h"
#include "port/game/q30_scripts_sys.h"
#include "port/game/q30_scripts_objsave.h"
#include "port/game/q30_scripts_debug.h"

std::string z30_printf_text(const std::string &format, const std::vector<long> &args)
{
    return z30_format(format, args);
}
