// The saved games' backups, as 3.0 keeps them: before a new file takes the old one's place, the old one is
// copied to backup/<name>/<name>-backup-NNN.<its ending> in the saves' folder, numbered after the newest
// there. The oldest past [zeldadx] save_backups (10; 0 keeps none, -1 all) go once the new file is in place.
//
// Written for the port (behavior from upstream ZQuest Classic 3.0: zc/saves.cpp, GPL).

#include "precompiled.h" //always first

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <algorithm>
#include <string>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#else
#include <dirent.h>
#endif

#include "zc_alleg.h"
#include "port/game/save_backups.h"

namespace
{

struct Backups
{
    std::string folder, dir, start, ending;     // the saves' folder, the backups' (each with its slash or
                                                // empty), "<name>-backup-", ".sav"
    std::vector<int> numbers;                   // oldest first
};

void note(Backups &b, const std::string &name)
{
    if(name.size() <= b.start.size() + b.ending.size() || name.compare(0, b.start.size(), b.start) ||
       name.compare(name.size() - b.ending.size(), std::string::npos, b.ending))
        return;

    const std::string digits = name.substr(b.start.size(), name.size() - b.start.size() - b.ending.size());

    if(digits.size() <= 9 && digits.find_first_not_of("0123456789") == std::string::npos)
        b.numbers.push_back(atoi(digits.c_str()));
}

#ifdef _WIN32
int note_found(AL_CONST char *path, int, void *param)
{
    note(*(Backups *)param, get_filename(path));
    return 0;
}
#endif

Backups find(const char *file)
{
    Backups b;
    const std::string name = get_filename(file);
    const size_t dot = name.rfind('.');
    const std::string stem = name.substr(0, dot);
    b.folder = std::string(file).substr(0, strlen(file) - name.size());
    b.dir = b.folder + "backup/" + stem + "/";
    b.start = stem + "-backup-";
    b.ending = dot == std::string::npos ? "" : name.substr(dot);
#ifdef _WIN32
    for_each_file_ex((b.dir + "*").c_str(), 0, FA_DIREC | FA_LABEL, note_found, &b);
#else

    if(DIR *dir = opendir(b.dir.c_str()))
    {
        while(const dirent *e = readdir(dir))
            note(b, e->d_name);

        closedir(dir);
    }

#endif
    std::sort(b.numbers.begin(), b.numbers.end());
    return b;
}

std::string name_of(const Backups &b, int number)
{
    char digits[16];
    snprintf(digits, sizeof(digits), "%03d", number);
    return b.dir + b.start + digits + b.ending;
}

bool make_folder(const std::string &dir)
{
#ifdef _WIN32
    return _mkdir(dir.c_str()) == 0 || errno == EEXIST;
#else
    return mkdir(dir.c_str(), 0755) == 0 || errno == EEXIST;
#endif
}

bool copy(const char *from, const char *to)
{
    FILE *in = fopen(from, "rb");

    if(!in)
        return false;

    FILE *out = fopen(to, "wb");
    bool good = out != NULL;
    char part[16384];

    for(size_t n; good && (n = fread(part, 1, sizeof(part), in)) > 0;)
        good = fwrite(part, 1, n, out) == n;

    good = good && !ferror(in);
    fclose(in);

    if(out && fclose(out) != 0)
        good = false;

    if(out && !good)
        delete_file(to);

    return good;
}

} // namespace

bool save_copy_file(const char *from, const char *to)
{
    return copy(from, to);
}

// With the folders above it. Only a file written there shows on every system that saves will be, too.
bool save_make_folder(const char *folder)
{
    const std::string dir = folder;

    for(size_t i = 1; i < dir.size(); ++i)
        if(dir[i] == '/' || dir[i] == '\\')
            make_folder(dir.substr(0, i));

    make_folder(dir);
    const std::string probe = dir + "/zc_probe.tmp";
    FILE *f = fopen(probe.c_str(), "wb");

    if(!f)
        return false;

    fclose(f);
    remove(probe.c_str());
    return true;
}

static int save_backups_kept()
{
    return get_config_int("zeldadx", "save_backups", 10);
}

void save_backups_add(const char *file)
{
    if(!save_backups_kept() || !exists(file))
        return;

    const Backups b = find(file);
    const std::string to = name_of(b, b.numbers.empty() ? 1 : b.numbers.back() + 1);

    if(!make_folder(b.folder + "backup") || !make_folder(b.dir.substr(0, b.dir.size() - 1)) || !copy(file, to.c_str()))
        al_trace("The saved games' backup %s could not be written\n", to.c_str());
}

void save_backups_prune(const char *file)
{
    const int keep = save_backups_kept();

    if(keep < 0)
        return;

    const Backups b = find(file);

    for(size_t i = 0; i + keep < b.numbers.size(); ++i)
        delete_file(name_of(b, b.numbers[i]).c_str());
}
