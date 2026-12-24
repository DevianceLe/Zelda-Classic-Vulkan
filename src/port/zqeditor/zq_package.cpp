// ZQuest's File > Export > Package (2.55 and 3.0): a folder with the player that plays just this quest, to
// give to people. packages/<title>/ is made anew each time, beside ZQuest; the files of
// packages/<title>_extra (music, a zc.cfg or zc_args.txt of one's own, assets/icon.png, assets/logo.png,
// assets/title_music.mp3) are put in last. Upstream makes these for Windows only.
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0, GPL; no jwin or Allegro code).

#include "precompiled.h" //always first

#include <stdio.h>
#include <string.h>
#include <string>

#include "zdefs.h"
#include "zquest.h"
#include "zq_class.h"
#include "zq_ask.h"
#include "zq_compile_proc.h"
#include "zq_package_files.h"

extern bool saved, first_save;
extern char *filepath;
extern zquestheader header;
int onSave();
int onSaveAs();

namespace
{

// Upstream's sanitize_spaces_ok, for ZQuest's own titles (one byte a letter): letters, digits, _ + - and
// single spaces stay, anything else in a row becomes one -.
std::string clean_name(const char *title, size_t max)
{
    std::string s;

    for(size_t i = 0; i < max && title[i]; ++i)
    {
        const unsigned char c = (unsigned char)title[i];
        const bool keep = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '+' || c == '-';

        if(keep)
            s += (char)c;
        else if(c <= ' ')
        {
            if(!s.empty() && s[s.size() - 1] != ' ')
                s += ' ';
        }
        else if(s.empty() || s[s.size() - 1] != '-')
            s += '-';
    }

    while(!s.empty() && s[s.size() - 1] == ' ')
        s.erase(s.size() - 1);

    // (names Windows keeps for itself, and one the package's own folder has)
    static const char *const taken[] = { "con", "prn", "aux", "nul", "data", NULL };

    for(int i = 0; taken[i]; ++i)
        if(stricmp(s.c_str(), taken[i]) == 0)
            s += "-quest";

    if(s.size() == 4 && (ustrnicmp(s.c_str(), "com", 3) == 0 || ustrnicmp(s.c_str(), "lpt", 3) == 0) && s[3] >= '0' && s[3] <= '9')
        s += "-quest";

    return s.empty() ? std::string("Quest") : s;
}

std::string in_quotes(const std::string &s)
{
    std::string q = "\"";

    for(size_t i = 0; i < s.size(); ++i)
    {
        if(s[i] == '"' || s[i] == '\\')
            q += '\\';

        q += s[i];
    }

    return q + "\"";
}

// The settings a new player starts with, where they differ from what the program itself takes when there
// are none (packaging/windows/zc.cfg): not the ones of whoever makes the package.
const char fresh_config[] =
    "[zeldadx]\n"
    "fullscreen = 0\n"
    "key_a = 26\n"
    "key_b = 24\n"
    "key_l = 1\n"
    "key_r = 19\n"
    "key_ex3 = 3\n"
    "key_ex4 = 22\n"
    "key_cheatmod_a1 = 117\n"
    "key_cheatmod_a2 = 118\n"
    "title = 3\n"
    "use_sfx_dat = 0\n"
    "doublebuffer = 1\n"
    "frame_rest_suggest = 1\n"
    "\n"
    "[SAVEFILE]\n"
    "save_filename = zc.sav\n"
    "\n"
    "[zplayer]\n"
    "fullscreen_mode = borderless\n"
    "scaling = fit\n";

} // namespace

// The same under a name of its own (the switch -package): NULL for the quest's title.
bool zq_package_quest_as(const char *quest, const char *as, std::string &where, std::string &why);

// Makes the package of the quest file open; where: its folder as shown to the user.
bool zq_package_quest(const char *quest, std::string &where, std::string &why)
{
    return zq_package_quest_as(quest, NULL, where, why);
}

bool zq_package_quest_as(const char *quest, const char *as, std::string &where, std::string &why)
{
    const std::string name = as && *as ? clean_name(as, strlen(as)) : clean_name(header.title, sizeof(header.title));
    const std::string root = zq_program_dir() + "packages";
    std::string file = quest ? quest : "";
    const size_t cut = file.find_last_of("/\\");

    if(cut != std::string::npos)
        file = file.substr(cut + 1);

    // a name every system can write; the quest's music folder is called after it (<quest>.qst_music), and
    // so keeps its name wherever that is possible
    bool plain = file.size() > 4 && stricmp(file.c_str() + file.size() - 4, ".qst") == 0;

    for(size_t i = 0; i < file.size(); ++i)
        plain = plain && (unsigned char)file[i] >= ' ' && (unsigned char)file[i] < 127 && !strchr("\"*/:<>?\\|", file[i]);

    if(!plain)
        file = name + ".qst";

    ZqPackage p;
    p.folder = root + "/" + name;
    p.extra = root + "/" + name + "_extra";
    p.program = name;
    p.quest = zq_full_path(quest);
    p.quest_name = file;
    p.args = "-only " + in_quotes(file) + " -window-title " + in_quotes(name);
    p.config = fresh_config;
    where = "packages/" + name;
    return zq_package_make(p, why);
}

// File > Export > Package.
int onExport_Package()
{
    if(!first_save || !saved)       // what is packaged is the file
    {
        if(first_save)
            onSave();
        else
            onSaveAs();

        if(!first_save || !saved)   // (cancelled, or refused)
            return D_O_K;
    }

    std::string where, why;

    if(!zq_package_quest(filepath, where, why))
    {
        zq_tell("Packaging Failed", why);
        return D_O_K;
    }

    zq_tell("Packaging Complete",
            "Package saved to " + where + ", beside ZQuest.\n\n"
            "It is all somebody needs to play this quest: they start the program in it, which offers nothing but this quest. "
            "It runs on the system it was made on.\n\n"
            "To add files, such as music, put them in a folder named " + where + "_extra and make the package again: they are copied into "
            "its data folder last. assets/icon.png there is the program's icon, assets/logo.png the picture on its title "
            "screen, assets/title_music.mp3 the title's music, and zc_args.txt holds the switches it starts with (-standalone in place "
            "of -only starts the quest without the file select screen).");
    return D_O_K;
}
