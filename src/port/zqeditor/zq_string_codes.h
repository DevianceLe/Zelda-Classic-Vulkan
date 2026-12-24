// The control codes of message strings: what each does and what its arguments are, for 2.53, 2.55 and 3.0
// quests (zq_string_codes.cpp). The Strings Help window lists them.

#ifndef ZQ_STRING_CODES_H
#define ZQ_STRING_CODES_H

#include <stdio.h>
#include <string>

// What an argument is (what a window could offer for it).
enum ZqCodeArg
{
    scaNONE, scaNUMBER, scaCSET, scaCOLOR, scaSPEED, scaFRAMES, scaFONT, scaSHADOW, scaSTRING, scaITEM, scaCOUNTER, scaPERCENT,
    scaLEVEL, scaDMAP, scaMAP, scaSCREEN, scaREGISTER, scaVALUE, scaX, scaY, scaEFFECT, scaSFX, scaMIDI, scaMUSIC, scaREFRESH,
    scaTILE, scaPIXELS, scaTILES, scaFLIP, scaPOSITION, scaSCREENSTATE, scaEXSTATE, scaGLOBALSTATE, scaLEVELSTATE, scaLEVELITEM,
    scaONOFF, scaTIMER, scaSCRIPT, scaBOTTLE, scaCOPYCAT
};

enum { ZQ_CODE_ARGS = 6 };

struct ZqStringCode
{
    short code;
    short since;                    // 0x253, 0x255 or 0x300
    short group;                    // zq_string_code_groups
    const char *name;               // as 2.55 and 3.0 write it in a string kept as text
    unsigned char arg[ZQ_CODE_ARGS];
    const char *args;               // the arguments' names, "cset, color"
    const char *what;
};

extern const char *const zq_string_code_groups[];
extern const ZqStringCode zq_string_codes[];
extern const int zq_string_code_count;

int zq_string_code_args(const ZqStringCode &c);     // how many arguments it must have
void zq_strings_help();                             // the window
int zq_string_codes_test(FILE *out);                // the table against the reader's own (-qst-hotkeys-test)

#endif
