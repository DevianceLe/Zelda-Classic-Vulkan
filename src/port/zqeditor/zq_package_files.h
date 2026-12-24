// The files of a packaged quest (zq_package_files.cpp): copying and clearing folders with SDL's file functions.
// Names are ZQuest's own (UTF-8 where the system's are).

#ifndef ZQ_PACKAGE_FILES_H
#define ZQ_PACKAGE_FILES_H

#include <string>

struct ZqPackage
{
    std::string folder;     // where it goes (packages/My Game), no separator at the end
    std::string extra;      // a folder whose files are put in last (packages/My Game_extra), if it is there
    std::string program;    // the program's name in it, without .exe
    std::string quest;      // the quest file
    std::string quest_name; // what it is called in the package
    std::string args;       // zc_args.txt
    std::string config;     // zc.cfg
};

// Makes the package anew; false with why set.
bool zq_package_make(const ZqPackage &p, std::string &why);

#endif
