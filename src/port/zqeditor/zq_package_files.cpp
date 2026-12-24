// Making the folder of a packaged quest (zq_package.cpp): the player, its files and the quest, copied from
// beside ZQuest. Kept apart from the rest of ZQuest because it needs the system headers, whose names clash
// with ZQuest's own.
//
//   packages/My Game/My Game(.exe)     the player (entry/zplayer_main.cpp: works in data/ when there is one)
//   packages/My Game/data/             the quest, the player's files, zc_args.txt, zc.cfg
//
// Written for the port (ported logic from upstream ZQuest Classic 3.0's package.cpp, GPL).

#include "zq_package_files.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_stdinc.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace
{

enum { NOTHING, A_FILE, A_FOLDER };

// (a link is what it points at when copying; when clearing it is only ever taken away itself)
int what(const std::string &path)
{
    SDL_PathInfo i;

    if(!SDL_GetPathInfo(path.c_str(), &i))
        return NOTHING;

    return i.type == SDL_PATHTYPE_DIRECTORY ? A_FOLDER : i.type == SDL_PATHTYPE_NONE ? NOTHING : A_FILE;
}

bool is_link(const std::string &path)
{
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, NULL, 0);
    std::vector<wchar_t> w((size_t)(n > 0 ? n : 1), 0);
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, &w[0], n);
    const DWORD a = GetFileAttributesW(&w[0]);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
#else
    struct stat s;
    return lstat(path.c_str(), &s) == 0 && S_ISLNK(s.st_mode);
#endif
}

SDL_EnumerationResult SDLCALL add_name(void *list, const char *, const char *name)
{
    ((std::vector<std::string> *)list)->push_back(name);
    return SDL_ENUM_CONTINUE;
}

bool names_in(const std::string &dir, std::vector<std::string> &names, std::string &why)
{
    if(SDL_EnumerateDirectory(dir.c_str(), add_name, &names))
        return true;

    why = dir + " can't be read: " + SDL_GetError();
    return false;
}

bool clear_folder(const std::string &dir, std::string &why)
{
    if(!is_link(dir) && what(dir) == A_FOLDER)
    {
        std::vector<std::string> names;

        if(!names_in(dir, names, why))
            return false;

        for(size_t i = 0; i < names.size(); ++i)
            if(!clear_folder(dir + "/" + names[i], why))
                return false;
    }

    if(SDL_RemovePath(dir.c_str()))
        return true;

    why = dir + " can't be removed: " + SDL_GetError();
    return false;
}

bool make_folder(const std::string &dir, std::string &why)
{
    if(SDL_CreateDirectory(dir.c_str()))
        return true;

    why = dir + " can't be made: " + SDL_GetError();
    return false;
}

bool copy_file(const std::string &from, const std::string &to, std::string &why)
{
    if(SDL_CopyFile(from.c_str(), to.c_str()))
        return true;

    why = from + " can't be copied: " + SDL_GetError();
    return false;
}

// Files already there are written over (3.0's extra files replace the package's own).
bool copy_folder(const std::string &from, const std::string &to, std::string &why)
{
    std::vector<std::string> names;

    if(!make_folder(to, why) || !names_in(from, names, why))
        return false;

    for(size_t i = 0; i < names.size(); ++i)
    {
        const std::string a = from + "/" + names[i], b = to + "/" + names[i];
        const int t = what(a);

        if(t == A_FOLDER ? !copy_folder(a, b, why) : t == A_FILE && !copy_file(a, b, why))
            return false;
    }

    return true;
}

bool write_text(const std::string &path, const std::string &text, std::string &why)
{
    if(SDL_SaveFile(path.c_str(), text.data(), text.size()))
        return true;

    why = path + " can't be written: " + SDL_GetError();
    return false;
}

#ifdef _WIN32

std::wstring wide(const std::string &s)
{
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
    std::wstring w((size_t)(n > 0 ? n : 0), L'\0');

    if(n > 0)
        MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);

    return w;
}

BOOL CALLBACK first_name(HMODULE, LPCWSTR, LPWSTR name, LONG_PTR to)
{
    std::pair<bool, std::vector<BYTE> > *p = (std::pair<bool, std::vector<BYTE> > *)to;
    p->first = true;

    if(IS_INTRESOURCE(name))
    {
        const WORD id = (WORD)(ULONG_PTR)name;
        p->second.assign((const BYTE *)&id, (const BYTE *)&id + sizeof(id));
    }
    else
        p->second.assign((const BYTE *)name, (const BYTE *)(name + wcslen(name) + 1));

    return FALSE;
}

// The program's icon in Windows' folders: the PNG in place of the player's own (its first icon group,
// which is the one that is shown; upstream does the same to its launcher).
bool set_icon(const std::string &exe, const std::string &png)
{
    size_t size = 0;
    void *data = SDL_LoadFile(png.c_str(), &size);
    static const unsigned char sign[8] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 };

    if(!data || size < 33 || memcmp(data, sign, 8) != 0)
    {
        SDL_free(data);
        return false;
    }

    const std::wstring file = wide(exe);
    std::pair<bool, std::vector<BYTE> > group(false, std::vector<BYTE>());
    WORD language = MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL);

    if(HMODULE m = LoadLibraryExW(file.c_str(), NULL, LOAD_LIBRARY_AS_DATAFILE))
    {
        EnumResourceNamesW(m, (LPCWSTR)RT_GROUP_ICON, first_name, (LONG_PTR)&group);
        LPCWSTR id = !group.first ? NULL : group.second.size() == sizeof(WORD) ? MAKEINTRESOURCEW(*(const WORD *)&group.second[0])
                                                                                : (LPCWSTR)&group.second[0];

        if(id)
            EnumResourceLanguagesW(m, (LPCWSTR)RT_GROUP_ICON, id,
                                   [](HMODULE, LPCWSTR, LPCWSTR, WORD l, LONG_PTR to) -> BOOL { *(WORD *)to = l; return FALSE; }, (LONG_PTR)&language);

        FreeLibrary(m);
    }

    LPCWSTR id = !group.first ? MAKEINTRESOURCEW(1) : group.second.size() == sizeof(WORD) ? MAKEINTRESOURCEW(*(const WORD *)&group.second[0])
                                                                                           : (LPCWSTR)&group.second[0];
    const WORD picture = 1000;      // (an id the player's own pictures don't have)
    const unsigned char *b = (const unsigned char *)data;
    const unsigned int w = (b[16] << 24) | (b[17] << 16) | (b[18] << 8) | b[19], h = (b[20] << 24) | (b[21] << 16) | (b[22] << 8) | b[23];
    BYTE head[20] = { 0, 0, 1, 0, 1, 0, (BYTE)(w < 256 ? w : 0), (BYTE)(h < 256 ? h : 0), 0, 0, 1, 0, 32, 0,
                      (BYTE)size, (BYTE)(size >> 8), (BYTE)(size >> 16), (BYTE)(size >> 24), (BYTE)picture, (BYTE)(picture >> 8) };
    HANDLE up = BeginUpdateResourceW(file.c_str(), FALSE);
    bool ok = up && UpdateResourceW(up, (LPCWSTR)RT_GROUP_ICON, id, language, head, sizeof(head)) &&
              UpdateResourceW(up, (LPCWSTR)RT_ICON, MAKEINTRESOURCEW(picture), language, data, (DWORD)size);

    if(up)
        ok = EndUpdateResourceW(up, ok ? FALSE : TRUE) != 0 && ok;

    SDL_free(data);
    return ok;
}

#endif

} // namespace

bool zq_package_make(const ZqPackage &p, std::string &why)
{
    const char *base = SDL_GetBasePath();
    const std::string from = base ? base : "";
    const std::string data = p.folder + "/data";
#ifdef _WIN32
    const std::string player = from + "zplayer.exe", program = p.folder + "/" + p.program + ".exe";
#else
    const std::string player = from + "zplayer", program = p.folder + "/" + p.program;
#endif

    if(what(player) != A_FILE)
        return why = player + " isn't there.", false;

    if(what(p.quest) != A_FILE)
        return why = p.quest + " isn't there.", false;

    if((is_link(p.folder) || what(p.folder) != NOTHING) && !clear_folder(p.folder, why))
        return false;

    if(!make_folder(data, why))
        return false;

    // what the player can't do without, then what it uses where it is there
    static const char *const needed[] = { "zelda.dat", "fonts.dat", "sfx.dat", "qst.dat", NULL };
    static const char *const more[] = { "zelda.nsf", "zc.icn", "soundfont.sf2", NULL };
    static const char *const folders[] = { "assets", "licenses", NULL };

    for(int i = 0; needed[i]; ++i)
        if(!copy_file(from + needed[i], data + "/" + needed[i], why))
            return false;

    for(int i = 0; more[i]; ++i)
        if(what(from + more[i]) == A_FILE && !copy_file(from + more[i], data + "/" + more[i], why))
            return false;

    for(int i = 0; folders[i]; ++i)
        if(what(from + folders[i]) == A_FOLDER && !copy_folder(from + folders[i], data + "/" + folders[i], why))
            return false;

    if(!copy_file(p.quest, data + "/" + p.quest_name, why) || !write_text(data + "/zc_args.txt", p.args, why) ||
       !write_text(data + "/zc.cfg", p.config, why))
        return false;

    if(what(p.extra) == A_FOLDER && !copy_folder(p.extra, data, why))
        return false;

    if(!copy_file(player, program, why))
        return false;

    // a program library beside the player goes beside it here as well (macOS: MoltenVK)
    std::vector<std::string> names;

    if(!names_in(from.empty() ? std::string(".") : from, names, why))
        return false;

    for(size_t i = 0; i < names.size(); ++i)
    {
        const std::string &n = names[i];
        const size_t dot = n.rfind('.');
        const std::string ext = dot == std::string::npos ? std::string() : n.substr(dot);

        if((SDL_strcasecmp(ext.c_str(), ".dylib") == 0 || SDL_strcasecmp(ext.c_str(), ".dll") == 0) && what(from + n) == A_FILE &&
           !copy_file(from + n, p.folder + "/" + n, why))
            return false;
    }

#ifdef _WIN32
    const std::string icons[] = { data + "/icon.png", data + "/assets/icon.png" };

    for(int i = 0; i < 2; ++i)
        if(what(icons[i]) == A_FILE)
        {
            set_icon(program, icons[i]);        // (a picture that can't be used: the player's own stays)
            break;
        }
#else
    if(chmod(program.c_str(), 0755) != 0)
        return why = program + " can't be made a program.", false;
#endif

    return true;
}
