// ZASM commands from 2.55 and 3.0 that run_script doesn't handle inline. Upstream's numbers
// (q30_scripts_defs.h); behaviour ported from engine/src/zc/ffscript.cpp and scripting/types.

#ifndef ZC_Q30_SCRIPTS_CMDS_H
#define ZC_Q30_SCRIPTS_CMDS_H

#include <algorithm>
#include <ctype.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#include <io.h>
#else
#include <dirent.h>
#include <strings.h>
#include <unistd.h>
#define strnicmp strncasecmp
#endif

extern ffscript *zasm30_stream;

// Upstream's ustricmp and ustrnicmp as its players run them: on UTF-8 text (Allegro's default
// format, which upstream keeps outside the ending), so "É" and "é" are equal and n counts
// characters, whatever text format this engine runs in (2.53's ASCII). Upstream 2.55.19
// (637497cd1) moved stricmp() onto ustricmp to match strnicmp(), which already used ustrnicmp.
static int z30_utf8_stricmp(const char *a, const char *b, int n = -1)
{
    const int was = get_uformat();
    set_uformat(U_UTF8);
    const int r = n < 0 ? ustricmp(a, b) : ustrnicmp(a, b, n);
    set_uformat(was);
    return r;
}

#include "q30_scripts_light.h"
#include "subscr.h"
#include "q30_scripts_subscr.h"
#include "q30_scripts_save.h"
#include "q30_scripts_data.h"

// ---- bitmaps ------------------------------------------------------------------------------------
// A script bitmap reference: 0 none; 10..17 the render targets; 1000+ a bitmap the script made.

static std::map<long, BITMAP *> zasm30_bitmaps;
// Bitmaps a failed bitmap->Read() left blank: upstream gives them a 256x176 picture but keeps the
// width and height it cleared, so Width and Height read 0 until the bitmap is made again.
static std::set<long> zasm30_bitmap_unsized;

// Upstream keeps every bitmap-> command until its layer is drawn, so those on a lower layer come
// first, whatever order the script gave them in. Here they run at once, except most of those on a
// layer above 0: they wait here, by bitmap, and run in their layers' order when something else
// needs the bitmap (z30_bitmap) or the frame's drawing starts (zasm30_run_waiting_draws).
struct Z30BitmapCommand
{
    int sdci[20];               // as zasm30_draw_now or zasm30_draw_cmd takes it
    std::string text;
    std::vector<long> v;
};

static std::map<long, std::vector<Z30BitmapCommand> > z30_waiting_draws;
static void z30_run_waiting(long ref);

// The bitmap as it is, for a check or its size: what waits for it goes on waiting.
static BITMAP *z30_bitmap_peek(long ref)
{
    // Game->LoadBitmapID(RT_SCREEN .. RT_BITMAP6) gives 9..16. 3.0 (upstream GetScriptBitmap):
    // 10..16 the render targets 0..6, 9 the screen, which only drawing time has (Blit puts it
    // with the screen's drawing). 2.55.18 reads them all as render targets 9..16: none.
    if(ref >= 9 && ref < 17)
        return (zasm30_ffscript_version >= 23 && ref >= 10) ? zscriptDrawingRenderTarget->GetBitmapPtr(ref - 10) : NULL;

    std::map<long, BITMAP *>::iterator it = zasm30_bitmaps.find(ref);
    return it == zasm30_bitmaps.end() ? NULL : it->second;
}

static BITMAP *z30_bitmap(long ref)
{
    z30_run_waiting(ref);
    return z30_bitmap_peek(ref);
}

static long z30_new_bitmap(int w, int h)
{
    w = vbound(w, 1, 4096);
    h = vbound(h, 1, 4096);

    BITMAP *bmp = create_bitmap_ex(8, w, h);

    if(!bmp)
        return 0;

    clear_bitmap(bmp);
    const long id = zasm30_object_id_new();      // (upstream's shared object ids)
    zasm30_bitmaps[id] = bmp;
    zasm30_obj_new(id);     // (version 28 on: counted, q30_scripts_arrays.h)
    return id;
}

static void z30_free_bitmap(long ref)
{
    zasm30_bitmap_unsized.erase(ref);
    z30_waiting_draws.erase(ref);

    std::map<long, BITMAP *>::iterator it = zasm30_bitmaps.find(ref);

    if(it != zasm30_bitmaps.end())
    {
        destroy_bitmap(it->second);
        zasm30_bitmaps.erase(it);
        zasm30_object_id_free(ref);
    }
}

// The array collector (zasm30_collect) marks the bitmaps a script made that are still referred
// to; with `sweep`, the others are freed. Script drawing to the screen copies a bitmap's pixels
// when the command is given, so no queued command needs one later.
static std::set<long> zasm30_bitmap_marks;

static bool zasm30_mark_bitmap(long v)
{
    if(v < 1000 || !zasm30_bitmaps.count(v))
        return false;

    zasm30_bitmap_marks.insert(v);
    return true;
}

static void zasm30_sweep_bitmaps(bool sweep)
{
    if(sweep)
    {
        for(std::map<long, BITMAP *>::iterator it = zasm30_bitmaps.begin(); it != zasm30_bitmaps.end(); )
        {
            if(it->first >= 1000 && !zasm30_bitmap_marks.count(it->first))
            {
                destroy_bitmap(it->second);
                z30_waiting_draws.erase(it->first);
                zasm30_object_id_free(it->first);
                zasm30_bitmaps.erase(it++);
            }
            else
                ++it;
        }
    }

    zasm30_bitmap_marks.clear();
}

// ---- RNG and stack objects (a list of user objects, ids from 1) ---------------------------------

static std::map<long, int> zasm30_rngs;          // a randgen object: its generator, zc_rng_user[n]
static std::map<long, std::vector<long> > zasm30_stacks;
static std::map<long, std::vector<byte> > zasm30_stack_types;       // ... which entries are objects (version 28 on)
static long zasm30_next_stack = 0x7E300001;     // Z30_STACK_BASE + 1 (below)

// a randgen object's generator, as upstream's checkRNG: the null object (RandGen) is the engine's own
static zc_mt *z30_rng(long ref)
{
    if(ref == 0)
        return &zc_rng_main;

    std::map<long, int>::const_iterator it = zasm30_rngs.find(ref);
    return it == zasm30_rngs.end() ? NULL : &zc_rng_user[it->second];
}

// ---- script files and directories ------------------------------------------------------------
// As upstream: a script can only reach Files/<quest name>/ beside the player.

enum { Z30_MAX_FILES = 256, Z30_MAX_DIRS = 256, Z30_MAX_STACKS = 256, Z30_MAX_ARRAY = 214748 };

// From ZScript version 25 upstream counts the references to a file, directory or stack: Free()
// does nothing, and the object goes (a file closes) when the last reference does. Here the
// collector (zasm30_collect) finds the ones scripts still refer to, when a file is about to be
// opened or removed and when a table is full. Their ids sit in ranges of their own, so a plain
// number in a script's variable isn't taken for one.
enum { Z30_FILE_BASE = 0x7E100000, Z30_DIR_BASE = 0x7E200000, Z30_STACK_BASE = 0x7E300000, Z30_HANDLE_END = 0x7E400000 };
static std::set<long> zasm30_handle_marks;

static bool z30_counted() { return zasm30_zscript_version >= 25; }

// As many as there can be of a kind: those that only refer to each other go first (upstream's
// UserDataContainer::create).
static void zasm30_make_room(bool full)
{
    if(full && zasm30_gc_arrays())
        zasm30_collect();
}

// A file's or directory's id is from the shared object pool (upstream's user_files /
// user_dirs.get_free); these say which slot each id names.
static std::map<long, int> zasm30_file_ids, zasm30_dir_ids;

static bool zasm30_mark_handle(long v)
{
    // (pool ids; the counted ones are also generators, palettes and weapondata)
    if(zasm30_stacks.count(v) || zasm30_file_ids.count(v) || zasm30_dir_ids.count(v) || zasm30_obj_refs.count(v))
    {
        zasm30_handle_marks.insert(v);
        return true;
    }

    if(v < Z30_FILE_BASE || v >= Z30_HANDLE_END)
        return false;

    zasm30_handle_marks.insert(v);
    return true;
}

struct Z30File
{
    bool used;
    FILE *f;
    std::string path;
    long id;
};

struct Z30Dir
{
    bool used;
    std::string path;
    long id;
    std::vector<std::string> names;
};

static Z30File z30_files[Z30_MAX_FILES];
static Z30Dir z30_dirs[Z30_MAX_DIRS];

static std::string z30_files_base()
{
    extern char *qstpath;
    std::string name = qstpath ? qstpath : "";
    const size_t slash = name.find_last_of("/\\");

    if(slash != std::string::npos)
        name = name.substr(slash + 1);

    const size_t dot = name.rfind('.');

    if(dot != std::string::npos)
        name = name.substr(0, dot);

    return "Files/" + (name.empty() ? std::string("quest") : name);
}

static std::string z30_lower(std::string s)
{
    for(size_t n = 0; n < s.size(); ++n)
        s[n] = (char)tolower((unsigned char)s[n]);

    return s;
}

// A Windows device name (one part of a path): what comes before the first dot, less any spaces
// before it, in any case ("nul.txt", "Com1.png", "aux .txt"). Upstream's parse_user_path
// (dd83933b0) refuses these as a script file's name on every platform. With `windows`, also the
// other names Windows takes for a device: COM and LPT with a superscript 1-3 (a cp1252 byte or
// UTF-8) and the console's.
static bool z30_device_name(const std::string &name, bool windows)
{
    static const char reserved[] = " aux com1 com2 com3 com4 com5 com6 com7 com8 com9 con lpt1 lpt2 lpt3 lpt4 lpt5 lpt6 lpt7 lpt8 lpt9 nul prn ";
    std::string device = z30_lower(name.substr(0, name.find('.')));

    while(!device.empty() && device[device.size() - 1] == ' ')
        device.erase(device.size() - 1);

    if(device.empty())
        return false;

    if(std::string(reserved).find(" " + device + " ") != std::string::npos)
        return true;

    if(!windows)
        return false;

    if(device == "conin$" || device == "conout$")
        return true;

    if(device.size() < 4 || (device.compare(0, 3, "com") != 0 && device.compare(0, 3, "lpt") != 0))
        return false;

    const std::string digit = device.substr(3);
    return digit == "\xb9" || digit == "\xb2" || digit == "\xb3"
           || digit == "\xc2\xb9" || digit == "\xc2\xb2" || digit == "\xc2\xb3";
}

// Windows: whether a path would reach a device (any part of it a device name). Every script file
// operation asks first, so nothing a script names opens a device (a COM port, the printer), not
// even to look at it (stat opens it there). Elsewhere these names are ordinary files.
static bool z30_opens_device(const std::string &path)
{
#ifdef _WIN32
    size_t start = 0;

    while(start <= path.size())
    {
        size_t end = path.find_first_of("/\\", start);

        if(end == std::string::npos)
            end = path.size();

        if(z30_device_name(path.substr(start, end - start), true))
            return true;

        start = end + 1;
    }
#else
    (void)path;
#endif
    return false;
}

// A music file a 2.55/3.0 quest names (a script's PlayEnhancedMusic and crossfades, music data,
// a DMap's music a script set): the same check, so on Windows "COM1.ogg" never opens the port
// (q30_audio.cpp's load_for_quest asks before it looks for the file).
bool q30_music_opens_device(const char *filename)
{
    return filename && z30_opens_device(filename);
}

// A script file's own name (upstream parse_user_path, on every platform): no trailing dot or
// space (Windows drops them), no device name.
static bool z30_file_name_ok(const std::string &name)
{
    if(name.empty() || name[name.size() - 1] == '.' || name[name.size() - 1] == ' ')
        return false;

    return !z30_device_name(name, false);
}

// Scripts can't create programs. The list is upstream's, from fileinfo.com's executable types,
// with the libraries, installers, shortcuts and shell and other scripts upstream 2.55.18 added.
static bool z30_extension_ok(const std::string &name)
{
    static const char banned[] = " .xlm .caction .8ck .actc .a6p .m3g .run .workflow .otm .apk .fxp .73k .0xe .exe .cmd .jsx .scar .wcm .jar .ebs2 .ipa .xap .ba_ .ac .bin .vlx .icd .elf .xbap .89k .widget .a7r .ex_ .zl9 .cgi .scr .coffee .ahk .plsc .air .ear .app .scptd .xys .hms .cyw .ebm .pwc .xqt .msl .seed .vexe .ebs .mcr .gpu .celx .wsh .frs .vxp .action .com .out .gadget .command .script .rfu .tcp .ex4 .bat .cof .phar .rxe .scb .ms .isu .fas .mlx .gpe .mrp .u3p .js .acr .epk .exe1 .jsf .rbf .rgs .vpm .ecf .hta .dld .applescript .prg .pyc .spr .nexe .server .appimage .pyo .dek .mrc .fpi .rpj .iim .vbs .pif .mel .scpt .csh .paf .ws .mm .acc .ex5 .mac .plx .snap .ps1 .vdo .mxe .gs .osx .sct .wiz .x86 .e_e .fky .azw2 .actm .cel .tiapp .thm .kix .wsf .vbe .lo .ls .tms .ezs .ds .n .esh .vbscript .arscript .qit .pex .dxl .wpm .s2a .sca .prc .shb .rbx .jse .beam .udf .mem .kx .ksh .rox .upx .mam .btm .es .asb .ipf .mio .sbs .hpf .ita .eham .ezt .dmc .qpx .ore .ncl .exopc .smm .pvd .ham .wpk .application .appref-ms .bash .chm .cpl .desktop .drv .dylib .inetloc .library-ms .lnk .msc .msi .msp .ocx .php .pl .psd1 .psm1 .py .pyw .rb .reg .scf .settingcontent-ms .sh .so .sys .terminal .url .vb .webloc .website .wsc .zsh ";
    const size_t dot = name.rfind('.');

    return dot == std::string::npos
           || std::string(banned).find(" " + z30_lower(name.substr(dot)) + " ") == std::string::npos;
}

// Turns a script's path into one inside the quest's folder; false if it would leave it.
static bool z30_resolve_path(const std::string &user, bool is_file, std::string &out)
{
    std::vector<std::string> parts;
    std::string cur;

    for(size_t n = 0; n <= user.size(); ++n)
    {
        const char c = n < user.size() ? user[n] : '/';

        if((unsigned char)c < 32 || strchr("<>|?*&^$#\":", c))
            return false;

        if(c != '/' && c != '\\')
        {
            cur += c;
            continue;
        }

        if(cur == "..")
        {
            if(parts.empty())
                return false;

            parts.pop_back();
        }
        else if(!cur.empty() && cur != ".")
            parts.push_back(cur);

        cur.clear();
    }

    if(is_file)
    {
        const char last = user.empty() ? '/' : user[user.size() - 1];

        if(parts.empty() || last == '/' || last == '\\' || !z30_extension_ok(parts.back()) || !z30_file_name_ok(parts.back()))
            return false;
    }

    out = z30_files_base();

    for(size_t n = 0; n < parts.size(); ++n)
        out += "/" + parts[n];

    return true;
}

// Without quest rule 678 (upstream parse_legacy_user_path, after get_filestr's trimming of
// slashes at both ends): a path relative to the program's folder that can't leave it.
static bool z30_legacy_path(std::string user, std::string &out)
{
    const size_t first = user.find_first_not_of('/');

    if(first != std::string::npos)
        user = user.substr(first);

    const size_t last = user.find_last_not_of('/');

    if(last != std::string::npos)
        user = user.substr(0, last + 1);

    if(user.find(':') != std::string::npos || (!user.empty() && (user[0] == '/' || user[0] == '\\')))
        return false;

    int depth = 0;
    std::string cur;

    for(size_t n = 0; n <= user.size(); ++n)
    {
        const char c = n < user.size() ? user[n] : '/';

        if(n < user.size() && (unsigned char)c < 32)
            return false;

        if(c != '/' && c != '\\')
        {
            cur += c;
            continue;
        }

        if(cur == "..")
        {
            if(--depth < 0)
                return false;
        }
        else if(!cur.empty() && cur != ".")
            ++depth;

        cur.clear();
    }

    out = user;
    return true;
}

static void z30_make_dirs_for(const std::string &file)
{
    if(z30_opens_device(file))
        return;

    for(size_t n = file.find('/'); n != std::string::npos; n = file.find('/', n + 1))
    {
#ifdef _WIN32
        _mkdir(file.substr(0, n).c_str());
#else
        mkdir(file.substr(0, n).c_str(), 0755);
#endif
    }
}

// upstream util::checkPath: a directory, or a regular file (a device is neither)
static bool z30_path_is(const std::string &path, bool dir)
{
    struct stat info;

    if(z30_opens_device(path) || stat(path.c_str(), &info) != 0)
        return false;

    return (info.st_mode & S_IFMT) == (dir ? S_IFDIR : S_IFREG);
}

static Z30File *z30_file(long ref, bool need_open)
{
    std::map<long, int>::const_iterator it = zasm30_file_ids.find(ref);

    if(it == zasm30_file_ids.end() || !z30_files[it->second].used)
        return NULL;

    Z30File *f = &z30_files[it->second];
    return need_open && !f->f ? NULL : f;
}

// File->PutChar and ->UngetChar's character (upstream 3d95e8a92): a string's characters are
// 0-255, and -128 to -1 are taken as they are too, for scripts written when characters outside
// ASCII were negative. Anything else is logged and wraps to a byte. (Cast to char, 255 became
// EOF, which ungetc refuses.)
static int z30_file_char(long c, const char *what)
{
    if(c < -128 || c > 255)
    {
        Z_scripterrlog("Invalid character val %ld passed to %s(); value will overflow.\n", c, what);
        c = (byte)c;
    }

    return (int)c;
}

static void z30_file_close(Z30File *f)
{
    if(f->f)
        fclose(f->f);

    f->f = NULL;
    f->path.clear();
}

// A file or directory goes: its slot is free and its id back in the pool.
static void z30_file_release(Z30File *f)
{
    z30_file_close(f);
    f->used = false;

    if(f->id)
    {
        zasm30_file_ids.erase(f->id);
        zasm30_object_id_free(f->id);
        f->id = 0;
    }
}

static void z30_dir_release(Z30Dir *d)
{
    d->used = false;
    d->names.clear();

    if(d->id)
    {
        zasm30_dir_ids.erase(d->id);
        zasm30_object_id_free(d->id);
        d->id = 0;
    }
}

// Before a file is opened or removed: closes the files no script refers to any more.
static void z30_collect_open_files()
{
    if(!z30_counted())
        return;

    for(int n = 0; n < Z30_MAX_FILES; ++n)
    {
        if(z30_files[n].used && z30_files[n].f)
        {
            zasm30_collect();
            return;
        }
    }
}

static long z30_new_file()
{
    for(int pass = 0; pass < 2; ++pass)
    {
        for(int n = 0; n < Z30_MAX_FILES; ++n)
        {
            if(!z30_files[n].used)
            {
                const long id = zasm30_object_id_new();     // (upstream's shared object ids)

                if(!id)
                    return 0;

                z30_files[n].used = true;
                z30_files[n].f = NULL;
                z30_files[n].path.clear();
                z30_files[n].id = id;
                zasm30_file_ids[id] = n;
                zasm30_obj_new(id);     // (version 28 on: counted, q30_scripts_arrays.h)
                return id;
            }
        }

        if(pass || !z30_counted())
            break;

        zasm30_collect();
    }

    Z_scripterrlog("Scripts have used all %d files.\n", (int)Z30_MAX_FILES);
    return 0;
}

// fopen ends the program on some bad mode strings, so only plain ones get through.
static bool z30_mode_ok(const char *mode)
{
    if(!mode[0] || !strchr("rwa", mode[0]) || strlen(mode) > 4)
        return false;

    return strspn(mode + 1, "+bt") == strlen(mode + 1);
}

static void z30_file_open(long path_ptr, const char *mode)
{
    string user;
    std::string path;
    ArrayH::getString(zasm30_aptr(path_ptr), user, 512);
    ri->d[2] = 0;
    ri->d[3] = 0;

    if(getenv("ZC_Q30_TRACE"))      // diagnostics: the files the quest's scripts open
        al_trace("q30: script opens file '%s' mode '%s'\n", user.c_str(), mode);

    z30_collect_open_files();

    if(!z30_mode_ok(mode) || !z30_resolve_path(user, true, path))
    {
        Z_scripterrlog("Script tried to open a bad file path or mode: '%s', '%s'.\n", user.c_str(), mode);
        return;
    }

    Z30File *f = z30_file(Z30_REF(FILE), false);

    if(!f)
    {
        Z30_REF(FILE) = z30_new_file();
        f = z30_file(Z30_REF(FILE), false);
    }

    ri->d[3] = Z30_REF(FILE);

    if(!f)
        return;

    z30_file_close(f);

    if(strchr(mode, 'w') || strchr(mode, 'a'))
        z30_make_dirs_for(path);

    f->f = z30_opens_device(path) ? NULL : fopen(path.c_str(), mode);

    if(f->f)
    {
        f->path = path;
        ri->d[2] = 10000;
    }
    else
        Z_scripterrlog("Script failed to open path '%s'.\n", path.c_str());
}

// Arrays grow to fit what is read into them (ArrayH::canGrow: unless the quest has them cut it short).
static void z30_fit_array(long ptr, ZScriptArray &a, long size)
{
    if(ArrayH::canGrow(ptr) && size > (long)a.Size() && size <= Z30_MAX_ARRAY)
        zasm30_resize_array(a, size);
}

// The start of every array read and write: the open file and the part of the array to use.
static Z30File *z30_array_args(ZScriptArray *&a, long &pos, long &count, bool reading)
{
    a = &ArrayH::getArray(zasm30_aptr(get_register(sarg1)));
    count = get_register(sarg2) / 10000;
    pos = zc_max(ri->d[0] / 10000, 0L);
    ri->d[2] = 0;

    Z30File *f = z30_file(Z30_REF(FILE), true);

    if(!f || count == 0 || a == &INVALIDARRAY)
        return NULL;

    if(reading && count > 0)
        z30_fit_array(zasm30_aptr(get_register(sarg1)), *a, pos + count);

    const long size = (long)a->Size();

    if(size <= 0 || pos >= size)
        return NULL;

    if(count < 0 || count > size - pos)
        count = size - pos;

    return f;
}

static void z30_file_read_chars()
{
    ZScriptArray *a;
    long pos, count;
    Z30File *f = z30_array_args(a, pos, count, true);

    if(!f)
        return;

    const long limit = pos + count;
    long q, got = 0;

    for(q = pos; q < limit; ++q)
    {
        const int c = fgetc(f->f);

        if(c <= 0 || feof(f->f) || ferror(f->f))
            break;

        (*a)[q] = c * 10000;
        ++got;
    }

    if(q >= limit)
    {
        --q;
        --got;
        ungetc((int)((*a)[q] / 10000), f->f);       // the last slot has to hold the terminator
    }

    (*a)[q] = 0;
    ri->d[2] = got * 10000;
}

static void z30_file_read_bytes()
{
    ZScriptArray *a;
    long pos, count;
    Z30File *f = z30_array_args(a, pos, count, true);

    if(!f)
        return;

    std::vector<unsigned char> data(count);
    ri->d[2] = (long)fread(&data[0], 1, count, f->f) * 10000;

    for(long q = 0; q < count; ++q)
        (*a)[pos + q] = data[q] * 10000;
}

static void z30_file_read_ints()
{
    ZScriptArray *a;
    long pos, count;
    Z30File *f = z30_array_args(a, pos, count, true);

    if(!f)
        return;

    std::vector<int> data(count);
    ri->d[2] = (long)fread(&data[0], 4, count, f->f) * 10000;

    for(long q = 0; q < count; ++q)
        (*a)[pos + q] = data[q];
}

static void z30_file_read_line()
{
    const long ptr = zasm30_aptr(get_register(sarg1));
    ZScriptArray &a = ArrayH::getArray(ptr);
    ri->d[2] = 0;
    Z30File *f = z30_file(Z30_REF(FILE), true);

    if(!f || &a == &INVALIDARRAY)
        return;

    const bool growable = ArrayH::canGrow(ptr);
    const size_t limit = growable ? Z30_MAX_ARRAY - 1 : (a.Size() ? a.Size() - 1 : 0);
    std::string line;

    while(line.size() < limit)
    {
        const int c = fgetc(f->f);

        if(c <= 0 || feof(f->f) || ferror(f->f))
            break;

        line += (char)c;

        if(c == '\n')
            break;
    }

    z30_fit_array(ptr, a, (long)line.size() + 1);

    if(a.Size() == 0)
        return;

    for(size_t q = 0; q < line.size() && q + 1 < a.Size(); ++q)
        a[q] = (unsigned char)line[q] * 10000;

    a[zc_min((dword)line.size(), a.Size() - 1)] = 0;
    ri->d[2] = (long)line.size() * 10000;
}

static void z30_file_write_chars()
{
    ZScriptArray *a;
    long pos, count;
    Z30File *f = z30_array_args(a, pos, count, false);

    if(!f)
        return;

    long q = 0;

    for(; q < count; ++q)
    {
        const long c = (*a)[pos + q] / 10000;

        if(!c || fputc((int)c, f->f) < 0)
            break;
    }

    ri->d[2] = q * 10000;
}

static void z30_file_write_bytes()
{
    ZScriptArray *a;
    long pos, count;
    Z30File *f = z30_array_args(a, pos, count, false);

    if(!f)
        return;

    std::vector<unsigned char> data(count);

    for(long q = 0; q < count; ++q)
        data[q] = (unsigned char)((*a)[pos + q] / 10000);

    ri->d[2] = (long)fwrite(&data[0], 1, count, f->f) * 10000;
}

static void z30_file_write_ints()
{
    ZScriptArray *a;
    long pos, count;
    Z30File *f = z30_array_args(a, pos, count, false);

    if(!f)
        return;

    std::vector<int> data(count);

    for(long q = 0; q < count; ++q)
        data[q] = (int)(*a)[pos + q];

    ri->d[2] = (long)fwrite(&data[0], 4, count, f->f) * 10000;
}

static Z30Dir *z30_dir(long ref)
{
    std::map<long, int>::const_iterator it = zasm30_dir_ids.find(ref);
    return it != zasm30_dir_ids.end() && z30_dirs[it->second].used ? &z30_dirs[it->second] : NULL;
}

// A listing as upstream's (its file selector's list): the folders first, each with a path
// separator at its end and ".." among them, then the files; both sorted without regard to case,
// digits compared as numbers.
static int z30_name_cmp(const std::string &a, const std::string &b)
{
    size_t i = 0, j = 0;

    while(i < a.size() && j < b.size())
    {
        const unsigned char ca = (unsigned char)a[i], cb = (unsigned char)b[j];

        if(isdigit(ca) && isdigit(cb))
        {
            size_t ie = i, je = j;
            unsigned long na = 0, nb = 0;

            while(ie < a.size() && isdigit((unsigned char)a[ie]))
                na = na * 10 + (unsigned long)(a[ie++] - '0');

            while(je < b.size() && isdigit((unsigned char)b[je]))
                nb = nb * 10 + (unsigned long)(b[je++] - '0');

            if(na != nb)
                return na < nb ? -1 : 1;

            i = ie;
            j = je;
            continue;
        }

        const int la = tolower(ca), lb = tolower(cb);

        if(la != lb)
            return la < lb ? -1 : 1;

        ++i;
        ++j;
    }

    return i < a.size() ? 1 : (j < b.size() ? -1 : 0);
}

static bool z30_name_less(const std::string &a, const std::string &b)
{
    return z30_name_cmp(a, b) < 0;
}

static void z30_dir_load(Z30Dir &d)
{
    std::vector<std::string> folders, files;
#ifdef _WIN32
    const char sep = '\\';
    _finddata_t info;
    const intptr_t find = _findfirst((d.path + "/*").c_str(), &info);

    if(find != -1)
    {
        do
        {
            if(!strcmp(info.name, "."))
                continue;

            if(info.attrib & _A_SUBDIR)
                folders.push_back(std::string(info.name) + sep);
            else
                files.push_back(info.name);
        }
        while(_findnext(find, &info) == 0);

        _findclose(find);
    }
#else
    const char sep = '/';
    DIR *dir = opendir(d.path.c_str());

    if(dir)
    {
        while(struct dirent *entry = readdir(dir))
        {
            if(!strcmp(entry->d_name, "."))
                continue;

            if(z30_path_is(d.path + "/" + entry->d_name, true))
                folders.push_back(std::string(entry->d_name) + sep);
            else
                files.push_back(entry->d_name);
        }

        closedir(dir);
    }
#endif
    std::sort(folders.begin(), folders.end(), z30_name_less);
    std::sort(files.begin(), files.end(), z30_name_less);
    d.names = folders;
    d.names.insert(d.names.end(), files.begin(), files.end());
}

static long z30_load_dir(const std::string &user)
{
    std::string path;

    if(!z30_resolve_path(user, false, path) || !z30_path_is(path, true))
    {
        Z_scripterrlog("Script tried to load a bad directory: '%s'.\n", user.c_str());
        return 0;
    }

    for(int pass = 0; pass < 2; ++pass)
    {
        for(int n = 0; n < Z30_MAX_DIRS; ++n)
        {
            if(!z30_dirs[n].used)
            {
                const long id = zasm30_object_id_new();     // (upstream's shared object ids)

                if(!id)
                    return 0;

                z30_dirs[n].used = true;
                z30_dirs[n].path = path;
                z30_dirs[n].id = id;
                zasm30_dir_ids[id] = n;
                z30_dir_load(z30_dirs[n]);
                zasm30_obj_new(id);     // (version 28 on: counted, q30_scripts_arrays.h)
                return id;
            }
        }

        if(pass || !z30_counted())
            break;

        zasm30_collect();
    }

    Z_scripterrlog("Scripts have used all %d directories.\n", (int)Z30_MAX_DIRS);
    return 0;
}

static void z30_reset_paldatas();

static void z30_reset_script_objects()
{
    for(int n = 0; n < Z30_MAX_FILES; ++n)
        z30_file_release(&z30_files[n]);

    for(int n = 0; n < Z30_MAX_DIRS; ++n)
        z30_dir_release(&z30_dirs[n]);

    zasm30_stacks.clear();
    zasm30_stack_types.clear();
    zasm30_next_stack = Z30_STACK_BASE + 1;
    z30_reset_paldatas();
}

// The end of a collection: with `sweep` the files, directories and stacks no script refers to go.
static bool zasm30_free_handle(long id);

static void zasm30_sweep_handles(bool sweep)
{
    if(sweep)
    {
        for(int n = 0; n < Z30_MAX_FILES; ++n)
        {
            if(z30_files[n].used && !zasm30_handle_marks.count(z30_files[n].id))
                z30_file_release(&z30_files[n]);
        }

        for(int n = 0; n < Z30_MAX_DIRS; ++n)
        {
            if(z30_dirs[n].used && !zasm30_handle_marks.count(z30_dirs[n].id))
                z30_dir_release(&z30_dirs[n]);
        }

        for(std::map<long, std::vector<long> >::iterator it = zasm30_stacks.begin(); it != zasm30_stacks.end(); )
        {
            if(!zasm30_handle_marks.count(it->first))
            {
                zasm30_object_id_free(it->first);
                zasm30_stack_types.erase(it->first);
                zasm30_stacks.erase(it++);
            }
            else
                ++it;
        }

        // generators, palettes and weapondata (counted from version 28 on; before that they stay)
        std::vector<long> gone;

        for(std::map<long, long>::const_iterator it = zasm30_obj_refs.begin(); it != zasm30_obj_refs.end(); ++it)
            if(!zasm30_handle_marks.count(it->first) && zasm30_object_index(it->first) < 0 && !zasm30_bitmaps.count(it->first))
                gone.push_back(it->first);

        for(size_t n = 0; n < gone.size(); ++n)
            zasm30_free_handle(gone[n]);
    }

    zasm30_handle_marks.clear();
}

static bool z30_free_paldata(long id);
static bool z30d_free_weapdata(long id);    // q30_scripts_data.h

// Something counted that is no class object or array goes: its count reached 0 (zasm30_erase).
static bool zasm30_free_handle(long id)
{
    if(zasm30_internal_free(id))        // an engine array
        return true;

    std::map<long, int>::const_iterator f = zasm30_file_ids.find(id);

    if(f != zasm30_file_ids.end())
    {
        z30_file_release(&z30_files[f->second]);
        return true;
    }

    std::map<long, int>::const_iterator d = zasm30_dir_ids.find(id);

    if(d != zasm30_dir_ids.end())
    {
        z30_dir_release(&z30_dirs[d->second]);
        return true;
    }

    if(zasm30_stacks.erase(id))
    {
        zasm30_stack_types.erase(id);
        zasm30_object_id_free(id);
        return true;
    }

    if(zasm30_bitmaps.count(id))
    {
        z30_free_bitmap(id);
        return true;
    }

    if(zasm30_rngs.erase(id) || z30_free_paldata(id) || z30d_free_weapdata(id))
    {
        zasm30_object_id_free(id);
        return true;
    }

    return false;
}

static bool zasm30_handle_marked(long id)
{
    return zasm30_handle_marks.count(id) != 0 || zasm30_bitmap_marks.count(id) != 0;
}

// Which entries of a stack are objects, and what it holds.
static byte z30_stack_type(long id, long index)
{
    std::map<long, std::vector<byte> >::const_iterator it = zasm30_stack_types.find(id);
    return it != zasm30_stack_types.end() && index >= 0 && index < (long)it->second.size() ? it->second[index] : 0;
}

// (`types` is kept as long as the last object's place)
static void z30_stack_set_type(long id, long index, byte type)
{
    if(!type && !zasm30_stack_types.count(id))
        return;

    std::vector<byte> &t = zasm30_stack_types[id];

    if(index >= (long)t.size())
    {
        if(!type)
            return;

        t.resize(index + 1, 0);
    }

    t[index] = type;
}

static void zasm30_stack_held(long id, std::vector<long> &held)
{
    std::map<long, std::vector<long> >::const_iterator it = zasm30_stacks.find(id);

    for(size_t n = 0; it != zasm30_stacks.end() && n < it->second.size(); ++n)
        if(z30_stack_type(id, (long)n))
            held.push_back(it->second[n]);
}

// (what stacks the last mark didn't reach hold)
static void zasm30_stacks_unreached_held(std::vector<long> &held)
{
    for(std::map<long, std::vector<byte> >::const_iterator it = zasm30_stack_types.begin(); it != zasm30_stack_types.end(); ++it)
        if(!zasm30_handle_marks.count(it->first))
            zasm30_stack_held(it->first, held);
}

// (the type a compiler gives a value; anything it doesn't know is no object)
static byte z30_object_type_arg(long v)
{
    return zasm30_gc_arrays() && v > 0 && v <= Z30O_WEAPONDATA ? (byte)v : (byte)Z30O_NONE;
}

// A stack can hold the only reference to an array.
static void zasm30_mark_stacks(std::vector<long> &work)
{
    for(std::map<long, std::vector<long> >::iterator it = zasm30_stacks.begin(); it != zasm30_stacks.end(); ++it)
        for(size_t n = 0; n < it->second.size(); ++n)
            zasm30_mark(it->second[n], work);
}

void zasm30_mark_owned(std::vector<long> &work);
static void z30_portals_mark(std::vector<long> &work);     // q30_scripts_sys.h

// What else a 3.0 script can store a reference in, for the collector (zasm30_collect): sprites'
// Misc[] and InitD[], generic scripts' Data[] and InitD[], and the 3.0 fields kept in zasm30_store.
static void zasm30_mark_engine(std::vector<long> &work)
{
    sprite_list *lists[] = { &guys, &items, &Lwpns, &Ewpns };

    for(int l = 0; l < 4; ++l)
        for(int i = 0; i < lists[l]->Count(); ++i)
            for(int n = 0; n < 16; ++n)
                zasm30_mark(lists[l]->spr(i)->miscellaneous[n], work);

    for(int n = 0; n < 16; ++n)
        zasm30_mark(Link.miscellaneous[n], work);

    for(std::map<long, Zasm30SpriteState>::iterator it = zasm30_sprite_states.begin(); it != zasm30_sprite_states.end(); ++it)
    {
        for(int n = 0; n < 8; ++n)
            zasm30_mark(it->second.initd[n], work);
        for(int n = 0; n < 16; ++n)
            zasm30_mark(it->second.misc2[n], work);
    }

    for(int q = 0; q < Q30_GENERIC_SLOTS; ++q)
    {
        for(size_t n = 0; n < zasm30_generic[q].data.size(); ++n)
            zasm30_mark(zasm30_generic[q].data[n], work);
        for(int n = 0; n < 8; ++n)
            zasm30_mark(zasm30_generic[q].initd[n], work);
    }

    for(std::map<std::pair<std::pair<long,long>,long>, long>::iterator it = zasm30_store.begin(); it != zasm30_store.end(); ++it)
        zasm30_mark(it->second, work);
    zasm30_mark_owned(work);     // objects living sprites own (q30_scripts_live.h)

    for(std::map<long, long>::const_iterator it = zasm30_script_owned.begin(); it != zasm30_script_owned.end(); ++it)
        zasm30_mark(it->first, work);       // and scripts

    for(Zasm30EngineSlots::const_iterator it = zasm30_engine_slots.begin(); it != zasm30_engine_slots.end(); ++it)
        zasm30_mark(it->second.id, work);
    z30_portals_mark(work);
}

// The sprite OBJ_OWN_CLASS gives an object to (upstream's get_own_sprite): the script type
// says which reference register names it. 0 if there is no such sprite.
static long zasm30_own_sprite_uid(long type)
{
    long uid = 0;

    switch(type)
    {
    case 0: uid = Z30_REF(SPRITE); break;   // ScriptType::None: sprite->OwnObject()
    case 6: uid = ri->lwpn; break;          // Lwpn
    case 7: uid = ri->guyref; break;        // NPC
    case 9: uid = ri->ewpn; break;          // Ewpn
    case 11: uid = ri->itemref; break;      // ItemSprite
    default: return 0;                      // an FFC isn't a sprite here
    }

    const Z30Sprite s = z30_sprite(uid);
    return s.s ? s.s->getUID() : 0;
}

static std::vector<long> *z30_stack()
{
    std::map<long, std::vector<long> >::iterator it = zasm30_stacks.find(Z30_REF(STACK));
    return it == zasm30_stacks.end() ? NULL : &it->second;
}

// ---- registers that belong to a family -----------------------------------------------------------

static bool zasm30_family_get(const long arg, long &ret)
{
    switch(arg)
    {
    case Z30R_BITMAPWIDTH:
    {
        BITMAP *b = z30_bitmap_peek(Z30_REF(BITMAP));
        ret = b ? (zasm30_bitmap_unsized.count(Z30_REF(BITMAP)) ? 0 : b->w * 10000) : -10000;
        return true;
    }
    case Z30R_BITMAPHEIGHT:
    {
        BITMAP *b = z30_bitmap_peek(Z30_REF(BITMAP));
        ret = b ? (zasm30_bitmap_unsized.count(Z30_REF(BITMAP)) ? 0 : b->h * 10000) : -10000;
        return true;
    }
    case Z30R_CREATEBITMAP:
    {
        // Game->CreateBitmap(width, height) and new bitmap(width, height): D0 holds the width and
        // D1 the height (upstream do_create_bitmap). qr_OLDCREATEBITMAP_ARGS (652), which upstream
        // also turns on for quests from 2.54 and 2.55 builds before 44, swaps them.
        extern int q255_header_build;
        const bool old_args = q30_quest_rule(652) || quest_header_zelda_version == 0x254
                              || (quest_header_zelda_version == 0x255 && q255_header_build < 44);
        int w = ri->d[0] / 10000, h = ri->d[1] / 10000;

        if(old_args)
            std::swap(w, h);

        ret = z30_new_bitmap(w, h);
        return true;
    }
    case Z30R_ALLOCATEBITMAPR:
        ret = z30_new_bitmap(1, 1);     // bitmap->Create sizes it
        return true;
    case Z30R_DROPSETCHOOSE:
    {
        extern int select_dropitem(int item_set, int x, int y);
        ret = select_dropitem(Z30_REF(DROPSETDATA), 0, 0) * 10000;
        return true;
    }
    case Z30R_FILEPOS:
    {
        Z30File *f = z30_file(Z30_REF(FILE), true);
        ret = f ? ftell(f->f) : -10000;
        return true;
    }
    case Z30R_FILEEOF:
    {
        Z30File *f = z30_file(Z30_REF(FILE), true);
        ret = f ? (feof(f->f) ? 10000 : 0) : -10000;
        return true;
    }
    case Z30R_FILEERR:
    {
        Z30File *f = z30_file(Z30_REF(FILE), true);
        ret = f ? ferror(f->f) * 10000 : -10000;
        return true;
    }
    case Z30R_DIRECTORYSIZE:
    {
        Z30Dir *d = z30_dir(Z30_REF(DIRECTORY));
        ret = d ? (long)d->names.size() * 10000 : 0;
        return true;
    }
    case Z30R_STACKSIZE:
    {
        std::vector<long> *st = z30_stack();
        ret = st ? (long)st->size() : -10000;
        return true;
    }
    case Z30R_STACKFULL:
        ret = z30_stack() ? 0 : -10000;     // only memory limits a stack here
        return true;
    default:
        ret = 0;
        return true;
    }
}

static bool zasm30_family_set(const long, const long)
{
    return true;
}

static void z30_list_del(sprite_list &list, long uid)
{
    for(int i = 0; i < list.Count(); ++i)
    {
        if(list.spr(i)->getUID() == uid)
        {
            list.del(i);
            return;
        }
    }
}

int q30_enemy_slide(enemy *e);
void q30_enemy_fire(enemy *e);
void q30_enemy_constant_walk(enemy *e, int rate, int homing, int special);
void q30_enemy_constant_walk_8(enemy *e, int rate, int homing, int special);
void q30_enemy_newdir(enemy *e, int rate, int homing, int special);      // guys.cpp
void q30_enemy_newdir_8(enemy *e, int rate, int homing, int special);

// ---- paldata objects ----------------------------------------------------------------------------
// Upstream's user_paldata. Colours are in the script's own range: 0-255, or 0-63 with
// qr_SCRIPTS_6_BIT_COLOR. This engine's palette and quest colour data are 6-bit.

enum { Z30_QR_SCRIPTS_6_BIT_COLOR = 480, Z30_PALDATA_COLORS = 256, Z30_MAX_PALDATAS = 4096 };

struct Z30PalData
{
    RGB c[Z30_PALDATA_COLORS];
    bool used[Z30_PALDATA_COLORS];

    Z30PalData() { memset(this, 0, sizeof(*this)); }
};

static std::map<long, Z30PalData> zasm30_paldatas;

static int z30_color_max() { return q30_compat_rule(Z30_QR_SCRIPTS_6_BIT_COLOR) ? 63 : 255; }   // (on before compat version 68)

// The engine's stored 6-bit component <-> the number scripts see.
static int z30_color_to_script(int c) { return z30_color_max() == 255 ? c * 255 / 63 : c; }
static int z30_color_from_script(int c) { return z30_color_max() == 255 ? vbound(c, 0, 255) * 63 / 255 : vbound(c, 0, 63); }

static Z30PalData *z30_paldata(long ref)
{
    std::map<long, Z30PalData>::iterator it = zasm30_paldatas.find(ref);
    return it == zasm30_paldatas.end() ? NULL : &it->second;
}

static bool z30_free_paldata(long id)
{
    return zasm30_paldatas.erase(id) != 0;
}

// 0 when the script already holds as many as this will keep.
static long z30_new_paldata()
{
    zasm30_make_room(zasm30_paldatas.size() >= (size_t)Z30_MAX_PALDATAS);

    if(zasm30_paldatas.size() >= (size_t)Z30_MAX_PALDATAS)
    {
        Z_scripterrlog("Scripts have created the most paldata objects this engine keeps (%d).\n", (int)Z30_MAX_PALDATAS);
        return 0;
    }

    const long id = zasm30_object_id_new();     // (upstream's shared object ids)
    zasm30_paldatas[id];
    zasm30_obj_new(id);
    return id;
}

static int z30_round_color(double v)
{
    const double max = z30_color_max();
    return int((v < 0 ? 0 : v > max ? max : v) + 0.5);
}

// From easyrgb.com, as upstream's are.
enum { Z30_CSPACE_RGB, Z30_CSPACE_CMYK, Z30_CSPACE_HSV, Z30_CSPACE_HSV_CW, Z30_CSPACE_HSV_CCW,
       Z30_CSPACE_HSL, Z30_CSPACE_HSL_CW, Z30_CSPACE_HSL_CCW };

static void z30_rgb_to_space(const RGB &c, double *out, int space)
{
    const double upper = z30_color_max();
    const double r = c.r / upper, g = c.g / upper, b = c.b / upper;
    const double lo = zc_min(zc_min(r, g), b), hi = zc_max(zc_max(r, g), b), del = hi - lo;

    if(space == Z30_CSPACE_CMYK)
    {
        double C = 1 - r, M = 1 - g, Y = 1 - b, K = zc_min(zc_min(C, M), Y);

        if(K >= 1)
            C = M = Y = 0;
        else
        {
            C = (C - K) / (1 - K);
            M = (M - K) / (1 - K);
            Y = (Y - K) / (1 - K);
        }

        out[0] = C;
        out[1] = M;
        out[2] = Y;
        out[3] = K;
        return;
    }

    double h = 0;

    if(del != 0)
    {
        const double dr = ((hi - r) / 6 + del / 2) / del;
        const double dg = ((hi - g) / 6 + del / 2) / del;
        const double db = ((hi - b) / 6 + del / 2) / del;

        if(r == hi) h = db - dg;
        else if(g == hi) h = 1.0 / 3 + dr - db;
        else h = 2.0 / 3 + dg - dr;

        if(h < 0) ++h;
        if(h > 1) --h;
    }

    if(space == Z30_CSPACE_HSV || space == Z30_CSPACE_HSV_CW || space == Z30_CSPACE_HSV_CCW)
    {
        out[0] = h;
        out[1] = del == 0 ? 0 : del / hi;
        out[2] = hi;
        return;
    }

    const double l = (hi + lo) / 2;
    out[0] = h;
    out[1] = del == 0 ? 0 : (l < 0.5 ? del / (hi + lo) : del / (2 - hi - lo));
    out[2] = l;
}

static double z30_hue_to_rgb(double v1, double v2, double h)
{
    if(h < 0) h += 1;
    if(h > 1) h -= 1;
    if(6 * h < 1) return v1 + (v2 - v1) * 6 * h;
    if(2 * h < 1) return v2;
    if(3 * h < 2) return v1 + (v2 - v1) * (2.0 / 3 - h) * 6;
    return v1;
}

static RGB z30_rgb_from_space(const double *a, int space)
{
    const double upper = z30_color_max();
    double r = 0, g = 0, b = 0;

    if(space == Z30_CSPACE_CMYK)
    {
        r = 1 - (a[0] * (1 - a[3]) + a[3]);
        g = 1 - (a[1] * (1 - a[3]) + a[3]);
        b = 1 - (a[2] * (1 - a[3]) + a[3]);
    }
    else if(space == Z30_CSPACE_HSV || space == Z30_CSPACE_HSV_CW || space == Z30_CSPACE_HSV_CCW)
    {
        const double h = a[0], s = a[1], v = a[2];

        if(s == 0)
            r = g = b = v;
        else
        {
            double hv = h * 6;
            if(hv >= 6) hv = 0;
            const int i = int(floor(hv));
            const double p = v * (1 - s), q = v * (1 - s * (hv - i)), t = v * (1 - s * (1 - (hv - i)));

            switch(i)
            {
            case 0: r = v; g = t; b = p; break;
            case 1: r = q; g = v; b = p; break;
            case 2: r = p; g = v; b = t; break;
            case 3: r = p; g = q; b = v; break;
            case 4: r = t; g = p; b = v; break;
            default: r = v; g = p; b = q; break;
            }
        }
    }
    else
    {
        const double h = a[0], s = a[1], l = a[2];

        if(s == 0)
            r = g = b = l;
        else
        {
            const double v2 = l < 0.5 ? l * (1 + s) : (l + s) - (s * l);
            const double v1 = 2 * l - v2;
            r = z30_hue_to_rgb(v1, v2, h + 1.0 / 3);
            g = z30_hue_to_rgb(v1, v2, h);
            b = z30_hue_to_rgb(v1, v2, h - 1.0 / 3);
        }
    }

    RGB out;
    out.r = z30_round_color(r * upper);
    out.g = z30_round_color(g * upper);
    out.b = z30_round_color(b * upper);
    out.filler = 0;
    return out;
}

// (upstream's Lerp: the product rounded before the add, as on x64; ARM64 would fuse the two)
static double z30_lerp(double a, double b, double t)
{
    volatile double d = (b - a) * t;
    return a + d;
}

// The hue interpolation that goes the way the colour space says around the wheel.
static double z30_wrap_lerp(double a, double b, double t, int direction)
{
    double dif = fabs(a - b);

    if(direction == 0)
    {
        if(dif > 0.5)
            dif = 1 - dif;
        direction = (a + dif == b) ? 1 : -1;
    }
    else if((direction > 0 && b < a) || (direction < 0 && b > a))
        dif = 1 - dif;

    double ret = z30_lerp(a, a + dif * direction, t);

    if(ret <= 0) ret += 1;
    else if(ret >= 1) ret -= 1;

    return ret;
}

// RGB, CMYK, HSV and HSL mix as upstream's do. Upstream's LAB and LCH spaces are mixed as RGB here.
static RGB z30_mix_color(const RGB &start, const RGB &end, double percent, int space)
{
    switch(space)
    {
    case Z30_CSPACE_CMYK:
    case Z30_CSPACE_HSV:
    case Z30_CSPACE_HSV_CW:
    case Z30_CSPACE_HSV_CCW:
    case Z30_CSPACE_HSL:
    case Z30_CSPACE_HSL_CW:
    case Z30_CSPACE_HSL_CCW:
    {
        double s[4] = { 0, 0, 0, 0 }, e[4] = { 0, 0, 0, 0 }, m[4];
        z30_rgb_to_space(start, s, space);
        z30_rgb_to_space(end, e, space);

        if(space == Z30_CSPACE_CMYK)
        {
            for(int q = 0; q < 4; ++q)
                m[q] = z30_lerp(s[q], e[q], percent);
        }
        else
        {
            const int direction = (space == Z30_CSPACE_HSV_CW || space == Z30_CSPACE_HSL_CW) ? 1
                                  : (space == Z30_CSPACE_HSV_CCW || space == Z30_CSPACE_HSL_CCW) ? -1 : 0;
            m[0] = z30_wrap_lerp(s[0], e[0], percent, direction);
            m[1] = z30_lerp(s[1], e[1], percent);
            m[2] = z30_lerp(s[2], e[2], percent);
            m[3] = 0;
        }

        return z30_rgb_from_space(m, space);
    }

    default:
    {
        RGB out;
        out.r = z30_round_color(z30_lerp(start.r, end.r, percent));
        out.g = z30_round_color(z30_lerp(start.g, end.g, percent));
        out.b = z30_round_color(z30_lerp(start.b, end.b, percent));
        out.filler = 0;
        return out;
    }
    }
}

byte *q255_level_cset(int level, int k);    // q255_media.cpp: a level palette's own CSet 1, 5, 7 or 8

// cset's 16 colours from si (6-bit, as colordata holds them)
static void z30_pal_load_cset_from(Z30PalData &p, int cset, const byte *si)
{
    for(int q = 0; q < 16; ++q, si += 3)
    {
        const int ind = CSET(cset) + q;
        p.c[ind].r = z30_color_to_script(si[0]);
        p.c[ind].g = z30_color_to_script(si[1]);
        p.c[ind].b = z30_color_to_script(si[2]);
        p.used[ind] = true;
    }
}

static void z30_pal_load_cset(Z30PalData &p, int cset, int dataset)
{
    z30_pal_load_cset_from(p, cset, colordata + CSET(dataset) * 3);
}

static void z30_pal_load_cset_main(Z30PalData &p, int cset)
{
    for(int q = 0; q < 16; ++q)
    {
        const int ind = CSET(cset) + q;
        p.c[ind].r = z30_color_to_script(RAMpal[ind].r);
        p.c[ind].g = z30_color_to_script(RAMpal[ind].g);
        p.c[ind].b = z30_color_to_script(RAMpal[ind].b);
        p.used[ind] = true;
    }
}

// False if the cset holds what si (16 colours, as colordata holds them) already does.
static bool z30_pal_write_cset_to(const Z30PalData &p, int cset, byte *si)
{
    bool changed = false;

    for(int q = 0; q < 16; ++q, si += 3)
    {
        const int ind = CSET(cset) + q;

        if(!p.used[ind])
            continue;

        const byte nr = (byte)z30_color_from_script(p.c[ind].r), ng = (byte)z30_color_from_script(p.c[ind].g), nb = (byte)z30_color_from_script(p.c[ind].b);

        if(si[0] != nr || si[1] != ng || si[2] != nb)
            changed = true;

        si[0] = nr;
        si[1] = ng;
        si[2] = nb;
    }

    return changed;
}

static bool z30_pal_write_cset(const Z30PalData &p, int cset, int dataset)
{
    return z30_pal_write_cset_to(p, cset, colordata + CSET(dataset) * 3);
}

static bool z30_pal_write_cset_main(const Z30PalData &p, int cset)
{
    bool changed = false;

    for(int q = 0; q < 16; ++q)
    {
        const int ind = CSET(cset) + q;

        if(!p.used[ind])
            continue;

        RGB col;
        col.r = (byte)z30_color_from_script(p.c[ind].r);
        col.g = (byte)z30_color_from_script(p.c[ind].g);
        col.b = (byte)z30_color_from_script(p.c[ind].b);
        col.filler = 0;

        if(RAMpal[ind].r != col.r || RAMpal[ind].g != col.g || RAMpal[ind].b != col.b)
            changed = true;

        RAMpal[ind] = col;
    }

    return changed;
}

static bool z30_valid_level(long level)
{
    return level >= 0 && level < MAXLEVELS;
}

// Reload the current DMap's level palette, if it's the one that changed.
static void z30_pal_level_refresh(long level)
{
    if(DMaps[currdmap].color == level)
    {
        loadlvlpal(level);
        currcset = level;

        if(darkroom && !get_bit(quest_rules, qr_FADE))
            loadfadepal(level * pdLEVEL + poFADE3);
    }
}

// Palette and bitmap scripts' colour commands that need the stack, in upstream's argument order.
static void z30_paldata_load_level(long level)
{
    Z30PalData *pd = z30_paldata(Z30_REF(PALDATA));

    if(!pd || !z30_valid_level(level))
        return;

    z30_pal_load_cset(*pd, 2, level * pdLEVEL + poLEVEL);
    z30_pal_load_cset(*pd, 3, level * pdLEVEL + poLEVEL + 1);
    z30_pal_load_cset(*pd, 4, level * pdLEVEL + poLEVEL + 2);
    z30_pal_load_cset(*pd, 9, level * pdLEVEL + poLEVEL + 3);

    // and the level's own CSets 1, 5, 7 and 8 (upstream's poNEWCSETS; q255_level_cset), or
    // the main palette's for a quest without them
    static const int csets[4] = { 1, 5, 7, 8 };

    for(int k = 0; k < 4; ++k)
    {
        if(const byte *si = q255_level_cset(level, k))
            z30_pal_load_cset_from(*pd, csets[k], si);
        else
            z30_pal_load_cset(*pd, csets[k], csets[k]);
    }
}

static void z30_paldata_write_level(long level, bool one_cset, int cset)
{
    Z30PalData *pd = z30_paldata(Z30_REF(PALDATA));

    if(!pd || !z30_valid_level(level))
        return;

    static const int csets[4] = { 2, 3, 4, 9 };
    static const int sets[4] = { 0, 1, 2, 3 };
    static const int new_csets[4] = { 1, 5, 7, 8 };     // the level's own (upstream's poNEWCSETS)
    bool changed = false;

    for(int q = 0; q < 4; ++q)
    {
        if(one_cset && csets[q] != cset)
            continue;

        if(z30_pal_write_cset(*pd, csets[q], level * pdLEVEL + poLEVEL + sets[q]))
            changed = true;
    }

    for(int k = 0; k < 4; ++k)
    {
        byte *si = q255_level_cset(level, k);

        if(!si || (one_cset && new_csets[k] != cset))
            continue;

        if(z30_pal_write_cset_to(*pd, new_csets[k], si))
            changed = true;
    }

    if(changed)
        z30_pal_level_refresh(level);
}

static void z30_paldata_write_cycle(long level, int cset)
{
    Z30PalData *pd = z30_paldata(Z30_REF(PALDATA));

    if(!pd || !z30_valid_level(level))
        return;

    bool changed = false;

    for(int q = 4; q <= 12; ++q)
    {
        if(cset >= 0 && q != cset)
            continue;

        if(z30_pal_write_cset(*pd, q, level * pdLEVEL + poLEVEL + q))
            changed = true;
    }

    if(changed && cset >= 0)
        z30_pal_level_refresh(level);
}

static bool zasm30_paldata_get(const long arg, long &ret)
{
    Z30PalData *pd = z30_paldata(Z30_REF(PALDATA));
    const long n = Z30_INDEX;
    ret = -10000;

    if(!pd || n < 0 || n >= Z30_PALDATA_COLORS || !pd->used[n])
        return true;

    const RGB &c = pd->c[n];

    if(arg == Z30R_PALDATACOLOR)
        ret = (long(c.r) << 16) | (long(c.g) << 8) | c.b;
    else
        ret = (arg == Z30R_PALDATAR ? c.r : arg == Z30R_PALDATAG ? c.g : c.b) * 10000;

    return true;
}

static bool zasm30_paldata_set(const long arg, const long value)
{
    Z30PalData *pd = z30_paldata(Z30_REF(PALDATA));
    const long n = Z30_INDEX;

    if(!pd || n < 0 || n >= Z30_PALDATA_COLORS)
        return true;

    if(arg == Z30R_PALDATACOLOR)
    {
        pd->c[n].r = (byte)((value >> 16) & 0xFF);
        pd->c[n].g = (byte)((value >> 8) & 0xFF);
        pd->c[n].b = (byte)(value & 0xFF);
        pd->used[n] = true;
        return true;
    }

    if(pd->used[n])
    {
        const byte v = (byte)vbound(value / 10000, 0, z30_color_max());

        if(arg == Z30R_PALDATAR) pd->c[n].r = v;
        else if(arg == Z30R_PALDATAG) pd->c[n].g = v;
        else pd->c[n].b = v;
    }

    return true;
}

static void z30_reset_paldatas()
{
    zasm30_paldatas.clear();
}

// bitmap->ReplaceColors, ShiftColors and MaskDraw, on the script's own bitmaps.
static void z30_replace_colors(BITMAP *bmp, int newcol, int start, int end, bool shift)
{
    for(int y = 0; y < bmp->h; ++y)
    {
        for(int x = 0; x < bmp->w; ++x)
        {
            const int c = bmp->line[y][x];

            if(c >= start && c <= end)
                bmp->line[y][x] = shift ? (byte)(c + newcol) : (byte)newcol;
        }
    }
}

static void z30_mask_draw(BITMAP *dest, BITMAP *mask, int color, int start, int end)
{
    const int w = zc_min(dest->w, mask->w), h = zc_min(dest->h, mask->h);

    for(int y = 0; y < h; ++y)
    {
        for(int x = 0; x < w; ++x)
        {
            const int c = mask->line[y][x];

            if(c >= start && c <= end)
                dest->line[y][x] = (byte)color;
        }
    }
}

// ---- helpers for commands --------------------------------------------------------------------

// Game->GetFFCScript(name) and the others: the file's bindings are numbered from 0 for script
// slot 1 (upstream's ffcmap[n-1] is slot n), so the slot is the binding + 1; -1 when no slot
// has that name (upstream's do_get_script_index_by_name).
static long z30_name_lookup(int table, const std::string &name)
{
    std::map<std::string, int>::iterator it = q30_script_names[table].find(name);
    return it == q30_script_names[table].end() ? -10000 : (it->second + 1) * 10000;
}

// The drawing primitive runs right away on the bitmap, with its arguments as a 2.53 command.
void zasm30_draw_now(BITMAP *bmp, int *sdci, std::string *str);
bool zasm30_draw_cmd(BITMAP *bmp, int *sdci, std::vector<long> *v, int xoffset, int yoffset, bool offscreen);  // q30_draws.h
bool q30_layer_is_bg(const mapscr *scr, int layer);     // maps.cpp

static void z30_read_bitmap_command(Z30BitmapCommand &c, int command, int numargs)
{
    memset(c.sdci, 0, sizeof(c.sdci));
    c.sdci[0] = command;

    for(int k = 1; k <= numargs; ++k)
        c.sdci[k] = SH::read_stack(SPR + (numargs - k));
}

static void z30_do_bitmap_command(BITMAP *bmp, Z30BitmapCommand &c)
{
    switch(c.sdci[0])
    {
    case ZASM30_DRAW_BASE + Z30C_CLEARBITMAP:
        clear_bitmap(bmp);
        break;

    case ZASM30_DRAW_BASE + Z30C_BITMAPCLEARTOCOLOR:
        clear_to_color(bmp, c.sdci[2] / 10000);
        break;

    case ZASM30_DRAW_BASE + Z30C_BMPREPLCOLOR:
    case ZASM30_DRAW_BASE + Z30C_BMPSHIFTCOLOR:
        z30_replace_colors(bmp, c.sdci[2] / 10000, c.sdci[3] / 10000, c.sdci[4] / 10000,
                           c.sdci[0] == ZASM30_DRAW_BASE + Z30C_BMPSHIFTCOLOR);
        break;

    default:
        if(c.sdci[0] >= ZASM30_DRAW_BASE)
            zasm30_draw_cmd(bmp, c.sdci, &c.v, 0, 0, false);
        else
            zasm30_draw_now(bmp, c.sdci, &c.text);
        break;
    }
}

static bool z30_lower_layer(const Z30BitmapCommand &a, const Z30BitmapCommand &b)
{
    return a.sdci[1] < b.sdci[1];
}

// Runs what waits for this bitmap, the lower layers first, each in the order it was given.
static void z30_run_waiting(long ref)
{
    std::map<long, std::vector<Z30BitmapCommand> >::iterator it = z30_waiting_draws.find(ref);

    if(it == z30_waiting_draws.end())
        return;

    std::vector<Z30BitmapCommand> run;
    run.swap(it->second);
    z30_waiting_draws.erase(it);
    BITMAP *bmp = z30_bitmap_peek(ref);

    if(!bmp)
        return;

    std::stable_sort(run.begin(), run.end(), z30_lower_layer);
    COLOR_MAP *saved_map = color_map;

    for(size_t n = 0; n < run.size(); ++n)
        z30_do_bitmap_command(bmp, run[n]);

    color_map = saved_map;
}

// The same for every bitmap: when a frame's drawing starts (do_primitives). Nothing for 2.53 quests.
void zasm30_run_waiting_draws()
{
    while(!z30_waiting_draws.empty())
        z30_run_waiting(z30_waiting_draws.begin()->first);
}

// A script draws on its bitmap: at once, or kept with those waiting for it.
static void z30_give_bitmap_command(long ref, Z30BitmapCommand &c)
{
    static int given_frame = 0;

    if(given_frame != frame)        // (left from a frame that wasn't drawn)
    {
        zasm30_run_waiting_draws();
        given_frame = frame;
    }

    BITMAP *bmp = z30_bitmap_peek(ref);

    if(!bmp)
        return;

    // (layer 2 or 3 as a background is drawn before layer 0: not kept)
    const int layer = c.sdci[1] / 10000;

    if(c.sdci[1] > 0 && zasm30_bitmaps.count(ref) && !((layer == 2 || layer == 3) && q30_layer_is_bg(tmpscr, layer)))
        z30_waiting_draws[ref].push_back(c);
    else
        z30_do_bitmap_command(bmp, c);
}

static void z30_user_bitmap_draw(int command, int base_command, int numargs)
{
    const long ref = SH::read_stack(SPR + numargs);

    if(!z30_bitmap_peek(ref))
        return;

    Z30BitmapCommand c;
    z30_read_bitmap_command(c, base_command, numargs);

    if(base_command == DRAWSTRINGR)
        ArrayH::getString(zasm30_aptr(c.sdci[8]), c.text);

    z30_give_bitmap_command(ref, c);
}

BITMAP *q30_load_image(const char *path);  // q30_image.cpp

// bitmap->Read() and ->Write() (upstream bmp_do_readr / bmp_do_writer, done at once as this
// engine draws to script bitmaps at once). The path is the quest's Files folder's with rule 678
// (qr_BITMAP_AND_FILESYSTEM_PATHS_ALWAYS_RELATIVE), the program folder's without it, and can't
// leave it. Read replaces the bitmap with the image, or with a blank 256x176 one when the file
// can't be read; on a pointer with no bitmap it makes one. Both leave the pointer in rEXP2
// (Read's binding reassigns it from there).
static void z30_bitmap_file(bool write)
{
    const int nargs = write ? 3 : 2;
    long ref = SH::read_stack(SPR + nargs);
    string user, path;
    ArrayH::getString(zasm30_aptr(SH::read_stack(SPR + nargs - 2)), user, 256);
    const bool overwrite = write && SH::read_stack(SPR) != 0;
    const bool target = ref >= 10 && ref < 17;     // a render target

    if(!write && !target && !z30_bitmap(ref))
    {
        ref = z30_new_bitmap(256, 176);
        SH::write_stack(SPR + nargs, ref);
    }

    ri->d[3] = ref;     // rEXP2

    if(!(q30_quest_rule(678) ? z30_resolve_path(user, true, path) : z30_legacy_path(user, path)) || path.empty())
    {
        Z_scripterrlog("Error: the path '%s' is not allowed for bitmap->%s().\n", user.c_str(), write ? "Write" : "Read");
        return;
    }

    if(!write)
    {
        if(target)
        {
            Z_scripterrlog("bitmap->Read() wanted to use to an invalid bitmap id: %ld. Aborting.\n", ref);
            return;
        }

        BITMAP *img = z30_path_is(path, false) ? q30_load_image(path.c_str()) : NULL;
        zasm30_bitmap_unsized.erase(ref);

        if(!img)
        {
            zasm30_bitmap_unsized.insert(ref);
            Z_scripterrlog("Failed to load image file %s.\nMaking a blank bitmap on the pointer.\n", path.c_str());
            img = create_bitmap_ex(8, 256, 176);

            if(img)
                clear_bitmap(img);
        }

        BITMAP *&b = zasm30_bitmaps[ref];

        if(b)
            destroy_bitmap(b);

        b = img;
        return;
    }

    BITMAP *bmp = z30_bitmap(ref);

    if(!bmp)
    {
        Z_scripterrlog("bitmap->Write() wanted to use to an invalid bitmap id: %ld. Aborting.\n", ref);
        return;
    }

    const size_t dot = path.rfind('.');
    const std::string ext = dot == std::string::npos ? "" : z30_lower(path.substr(dot));

    if(ext != ".png" && ext != ".bmp" && ext != ".pcx" && ext != ".tga" && ext != ".gif")
    {
        Z_scripterrlog("No extension, or invalid extension provided for writing bitmap file %s. Could not write the file.\nValid types are .png, .gif, .pcx, .tgx, and .bmp. Aborting.\n", path.c_str());
        return;
    }

    if(!overwrite && z30_path_is(path, false))
    {
        Z_scripterrlog("Cannot write file '%s' because the file already exists in the specified path.\n", path.c_str());
        return;
    }

    z30_make_dirs_for(path);

    if(!z30_opens_device(path))     // (upstream writes into the device, then says this)
        save_bitmap(path.c_str(), bmp, RAMpal);

    if(!z30_path_is(path, false))
        Z_scripterrlog("Failed to create file '%s'\n", path.c_str());
}

int q30_summon_enemy(enemy *e, int id, int count, int limit, bool random_count);      // guys.cpp: upstream's enemy::summon_enemy

// A command's third argument (v24+ quests keep it beside the command, in the literal table).
static bool z30_sarg3(long &out)
{
    std::map<const ffscript *, Zasm30Literal>::const_iterator it = zasm30_literals.find(zasm30_cur_cmd);

    if(!zasm30_cur_cmd || it == zasm30_literals.end() || it->second.vec.empty())
        return false;

    out = it->second.vec[0];
    return true;
}

static void z30_arrayptr_to_string(long ptr, string &out)
{
    ArrayH::getString(zasm30_aptr(ptr), out, 4096);
}

// Writes a string into a script's array for the commands that always make it larger to fit it
// (upstream's always_resize). Returns what setArray returns.
static int z30_set_string(long ptr, const std::string &s)
{
    return ArrayH::setArray(ptr, s, true);
}

// sprintf for the variadic forms (args from PUSHVARG): the same conversions as zasm255_format,
// which reads its arguments off the stack instead.
static std::string z30_format(const std::string &format, const std::vector<long> &args)
{
    std::string out;
    size_t next = 0;
    const bool old_args = q30_quest_rule(683);      // qr_OLD_PRINTF_ARGS: no digits, an unknown letter prints as it is
    const bool no_fill = q30_quest_rule(689);       // qr_PRINTF_NO_0FILL: out of arguments, the rest prints as it is

    for(size_t i = 0; i < format.size(); ++i)
    {
        if(no_fill && next >= args.size())
        {
            out += format.substr(i);
            break;
        }

        if(format[i] != '%')
        {
            out += format[i];
            continue;
        }

        if(++i >= format.size())
            break;

        bool zero_fill = false;
        int min_digits = 0;

        if(!old_args && format[i] == '0')
        {
            zero_fill = true;
            ++i;
        }

        // (the width is capped at 10 below; a longer run of digits must not overflow the count
        // first, which made the width negative and the number overrun its buffer)
        while(!old_args && i < format.size() && format[i] >= '0' && format[i] <= '9')
        {
            if(min_digits < 100)
                min_digits = min_digits * 10 + (format[i] - '0');

            ++i;
        }

        if(i >= format.size())
            break;

        const char f = format[i];

        if(f == '%')
        {
            out += '%';
            continue;
        }

        if(!strchr("dfiplscxXbBa", f))      // not a specifier: takes no argument, and the text goes on
        {
            if(old_args)
                out += f;
            else
                Z_scripterrlog("Error: '%%%c' is not a valid printf argument.\n", f);
            continue;
        }

        const long arg = next < args.size() ? args[next] : 0;
        ++next;
        char spec[16], buf[64];
        min_digits = zc_min(min_digits, (f == 'b' || f == 'B') ? 32 : 10);
        sprintf(spec, "%%%s%dl%c", zero_fill ? "0" : "", min_digits, (f == 'x' || f == 'X') ? f : 'd');

        switch(f)
        {
        case 'd': case 'f': case 'i': case 'p':
        {
            sprintf(buf, min_digits ? spec : "%ld", (intptr_t)(arg / 10000));   // (long is an int on 64-bit Linux: zcport/lp64.h)

            if(arg < 0 && buf[0] != '-')
                out += '-';

            out += buf;

            if(f == 'f' || (f == 'd' && (arg % 10000)))
            {
                unsigned long fraction = (arg < 0 ? ((unsigned long)0 - (unsigned long)arg) : (unsigned long)arg) % 10000;
                sprintf(buf, ".%04lu", (uintptr_t)fraction);
                size_t end = strlen(buf);

                while(end > 2 && buf[end - 1] == '0')
                    buf[--end] = 0;

                out += buf;
            }
            break;
        }
        case 'l':
            sprintf(buf, min_digits ? spec : "%ld", (intptr_t)arg);
            out += buf;
            break;
        case 's':
            if(arg)
            {
                std::string text;
                ArrayH::getString(zasm30_aptr(arg), text, 4096);
                out += text;
            }
            else
                out += "<NULL>";
            break;
        case 'c':
            out += (char)(arg / 10000);
            break;
        case 'a':       // an array, each value in the format that follows
        {
            size_t last = i + 1;

            while(last < format.size() && format[last] == 'a')      // (arrays of arrays)
                ++last;

            if(last >= format.size() || !strchr("dfiplscxXbB", format[last]))
            {
                Z_scripterrlog("Format '%%a%c' is invalid!\n", last < format.size() ? format[last] : ' ');
                break;
            }

            const std::string each = format.substr(i + 1, last - i);
            i = last;

            if(!arg)
            {
                out += "{ NULL }";
                break;
            }

            ZScriptArray &a = ArrayH::getArray(zasm30_aptr(arg));

            if(&a == &INVALIDARRAY)
            {
                out += "{ INVALID ARRAY }";
                break;
            }

            sprintf(buf, "%%%s", zero_fill ? "0" : "");
            std::string one = buf;

            if(min_digits)
            {
                sprintf(buf, "%d", min_digits);
                one += buf;
            }

            one += each;
            out += "{ ";

            for(dword q = 0; q < a.Size(); ++q)
                out += (q ? ", " : "") + z30_format(one, std::vector<long>(1, a[q]));

            out += " }";
            break;
        }
        case 'x': case 'X':
            sprintf(buf, min_digits ? spec : (f == 'x' ? "%lx" : "%lX"), (uintptr_t)(unsigned long)(arg / 10000));
            out += "0x";
            out += buf;
            break;
        case 'b': case 'B':
        {
            const unsigned long bits = f == 'b' ? (unsigned long)(arg / 10000) : (unsigned long)arg;
            int digits = min_digits;

            for(int q = digits; q < 32; ++q)
                if(bits & (1ul << q))
                    digits = q + 1;

            for(int q = digits - 1; q >= 0; --q)
                out += (bits & (1ul << q)) ? '1' : '0';
            break;
        }
        }
    }

    return out;
}

FONT *get_zc_font(int index);
void textout_styled_aligned_ex(BITMAP *bmp, const FONT *f, const char *s, int x, int y, int textstyle, int alignment, int color, int shadow, int bg);

// bitmap->Dither(layer, mask, color, type, arg)
static void z30_bmp_dither()
{
    BITMAP *dest = z30_bitmap(SH::read_stack(SPR + 5));
    BITMAP *mask = z30_bitmap(SH::read_stack(SPR + 3));
    const long color = SH::read_stack(SPR + 2) / 10000;
    const long type = SH::read_stack(SPR + 1) / 10000;
    const long arg = SH::read_stack(SPR) / 10000;

    if(!dest || !mask)
        return;

    if(type < 0 || type >= Z30_DITH_MAX)
    {
        Z_scripterrlog("bitmap->Dither() used an invalid dither type: %ld. Aborting.\n", type);
        return;
    }

    z30_ditherblit(dest, mask, (byte)color, (int)type, (byte)arg, 0, 0);
}

// bitmap->WriteTile(layer, x, y, tile, is8bit, mask): the 16x16 square of the bitmap at x, y
// becomes the tile (upstream's write_tile): its pixels taken modulo 16 for a 4-bit tile, 256 for
// an 8-bit one; with mask, only the non-zero ones are written over what the tile had.
static void z30_bmp_write_tile()
{
    const long ref = SH::read_stack(SPR + 6);
    BITMAP *src = z30_bitmap(ref);
    const int x = SH::read_stack(SPR + 4) / 10000;
    const int y = SH::read_stack(SPR + 3) / 10000;
    const long tile = SH::read_stack(SPR + 2) / 10000;
    const bool is8bit = SH::read_stack(SPR + 1) != 0;
    const bool overlay = SH::read_stack(SPR) != 0;

    if(!src)
    {
        Z_scripterrlog("bitmap->WriteTile() wanted to read from an invalid bitmap id: %ld. Aborting.\n", ref);
        return;
    }

    if(tile < 0 || tile >= NEWMAXTILES)
        return;

    unpack_tile(newtilebuf, (int)tile, 0, true);
    byte px[256];
    memcpy(px, unpackbuf, sizeof(px));
    bool blank = !is8bit;
    const int mod = is8bit ? 256 : 16;

    for(int tx = 0; tx < 16; ++tx)
        for(int ty = 0; ty < 16; ++ty)
        {
            const int v = getpixel(src, x + tx, y + ty) % mod;    // -1 off the bitmap, as upstream

            if(v)
            {
                blank = false;
                px[tx + 16 * ty] = (byte)v;
            }
            else if(!overlay)
                px[tx + 16 * ty] = 0;
        }

    if(overlay)
    {
        if(!blank)
            blank_tile_table[tile] = false;
    }
    else
        blank_tile_table[tile] = blank;

    reset_tile(newtilebuf, (int)tile, is8bit ? tf8Bit : tf4Bit);
    pack_tile(newtilebuf, px, (int)tile);
    unpack_tile(newtilebuf, (int)tile, 0, true);    // the cached copy follows
}

// Polygon(layer, points, coordinates[], colour, opacity) on a bitmap (upstream do_polygonr): the
// array holds x, y pairs; points is capped to what it holds; opacity 127 or less is translucent.
static void z30_draw_polygon(BITMAP *bmp, long points, std::vector<int> &pos, int color, int opacity, int xoffset, int yoffset)
{
    size_t sz = pos.size() & ~(size_t)1;

    if(points > (long)(sz / 2))
        points = (long)(sz / 2);

    if(points < 1)
        return;

    for(size_t q = 0; q < sz; q += 2)
    {
        pos[q] += xoffset;
        pos[q + 1] += yoffset;
    }

    if(opacity <= 127)
        drawing_mode(DRAW_MODE_TRANS, NULL, 0, 0);
    else
        drawing_mode(DRAW_MODE_SOLID, NULL, 0, 0);

    polygon(bmp, (int)points, &pos[0], color);
    drawing_mode(DRAW_MODE_SOLID, NULL, 0, 0);
}

static void z30_array_ints(long ptr, std::vector<int> &out)
{
    ZScriptArray &a = ArrayH::getArray(ptr);
    out.clear();

    if(&a == &INVALIDARRAY)
        return;

    for(dword q = 0; q < a.Size(); ++q)
        out.push_back((int)(a[q] / 10000));
}

// bitmap->Polygon(layer, points, coordinates[], colour, opacity): drawn now, as the other
// bitmap commands of these quests are.
static void z30_bmp_polygon()
{
    BITMAP *dest = z30_bitmap(SH::read_stack(SPR + 5));
    const long points = SH::read_stack(SPR + 3) / 10000;
    const long ptr = zasm30_aptr(SH::read_stack(SPR + 2));
    const int color = SH::read_stack(SPR + 1) / 10000;
    const int opacity = SH::read_stack(SPR) / 10000;

    if(!dest)
        return;

    std::vector<int> pos;
    z30_array_ints(ptr, pos);
    color_map = &trans_table2;
    z30_draw_polygon(dest, points, pos, color, opacity, 0, 0);
    color_map = &trans_table;
}

// Screen->Polygon(layer, points, coordinates[], colour, opacity): queued with the frame's other
// screen drawing (2.53's drawing commands), the coordinates kept in the command's vector.
static void z30_screen_polygon()
{
    const long ptr = zasm30_aptr(SH::read_stack(SPR + 2));

    if(!ptr)
    {
        Z_scripterrlog("Invalid array pointer %ld passed to Screen->Polygon(). Aborting.\n", ptr);
        return;
    }

    std::vector<int> pos;
    z30_array_ints(ptr, pos);

    if(pos.empty() || q30_skip_script_draws)
        return;

    const int j = script_drawing_commands.GetNext();

    if(j == -1)
    {
        Z_scripterrlog("Max draw primitive limit reached\n");
        return;
    }

    script_drawing_commands[j][0] = ZASM30_DRAW_POLYGON;
    script_drawing_commands[j][18] = zscriptDrawingRenderTarget->GetCurrentRenderTarget();

    for(int k = 1; k <= 5; ++k)
        script_drawing_commands[j][k] = SH::read_stack(SPR + (5 - k));

    std::vector<long> *v = script_drawing_commands.GetVector();
    v->assign(pos.begin(), pos.end());
    script_drawing_commands[j].SetVector(v);
    zasm30_capture_draw_origin(j);
}

// script_drawing.cpp's do_primitives, for a queued Screen->Polygon: sdci[2] points, sdci[4]
// colour, sdci[5] opacity, the coordinates in the command's vector.
void zasm30_do_polygon(BITMAP *bmp, int i, int *sdci, int xoffset, int yoffset)
{
    std::vector<long> *v = (std::vector<long> *)script_drawing_commands[i].GetPtr();

    if(!v || v->empty())
        return;

    std::vector<int> pos(v->begin(), v->end());
    z30_draw_polygon(bmp, sdci[2] / 10000, pos, sdci[4] / 10000, sdci[5] / 10000, xoffset, yoffset);
}

// A screen drawing command a 2.55/3.0 script just queued (command j) remembers where its
// coordinates start: the script's Screen->DrawOrigin, with DEFAULT made REGION inside a
// scrolling region and PLAYING_FIELD outside one (upstream get_draw_origin_for_screen_draw_command).
// The two scrolling-time region origins are drawn as REGION here. A DRAW_ORIGIN_SPRITE command
// whose sprite doesn't exist is never drawn. 2.53 quests: nothing is recorded.
void zasm30_capture_draw_origin(int j)
{
    if(!zasm30_ffscript_version || j < 0)
        return;

    long origin = zasm30_frame().draw_origin, target = 0;

    if(origin == Z30_DRAW_ORIGIN_DEFAULT)
        origin = q30_region_on() ? Z30_DRAW_ORIGIN_REGION : Z30_DRAW_ORIGIN_PLAYING_FIELD;
    else if(origin == Z30_DRAW_ORIGIN_REGION_SCROLLING_NEW || origin == Z30_DRAW_ORIGIN_REGION_SCROLLING_OLD)
        origin = Z30_DRAW_ORIGIN_REGION;

    if(origin == Z30_DRAW_ORIGIN_SPRITE)
    {
        target = zasm30_frame().draw_origin_target;

        if(!z30_sprite(target).s)
        {
            Z_scripterrlog("Warning: Ignoring draw command using DRAW_ORIGIN_SPRITE with non-existent sprite uid: %ld.\n", target);
            script_drawing_commands[j][0] = 0;  // never drawn
            return;
        }
    }

    script_drawing_commands[j].q30_origin = (int)origin + 1;
    script_drawing_commands[j].q30_origin_target = (int)target;
}

// do_primitives (script_drawing.cpp), for a command with a recorded origin: where its
// coordinates start on the bitmap being drawn. xoff, yoff are what that caller passes, the
// playing field's top-left less a scrolling region's camera while one applies (q30_draw_cam_x/y).
// PLAYING_FIELD stays put on the playing field, SCREEN starts at the screen's top-left, REGION
// moves with the region's screens, SPRITE follows its sprite (upstream get_draw_origin_offset).
// False: the sprite has gone since, so the command isn't drawn.
// The placing itself is q30_regions.cpp's, which also knows the canvas the lower layers of a
// scrolling region are drawn on.
bool zasm30_draw_origin_offset(int origin, int target, int xoff, int yoff, int &x, int &y)
{
    if(origin - 1 == Z30_DRAW_ORIGIN_SPRITE && !z30_sprite(target).s)
        return false;

    return q30_draw_origin_offset(origin - 1, target, xoff, yoff, &x, &y);
}

// bitmap->Blit(layer, RT_SCREEN, sx, sy, sw, sh, dx, dy, dw, dh, rotation, cx, cy, mode, lit, mask):
// upstream defers every bitmap command to drawing time and runs them in order, so the blit sees
// the bitmap as the commands before it left it. Here bitmap commands have run by the time the
// bitmap is read (z30_bitmap), so the source rectangle is copied now and drawn onto the layer with the frame's other screen drawing.
// Screen->DrawOrigin places dx, dy (zasm30_capture_draw_origin). Rotation, a pivot, flips and a
// lit colour are drawn as upstream's bmp_do_drawbitmapexr draws them (q30_scripts_bmpblit.h), on
// a sub-bitmap the size of the whole source bitmap, which the command keeps.
#include "q30_scripts_bmpblit.h"

static void z30_queue_screen_blit(BITMAP *src, int layer, int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh, int mode,
                                  bool masked, int rot, int cx, int cy, int lit)
{
    if(zasm30_trace_on)
    {
        static int shown = 0;

        if(shown++ < 20)
            al_trace("q30: blit to the screen: layer %d, %s source, %dx%d from %d,%d to %d,%d (%dx%d), mode %d, masked %d, origin %ld\n",
                     layer, src ? "a" : "no", sw, sh, sx, sy, dx, dy, dw, dh, mode, masked ? 1 : 0,
                     zasm30_frame().draw_origin);
    }

    if(!src || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0 || sw > 4096 || sh > 4096)
        return;

    if(zasm30_trace_on && (rot != 0 || (mode & ~1)))
    {
        static int shown_r = 0;

        if(shown_r++ < 20)
            al_trace("q30: rotated or flipped blit to the screen: layer %d, %dx%d from %d,%d to %d,%d (%dx%d), rotation %d, "
                     "pivot %d,%d, mode %d, lit %d, source %dx%d, frame %d\n", layer, sw, sh, sx, sy, dx, dy, dw, dh, rot, cx, cy,
                     mode, lit, src->w, src->h, frame);
    }

    if(q30_skip_script_draws)
        return;

    const int j = script_drawing_commands.GetNext();

    if(j == -1)
    {
        Z_scripterrlog("Max draw primitive limit reached\n");
        return;
    }

    script_drawing_commands[j][0] = ZASM30_DRAW_SCREEN_BLIT;
    script_drawing_commands[j][1] = layer * 10000;
    script_drawing_commands[j][2] = sw;
    script_drawing_commands[j][3] = sh;
    script_drawing_commands[j][4] = dx;
    script_drawing_commands[j][5] = dy;
    script_drawing_commands[j][6] = dw;
    script_drawing_commands[j][7] = dh;
    script_drawing_commands[j][8] = mode;
    script_drawing_commands[j][9] = masked ? 1 : 0;
    script_drawing_commands[j][10] = rot;
    script_drawing_commands[j][11] = cx;
    script_drawing_commands[j][12] = cy;
    script_drawing_commands[j][13] = lit;
    script_drawing_commands[j][14] = src->w;     // (the sub-bitmap upstream rotates or flips)
    script_drawing_commands[j][15] = src->h;
    script_drawing_commands[j][18] = -1;    // the screen, whatever the current render target
    zasm30_capture_draw_origin(j);

    std::vector<long> *v = script_drawing_commands.GetVector();
    v->resize((size_t)sw * sh);

    for(int y = 0; y < sh; ++y)
        for(int x = 0; x < sw; ++x)
        {
            const int px = sx + x, py = sy + y;
            (*v)[(size_t)y * sw + x] = (px >= 0 && py >= 0 && px < src->w && py < src->h) ? getpixel(src, px, py) : 0;
        }

    script_drawing_commands[j].SetVector(v);
}

// bitmap->Blit and BlitTo between two script bitmaps: upstream's own drawing when it is turned,
// pivoted, flipped or translucent, through a sub-bitmap as big as the one read from (as upstream's
// bmp_do_drawbitmapexr and bmp_do_blittor make it).
//
// The stretch blits read the whole source rectangle, so one that reaches past the bitmap it reads
// from (a piece of the screen near its edge, with the draw origin's offset) would read past its
// memory. Such a rectangle is first copied into a blank one of its own size, where the part outside
// stays empty (as upstream's clip_blit_source_rect); one too large to copy is not drawn.
static void z30_bitmap_blit(BITMAP *src, BITMAP *dst, int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh, int rot,
                            int cx, int cy, int mode, int lit, bool masked)
{
    if(!src || !dst || sw <= 0 || sh <= 0)
        return;

    const int subw = src->w, subh = src->h;
    BITMAP *inside = NULL;

    if(sx < 0 || sy < 0 || (int64_t)sx + sw > src->w || (int64_t)sy + sh > src->h)
    {
        inside = sw <= 4096 && sh <= 4096 ? create_bitmap_ex(8, sw, sh) : NULL;

        if(!inside)
            return;

        clear_bitmap(inside);
        blit(src, inside, sx, sy, 0, 0, sw, sh);    // (blit clips what it reads)
        src = inside;
        sx = sy = 0;
    }

    if(rot || mode)
        z30b_blit_rotated(dst, src, sx, sy, sw, sh, dx, dy, dw, dh, (float)rot, cx, cy, mode, lit, masked, subw, subh);
    else if(masked)
        masked_stretch_blit(src, dst, sx, sy, sw, sh, dx, dy, dw, dh);
    else
        stretch_blit(src, dst, sx, sy, sw, sh, dx, dy, dw, dh);

    if(inside)
        destroy_bitmap(inside);
}

// bitmap->BlitTo(layer, RT_SCREEN, ...): queued with the screen's drawing on that layer.
static void z30_queue_screen_grab(long dst_ref, int layer, int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh, int rot,
                                  int cx, int cy, int mode, int lit, bool masked)
{
    if(sw <= 0 || sh <= 0 || q30_skip_script_draws)
        return;

    const int j = script_drawing_commands.GetNext();

    if(j == -1)
    {
        Z_scripterrlog("Max draw primitive limit reached\n");
        return;
    }

    int *c = &script_drawing_commands[j][0];
    c[0] = ZASM30_DRAW_SCREEN_GRAB;
    c[1] = layer * 10000;
    c[2] = (int)dst_ref;
    c[3] = sx;
    c[4] = sy;
    c[5] = sw;
    c[6] = sh;
    c[7] = dx;
    c[8] = dy;
    c[9] = dw;
    c[10] = dh;
    c[11] = rot;
    c[12] = cx;
    c[13] = cy;
    c[14] = mode;
    c[15] = lit;
    c[16] = masked ? 1 : 0;
    c[18] = -1;     // (it reads the screen, whatever the current render target)
    zasm30_capture_draw_origin(j);
}

// script_drawing.cpp's do_primitives, for a queued BlitTo from the screen: the offsets are the draw
// origin's, on the screen's side (upstream's secondary draw origin).
void zasm30_do_screen_grab(BITMAP *bmp, int *c, int xoffset, int yoffset)
{
    z30_bitmap_blit(bmp, z30_bitmap(c[2]), c[3] + xoffset, c[4] + yoffset, c[5], c[6], c[7], c[8], c[9], c[10], c[11], c[12], c[13],
                    c[14], c[15], c[16] != 0);
}

// script_drawing.cpp's do_primitives, for a queued screen blit (see z30_queue_screen_blit).
void zasm30_do_screen_blit(BITMAP *bmp, int i, int *sdci, int xoffset, int yoffset)
{
    std::vector<long> *v = (std::vector<long> *)script_drawing_commands[i].GetPtr();
    const int sw = sdci[2], sh = sdci[3], dw = sdci[6], dh = sdci[7];

    if(!v || (long)v->size() != (long)sw * sh)
        return;

    BITMAP *tmp = create_bitmap_ex(8, sw, sh);

    if(!tmp)
        return;

    for(int y = 0; y < sh; ++y)
        for(int x = 0; x < sw; ++x)
            _putpixel(tmp, x, y, (int)(*v)[(size_t)y * sw + x]);

    const int x = sdci[4] + xoffset, y = sdci[5] + yoffset;    // (offsets from the command's draw origin)

    if(sdci[10] != 0 || (sdci[8] & ~1))     // rotation, a pivot or flips: upstream's own drawing
    {
        z30b_blit_rotated(bmp, tmp, 0, 0, sw, sh, x, y, dw, dh, (float)sdci[10], sdci[11], sdci[12], sdci[8], sdci[13],
                          sdci[9] != 0, sdci[14], sdci[15]);
        destroy_bitmap(tmp);
        return;
    }

    BITMAP *drawn = tmp;

    if(dw != sw || dh != sh)
    {
        drawn = create_bitmap_ex(8, dw, dh);

        if(!drawn)
        {
            destroy_bitmap(tmp);
            return;
        }

        stretch_blit(tmp, drawn, 0, 0, sw, sh, 0, 0, dw, dh);
    }

    if(sdci[8] & 1)     // BITDX_TRANS
        draw_trans_sprite(bmp, drawn, x, y);
    else if(sdci[9])
        masked_blit(drawn, bmp, 0, 0, x, y, dw, dh);
    else
        blit(drawn, bmp, 0, 0, x, y, dw, dh);

    if(drawn != tmp)
        destroy_bitmap(drawn);

    destroy_bitmap(tmp);
}

// bitmap->DrawScreenComboFlags(layer, map, screen, x, y, rotation): each square of the screen
// filled with the palette index of its placed flag, as upstream's draw_map_cflag.
static void z30_bmp_draw_screen_flags()
{
    enum { Z30_QR_BROKEN_DRAWSCREEN_FUNCTIONS = 320 };

    BITMAP *dest = z30_bitmap(SH::read_stack(SPR + 6));
    const long map = SH::read_stack(SPR + 4) / 10000 - 1;
    const long scr = SH::read_stack(SPR + 3) / 10000;
    const int x = SH::read_stack(SPR + 2) / 10000;
    const int y = SH::read_stack(SPR + 1) / 10000;
    const int rotation = SH::read_stack(SPR) / 10000;

    if(!dest)
        return;

    const long index = map * MAPSCRS + scr;

    if(map < 0 || scr < 0 || scr >= MAPSCRS || index >= (long)TheMaps.size())
    {
        al_trace("DrawScreen: invalid map or screen index. \n");
        return;
    }

    const bool broken = q30_quest_rule(Z30_QR_BROKEN_DRAWSCREEN_FUNCTIONS);
    BITMAP *b = dest;
    int ox = x, oy = y;

    if(rotation != 0)
    {
        b = create_bitmap_ex(8, 256, 176);
        if(!b)
            return;
        clear_bitmap(b);
        ox = oy = 0;
    }

    // with the old rule, the layers' flags are drawn over layer 0's
    for(int lyr = 0; lyr < (broken ? 7 : 1); ++lyr)
    {
        const mapscr *m = &TheMaps[index];

        if(lyr)
        {
            if(!m->layermap[lyr - 1])
                continue;
            const long li = (m->layermap[lyr - 1] - 1) * MAPSCRS + m->layerscreen[lyr - 1];
            if(li < 0 || li >= (long)TheMaps.size())
                continue;
            m = &TheMaps[li];
        }

        for(int i = 0; i < 176 && i < (int)m->sflag.size(); ++i)
        {
            const int c = q30_flag_number(m->sflag[i]);

            if(c || broken)
                rectfill(b, ox + ((i & 15) << 4), oy + (i & 0xF0), ox + ((i & 15) << 4) + 15, oy + (i & 0xF0) + 15, c);
        }
    }

    if(rotation != 0)
    {
        rotate_sprite(dest, b, x, y, ftofix(rotation / 360.0 * 256.0));    // degrees to allegro's 256ths
        destroy_bitmap(b);
    }
}

// bitmap->DrawString(layer, x, y, font, color, bg, format, string, opacity, shadow type, shadow colour)
static void z30_bmp_draw_string2()
{
    long a[12];

    for(int k = 1; k <= 11; ++k)
        a[k] = SH::read_stack(SPR + (11 - k));

    BITMAP *dest = z30_bitmap(SH::read_stack(SPR + 11));

    if(!dest)
        return;

    std::string text;
    ArrayH::getString(zasm30_aptr(a[8]), text, 256);

    int x = a[2] / 10000;
    const int y = a[3] / 10000;
    FONT *f = get_zc_font(a[4] / 10000);
    const int color = a[5] / 10000;
    int bg = a[6] / 10000;
    const int format = a[7] / 10000;
    const int opacity = a[9] / 10000;
    const int style = a[10] / 10000;
    const int shadow = a[11] / 10000;

    if(bg < -1)
        bg = -1;

    if(opacity < 128)
    {
        const int w = zc_min(text_length(f, text.c_str()), 512);
        const int h = text_height(f);
        BITMAP *t = w > 0 && h > 0 ? create_bitmap_ex(8, w, h) : NULL;

        if(!t)
            return;

        clear_bitmap(t);
        textout_styled_aligned_ex(t, f, text.c_str(), 0, 0, style, 0, color, shadow, bg);     // left-aligned

        if(format == 2)
            x -= w;
        else if(format == 1)
            x -= w / 2;

        color_map = &trans_table2;
        draw_trans_sprite(dest, t, x, y);
        color_map = &trans_table;
        destroy_bitmap(t);
    }
    else
        textout_styled_aligned_ex(dest, f, text.c_str(), x, y, style, format, color, shadow, bg);
}

// One-shot nested run of a generic script, frame after frame, frozen.
static bool z30_run_generic_frozen(word script)
{
    if(script < 1 || script >= Q30_GENERIC_SLOTS || !q30_generic_scripts[script] || zasm30_generic_frozen_depth >= 400)
        return false;

    extern void doScriptMenuDraws();

    // Saved for this nesting: the frame running us stays as it was.
    refInfo *saved_ri = ri;
    ffscript *saved_curscript = curscript;
    long (*saved_stack)[ZSCRIPT_STACK_ALLOC] = stack;
    Zasm30Frame *saved_frame = zasm30_cur_frame;
    Zasm30Instance *saved_inst = zasm30_cur_inst;
    long *saved_sp = zasm30_wide_sp;
    long saved_limit = zasm30_stack_limit;
    long saved_arg1 = sarg1, saved_arg2 = sarg2;
    byte saved_type = curScriptType;
    word saved_num = curScriptNum;
    int depth = ++zasm30_generic_frozen_depth;

    zasm30_drop_instance(SCRIPT_GENERICFROZEN, depth);
    Zasm30Instance *in = zasm30_instance(SCRIPT_GENERICFROZEN, depth);
    const bool saved_skip = q30_skip_script_draws;  // (it draws its own frames, as upstream)
    q30_skip_script_draws = false;
    // upstream's script_menu_buf: the screen as it was when the script started, under its draws
    BITMAP *menu = create_bitmap_ex(8, framebuf->w, framebuf->h);

    if(menu)
        blit(framebuf, menu, 0, 0, 0, 0, framebuf->w, framebuf->h);

    while(in->doscript && !Quit)
    {
        script_drawing_commands.Clear();
        load_control_state();
        zasm30_run(SCRIPT_GENERICFROZEN, script, depth);
        clear_bitmap(framebuf);

        if(!q30_game_suspended(Z30SUS_COMBOANIM))
            animate_combos();

        if(menu)
            blit(menu, framebuf, 0, 0, 0, 0, framebuf->w, framebuf->h);

        doScriptMenuDraws();
        advanceframe(true);
    }

    if(menu)
        destroy_bitmap(menu);

    script_drawing_commands.Clear();
    q30_skip_script_draws = saved_skip;
    zasm30_drop_instance(SCRIPT_GENERICFROZEN, depth);
    --zasm30_generic_frozen_depth;

    ri = saved_ri;
    curscript = saved_curscript;
    stack = saved_stack;
    zasm30_cur_frame = saved_frame;
    zasm30_cur_inst = saved_inst;
    zasm30_wide_sp = saved_sp;
    zasm30_stack_limit = saved_limit;
    sarg1 = saved_arg1;
    sarg2 = saved_arg2;
    curScriptType = saved_type;
    curScriptNum = saved_num;
    return true;
}

// ---- message strings -----------------------------------------------------------------------------
// Text a script gives a message, in the binary form MsgStr::s holds (see store_message_text in
// q255_basic.cpp, which this follows for what can be parsed without its command table).

extern dword q255_compat_rule_version;

enum { Z30_QR_MSG_BINARY_ENCODING = 489, Z30_SCC_LARGEST_ARG = 65023, Z30_SCC_MAX_ARGS = 10 };

static void z30_msg_literal(std::string &out, char c)
{
    if(out.size() < (size_t)MSGSIZE)
        out += c;
}

// A command goes in whole or not at all, and not where parsemsgcode won't read it.
static void z30_msg_command(std::string &out, int code, const int *args, int count)
{
    std::string bytes(1, (char)((code % 254) + 1));

    for(int q = 0; q < count; ++q)
    {
        const int arg = (args[q] < 0 || args[q] > Z30_SCC_LARGEST_ARG) ? Z30_SCC_LARGEST_ARG : args[q];
        bytes += (char)((arg % 254) + 1);

        if(arg >= 254)
        {
            bytes += (char)0xff;
            bytes += (char)(arg / 254);
        }
    }

    if(out.size() < (size_t)(MSGSIZE - 2) && out.size() + bytes.size() <= (size_t)MSGSIZE)
        out += bytes;
}

static bool z30_msg_number(const std::string &s, size_t &pos, int &value)
{
    const size_t start = pos;
    value = 0;

    for(; pos < s.size() && isdigit((unsigned char)s[pos]); ++pos)
    {
        if(value <= Z30_SCC_LARGEST_ARG)
            value = value * 10 + (s[pos] - '0');
    }

    return pos != start;
}

// Reads \code\arg\arg\ and the optional space after it; pos stays put if it isn't one.
static bool z30_msg_scc(const std::string &s, size_t &pos, int &code, int *args, int &count)
{
    size_t p = pos + 1;
    count = 0;

    if(!z30_msg_number(s, p, code))
        return false;

    while(p + 1 < s.size() && s[p] == '\\' && isdigit((unsigned char)s[p + 1]))
    {
        int value;
        ++p;
        z30_msg_number(s, p, value);

        if(count < Z30_SCC_MAX_ARGS)
            args[count++] = value;
    }

    if(p >= s.size() || s[p] != '\\')
        return false;

    ++p;

    if(p < s.size() && s[p] == ' ')
        ++p;

    pos = p;
    return true;
}

// Commands written by name stay in the text: the name table belongs to q255_basic.cpp.
static std::string z30_msg_from_ascii(const std::string &s)
{
    std::string out;

    for(size_t cur = 0; cur < s.size();)
    {
        const char c = s[cur];

        if(c == '\n')
        {
            z30_msg_command(out, MSGC_NEWLINE, NULL, 0);
            ++cur;
        }
        else if(c != '\\')
        {
            if((unsigned char)c >= 32)
                z30_msg_literal(out, c);

            ++cur;
        }
        else if(cur + 1 < s.size() && (s[cur + 1] == '\\' || s[cur + 1] == '{' || s[cur + 1] == '}'))
        {
            z30_msg_literal(out, s[cur + 1]);
            cur += 2;
        }
        else
        {
            int code = 0, count = 0, args[Z30_SCC_MAX_ARGS];

            if(z30_msg_scc(s, cur, code, args, count))
            {
                if((code >= 1 && code <= 17) || code == 20 || code == 21 || code == 25)
                    z30_msg_command(out, code, args, count);
            }
            else
            {
                z30_msg_literal(out, c);
                ++cur;
            }
        }
    }

    return out;
}

// (upstream: qr_OLD_SCRIPTS_MESSAGE_DATA_BINARY_ENCODING)
static bool z30_msg_binary()
{
    return q30_quest_rule(Z30_QR_MSG_BINARY_ENCODING) || q255_compat_rule_version < 94;
}

// the text a script reads
static std::string z30_msg_get(long id)
{
    return q30_msg_engine() ? q30_msg_get_text((int)id, !z30_msg_binary()) : std::string(MsgStrings[id].s);
}

static void z30_msg_set(long id, const std::string &text)
{
    const bool binary = z30_msg_binary();
    const std::string out = binary ? text.substr(0, MSGSIZE) : z30_msg_from_ascii(text);

    memcpy(MsgStrings[id].s, out.data(), out.size());
    MsgStrings[id].s[out.size()] = 0;
    q30_set_msg_long_text((int)id, NULL);     // the quest's longer text no longer applies
    q30_msg_set_text((int)id, text, !binary); // the message engine's copy, whole (q30_msg.cpp)
}

// ---- solidity on a screen other than the current one ----------------------------------------------
// _walkflag in maps.cpp, for one point of a screen chosen by the script.

static const mapscr *z30_layer_screen(const mapscr *m, int layer)
{
    const int lmap = m->layermap[layer];

    if(lmap <= 0)
        return m;

    const size_t index = (size_t)(lmap - 1) * MAPSCRS + m->layerscreen[layer];
    return index < TheMaps.size() && (TheMaps[index].valid & mVALID) ? &TheMaps[index] : m;
}

static bool z30_mapdata_solid(const mapscr *m, int x, int y)
{
    const bool lttp = get_bit(quest_rules, qr_LTTPWALK) != 0;

    if(x < 0 || y < 0 || x > (lttp ? 255 : 248) || y > (lttp ? 175 : 168))
        return false;

    const int pos = (x >> 4) + (y & 0xF0);
    const mapscr *s1 = z30_layer_screen(m, 0), *s2 = z30_layer_screen(m, 1);
    const newcombo &c = combobuf[m->data[pos]], &c1 = combobuf[s1->data[pos]], &c2 = combobuf[s2->data[pos]];
    const bool dried = (iswater_type(c.type) || iswater_type(c1.type) || iswater_type(c2.type)) && DRIEDLAKE;
    const int bit = ((x & 8) ? 4 : 1) << ((y & 8) ? 1 : 0);

    return ((c.walk & bit) || (c1.walk & bit) || (c2.walk & bit)) && !dried;
}

// ---- npc movement ----------------------------------------------------------------------------------
// enemy::scr_walkflag, scr_canmove and movexy from upstream's guys.cpp, on 2.53's enemy, which has
// no per-enemy move flags: fliers ignore solidity and everything else obeys it.

// (px,py) is the point to test, (nx,ny) where the hitbox's corner would end up. mf: the
// enemy's move flags, of which "ignore screen edge" and "ignore block flags" count here.
enum { Z30_MOVE_IGNORE_SOLIDITY = 1 << 11, Z30_MOVE_IGNORE_BLOCKFLAGS = 1 << 12, Z30_MOVE_IGNORE_SCREENEDGE = 1 << 13 };

static bool z30_npc_blocked(int px, int py, int special, int nx, int ny, dword mf)
{
    const int yg = special == spw_floater ? 8 : 0;
    const int nb = get_bit(quest_rules, qr_NOBORDER) ? 16 : 0;
    const bool edge = !(mf & Z30_MOVE_IGNORE_SCREENEDGE), blockflags = !(mf & Z30_MOVE_IGNORE_BLOCKFLAGS);

    // the playing field's edges: the screen's, or a 3.0 scrolling region's
    int rl, rt, rr, rb;
    q30_region_bounds(&rl, &rt, &rr, &rb);

    if(edge && (nx < rl + 16 - nb || ny < rt + zc_max(16 - yg - nb, 0) || nx >= rr - 16 + nb || ny >= rb - 16 + nb))
        return true;

    if(px < rl || px >= rr || py < rt || py >= rb)
        return edge;

    bool flying = false;

    switch(special)
    {
    case spw_clipbottomright:
        if(py >= rb - 48 || px >= rr - 48)
            return true;
        break;

    case spw_wizzrobe:
    case spw_floater:
        if(edge && isdungeon() && (py < rt + 32 - yg || py >= rb - 32 || px < rl + 32 || px >= rr - 32))
            return true;
        if(blockflags && flyerblocked(px, py, special))
            return true;
        flying = true;
        break;
    }

    if(flying)
        return false;

    px &= ~7;
    py &= ~7;

    if(blockflags && groundblocked(px, py))
        return true;

    if(mf & Z30_MOVE_IGNORE_SOLIDITY)
        return false;

    return special == spw_water ? water_walkflag(px, py, 1) : _walkflag(px, py, 1);
}

static bool z30_npc_ign_sv = false;     // (upstream's ign_sv: q30_npc_jump_step)

static bool z30_npc_can_step(enemy *e, double dx, double dy, int special)
{
    if(dx == 0 && dy == 0)
        return true;

    if(dy < 0 && !z30_npc_ign_sv && canfall(e->id) && (q30_sideview_gravity(tmpscr)))
        return false;

    if(dx != 0 && dy != 0)
        return z30_npc_can_step(e, dx, 0, special) && z30_npc_can_step(e, 0, dy, special);

    const double bx = double(e->x) + e->hxofs, by = double(e->y) + e->hyofs;
    const int w = zc_max(int(e->hxsz), 1), h = zc_max(int(e->hysz), 1);
    const dword mf = q30_npc_moveflags(e);
    const double rx = bx + w - 1, ry = by + h - 1;

    if(dx != 0)
    {
        if(dx < 0 && (special == spw_clipbottomright || special == spw_clipright))
            special = spw_none;

        const int mx = int(dx < 0 ? floor(bx + dx) : ceil(rx + dx));
        const int nx = dx < 0 ? mx : mx - w + 1;

        for(double t = 0; by + t < ry; t += 8)
        {
            if(z30_npc_blocked(mx, int(by + t), special, nx, int(by), mf))
                return false;
        }

        return !z30_npc_blocked(mx, int(ry), special, nx, int(by), mf);
    }

    if(dy < 0 && special == spw_clipbottomright)
        special = spw_none;

    const int my = int(dy < 0 ? floor(by + dy) : ceil(ry + dy));
    const int ny = dy < 0 ? my : my - h + 1;

    for(double t = 0; bx + t < rx; t += 8)
    {
        if(z30_npc_blocked(int(bx + t), my, special, int(bx), ny, mf))
            return false;
    }

    return !z30_npc_blocked(int(rx), my, special, int(bx), ny, mf);
}

// Moves as far as it can along one axis; false if something was in the way.
static bool z30_npc_move_axis(enemy *e, double d, bool horizontal, int special, bool earlyret)
{
    if(d == 0)
        return true;

    const double step = d < 0 ? -1 : 1;
#define Z30_CAN(v) z30_npc_can_step(e, horizontal ? (v) : 0, horizontal ? 0 : (v), special)
#define Z30_ADD(v) (horizontal ? (e->x = fix(double(e->x) + (v))) : (e->y = fix(double(e->y) + (v))))

    if(Z30_CAN(d))
    {
        Z30_ADD(d);
        return true;
    }

    if(earlyret)
        return false;

    while(fabs(d) >= 1 && Z30_CAN(step))
    {
        Z30_ADD(step);
        d -= step;
    }

    // The rest of the distance is under a pixel: the most of it that still fits.
    if(fabs(d) >= 1)
        d = fmod(d, 1.0);

    double low = 0, high = d;

    for(int q = 0; q < 14; ++q)
    {
        const double mid = (low + high) / 2;

        if(Z30_CAN(mid))
            low = mid;
        else
            high = mid;
    }

    Z30_ADD(low);
#undef Z30_CAN
#undef Z30_ADD
    return false;
}

static bool z30_npc_movexy(enemy *e, double dx, double dy, int special, bool earlyret)
{
    if(dy < 0 && !z30_npc_ign_sv && canfall(e->id) && (q30_sideview_gravity(tmpscr)))
        dy = 0;

    bool ret = true;
    const double scale = 2;

    while(fabs(dx) > scale || fabs(dy) > scale)
    {
        const bool horizontal = fabs(dx) > fabs(dy);
        double &d = horizontal ? dx : dy;
        const double part = d < 0 ? -scale : scale;

        if(z30_npc_movexy(e, horizontal ? part : 0, horizontal ? 0 : part, special, earlyret))
            d -= part;
        else
        {
            if(earlyret)
                return false;

            d = part;       // the other axis keeps going
            ret = false;
        }
    }

    const bool x_ok = z30_npc_move_axis(e, dx, true, special, earlyret);

    if(!x_ok && earlyret)
        return false;

    const bool y_ok = z30_npc_move_axis(e, dy, false, special, earlyret);
    return ret && x_ok && y_ok;
}

// An enemy's jump in sideview (guys.cpp): up by dy (below 0) as far as nothing is in the way.
bool q30_npc_jump_step(enemy *e, double dy)
{
    z30_npc_ign_sv = true;
    const bool ok = z30_npc_movexy(e, 0, dy, spw_none, false);
    z30_npc_ign_sv = false;
    return ok;
}

static bool z30_npc_dir_delta(long dir, double px, double &dx, double &dy)
{
    static const signed char table[16] = { up, down, left, right, l_up, r_up, l_down, r_down,
                                           up, r_up, right, r_down, down, l_down, left, l_up };

    if(dir < 0 || dir >= 16)
        return false;

    const double diag = px * 0.7071;

    switch(table[dir])
    {
    case up:      dx = 0; dy = -px; break;
    case down:    dx = 0; dy = px; break;
    case left:    dx = -px; dy = 0; break;
    case right:   dx = px; dy = 0; break;
    case r_up:    dx = diag; dy = -diag; break;
    case r_down:  dx = diag; dy = diag; break;
    case l_up:    dx = -diag; dy = -diag; break;
    default:      dx = -diag; dy = diag; break;     // l_down
    }

    return true;
}

// npc->Move(), MoveAtAngle(), MoveXY() and their CanMove forms. rINDEX is the direction, angle or
// x distance, rEXP2 the distance or y distance, rEXP1 the special; the answer goes in rEXP1.
static void z30_npc_move_command(word cmd)
{
    const double a = zc_script_num(ri->d[0]), b = zc_script_num(ri->d[3]);
    const int special = ri->d[2] / 10000;
    ri->d[2] = 0;

    if(GuyH::loadNPC(ri->guyref, "npc->Move()") != SH::_NoError)
        return;

    enemy *e = GuyH::getNPC();
    double dx = 0, dy = 0;

    switch(cmd)
    {
    case Z30C_NPCMOVE:
    case Z30C_NPCCANMOVEDIR:
        if(!z30_npc_dir_delta(ri->d[0] / 10000, b, dx, dy))
            return;
        break;

    case Z30C_NPCMOVEANGLE:
    case Z30C_NPCCANMOVEANGLE:
    {
        const double radians = zc_script_radians(ri->d[0]);    // (upstream's PI and deterministic trig)
        dx = zc_cos(radians) * b;
        dy = zc_sin(radians) * b;
        break;
    }

    default:
        dx = a;
        dy = b;
        break;
    }

    if(cmd == Z30C_NPCMOVE || cmd == Z30C_NPCMOVEANGLE || cmd == Z30C_NPCMOVEXY)
    {
        ri->d[2] = z30_npc_movexy(e, dx, dy, special, false) ? 10000 : 0;
        return;
    }

    const fix old_x = e->x, old_y = e->y;
    ri->d[2] = z30_npc_movexy(e, dx, dy, special, true) ? 10000 : 0;
    e->x = old_x;
    e->y = old_y;
}

// ---- the commands ------------------------------------------------------------------------------

// Combo scripts run on the layers the quest's rules name (upstream's combo_script_engine).
bool zasm30_combo_layer_on(int layer) { return q30_quest_rule(669 + layer); }   // qr_COMBOSCRIPTS_LAYER_0 to _6

long zasm30_hero_initd[Q30_HERO_SLOTS][8];
long zasm30_global_initd[Q30_GLOBAL_SLOTS][8];

// Hero->WarpEx. args: type, dmap, screen, x, y, effect, sound, flags, dir. A negative x means
// y is a warp return square. 2.53 warps through side warp A, so that is what this borrows; the
// exact position, if any, is applied once the warp has happened (zasm30_apply_pending_warp).
// Screen tints (Graphics->Tint, MonochromeHue). Palette reloads call q30_tint_palette_loaded.
extern PALETTE RAMpal;
extern bool refreshpal;
static RGB z30_tint_backup[PAL_SIZE];
static bool z30_tinted = false;
static int z30_tint[4] = { 0, 0, 0, -1 };   // r, g, b, base: -1 none, 0 uniform grey, 1 weighted grey

extern void (*q30_tint_palette_loaded_hook)();

// what the last tint left in the palette, to tell the colours the game loaded since
static RGB z30_tint_applied[PAL_SIZE];

// The weighted grey of a colour, 0.299 r + 0.587 g + 0.114 b rounded down, the same on every
// machine (upstream 9641edf23 distributed_grey): each product and the first sum are stored apart,
// so an arm64 build can't fuse a multiply into an add, which rounds some colours one step darker
// than x64. The sum goes in x64's order, (r + g) + b.
static int z30_weighted_grey(const RGB &c)
{
    volatile double r = 0.299 * c.r, g = 0.587 * c.g, b = 0.114 * c.b;
    volatile double rg = r + g;
    return (int)(rg + b);
}

// Upstream's addColour, on colours 0 to 0xEF. (Its clamp is 255, but the palette it tints is this
// 6-bit one: what passes 63 shows as white there, as the 63 here does.) With 8-bit script colours
// (qr_SCRIPTS_6_BIT_COLOR off) the tint is in upstream's 8-bit units: each colour goes to 8 bits
// as the screen shows it, takes the tint there and comes back as the nearest 6-bit colour.
static int z30_nearest_6bit(int v)
{
    int c = v >> 2;

    if(c < 63 && abs(_rgb_scale_6[c + 1] - v) < abs(_rgb_scale_6[c] - v))
        ++c;

    return c;
}

static void z30_add_colour()
{
    const bool eight = z30_color_max() == 255;

    for(int i = 0; i <= 0xEF; ++i)
    {
        if(eight)
        {
            RGB c = { (unsigned char)_rgb_scale_6[RAMpal[i].r & 63], (unsigned char)_rgb_scale_6[RAMpal[i].g & 63],
                      (unsigned char)_rgb_scale_6[RAMpal[i].b & 63], 0 };

            if(z30_tint[3] >= 0)
                c.r = c.g = c.b = (unsigned char)(z30_tint[3] == 0 ? (c.r + c.g + c.b) / 3 : z30_weighted_grey(c));

            RAMpal[i].r = z30_nearest_6bit(vbound(c.r + z30_tint[0], 0, 255));
            RAMpal[i].g = z30_nearest_6bit(vbound(c.g + z30_tint[1], 0, 255));
            RAMpal[i].b = z30_nearest_6bit(vbound(c.b + z30_tint[2], 0, 255));
            continue;
        }

        if(z30_tint[3] >= 0)
        {
            int grey = z30_tint[3] == 0 ? (RAMpal[i].r + RAMpal[i].g + RAMpal[i].b) / 3
                       : z30_weighted_grey(RAMpal[i]);
            RAMpal[i].r = RAMpal[i].g = RAMpal[i].b = grey;
        }

        RAMpal[i].r = vbound(RAMpal[i].r + z30_tint[0], 0, 63);
        RAMpal[i].g = vbound(RAMpal[i].g + z30_tint[1], 0, 63);
        RAMpal[i].b = vbound(RAMpal[i].b + z30_tint[2], 0, 63);
    }

    memcpy(z30_tint_applied, RAMpal, sizeof(z30_tint_applied));
}

static void z30_apply_tint(int r, int g, int b, int base)
{
    // diagnostics (ZC_Q30_TRACE): where the quest's scripts tint the screen
    static int traces = getenv("ZC_Q30_TRACE") ? 40 : 0;

    if(traces > 0)
    {
        --traces;
        al_trace("q30: tint %d %d %d base %d on dmap %d screen %d, frame %d\n", r, g, b, base, (int)currdmap, (int)currscr, (int)frame);
    }

    if(z30_tinted)
    {
        memcpy(RAMpal, z30_tint_backup, sizeof(z30_tint_backup));
        z30_tint[0] = vbound(z30_tint[0] + r, -32768, 32767);
        z30_tint[1] = vbound(z30_tint[1] + g, -32768, 32767);
        z30_tint[2] = vbound(z30_tint[2] + b, -32768, 32767);
    }
    else
    {
        memcpy(z30_tint_backup, RAMpal, sizeof(z30_tint_backup));
        z30_tint[0] = r;
        z30_tint[1] = g;
        z30_tint[2] = b;
    }

    z30_tint[3] = base;
    z30_add_colour();
    z30_tinted = true;
    refreshpal = true;
}

static void z30_clear_tint()
{
    if(z30_tinted)
    {
        memcpy(RAMpal, z30_tint_backup, sizeof(z30_tint_backup));
        z30_tinted = false;
        refreshpal = true;
    }
}

// upstream's doClearTint as a game ends (zelda.cpp) or the game over screen saves (title.cpp)
void q30_clear_tint()
{
    z30_clear_tint();
}

// The game just loaded a palette over the tinted one: keep the tint on the new colours.
// Only the colours that changed are new (a level palette brings a few CSets): the others still
// hold the tint, and their true colours stay as they were kept (upstream's loaders write the new
// colours into its copy one by one, then tint it again).
static void z30_tint_palette_loaded()
{
    if(z30_tinted)
    {
        for(int i = 0; i < PAL_SIZE; ++i)
            if(i > 0xEF || RAMpal[i].r != z30_tint_applied[i].r || RAMpal[i].g != z30_tint_applied[i].g
               || RAMpal[i].b != z30_tint_applied[i].b)
                z30_tint_backup[i] = RAMpal[i];

        memcpy(RAMpal, z30_tint_backup, sizeof(z30_tint_backup));
        z30_add_colour();
        refreshpal = true;
    }
}

FONT *get_zc_font(int index);

static bool zasm30_warp_pending = false;
static int zasm30_warp_x = 0, zasm30_warp_y = 0, zasm30_warp_dir = -1;

// The warp LinkClass::dowarp makes next is a script's WarpEx (upstream's warp_player): its flags, or -1, and its sound.
int q30_warpex_flags = -1, q30_warpex_sound = 0;

// A script command's flags: with qr_OLD_BROKEN_WARPEX_MUSIC "restart the music" and its opposite are swapped.
static void zasm30_warp_music_rule(int *a)
{
    if(!q30_version_rule(435))
        return;

    a[7] = (a[7] & 0x4) ? (a[7] | 0x200) : (a[7] & ~0x200);
    a[7] ^= 0x4;
}

static void zasm30_warp_ex(const int *a)
{
    const int type = a[0], dmap = a[1], screen = a[2], x = a[3], y = a[4], effect = a[5], sound = a[6], dir = a[8];

    if(dmap < 0 || dmap >= MAXDMAPS || screen < 0 || screen >= MAPSCRS)
    {
        Z_scripterrlog("Invalid destination passed to WarpEx(): DMap %d, screen %d\n", dmap, screen);
        return;
    }

    // A screen off the edge of its map (a small DMap's negative offset, or past the last map)
    // is refused here as in upstream's warp_player (the first check: 3.0 quests, 001bfee44; the
    // second is older and in 2.55 too). dowarp cancels such a warp as well, but only after the
    // sound has played, and the arrival position below would then move Link where he stands.
    {
        extern int q255_header_version[3];      // q255_basic.cpp: a 2.55/3.0 quest's header version
        const int dest_screen = screen + DMaps[dmap].xoff;

        if(q255_header_version[0] >= 3 && (unsigned)dest_screen >= MAPSCRS)
        {
            Z_scripterrlog("Screen %d of DMap %d passed to WarpEx() is outside its map (DMap offset %d). Aborting.\n",
                           screen, dmap, (int)DMaps[dmap].xoff);
            return;
        }

        if(DMaps[dmap].map * MAPSCRS + dest_screen >= (int)TheMaps.size())
        {
            Z_scripterrlog("Invalid destination passed to WarpEx(). Aborting.\n");
            return;
        }
    }

    if(type == wtNOWARP)
        return;

    int warp_type = type;

    if(type == wtIWARP) // the effect argument picks the look of an instant warp
    {
        static const int by_effect[] = { wtIWARP, wtIWARPZAP, wtIWARPWAVE, wtIWARP, wtIWARPOPEN };

        if(effect >= 0 && effect < 5)
            warp_type = by_effect[effect];
    }

    // (side warp A of Link's screen: in a 3.0 scrolling region the script may be another screen's,
    // standing in for the current one, as in do_warp)
    mapscr *hero_scr = q30_region_hero_scr();
    hero_scr->sidewarpdmap[0] = dmap;
    hero_scr->sidewarpscr[0] = screen;
    hero_scr->sidewarptype[0] = warp_type;

    if(x < 0)
    {
        hero_scr->warpreturnc = (hero_scr->warpreturnc & ~(3 << 8)) | ((y & 3) << 8);
        zasm30_warp_pending = false;
    }
    else
    {
        zasm30_warp_pending = true;
        zasm30_warp_x = x;
        zasm30_warp_y = y;
    }

    zasm30_warp_dir = dir;
    q30_warpex_flags = a[7] & 0x7FFFFFFF;
    q30_warpex_sound = sound;       // (played once the warp has stopped the others)
    Link.ffwarp = true;
}

static void zasm30_apply_pending_warp()
{
    if(!zasm30_warp_pending || Link.ffwarp)
        return;

    zasm30_warp_pending = false;
    Link.setX(zasm30_warp_x);
    Link.setY(zasm30_warp_y);

    if(zasm30_warp_dir >= 0 && zasm30_warp_dir < 4)
        Link.setDir(zasm30_warp_dir);
}

// For the message engine (q30_msg.cpp). A string's Warp command: upstream's
// FFCore.warp_player(wtIWARP, dmap, scr, x, y, effect, sound, 0, 0), as WarpEx does it here
// (x -1: the return square y), Link facing up afterwards.
bool q30_msg_script_warp(int dmap, int scr, int x, int y, int effect, int sound)
{
    int args[10] = { wtIWARP, dmap, scr, x, y, effect, sound, 0, up, 0 };
    zasm30_warp_ex(args);
    return true;
}

// A string's RunFrozenGenericScript: the script's own InitD, or the ones the string gives
// (count of them, the rest 0) for this run only.
bool q30_msg_run_generic_frozen(int script, const long *initd, int count)
{
    if(script < 1 || script >= Q30_GENERIC_SLOTS)
        return false;

    long saved[8];
    memcpy(saved, zasm30_generic[script].initd, sizeof(saved));

    if(count > 0)
    {
        memset(zasm30_generic[script].initd, 0, sizeof(saved));
        memcpy(zasm30_generic[script].initd, initd, sizeof(long) * (count > 8 ? 8 : count));
    }

    const bool ok = z30_run_generic_frozen((word)script);
    memcpy(zasm30_generic[script].initd, saved, sizeof(saved));
    return ok;
}

static bool zasm30_live_command(word cmd);
#include "q30_scripts_draw.h"
static bool zasm30_sys_command(word cmd);   // q30_scripts_sys.h

long q30_live_state(int what, bool write, long value);  // q30_triggers.cpp: the Hero state kept there

static bool zasm30_command(word cmd)
{
    // diagnostics (ZC_Q30_TRACE): the first time each file, directory or stack command runs
    static const bool trace_cmds = getenv("ZC_Q30_TRACE") != NULL;

    if(trace_cmds && (cmd == Z30C_FILEEXISTS || (cmd >= Z30C_FILECLOSE && cmd <= Z30C_FILEGETERROR) || cmd == Z30C_FILEREMOVE
                      || cmd == Z30C_FILESYSREMOVE || (cmd >= Z30C_DIRECTORYGET && cmd <= Z30C_FILEWRITEBYTES) || cmd == Z30C_FILEREADBYTES || cmd == Z30C_FILEOWN
                      || cmd == Z30C_DIRECTORYOWN || (cmd >= Z30C_STACKFREE && cmd <= Z30C_STACKCLEAR)))
    {
        static std::set<int> seen;

        if(seen.insert(cmd).second)
            al_trace("q30: file/directory/stack command %d first runs on dmap %d screen %d, frame %d\n", (int)cmd, (int)currdmap,
                     (int)currscr, (int)frame);
    }

    if(zasm30_data_command(cmd) || zasm30_sub_command(cmd) || zasm30_live_command(cmd))   // (q30_scripts_data.h, q30_scripts_live.h)
        return true;

    if(zasm30_draw_command(cmd))
        return true;

    if(zasm30_sys_command(cmd))
        return true;

    switch(cmd)
    {
    case Z30C_WARPEX:
    {
        int n = sarg1 / 10000, args[10];
        memset(args, 0, sizeof(args));
        args[8] = -1;

        if(n >= 8 && n <= 10)
        {
            // (SPR: a 2.55/3.0 script's stack pointer; ri->sp is only a 2.53 script's)
            for(int q = 0; q < n; ++q)
                args[q] = SH::read_stack(SPR + (n - q - 1)) / 10000;

            zasm30_warp_music_rule(args);
            zasm30_warp_ex(args);
        }
        return true;
    }

    case Z30C_LINKWARPEXR:
    {
        long ptr = zasm30_aptr(get_register(sarg1));
        ZScriptArray &a = ArrayH::getArray(ptr);

        if(&a != &INVALIDARRAY && (a.Size() == 8 || a.Size() == 9))
        {
            int args[10];
            memset(args, 0, sizeof(args));
            args[8] = -1;

            for(dword q = 0; q < a.Size(); ++q)
                args[q] = a[q] / 10000;

            zasm30_warp_music_rule(args);
            zasm30_warp_ex(args);
        }
        return true;
    }

    case Z30C_TINT:
        q30_tint_palette_loaded_hook = z30_tint_palette_loaded;
        z30_apply_tint(SH::read_stack(SPR + 2) / 10000, SH::read_stack(SPR + 1) / 10000, SH::read_stack(SPR) / 10000, -1);
        return true;

    case Z30C_MONOHUE:
        q30_tint_palette_loaded_hook = z30_tint_palette_loaded;
        z30_apply_tint(SH::read_stack(SPR + 3) / 10000, SH::read_stack(SPR + 2) / 10000, SH::read_stack(SPR + 1) / 10000, (SH::read_stack(SPR) / 10000) ? 1 : 0);
        return true;

    case Z30C_CLEARTINT:
        z30_clear_tint();
        return true;

    // -- string.h style commands, and text measuring -------------------------------------------
    case Z30C_STRINGLENGTH:
    {
        string str;
        ArrayH::getString(zasm30_aptr(get_register(sarg2)), str);
        set_register(sarg1, (long)str.length() * 10000);
        return true;
    }

    case Z30C_STRINGCOPY:
    {
        string str;
        ArrayH::getString(zasm30_aptr(get_register(sarg2)), str);
        ArrayH::setArray(zasm30_aptr(get_register(sarg1)), str);
        return true;
    }

    case Z30C_ARRAYCOPY:
    {
        const long dp = zasm30_aptr(get_register(sarg1)), sp = zasm30_aptr(get_register(sarg2));

        // an engine array (Screen->D, an npc's Misc[]): upstream's ArrayH::copyValues sets every
        // element through ArrayManager, so each one goes through the register
        if(zasm30_is_iarr_proxy(dp) || zasm30_is_iarr_proxy(sp))
        {
            const long dn = (long)ArrayH::getSize(dp), sn = (long)ArrayH::getSize(sp);

            for(long n = 0; dn > 0 && sn > 0 && n < dn && n < sn; ++n)
            {
                const long v = ArrayH::getElement(sp, n);
                const byte type = zasm30_gc_arrays() ? zasm30_ptr_elem_type(sp, n) : (byte)Z30O_NONE;

                if(zasm30_is_iarr_proxy(dp))
                    zasm30_iarr_type = type;
                else if(zasm30_array_holds(dp))
                    zasm30_elem_write(dp, n, v, type);

                ArrayH::setElement(dp, n, v);
            }
            return true;
        }

        ZScriptArray &dest = ArrayH::getArray(zasm30_aptr(get_register(sarg1)));
        ZScriptArray &src = ArrayH::getArray(zasm30_aptr(get_register(sarg2)));

        if(&dest != &INVALIDARRAY && &src != &INVALIDARRAY && &dest != &src)
            for(dword n = 0; n < dest.Size() && n < src.Size(); ++n)
            {
                if(zasm30_array_holds(dp))      // (with what the source says each element is)
                    zasm30_elem_write(dp, (long)n, src[n], zasm30_elem_type(sp, zasm30_array_holds(sp), (long)n));

                dest[n] = src[n];
            }
        return true;
    }

    case Z30C_STRINGNCOMPARE:
    case Z30C_STRINGNICOMPARE:
    {
        string a, b;
        ArrayH::getString(zasm30_aptr(ri->d[0]), a);
        ArrayH::getString(zasm30_aptr(ri->d[3]), b);
        long len = ri->d[2] / 10000;
        int r = cmd == Z30C_STRINGNCOMPARE ? strncmp(a.c_str(), b.c_str(), len) :
                len > 0 ? z30_utf8_stricmp(a.c_str(), b.c_str(), (int)len) : 0;     // (ustrnicmp: nothing to compare)
        set_register(sarg1, vbound(r, -1, 1) * 10000);
        return true;
    }

    case Z30C_STRINGICOMPARE:
    {
        string a, b;
        ArrayH::getString(zasm30_aptr(ri->d[0]), a);
        ArrayH::getString(zasm30_aptr(ri->d[1]), b);
        set_register(sarg1, vbound(z30_utf8_stricmp(a.c_str(), b.c_str()), -1, 1) * 10000);
        return true;
    }

    case Z30C_STRCAT:
    {
        string a, b;
        ArrayH::getString(zasm30_aptr(ri->d[0]), a);
        ArrayH::getString(zasm30_aptr(ri->d[1]), b);
        bool over = ArrayH::setArray(zasm30_aptr(ri->d[0]), a + b) == SH::_Overflow;
        set_register(sarg1, over ? 0 : ri->d[0]);
        return true;
    }

    case Z30C_STRSTR:
    {
        string a, b;
        ArrayH::getString(zasm30_aptr(ri->d[0]), a);
        ArrayH::getString(zasm30_aptr(ri->d[1]), b);
        set_register(sarg1, a.empty() ? -10000 : (long)a.find(b) * 10000);
        return true;
    }

    case Z30C_STRSPN:
    case Z30C_STRCSPN:
    {
        string a, b;
        ArrayH::getString(zasm30_aptr(ri->d[0]), a);
        ArrayH::getString(zasm30_aptr(ri->d[1]), b);
        size_t n = cmd == Z30C_STRSPN ? strspn(a.c_str(), b.c_str()) : strcspn(a.c_str(), b.c_str());
        set_register(sarg1, (long)n * 10000);
        return true;
    }

    case Z30C_STRCHR:
    case Z30C_STRRCHR:
    {
        string a;
        ArrayH::getString(zasm30_aptr(ri->d[0]), a);
        char c = (char)(ri->d[1] / 10000);
        size_t at = cmd == Z30C_STRCHR ? a.find_first_of(c) : a.find_last_of(c);
        set_register(sarg1, a.empty() ? -10000 : (long)at * 10000);
        return true;
    }

    case Z30C_UPPERTOLOWER:
    case Z30C_LOWERTOUPPER:
    case Z30C_CONVERTCASE:
    {
        long ptr = zasm30_aptr(get_register(sarg1));
        string a;
        ArrayH::getString(ptr, a);

        for(size_t n = 0; n < a.size(); ++n)
        {
            byte c = (byte)a[n];

            if(cmd == Z30C_UPPERTOLOWER)
                c = (byte)tolower(c);
            else if(cmd == Z30C_LOWERTOUPPER)
                c = (byte)toupper(c);
            else if(c >= 'A' && c <= 'Z')
                c += 32;
            else if(c >= 'a' && c <= 'z')
                c -= 32;

            a[n] = (char)c;
        }

        ArrayH::setArray(ptr, a);
        set_register(sarg1, 10000);
        return true;
    }

    case Z30C_XTOI:
    {
        string a;
        ArrayH::getString(zasm30_aptr(get_register(sarg2)), a);
        const char *p = a.c_str();
        bool negative = *p == '-';
        if(negative)
            ++p;
        if(p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
            p += 2;
        long value = strtol(p, NULL, 16);
        set_register(sarg1, (negative ? -value : value) * 10000);
        return true;
    }

    case Z30C_XTOA:
    {
        long ptr = zasm30_aptr(get_register(sarg1)), number = get_register(sarg2) / 10000;
        char text[32];
        sprintf(text, "%s0x%lX", number < 0 ? "-" : "", number < 0 ? -number : number);
        bool over = ArrayH::setArray(ptr, string(text)) == SH::_Overflow;
        set_register(sarg1, over ? 0 : (long)strlen(text) * 10000);
        return true;
    }

    case Z30C_ILEN:
    {
        string a;
        ArrayH::getString(zasm30_aptr(get_register(sarg2)), a);
        size_t n = (!a.empty() && a[0] == '-') ? 1 : 0;
        while(n < a.size() && a[n] >= '0' && a[n] <= '9')
            ++n;
        set_register(sarg1, (long)n * 10000);
        return true;
    }

    case Z30C_ITOACAT:
    {
        long ptr = zasm30_aptr(get_register(sarg1));
        string a;
        ArrayH::getString(ptr, a);
        char digits[32];
        sprintf(digits, "%ld", (intptr_t)(get_register(sarg2) / 10000));
        bool over = ArrayH::setArray(ptr, a + digits) == SH::_Overflow;
        set_register(sarg1, over ? 0 : get_register(sarg1));
        return true;
    }

    case Z30C_FONTHEIGHTR:
        ri->d[2] = text_height(get_zc_font(get_register(sarg1) / 10000)) * 10000;
        return true;

    case Z30C_STRINGWIDTHR:
    {
        string a;
        ArrayH::getString(zasm30_aptr(get_register(sarg1)), a, 512);
        ri->d[2] = text_length(get_zc_font(get_register(sarg2) / 10000), a.c_str()) * 10000;
        return true;
    }

    case Z30C_CHARWIDTHR:
    {
        char text[2] = { (char)(get_register(sarg1) / 10000), 0 };
        ri->d[2] = text_length(get_zc_font(get_register(sarg2) / 10000), text) * 10000;
        return true;
    }

    // -- stack frame access from before 3.0: the offset is in fixed point --------------------
    case Z30C_LOADD:
        set_register(sarg1, SH::read_stack((sarg2 + ri->d[4]) / 10000));
        return true;

    case Z30C_STORED:
        SH::write_stack((sarg2 + ri->d[4]) / 10000, get_register(sarg1));
        return true;

    case Z30C_STOREDV:
        SH::write_stack((sarg2 + ri->d[4]) / 10000, sarg1);
        return true;

    // -- music and sound (src/port/game/q30_audio.cpp) -----------------------------------------
    case Z30C_PLAY_MUSIC:
        q30_play_music(get_register(sarg1));
        return true;

    case Z30C_ADJUSTVOLUMER:
    case Z30C_ADJUSTVOLUMEV:
        q30_adjust_music_volume(SH::get_arg(sarg1, cmd == Z30C_ADJUSTVOLUMEV));
        return true;

    case Z30C_ADJUSTSFXVOLUMER:
    case Z30C_ADJUSTSFXVOLUMEV:
        q30_adjust_sfx_volume(SH::get_arg(sarg1, cmd == Z30C_ADJUSTSFXVOLUMEV));
        return true;

    case Z30C_PLAYENHMUSICEX:
    {
        long ptr = zasm30_aptr(get_register(sarg1));

        if(!ptr)
        {
            q30_play_enhanced(NULL, 0);
            return true;
        }

        string name;
        ArrayH::getString(ptr, name, 256);
        set_register(sarg2, q30_play_enhanced(name.c_str(), get_register(sarg2) / 10000 - 1) ? 10000 : 0);
        return true;
    }

    case Z30C_GETENHMUSICPOS:
        set_register(sarg1, q30_enh_get_pos());
        return true;

    case Z30C_SETENHMUSICPOS:
        q30_enh_set_pos(get_register(sarg1));
        return true;

    case Z30C_SETENHMUSICSPEED:
        q30_enh_set_speed(get_register(sarg1));
        return true;

    case Z30C_GETENHMUSICLEN:
        set_register(sarg1, q30_enh_get_length());
        return true;

    case Z30C_SETENHMUSICLOOP:
        q30_enh_set_loop(get_register(sarg1) / 10000.0, get_register(sarg2) / 10000.0);
        return true;

    case Z30C_ENHCROSSFADE:
    {
        long ptr = zasm30_aptr(SH::read_stack(SPR + 5));
        string name;

        if(ptr)
            ArrayH::getString(ptr, name, 256);

        bool done = q30_enh_crossfade(ptr ? name.c_str() : NULL, SH::read_stack(SPR + 4) / 10000,
                                      zc_max(SH::read_stack(SPR + 3) / 10000, 0), zc_max(SH::read_stack(SPR + 2) / 10000, 0),
                                      SH::read_stack(SPR + 1) / 10000, SH::read_stack(SPR));
        ri->d[2] = done ? 10000 : 0;
        return true;
    }

    case Z30C_PLAYSOUNDEX:
        q30_sfx_ex(SH::read_stack(SPR + 4) / 10000, SH::read_stack(SPR + 3), SH::read_stack(SPR + 2),
                   SH::read_stack(SPR + 1), SH::read_stack(SPR), true);
        return true;

    case Z30C_GETSFXCOMPLETION:
        set_register(sarg1, q30_sfx_completion(get_register(sarg1) / 10000));
        return true;

    case Z30C_LOADMUSICDATA:
    {
        long ref = get_register(sarg1) / 10000;
        Z30_REF(MUSIC) = q30_music_exists(ref) ? ref : 0;
        return true;
    }

    case Z30C_GETMUSICDATABYNAME:
    {
        string name;
        ArrayH::getString(zasm30_aptr(get_register(sarg1)), name, 256);
        set_register(sarg1, q30_music_by_name(name.c_str()) * 10000);
        return true;
    }

    case Z30C_MUSICDATA_GETPATH:
    case Z30C_MUSICDATA_GETNAME:
        z30_set_string(zasm30_aptr(get_register(sarg1)), string(cmd == Z30C_MUSICDATA_GETPATH ? q30_musicdata_path(Z30_REF(MUSIC)) : q30_musicdata_name(Z30_REF(MUSIC))));
        return true;

    case Z30C_MUSICDATA_SETPATH:
    case Z30C_MUSICDATA_SETNAME:
    {
        string text;
        ArrayH::getString(zasm30_aptr(get_register(sarg1)), text, 2048);

        if(cmd == Z30C_MUSICDATA_SETPATH)
            q30_musicdata_set_path(Z30_REF(MUSIC), text.c_str());
        else
            q30_musicdata_set_name(Z30_REF(MUSIC), text.c_str());
        return true;
    }

    // -- object loads ---------------------------------------------------------------------------
    case Z30C_LOADNPCDATAR:
    case Z30C_LOADNPCDATAV:
    {
        long id = SH::get_arg(sarg1, cmd == Z30C_LOADNPCDATAV) / 10000;
        Z30_REF(NPCDATA) = (id >= 1 && id < MAXGUYS) ? id : -1;
        return true;
    }
    case Z30C_LOADSPRITEDATAR:
    case Z30C_LOADSPRITEDATAV:
    {
        long id = SH::get_arg(sarg1, cmd == Z30C_LOADSPRITEDATAV) / 10000;
        Z30_REF(SPRITEDATA) = (unsigned(id) < MAXWPNS) ? id : 0;
        return true;
    }
    case Z30C_LOADCOMBODATAR:
    case Z30C_LOADCOMBODATAV:
    {
        long id = SH::get_arg(sarg1, cmd == Z30C_LOADCOMBODATAV) / 10000;
        Z30_REF(COMBODATA) = (unsigned(id) < MAXCOMBOS) ? id : 0;
        return true;
    }
    case Z30C_LOADDMAPDATAR:
    case Z30C_LOADDMAPDATAV:
    {
        long id = SH::get_arg(sarg1, cmd == Z30C_LOADDMAPDATAV) / 10000;
        Z30_REF(DMAPDATA) = (unsigned(id) < MAXDMAPS) ? id : -1;
        return true;
    }
    case Z30C_LOADDROPSETR:
    {
        long id = get_register(sarg1) / 10000;
        Z30_REF(DROPSETDATA) = id;
        return true;
    }
    case Z30C_LOADSHOPR:
    case Z30C_LOADSHOPV:
    {
        long id = SH::get_arg(sarg1, cmd == Z30C_LOADSHOPV) / 10000;
        Z30_REF(SHOPDATA) = id;
        return true;
    }
    case Z30C_LOADINFOSHOPR:
    case Z30C_LOADINFOSHOPV:
    {
        long id = SH::get_arg(sarg1, cmd == Z30C_LOADINFOSHOPV) / 10000;
        Z30_REF(SHOPDATA) = id + 256;
        return true;
    }
    case Z30C_LOADMESSAGEDATAR:
    case Z30C_LOADMESSAGEDATAV:
    {
        long id = SH::get_arg(sarg1, cmd == Z30C_LOADMESSAGEDATAV) / 10000;
        Z30_REF(MSGDATA) = id;
        return true;
    }
    case Z30C_LOADGENERICDATA:
    {
        long id = get_register(sarg1) / 10000;
        Z30_REF(GENERICDATA) = (id >= 1 && id < Q30_GENERIC_SLOTS) ? id : 0;
        return true;
    }
    case Z30C_LOADBITMAPDATAR:
    case Z30C_LOADBITMAPDATAV:
    {
        long id = SH::get_arg(sarg1, cmd == Z30C_LOADBITMAPDATAV) / 10000;
        Z30_REF(BITMAP) = id + 10;
        return true;
    }
    case Z30C_LOADTMPSCR:
    {
        // Screen->... layer 0..6 of the current screen.
        long layer = get_register(sarg1) / 10000;
        Z30_REF(MAPDATA) = (layer >= 0 && layer <= 6) ? z30_md_tmp_ref(true, currscr, (int)layer) : 0;  // (TemporaryCurrentRegion)
        set_register(sarg1, Z30_REF(MAPDATA));
        return true;
    }
    case Z30C_LOADTMPSCR2:
    {
        // Game->LoadTempScreen(layer, screen): one screen of the current region (TemporaryCurrentScreen)
        const long layer = get_register(sarg1) / 10000, screen = get_register(sarg2) / 10000;
        const bool in_region = q30_region_screen_index((int)screen) >= 0;

        if(!in_region)
            Z_scripterrlog("Must use a screen in the current region. got: %ld\n", screen);

        Z30_REF(MAPDATA) = (in_region && layer >= 0 && layer <= 6) ? z30_md_tmp_ref(false, (int)screen, (int)layer) : 0;
        set_register(sarg1, Z30_REF(MAPDATA));
        return true;
    }
    case Z30C_LOADSCROLLSCR:
    {
        // Game->LoadScrollingScreen(layer): layer 0..6 of the screen a scroll leaves
        long layer = get_register(sarg1) / 10000;
        Z30_REF(MAPDATA) = (layer >= 0 && layer <= 6) ? z30_md_scroll_ref((int)layer) : 0;
        set_register(sarg1, Z30_REF(MAPDATA));
        return true;
    }
    case Z30C_LOADSCROLLSCR2:
    {
        // Game->LoadScrollingScreen(layer, screen): only the screen being left is kept here (no 3.0 region's others)
        const int layer = get_register(sarg1) / 10000, screen = get_register(sarg2) / 10000;
        const bool in_scroll = screen >= 0 && screen == q30_scroll_old_screen();

        if(!in_scroll)
            Z_scripterrlog("Must use a screen in the current scrolling region. got: %d\n", screen);

        Z30_REF(MAPDATA) = (in_scroll && layer >= 0 && layer <= 6) ? z30_md_scroll_ref(layer) : 0;
        set_register(sarg1, Z30_REF(MAPDATA));
        return true;
    }
    case Z30C_LOADNPCBYSUID:
    {
        long uid = get_register(sarg1);
        ri->guyref = guys.getByUID(uid) ? uid : 0;
        return true;
    }
    case Z30C_LOADLWEAPONBYSUID:
    {
        long uid = get_register(sarg1);
        ri->lwpn = (Lwpns.getByUID(uid) || q30_lifted_weapon(uid)) ? uid : 0;
        return true;
    }
    case Z30C_LOADWEAPONCBYSUID:
    {
        long uid = get_register(sarg1);
        ri->ewpn = Ewpns.getByUID(uid) ? uid : 0;
        return true;
    }

    // -- script slots by name ------------------------------------------------------------------
    case Z30C_GETFFCSCRIPT:
    case Z30C_GETITEMSCRIPT:
    case Z30C_GETNPCSCRIPT:
    case Z30C_GETLWEAPONSCRIPT:
    case Z30C_GETEWEAPONSCRIPT:
    case Z30C_GETHEROSCRIPT:
    case Z30C_GETGLOBALSCRIPT:
    case Z30C_GETDMAPSCRIPT:
    case Z30C_GETSCREENSCRIPT:
    case Z30C_GETSPRITESCRIPT:
    case Z30C_GETCOMBOSCRIPT:
    case Z30C_GETGENERICSCRIPT:
    case Z30C_GETSUBSCREENSCRIPT:
    case Z30C_GETUNTYPEDSCRIPT:
    {
        // Upstream: the name is in the array at sarg1's register, and the slot goes back there.
        string name;
        ArrayH::getString(zasm30_aptr(get_register(sarg1)), name, 256);
        int table = -1;
        switch(cmd)
        {
        case Z30C_GETFFCSCRIPT: table = q30_names_ffc; break;
        case Z30C_GETITEMSCRIPT: table = q30_names_item; break;
        case Z30C_GETNPCSCRIPT: table = q30_names_npc; break;
        case Z30C_GETLWEAPONSCRIPT: table = q30_names_lweapon; break;
        case Z30C_GETEWEAPONSCRIPT: table = q30_names_eweapon; break;
        case Z30C_GETHEROSCRIPT: table = q30_names_hero; break;
        case Z30C_GETGLOBALSCRIPT: table = q30_names_global; break;
        case Z30C_GETDMAPSCRIPT: table = q30_names_dmap; break;
        case Z30C_GETSCREENSCRIPT: table = q30_names_screen; break;
        case Z30C_GETSPRITESCRIPT: table = q30_names_itemsprite; break;
        case Z30C_GETCOMBOSCRIPT: table = q30_names_combo; break;
        case Z30C_GETGENERICSCRIPT: table = q30_names_generic; break;
        case Z30C_GETSUBSCREENSCRIPT: table = q30_names_subscreen; break;
        }
        set_register(sarg1, table >= 0 ? z30_name_lookup(table, name) : -10000);
        return true;
    }

    // -- arrays and strings -------------------------------------------------------------------
    case Z30C_ISVALIDARRAY:
        // upstream's do_isvalidarray only answers: an invalid pointer is no script error. Logging
        // one made a script that checks every enemy's array each frame (Tales of Murdoch) write
        // millions of lines and run five times slower.
        set_register(sarg1, ArrayH::isValid(zasm30_aptr(get_register(sarg1))) ? 10000 : 0);
        return true;
    case Z30C_ISVALIDOBJECT:
        set_register(sarg1, zasm30_object_valid(get_register(sarg1)) ? 10000 : 0);
        return true;
    case Z30C_OWNARRAYR:
    {
        // OwnArray(): the array now belongs to the script that asked, so it goes when that
        // script's instance does (never, for a global or FFC script), and the end of its scope no
        // longer frees it (upstream 3.0 sets specOwned). Arrays a 3.0 script made are the
        // collector's.
        const long p = get_register(sarg1) / 10000;

        if(zasm30_gc_arrays() && zasm30_counted_slot(get_register(sarg1)))
            zasm30_own_by_script(get_register(sarg1));
        else if(curscript != zasm30_stream && p > 0 && p < MAX_ZCARRAY_SIZE && localRAM[p].Size() != 0)
        {
            zasm30_array_inst[p] = zasm30_cur_inst;
            zasm30_array_owned[p] = true;
            zasm30_array_destroyed[p] = false;
        }

        return true;
    }
    case Z30C_DESTROYARRAYR:
    {
        // DestroyArray() in scripts made before 3.0's array collector (upstream do_destroy_array):
        // a local array goes now, and the end of its scope then leaves it alone; global arrays are
        // ignored. A 3.0 script's arrays are the collector's (upstream refuses there).
        const long p = get_register(sarg1) / 10000;

        if(curscript == zasm30_stream || (p >= MAX_ZCARRAY_SIZE && p < MAX_ZCARRAY_SIZE * 2))
            return true;

        if(p > 0 && p < MAX_ZCARRAY_SIZE && (localRAM[p].Size() != 0 || zasm30_empty_array[p]))
        {
            localRAM[p].Clear();
            zasm30_empty_array[p] = false;
            arrayOwner[p] = 255;
            zasm30_array_inst[p] = NULL;
            zasm30_array_destroyed[p] = true;
        }
        else
            Z_scripterrlog("Tried to 'DestroyArray()' an invalid array '%ld'\n", p);

        return true;
    }
    case Z30C_BITMAPOWN:
    case Z30C_FILEOWN:
    case Z30C_DIRECTORYOWN:
    case Z30C_RNGOWN:
    case Z30C_PALDATAOWN:
    {
        const long id = cmd == Z30C_BITMAPOWN ? Z30_REF(BITMAP) : cmd == Z30C_FILEOWN ? Z30_REF(FILE) : cmd == Z30C_DIRECTORYOWN ? Z30_REF(DIRECTORY)
                        : cmd == Z30C_RNGOWN ? Z30_REF(RNG) : Z30_REF(PALDATA);

        if(zasm30_gc_arrays() && id >= 60000)       // (never the system bitmaps)
            zasm30_own_by_script(id);
        return true;
    }

    // -- bitmaps --------------------------------------------------------------------------------
    case Z30C_READBITMAP:       // bitmap->Read(layer, filename)
    case Z30C_WRITEBITMAP:      // bitmap->Write(layer, filename, allow_overwrite)
        z30_bitmap_file(cmd == Z30C_WRITEBITMAP);
        return true;
    case Z30C_REGENERATEBITMAP:
    {
        // bitmap->Create(layer, width, height), as upstream's run_script and bmp_do_regenr: the
        // pointer at SP+3 and the size on the stack (swapped under qr_OLDCREATEBITMAP_ARGS, as
        // Game->CreateBitmap above). A pointer that names no bitmap gets a new one. D3 (rEXP2)
        // gives the pointer back; the compiler assigns it to the variable Create was called on.
        extern int q255_header_build;
        const bool old_args = q30_quest_rule(652) || quest_header_zelda_version == 0x254
                              || (quest_header_zelda_version == 0x255 && q255_header_build < 44);
        long ref = SH::read_stack(SPR + 3);
        int w = SH::read_stack(SPR + 1) / 10000, h = SH::read_stack(SPR) / 10000;

        if(old_args)
            std::swap(w, h);

        if(!zasm30_bitmaps.count(ref))
        {
            ri->d[3] = z30_new_bitmap(w, h);
            return true;
        }

        zasm30_bitmap_unsized.erase(ref);
        z30_waiting_draws.erase(ref);
        BITMAP *&b = zasm30_bitmaps[ref];

        if(b)
            destroy_bitmap(b);

        b = create_bitmap_ex(8, vbound(w, 1, 4096), vbound(h, 1, 4096));
        if(b)
            clear_bitmap(b);
        ri->d[3] = ref;
        return true;
    }
    case Z30C_BITMAPFREE:
    {
        z30_free_bitmap(Z30_REF(BITMAP));
        return true;
    }
    case Z30C_CLEARBITMAP:
    case Z30C_BITMAPCLEARTOCOLOR:
    {
        const int numargs = cmd == Z30C_CLEARBITMAP ? 1 : 2;
        Z30BitmapCommand c;
        z30_read_bitmap_command(c, ZASM30_DRAW_BASE + cmd, numargs);
        z30_give_bitmap_command(SH::read_stack(SPR + numargs), c);
        return true;
    }
    case Z30C_BMPRECTR: z30_user_bitmap_draw(cmd, RECTR, 12); return true;
    case Z30C_BMPCIRCLER: z30_user_bitmap_draw(cmd, CIRCLER, 11); return true;
    case Z30C_BMPARCR: z30_user_bitmap_draw(cmd, ARCR, 14); return true;
    case Z30C_BMPELLIPSER: z30_user_bitmap_draw(cmd, ELLIPSER, 12); return true;
    case Z30C_BMPLINER: z30_user_bitmap_draw(cmd, LINER, 11); return true;
    case Z30C_BMPSPLINER: z30_user_bitmap_draw(cmd, SPLINER, 11); return true;
    case Z30C_BMPPUTPIXELR: z30_user_bitmap_draw(cmd, PUTPIXELR, 8); return true;
    case Z30C_BMPDRAWTILER: z30_user_bitmap_draw(cmd, DRAWTILER, 15); return true;
    case Z30C_BMPDRAWCOMBOR: z30_user_bitmap_draw(cmd, DRAWCOMBOR, 16); return true;
    case Z30C_BMPFASTTILER: z30_user_bitmap_draw(cmd, FASTTILER, 6); return true;
    case Z30C_BMPFASTCOMBOR: z30_user_bitmap_draw(cmd, FASTCOMBOR, 6); return true;
    case Z30C_BMPDRAWCHARR: z30_user_bitmap_draw(cmd, DRAWCHARR, 10); return true;
    case Z30C_BMPDRAWINTR: z30_user_bitmap_draw(cmd, DRAWINTR, 11); return true;
    case Z30C_BMPDRAWSTRINGR: z30_user_bitmap_draw(cmd, DRAWSTRINGR, 9); return true;
    case Z30C_BMPQUADR: z30_user_bitmap_draw(cmd, QUADR, 16); return true;
    case Z30C_BMPTRIANGLER: z30_user_bitmap_draw(cmd, TRIANGLER, 14); return true;
    case Z30C_BMPDRAWLAYERR: z30_user_bitmap_draw(cmd, DRAWLAYERR, 8); return true;
    case Z30C_BMPDRAWSCREENR: z30_user_bitmap_draw(cmd, DRAWSCREENR, 6); return true;
    case Z30C_BMPBLIT:
    {
        // bmp->Blit(layer, dest, srcx, srcy, srcw, srch, dstx, dsty, dstw, dsth, ...)
        long src_ref = SH::read_stack(SPR + 16);
        long dst_ref = SH::read_stack(SPR + 14);
        int sx = SH::read_stack(SPR + 13) / 10000, sy = SH::read_stack(SPR + 12) / 10000;
        int sw = SH::read_stack(SPR + 11) / 10000, sh = SH::read_stack(SPR + 10) / 10000;
        int dx = SH::read_stack(SPR + 9) / 10000, dy = SH::read_stack(SPR + 8) / 10000;
        int dw = SH::read_stack(SPR + 7) / 10000, dh = SH::read_stack(SPR + 6) / 10000;
        bool masked = SH::read_stack(SPR) != 0;

        // RT_SCREEN (-1), or RT_CURRENT (-2) with no render target set: onto the screen's layer
        // RT_* as a number or raw; 3.0: LoadBitmapID's RT_SCREEN / RT_CURRENT pointers (9, 8) too
        const long dst_rt = dst_ref <= -10000 ? dst_ref / 10000
                            : (zasm30_ffscript_version >= 23 && (dst_ref == 8 || dst_ref == 9)) ? dst_ref - 10 : dst_ref;

        if(dst_rt == -1 || (dst_rt == -2 && zscriptDrawingRenderTarget->GetCurrentRenderTarget() < 0))
        {
            z30_queue_screen_blit(z30_bitmap(src_ref), SH::read_stack(SPR + 15) / 10000, sx, sy, sw, sh, dx, dy, dw, dh,
                                  SH::read_stack(SPR + 2) / 10000, masked, SH::read_stack(SPR + 5) / 10000,
                                  SH::read_stack(SPR + 4) / 10000, SH::read_stack(SPR + 3) / 10000, SH::read_stack(SPR + 1) / 10000);
            return true;
        }

        z30_bitmap_blit(z30_bitmap(src_ref), z30_bitmap(dst_ref), sx, sy, sw, sh, dx, dy, dw, dh, SH::read_stack(SPR + 5) / 10000,
                        SH::read_stack(SPR + 4) / 10000, SH::read_stack(SPR + 3) / 10000, SH::read_stack(SPR + 2) / 10000,
                        SH::read_stack(SPR + 1) / 10000, masked);
        return true;
    }
    case Z30C_BMPBLITTO:
    {
        long dst_ref = SH::read_stack(SPR + 16);
        long src_ref = SH::read_stack(SPR + 14);
        int sx = SH::read_stack(SPR + 13) / 10000, sy = SH::read_stack(SPR + 12) / 10000;
        int sw = SH::read_stack(SPR + 11) / 10000, sh = SH::read_stack(SPR + 10) / 10000;
        int dx = SH::read_stack(SPR + 9) / 10000, dy = SH::read_stack(SPR + 8) / 10000;
        int dw = SH::read_stack(SPR + 7) / 10000, dh = SH::read_stack(SPR + 6) / 10000;
        bool masked = SH::read_stack(SPR) != 0;

        // from RT_SCREEN (-1), or RT_CURRENT (-2) with no render target set (numbers as in Blit): the
        // screen as it is when this layer is drawn, so it waits with the screen's drawing
        const long src_rt = src_ref <= -10000 ? src_ref / 10000
                            : (zasm30_ffscript_version >= 23 && (src_ref == 8 || src_ref == 9)) ? src_ref - 10 : src_ref;

        if(src_rt == -1 || (src_rt == -2 && zscriptDrawingRenderTarget->GetCurrentRenderTarget() < 0))
        {
            z30_queue_screen_grab(dst_ref, SH::read_stack(SPR + 15) / 10000, sx, sy, sw, sh, dx, dy, dw, dh,
                                  SH::read_stack(SPR + 5) / 10000, SH::read_stack(SPR + 4) / 10000, SH::read_stack(SPR + 3) / 10000,
                                  SH::read_stack(SPR + 2) / 10000, SH::read_stack(SPR + 1) / 10000, masked);
            return true;
        }

        z30_bitmap_blit(z30_bitmap(src_ref), z30_bitmap(dst_ref), sx, sy, sw, sh, dx, dy, dw, dh, SH::read_stack(SPR + 5) / 10000,
                        SH::read_stack(SPR + 4) / 10000, SH::read_stack(SPR + 3) / 10000, SH::read_stack(SPR + 2) / 10000,
                        SH::read_stack(SPR + 1) / 10000, masked);
        return true;
    }
    case Z30C_GRAPHICSGETPIXEL:
    {
        int xpos = ri->d[1] / 10000, ypos = ri->d[0] / 10000;
        BITMAP *b = z30_bitmap(ri->d[2]);

        if(!b)
            b = scrollbuf;

        // (qr_BROKEN_GETPIXEL_VALUE, 350, on for compat rules before 32: the index itself)
        const bool raw = q30_quest_rule(350) || q255_compat_rule_version < 32;
        set_register(sarg1, getpixel(b, xpos, ypos) * (raw ? 1 : 10000));
        return true;
    }
    case Z30C_FFCTRIGGER:
    {
        // (an ffc on another screen of a scrolling region has no triggers running here)
        const int idx = get_register(sarg1) / 10000;
        const bool here = zasm30_frame().ffc_screen < 0;
        set_register(sarg1, here && ri->ffcref != Z30_NO_FFC && q30_trigger_ffc(ri->ffcref, idx) ? 10000 : 0);
        return true;
    }

    // -- rng objects: upstream's generators (zc_rng_user; see zc_rng.h), its draws ----------------
    case Z30C_LOADRNG:
    {
        // upstream: the new object takes the generator numbered by how many objects there are (no draw, no seed)
        zasm30_make_room(zasm30_rngs.size() >= ZC_USER_RNGS);

        if(zasm30_rngs.size() >= ZC_USER_RNGS)
        {
            ri->d[2] = 0;
            return true;
        }

        const long id = zasm30_object_id_new();     // (upstream's shared object ids)
        zasm30_rngs[id] = 0;
        zasm30_rngs[id] = (int)zasm30_rngs.size() - 1;
        zasm30_obj_new(id);
        Z30_REF(RNG) = id;
        ri->d[2] = id;
        return true;
    }
    case Z30C_RNGRAND1:                     // (no arguments: the result in rEXP1)
    {
        zc_mt *g = z30_rng(Z30_REF(RNG));
        ri->d[2] = g ? (long)zc_rand_range(214748, -214748, g) * 10000L : -10000L;
        return true;
    }
    case Z30C_RNGRAND2:
    {
        zc_mt *g = z30_rng(Z30_REF(RNG));
        set_register(sarg1, g ? (long)zc_rand_range((int)(get_register(sarg1) / 10000), 0, g) * 10000L : -10000L);
        return true;
    }
    case Z30C_RNGRAND3:
    {
        zc_mt *g = z30_rng(Z30_REF(RNG));
        set_register(sarg1, g ? (long)zc_rand_range((int)(get_register(sarg1) / 10000), (int)(get_register(sarg2) / 10000), g) * 10000L
                              : -10000L);
        return true;
    }
    case Z30C_RNGLRAND1:
    {
        zc_mt *g = z30_rng(Z30_REF(RNG));
        ri->d[2] = g ? (long)(int)zc_mt_next(g) : -10000L;
        return true;
    }
    case Z30C_RNGLRAND2:
    {
        zc_mt *g = z30_rng(Z30_REF(RNG));
        ri->d[2] = g ? (long)zc_rand_range((int)get_register(sarg1), 0, g) : -10000L;
        return true;
    }
    case Z30C_RNGLRAND3:
    {
        zc_mt *g = z30_rng(Z30_REF(RNG));
        ri->d[2] = g ? (long)zc_rand_range((int)get_register(sarg1), (int)get_register(sarg2), g) : -10000L;
        return true;
    }
    case Z30C_RNGSEED:
        if(zc_mt *g = z30_rng(Z30_REF(RNG)))
            zc_mt_seed(g, (unsigned int)(int)get_register(sarg1));
        return true;
    case Z30C_RNGRSEED:                     // (no arguments: the new seed in rEXP1)
    {
        // upstream's user_rng::srand(): the time, plus or minus the product of two of its draws
        zc_mt *g = z30_rng(Z30_REF(RNG));

        if(!g)
        {
            ri->d[2] = -10000L;
            return true;
        }

        const int64_t r1 = (int)zc_mt_next(g), r2 = (int)zc_mt_next(g);
        const int sign = ((int)zc_mt_next(g) % 2) ? 1 : -1;
        const int32_t seed = (int32_t)((int64_t)time(0) + r1 * r2 * sign);
        zc_mt_seed(g, (unsigned int)seed);
        ri->d[2] = seed;
        return true;
    }
    case Z30C_RNGFREE:
        if(zasm30_rngs.erase(Z30_REF(RNG)))
            zasm30_object_id_free(Z30_REF(RNG));
        return true;

    // -- stack objects ------------------------------------------------------------------------
    case Z30C_LOADSTACK:
    {
        // upstream: 256 stacks at a time
        if(zasm30_stacks.size() >= Z30_MAX_STACKS && z30_counted())
            zasm30_collect();

        if(zasm30_stacks.size() >= Z30_MAX_STACKS)
        {
            Z_scripterrlog("Scripts have used all %d stacks.\n", (int)Z30_MAX_STACKS);
            Z30_REF(STACK) = 0;
            ri->d[2] = 0;
            return true;
        }

        const long id = zasm30_object_id_new();     // (upstream's shared object ids)

        if(!id)
        {
            Z30_REF(STACK) = 0;
            ri->d[2] = 0;
            return true;
        }

        zasm30_stacks[id];
        zasm30_obj_new(id);     // (version 28 on: counted, q30_scripts_arrays.h)
        Z30_REF(STACK) = id;
        ri->d[2] = id;
        return true;
    }
    case Z30C_STACKOWN:
        if(zasm30_gc_arrays() && z30_stack())
            zasm30_own_by_script(Z30_REF(STACK));
        return true;
    case Z30C_STACKFREE:
        if(!z30_counted() && zasm30_stacks.erase(Z30_REF(STACK)))   // (counted: it lives while something refers to it)
            zasm30_object_id_free(Z30_REF(STACK));
        return true;
    case Z30C_STACKCLEAR:
    {
        if(std::vector<long> *st = z30_stack())
        {
            // (emptied before anything goes: a destructor can use this same stack)
            std::vector<long> held;
            zasm30_stack_held(Z30_REF(STACK), held);
            st->clear();
            zasm30_stack_types.erase(Z30_REF(STACK));

            for(size_t n = 0; n < held.size(); ++n)
                zasm30_ref_dec(held[n]);
        }
        return true;
    }
    case Z30C_STACKGET:
    {
        std::vector<long> *st = z30_stack();
        const long idx = get_register(sarg1);
        set_register(sarg1, st && idx >= 0 && idx < (long)st->size() ? (*st)[idx] : 0);
        return true;
    }
    case Z30C_STACKSET:
    {
        std::vector<long> *st = z30_stack();
        const long idx = get_register(sarg1);
        if(st && idx >= 0 && idx < (long)st->size())
        {
            const long id = Z30_REF(STACK), v = get_register(sarg2), old = (*st)[idx];
            const byte type = z30_object_type_arg(zasm30_arg3(zasm30_cur_cmd)), was = z30_stack_type(id, idx);
            (*st)[idx] = v;
            z30_stack_set_type(id, idx, type);

            if(type)
                zasm30_ref_inc(v);

            if(was)
                zasm30_ref_dec(old);
        }
        return true;
    }
    case Z30C_STACKPOPBACK:
    case Z30C_STACKPEEKBACK:
    {
        std::vector<long> *st = z30_stack();
        const bool has = st && !st->empty();
        set_register(sarg1, has ? st->back() : 0);
        if(has && cmd == Z30C_STACKPOPBACK)
        {
            const long id = Z30_REF(STACK), v = st->back();
            const byte type = z30_stack_type(id, (long)st->size() - 1);
            z30_stack_set_type(id, (long)st->size() - 1, Z30O_NONE);
            st->pop_back();

            if(type)
                zasm30_ref_to_pool(v);
        }
        return true;
    }
    case Z30C_STACKPOPFRONT:
    case Z30C_STACKPEEKFRONT:
    {
        std::vector<long> *st = z30_stack();
        const bool has = st && !st->empty();
        set_register(sarg1, has ? st->front() : 0);
        if(has && cmd == Z30C_STACKPOPFRONT)
        {
            const long id = Z30_REF(STACK), v = st->front();
            const byte type = z30_stack_type(id, 0);
            st->erase(st->begin());

            if(zasm30_stack_types.count(id) && !zasm30_stack_types[id].empty())
                zasm30_stack_types[id].erase(zasm30_stack_types[id].begin());

            if(type)
                zasm30_ref_to_pool(v);
        }
        return true;
    }
    case Z30C_STACKPUSHBACK:
    {
        if(std::vector<long> *st = z30_stack())
        {
            const byte type = z30_object_type_arg(sarg2);
            st->push_back(get_register(sarg1));
            z30_stack_set_type(Z30_REF(STACK), (long)st->size() - 1, type);

            if(type)
                zasm30_ref_inc(st->back());
        }
        return true;
    }
    case Z30C_STACKPUSHFRONT:
    {
        if(std::vector<long> *st = z30_stack())
        {
            const byte type = z30_object_type_arg(sarg2);
            const long id = Z30_REF(STACK), v = get_register(sarg1);
            st->insert(st->begin(), v);

            if(zasm30_stack_types.count(id))
                zasm30_stack_types[id].insert(zasm30_stack_types[id].begin(), 0);

            z30_stack_set_type(id, 0, type);

            if(type)
                zasm30_ref_inc(v);
        }
        return true;
    }

    // -- hero movement and others ---------------------------------------------------------------
    case Z30C_HEROMOVEXY:
    case Z30C_HEROCANMOVEXY:
    case Z30C_HEROMOVEATANGLE:
    case Z30C_HEROCANMOVEATANGLE:
    case Z30C_HEROMOVE:
    case Z30C_HEROCANMOVE:
    {
        const double a = zc_script_num(SH::read_stack(SPR + 4)), b = zc_script_num(SH::read_stack(SPR + 3));
        const bool ign_sv = SH::read_stack(SPR + 1) != 0, shove = SH::read_stack(SPR) != 0;    // (+ 2, is_knockback: nothing reads it upstream)
        double dx = 0, dy = 0;
        bool valid = true;

        switch(cmd)
        {
        case Z30C_HEROMOVEXY:
        case Z30C_HEROCANMOVEXY:
            dx = a;
            dy = b;
            break;

        case Z30C_HEROMOVEATANGLE:
        case Z30C_HEROCANMOVEATANGLE:
            dx = zc_cos(zc_script_radians(SH::read_stack(SPR + 4))) * b;      // (upstream's PI and deterministic trig)
            dy = zc_sin(zc_script_radians(SH::read_stack(SPR + 4))) * b;
            break;

        default:
            valid = z30_npc_dir_delta(SH::read_stack(SPR + 4) / 10000, b, dx, dy);
            break;
        }

        if(!valid)
        {
            ri->d[2] = 0;
            return true;
        }

        const bool moves = cmd == Z30C_HEROMOVEXY || cmd == Z30C_HEROMOVEATANGLE || cmd == Z30C_HEROMOVE;
        const bool ok = moves ? Link.q30_script_move_xy(dx, dy, ign_sv, shove) : Link.q30_script_can_move(dx, dy, ign_sv, shove);
        ri->d[2] = ok ? 10000 : 0;
        return true;
    }
    case Z30C_HEROLIFTGRAB:     // Hero->LiftWeapon(weapon, timer, height): what he held goes
    {
        weapon *w = (weapon *)Lwpns.getByUID(SH::read_stack(SPR + 2));
        const int time = (byte)(SH::read_stack(SPR + 1) / 10000);
        const long height = SH::read_stack(SPR);

        if(!w && q30_lifted_weapon() && q30_lifted_weapon()->getUID() == SH::read_stack(SPR + 2))
            w = q30_lifted_weapon();    // (already held: its lift starts over)
        else if(w)
            q30_set_lifted_weapon(w);

        if(w)
        {
            q30_live_state(9, true, time);      // (Z30LS_LIFTCLK, LIFTTCLK, LIFTHEIGHT)
            q30_live_state(10, true, time);
            q30_live_state(11, true, zc_max(0L, height));
        }
        return true;
    }
    case Z30C_HEROLIFTRELEASE:  // Hero->ReleaseLiftWeapon(): back among the lweapons, where it is
        ri->d[2] = q30_release_lifted_weapon();
        return true;
    case Z30C_KILLPLAYER:       // Hero->Kill(bypass_revive): he dies at his next check (link.cpp)
        q30_hero_kill = get_register(sarg1) ? 2 : 1;
        return true;
    case Z30C_HEROISFLICKERFRAME:
        ri->d[2] = (get_bit(quest_rules, qr_LINKFLICKER) && (Link.getClock() || Link.getHClk()) && q30_flicker_phase(true)) ? 10000 : 0;
        return true;

    // -- npc --------------------------------------------------------------------------------------
    case Z30C_NPCKICKBUCKET:
    {
        if(GuyH::loadNPC(ri->guyref, "npc->Remove()") == SH::_NoError)
        {
            int ind = GuyH::getNPCIndex(ri->guyref);
            GuyH::getNPC()->stop_bgsfx(ind);
            guys.del(ind);
        }
        return true;
    }
    case Z30C_NPCSLIDE:
    {
        if(GuyH::loadNPC(ri->guyref, "npc->Slide()") == SH::_NoError)
            set_register(sarg1, q30_enemy_slide(GuyH::getNPC()) * 10000);
        else
            set_register(sarg1, -10000);
        return true;
    }
    case Z30C_NPCMOVEPAUSED:    // (upstream's is_move_paused)
        ri->d[2] = 0;

        if(GuyH::loadNPC(ri->guyref, "npc->MovePaused()") == SH::_NoError)
        {
            enemy *e = GuyH::getNPC();
            const Zasm30SpriteState *st = zasm30_sprite_state_if(e->getUID());

            if(e->clk < 0 || e->dying || e->stunclk || watch || e->ceiling || e->q30_frozenclock || q30_enemy_fall_clk(e->getUID()) || (st && st->drown_clk))
                ri->d[2] = 10000;
        }
        return true;
    case Z30C_NPCISFLICKERFRAME:
        ri->d[2] = 0;

        if(GuyH::loadNPC(ri->guyref, "npc->isFlickerFrame()") == SH::_NoError)
        {
            enemy *e = GuyH::getNPC();

            if(e->family != eeGANON && e->hclk && get_bit(quest_rules, qr_ENEMIESFLICKER)
               && (q30_quest_rule(648) || q30_npc_can_flicker(e->getUID())) && q30_flicker_phase(false))     // (qr_OLDSPRITEDRAWS)
                ri->d[2] = 10000;
        }
        return true;
    case Z30C_NPCMOVE:
    case Z30C_NPCMOVEANGLE:
    case Z30C_NPCMOVEXY:
    case Z30C_NPCCANMOVEDIR:
    case Z30C_NPCCANMOVEANGLE:
    case Z30C_NPCCANMOVEXY:
        z30_npc_move_command(cmd);
        return true;

    case Z30C_NPCADD:
    {
        ri->d[2] = ri->d[3] = 0;
        ZScriptArray &a = ArrayH::getArray(zasm30_aptr(get_register(sarg1)));

        if(&a == &INVALIDARRAY || a.Size() < 1)
            return true;

        const long id = a[0] / 10000;
        const int nx = a.Size() == 3 ? a[1] / 10000 : 0, ny = a.Size() == 3 ? a[2] / 10000 : 0;

        if(BC::checkGuyID(id, "npc->Create()") != SH::_NoError)
            return true;

        const word created = addenemy(nx, ny, id, -10);

        if(created == 0)
        {
            ri->guyref = LONG_MAX;
            Z_scripterrlog("Couldn't create NPC \"%s\", screen NPC limit reached\n", guy_string[id]);
            return true;
        }

        word index = guys.Count() - created;    // the main enemy, not a segment
        ri->guyref = guys.spr(index)->getUID();

        for(; index < guys.Count(); ++index)
            ((enemy *)guys.spr(index))->script_spawned = true;

        ri->d[2] = ri->d[3] = ri->guyref;
        return true;
    }

    case Z30C_NPCDEAD:
        if(GuyH::loadNPC(ri->guyref, "npc->isDead()") == SH::_NoError)
            set_register(sarg1, (GuyH::getNPC()->dying && !q30_npc_immortal(ri->guyref)) ? 10000 : 0);
        else
            set_register(sarg1, 0);
        return true;

    case Z30C_NPCATTACK:
        if(GuyH::loadNPC(ri->guyref, "npc->Attack()") == SH::_NoError)
            q30_enemy_fire(GuyH::getNPC());
        return true;
    case Z30C_NPCLINKINRANGE:
    {
        if(GuyH::loadNPC(ri->guyref, "npc->LinkInRange()") == SH::_NoError)
        {
            enemy *e = GuyH::getNPC();
            const int range = get_register(sarg1) / 10000;
            set_register(sarg1, (abs(int(Link.getX()) - int(e->x)) <= range && abs(int(Link.getY()) - int(e->y)) <= range) ? 10000 : 0);
        }
        return true;
    }

    // -- weapons / items -------------------------------------------------------------------------
    case Z30C_LWPNDEL:
    {
        z30_list_del(Lwpns, ri->lwpn);
        return true;
    }
    case Z30C_EWPNDEL:
    {
        z30_list_del(Ewpns, ri->ewpn);
        return true;
    }
    case Z30C_ITEMDEL:
    {
        z30_list_del(items, ri->itemref);
        return true;
    }
    case Z30C_RUNITEMSCRIPT:
    {
        const int itemid = ri->idata;
        const long mode = get_register(sarg1) / 10000;

        if(q30_items_keep_running())
        {
            if(unsigned(itemid) < unsigned(q30_items_end()))
                zasm30_item_run_command(itemid, mode);

            return true;
        }

        if(unsigned(itemid) < unsigned(q30_items_end()) && mode != 0 && itemsbuf[itemid].script)
        {
            // Run it now; a script called from a script is one frame deep anyway here.
            refInfo *r = ri;
            ffscript *c = curscript;
            long(*st)[ZSCRIPT_STACK_ALLOC] = stack;
            Zasm30Frame *f = zasm30_cur_frame;
            Zasm30Instance *in = zasm30_cur_inst;
            long *sp = zasm30_wide_sp;
            long lim = zasm30_stack_limit;
            long a1 = sarg1, a2 = sarg2;
            ZScriptVersion::RunScript(SCRIPT_ITEM, itemsbuf[itemid].script, itemid & 0xFFF);     // (items 256 and up too)
            ri = r;
            curscript = c;
            stack = st;
            zasm30_cur_frame = f;
            zasm30_cur_inst = in;
            zasm30_wide_sp = sp;
            zasm30_stack_limit = lim;
            sarg1 = a1;
            sarg2 = a2;
        }
        return true;
    }

    // -- the X and Y item buttons -------------------------------------------------------------------
    case Z30C_SELECTXWPNR:
    case Z30C_SELECTYWPNR:
    {
        static const byte dirs[4] = { SEL_UP, SEL_DOWN, SEL_LEFT, SEL_RIGHT };
        const long dir = get_register(sarg1) / 10000;

        if(dir >= 0 && dir < 4)
            q30_select_next_button_item(cmd == Z30C_SELECTXWPNR, dirs[dir]);

        return true;
    }

    // -- generic scripts --------------------------------------------------------------------------
    case Z30C_RUNGENFRZSCR:
    {
        bool ok = z30_run_generic_frozen(Z30_REF(GENERICDATA));
        set_register(sarg1, ok ? 10000 : 0);
        return true;
    }

    // -- message strings -----------------------------------------------------------------------
    case Z30C_MESSAGEDATASETSTRINGR:
    case Z30C_MESSAGEDATASETSTRINGV:
    {
        const long id = Z30_REF(MSGDATA);

        if(BC::checkMessage(id, "messagedata->Set()") == SH::_NoError)
        {
            string text;
            ArrayH::getString(zasm30_aptr(get_register(sarg1)), text, 8192);
            z30_msg_set(id, text);
        }
        return true;
    }

    case Z30C_MESSAGEDATAGETSTRINGR:
    case Z30C_MESSAGEDATAGETSTRINGV:
    {
        const long id = Z30_REF(MSGDATA);

        if(BC::checkMessage(id, "messagedata->Get()") == SH::_NoError)
            ArrayH::setArray(zasm30_aptr(get_register(sarg1)), z30_msg_get(id), q255_header_version[0] >= 3);    // (as Game->GetMessage)
        return true;
    }

    // -- answers a script branches on ---------------------------------------------------------
    case Z30C_MAPDATAISSOLID:
    {
        const int x = ri->d[0] / 10000, y = ri->d[1] / 10000;
        const long ref = Z30_REF(MAPDATA);
        const mapscr *m = z30_mapdata(ref);

        if(!m)
            set_register(sarg1, 10000);
        // (a temp screen's x, y are region pixels in a scrolling region)
        else if(m == tmpscr || (z30_md_region(ref) && z30_md_layer(ref) == 0))
            set_register(sarg1, _walkflag(x - q30_region_origin_x(), y - q30_region_origin_y(), 1) ? 10000 : 0);
        else
            set_register(sarg1, z30_mapdata_solid(m, x, y) ? 10000 : 0);
        return true;
    }

    case Z30C_SCRTRIGGERCOMBO:
    case Z30C_SCRTRIGGERCOMBO2:     // (layer, pos, trigger index)
    {
        // (in a scrolling region pos is a combo position across it; only the current screen's
        // combos have triggers running here)
        const int layer = get_register(sarg1) / 10000;
        int pos = get_register(sarg2) / 10000;
        bool current = true;
        long arg3 = 0;
        const int idx = (cmd == Z30C_SCRTRIGGERCOMBO2 && z30_sarg3(arg3)) ? (int)(get_register(arg3) / 10000) : 0;

        if(q30_region_on() && (!q30_region_rpos_screen(pos, 0, &pos, &current) || !current))
        {
            set_register(sarg1, 0);
            return true;
        }

        set_register(sarg1, q30_trigger_combo_at(layer, pos, idx) ? 10000 : 0);
        return true;
    }

    case Z30C_ISVALIDBITMAP:
        set_register(sarg1, z30_bitmap_peek(get_register(sarg1)) ? 10000 : 0);
        return true;

    case Z30C_ISALLOCATEDBITMAP:
        set_register(sarg1, zasm30_bitmaps.count(get_register(sarg1)) ? 10000 : 0);
        return true;

    case Z30C_GETCOMBOBYNAME:
    {
        string name;
        ArrayH::getString(zasm30_aptr(get_register(sarg1)), name, 256);
        long found = -1;

        for(int q = 0; q < MAXCOMBOS && !name.empty(); ++q)
        {
            const Q30Combo *c = q30_combo(q);

            if(c && name == c->label)
            {
                found = q;
                break;
            }
        }

        set_register(sarg1, found * 10000);
        return true;
    }

    // -- bitmap colours (bitmap->ReplaceColors, ShiftColors, MaskDraw) -------------------------
    case Z30C_BMPREPLCOLOR:
    case Z30C_BMPSHIFTCOLOR:
    {
        Z30BitmapCommand c;
        z30_read_bitmap_command(c, ZASM30_DRAW_BASE + cmd, 4);
        z30_give_bitmap_command(SH::read_stack(SPR + 4), c);
        return true;
    }
    case Z30C_BMPMASKDRAW:
    case Z30C_BMPMASKDRAW2:
    case Z30C_BMPMASKDRAW3:
    {
        const int numargs = cmd == Z30C_BMPMASKDRAW ? 3 : cmd == Z30C_BMPMASKDRAW2 ? 4 : 5;
        BITMAP *dest = z30_bitmap(SH::read_stack(SPR + numargs));
        BITMAP *mask = z30_bitmap(SH::read_stack(SPR + numargs - 2));
        const long color = SH::read_stack(SPR + numargs - 3) / 10000;
        long start = 0x01, end = 0xFF;

        if(numargs >= 4)
            start = SH::read_stack(SPR + numargs - 4) / 10000;

        if(numargs == 4)
            end = start;
        else if(numargs == 5)
            end = SH::read_stack(SPR) / 10000;

        if(dest && mask && unsigned(color) <= 0xFF)
            z30_mask_draw(dest, mask, color, vbound(start, 0, 255), vbound(end, 0, 255));

        return true;
    }

    // -- sounds ---------------------------------------------------------------------------------
    case Z30C_ENDSOUNDR:
    case Z30C_ENDSOUNDV:
    {
        const long id = SH::get_arg(sarg1, cmd == Z30C_ENDSOUNDV) / 10000;

        if(BC::checkSFXID(id, "Audio->EndSound()") == SH::_NoError)
            stop_sfx(id);

        return true;
    }
    case Z30C_ADJUSTSFX:
        q30_sfx_ex(SH::read_stack(SPR + 4) / 10000, SH::read_stack(SPR + 3), SH::read_stack(SPR + 2),
                   SH::read_stack(SPR + 1), SH::read_stack(SPR), false);
        return true;

    // -- npc movement and sound -------------------------------------------------------------------
    case Z30C_NPCSTOPBGSFX:
        if(GuyH::loadNPC(ri->guyref, "npc->StopBGSFX()") == SH::_NoError)
            GuyH::getNPC()->stop_bgsfx(GuyH::getNPCIndex(ri->guyref));
        return true;
    case Z30C_NPCCONSTWALK:
    case Z30C_NPCCONSTWALK8:
    {
        ZScriptArray &a = ArrayH::getArray(zasm30_aptr(get_register(sarg1)));

        if(&a != &INVALIDARRAY && a.Size() == 3 && GuyH::loadNPC(ri->guyref, "npc->ConstantWalk()") == SH::_NoError)
        {
            const int rate = a[0] / 10000, homing = a[1] / 10000, special = a[2] / 10000;

            if(cmd == Z30C_NPCCONSTWALK)
                q30_enemy_constant_walk(GuyH::getNPC(), rate, homing, special);
            else
                q30_enemy_constant_walk_8(GuyH::getNPC(), rate, homing, special);
        }
        return true;
    }

    // -- palette data ----------------------------------------------------------------------------
    case Z30C_CREATEPALDATA:
        Z30_REF(PALDATA) = z30_new_paldata();
        ri->d[2] = Z30_REF(PALDATA);
        return true;
    case Z30C_CREATEPALDATACLR:
    {
        const long clr = get_register(sarg1);
        Z30_REF(PALDATA) = z30_new_paldata();

        if(Z30PalData *pd = z30_paldata(Z30_REF(PALDATA)))
        {
            RGB c;
            c.r = (byte)vbound((clr >> 16) & 0xFF, 0, z30_color_max());
            c.g = (byte)vbound((clr >> 8) & 0xFF, 0, z30_color_max());
            c.b = (byte)vbound(clr & 0xFF, 0, z30_color_max());
            c.filler = 0;

            for(int q = 0; q < 240; ++q)
            {
                pd->c[q] = c;
                pd->used[q] = true;
            }
        }

        ri->d[2] = Z30_REF(PALDATA);
        return true;
    }
    case Z30C_CREATERGB:
    {
        const int max_value = z30_color_max();
        const long r = vbound(SH::read_stack(SPR + 2) / 10000, 0, max_value);
        const long g = vbound(SH::read_stack(SPR + 1) / 10000, 0, max_value);
        const long b = vbound(SH::read_stack(SPR) / 10000, 0, max_value);
        ri->d[2] = (r << 16) | (g << 8) | b;
        return true;
    }
    case Z30C_CREATERGBHEX:
    {
        const long hex = get_register(sarg1);
        const int shift = z30_color_max() == 255 ? 0 : 2;
        ri->d[2] = ((((hex >> 16) & 0xFF) >> shift) << 16) | ((((hex >> 8) & 0xFF) >> shift) << 8) | ((hex & 0xFF) >> shift);
        return true;
    }
    case Z30C_MIXCLR:
    {
        const long a = SH::read_stack(SPR + 3), b = SH::read_stack(SPR + 2);
        RGB start, end;
        start.r = (byte)((a >> 16) & 0xFF); start.g = (byte)((a >> 8) & 0xFF); start.b = (byte)(a & 0xFF); start.filler = 0;
        end.r = (byte)((b >> 16) & 0xFF); end.g = (byte)((b >> 8) & 0xFF); end.b = (byte)(b & 0xFF); end.filler = 0;
        const RGB out = z30_mix_color(start, end, (float)zc_script_num(SH::read_stack(SPR + 1)), SH::read_stack(SPR) / 10000);
        ri->d[2] = (long(out.r) << 16) | (long(out.g) << 8) | out.b;
        return true;
    }
    case Z30C_PALDATALOADLEVEL: z30_paldata_load_level(get_register(sarg1) / 10000); return true;
    case Z30C_PALDATALOADSPRITE:
    {
        const long page = get_register(sarg1) / 10000;
        Z30PalData *pd = z30_paldata(Z30_REF(PALDATA));

        if(pd && (page == 0 || page == 1))
            for(int q = 0; q < 15; ++q)
                z30_pal_load_cset(*pd, q, pSprite(page * 15 + q));

        return true;
    }
    case Z30C_PALDATALOADMAIN:
        if(Z30PalData *pd = z30_paldata(Z30_REF(PALDATA)))
            for(int q = 0; q < 16; ++q)
                z30_pal_load_cset_main(*pd, q);
        return true;
    case Z30C_PALDATALOADCYCLE:
    {
        const long level = get_register(sarg1) / 10000;
        Z30PalData *pd = z30_paldata(Z30_REF(PALDATA));

        if(pd && z30_valid_level(level))
            for(int q = 4; q <= 12; ++q)
                z30_pal_load_cset(*pd, q, level * pdLEVEL + poLEVEL + q);

        return true;
    }
    case Z30C_PALDATAWRITELEVEL: z30_paldata_write_level(get_register(sarg1) / 10000, false, 0); return true;
    case Z30C_PALDATAWRITELEVELCS: z30_paldata_write_level(get_register(sarg1) / 10000, true, get_register(sarg2) / 10000); return true;
    case Z30C_PALDATAWRITEMAIN:
    case Z30C_PALDATAWRITEMAINCS:
    {
        Z30PalData *pd = z30_paldata(Z30_REF(PALDATA));
        const long only = cmd == Z30C_PALDATAWRITEMAINCS ? get_register(sarg1) / 10000 : -1;
        bool changed = false;

        if(pd)
        {
            for(int q = 0; q < 16; ++q)
                if((only < 0 || only == q) && z30_pal_write_cset_main(*pd, q))
                    changed = true;
        }

        if(changed)
            refreshpal = true;

        return true;
    }
    case Z30C_PALDATAWRITECYCLE: z30_paldata_write_cycle(get_register(sarg1) / 10000, -1); return true;
    case Z30C_PALDATAWRITECYCLECS: z30_paldata_write_cycle(get_register(sarg1) / 10000, get_register(sarg2) / 10000); return true;
    case Z30C_PALDATAVALIDCLR:
    {
        Z30PalData *pd = z30_paldata(Z30_REF(PALDATA));
        const long ind = get_register(sarg1) / 10000;
        set_register(sarg1, (pd && ind >= 0 && ind < Z30_PALDATA_COLORS && pd->used[ind]) ? 10000 : 0);
        return true;
    }
    case Z30C_PALDATACLEARCLR:
    {
        Z30PalData *pd = z30_paldata(Z30_REF(PALDATA));
        const long ind = get_register(sarg1) / 10000;

        if(pd && ind >= 0 && ind < Z30_PALDATA_COLORS)
            pd->used[ind] = false;

        return true;
    }
    case Z30C_PALDATACLEARCSET:
    {
        Z30PalData *pd = z30_paldata(Z30_REF(PALDATA));
        const long cs = get_register(sarg1) / 10000;

        if(pd && cs >= 0 && cs < 16)
            for(int q = 0; q < 16; ++q)
                pd->used[CSET(cs) + q] = false;

        return true;
    }
    case Z30C_PALDATAMIX:
    case Z30C_PALDATAMIXCS:
    {
        const int off = cmd == Z30C_PALDATAMIXCS ? 1 : 0;
        Z30PalData *pd = z30_paldata(SH::read_stack(SPR + 4 + off));
        Z30PalData *a = z30_paldata(SH::read_stack(SPR + 3 + off)), *b = z30_paldata(SH::read_stack(SPR + 2 + off));
        const long cset = off ? SH::read_stack(SPR + 2) / 10000 : -1;
        const double percent = zc_script_num(SH::read_stack(SPR + 1));
        const long space = SH::read_stack(SPR) / 10000;

        if(pd && a && b && (off == 0 || (cset >= 0 && cset < 16)))
        {
            const int first = off ? CSET(cset) : 0, last = off ? CSET(cset) + 16 : Z30_PALDATA_COLORS;

            for(int q = first; q < last; ++q)
                if(a->used[q] && b->used[q])
                {
                    pd->c[q] = z30_mix_color(a->c[q], b->c[q], percent, space);
                    pd->used[q] = true;
                }
        }

        return true;
    }
    case Z30C_PALDATACOPY:
    {
        Z30PalData *pd = z30_paldata(Z30_REF(PALDATA)), *dest = z30_paldata(get_register(sarg1));

        if(pd && dest)
            *dest = *pd;

        return true;
    }
    case Z30C_PALDATACOPYCSET:
    {
        Z30PalData *pd = z30_paldata(SH::read_stack(SPR + 3)), *dest = z30_paldata(SH::read_stack(SPR + 2));
        const long cs = SH::read_stack(SPR + 1) / 10000, cs2 = SH::read_stack(SPR) / 10000;

        if(pd && dest && cs >= 0 && cs < 16 && cs2 >= 0 && cs2 < 16)
            for(int q = 0; q < 16; ++q)
            {
                dest->c[CSET(cs2) + q] = pd->c[CSET(cs) + q];
                dest->used[CSET(cs2) + q] = pd->used[CSET(cs) + q];
            }

        return true;
    }
    case Z30C_PALDATAFREE:
        if(zasm30_paldatas.erase(Z30_REF(PALDATA)))
            zasm30_object_id_free(Z30_REF(PALDATA));
        return true;

    // -- bitmap drawing that the 2.53 draw commands have no form of ----------------------------
    case Z30C_BMPDITHER: z30_bmp_dither(); return true;
    case Z30C_BMPWRITETILE: z30_bmp_write_tile(); return true;
    case Z30C_BMPPOLYGONR: z30_bmp_polygon(); return true;
    case Z30C_POLYGONR: z30_screen_polygon(); return true;

    // bitmap->MaskedBlit(layer, mask, pattern, repeats[, colour | start, end]): where the mask's
    // pixel is in the range (1..255, one colour, or start..end), the pattern's pixel is written,
    // the pattern tiled when it repeats (upstream mask_blit).
    case Z30C_BMPMASKBLIT:
    case Z30C_BMPMASKBLIT2:
    case Z30C_BMPMASKBLIT3:
    {
        const int numargs = cmd == Z30C_BMPMASKBLIT ? 4 : cmd == Z30C_BMPMASKBLIT2 ? 5 : 6;
        BITMAP *dest = z30_bitmap(SH::read_stack(SPR + numargs));
        BITMAP *mask = z30_bitmap(SH::read_stack(SPR + numargs - 2));
        BITMAP *pattern = z30_bitmap(SH::read_stack(SPR + numargs - 3));
        const bool repeats = SH::read_stack(SPR + numargs - 4) != 0;
        long start = 0x01, end = 0xFF;

        if(cmd == Z30C_BMPMASKBLIT2)
            start = end = SH::read_stack(SPR) / 10000;
        else if(cmd == Z30C_BMPMASKBLIT3)
        {
            start = SH::read_stack(SPR + 1) / 10000;
            end = SH::read_stack(SPR) / 10000;
        }

        if(!dest || !mask || !pattern)
        {
            Z_scripterrlog("bitmap->MaskedBlit() was given an invalid bitmap. Aborting.\n");
            return true;
        }

        start = vbound(start, 0, 255);
        end = vbound(end, 0, 255);
        int wid = zc_min(dest->w, mask->w), hei = zc_min(dest->h, mask->h);

        if(!repeats)
        {
            wid = zc_min(wid, pattern->w);
            hei = zc_min(hei, pattern->h);
        }

        for(int ty = 0; ty < hei; ++ty)
            for(int tx = 0; tx < wid; ++tx)
            {
                const int c = mask->line[ty][tx];

                if(c >= start && c <= end)
                    dest->line[ty][tx] = pattern->line[ty % pattern->h][tx % pattern->w];
            }

        return true;
    }

    // -- screen effects: Screen->ZapIn/ZapOut/WavyIn/WavyOut and Screen->Zap/Wavy(out): the
    // warp effects 2.53 already has, run right away as upstream does --------------------------
    case Z30C_SETCONTINUESCREEN:    // (as upstream runs these two: this one the texts, the other the settings)
    {
        const long line = get_register(sarg1) / 10000;

        if(line >= 0 && line <= 3)
            z30_gameover_text_write((int)line, get_register(sarg2));

        return true;
    }
    case Z30C_SETCONTINUESTRING:
    {
        const long what = get_register(sarg1) / 10000;

        if(what < 0 || what > 11)
            set_register(sarg1, -10000);
        else
            z30_gameover_write((int)what, get_register(sarg2) / 10000);

        return true;
    }
    case Z30C_ZAPIN: zapin(); return true;
    case Z30C_ZAPOUT: zapout(); return true;
    case Z30C_WAVYIN: wavyin(); return true;
    case Z30C_WAVYOUT: wavyout(false); return true;
    case Z30C_FXZAPR:
    case Z30C_FXZAPV:
    case Z30C_FXWAVYR:
    case Z30C_FXWAVYV:
    {
        const bool v = cmd == Z30C_FXZAPV || cmd == Z30C_FXWAVYV;
        const bool out = (v ? sarg1 : get_register(sarg1)) != 0;

        if(cmd == Z30C_FXZAPR || cmd == Z30C_FXZAPV)
        {
            if(out) zapout(); else zapin();
        }
        else
        {
            if(out) wavyout(false); else wavyin();
        }
        return true;
    }

    // -- lweapon/eweapon->MakeAngular() and MakeDirectional() (upstream do_lwpnmakeangular...):
    // a weapon moving in one of the 8 directions keeps the same motion as an angle, and back ---
    case Z30C_LWPNMAKEANGULAR:
    case Z30C_EWPNMAKEANGULAR:
    case Z30C_LWPNMAKEDIRECTIONAL:
    case Z30C_EWPNMAKEDIRECTIONAL:
    {
        // (EWPNMAKEDIRECTIONAL takes its eweapon from the lweapon reference, as upstream: the compilers
        // before 3.0 prerelease 241 put a stray one after every eweapon->MakeAngular(), which must do nothing)
        const bool lw = cmd == Z30C_LWPNMAKEANGULAR || cmd == Z30C_LWPNMAKEDIRECTIONAL;
        weapon *w = lw ? z30_lwpn_ref() : cmd == Z30C_EWPNMAKEANGULAR ? z30_ewpn_ref() :
                    (weapon *)Ewpns.getByUID(ri->lwpn);

        if(!w)
            return true;

        if(cmd == Z30C_LWPNMAKEANGULAR || cmd == Z30C_EWPNMAKEANGULAR)
        {
            if(w->angular)
                return true;

            const double step = (double)w->step;
            const int nd = w->dir & 7;      // upstream NORMAL_DIR for the 8 directions
            double vx = 0, vy = 0;

            switch(nd)
            {
            case l_up: case l_down: case left: vx = -step; break;
            case r_up: case r_down: case right: vx = step; break;
            }

            switch(nd)
            {
            case l_up: case r_up: case up: vy = -step; break;
            case l_down: case r_down: case down: vy = step; break;
            }

            w->angular = true;
            w->angle = zc_atan2(vy, vx);
            w->step = fix(sqrt(vx * vx + vy * vy));
        }
        else if(w->angular)
        {
            double a = fmod(w->angle, 2 * PI);
            if(a < 0)
                a += 2 * PI;
            // the nearest of the 8 directions, as upstream's AngleToDir
            static const int dirs[8] = { right, r_down, down, l_down, left, l_up, up, r_up };
            w->dir = dirs[(int)floor(a / (PI / 4) + 0.5) & 7];
            w->angular = false;
        }
        return true;
    }

    // npc->NewDir(int[] {rate, homing, special}): 2.53's own new-direction choice.
    case Z30C_NPCNEWDIR:
    case Z30C_NPCNEWDIR8:
    {
        ZScriptArray &a = ArrayH::getArray(zasm30_aptr(get_register(sarg1)));

        if(&a == &INVALIDARRAY || GuyH::loadNPC(ri->guyref, "npc->NewDir()") != SH::_NoError)
            return true;

        if(a.Size() != 3)
        {
            Z_scripterrlog("Invalid array size passed to npc->NewDir(): %ld\n", (long)a.Size());
            return true;
        }

        if(cmd == Z30C_NPCNEWDIR)
            q30_enemy_newdir(GuyH::getNPC(), a[0] / 10000, a[1] / 10000, a[2] / 10000);
        else
            q30_enemy_newdir_8(GuyH::getNPC(), a[0] / 10000, a[1] / 10000, a[2] / 10000);
        return true;
    }

    // Game->SaveSRAM()/LoadSRAM(): 2.55 wrote the quest's live data to a .zcsram file; 3.0 removed
    // it ("repeatedly broken with updates") and so does this player: the script is told it failed.
    case Z30C_SAVEGAMESTRUCTS:
    case Z30C_READGAMESTRUCTS:
    {
        static bool said = false;
        if(!said)
            Z_scripterrlog("SaveSRAM() and LoadSRAM() are not supported (removed in ZC 3.0 as well).\n");
        said = true;
        set_register(sarg1, -10000);
        return true;
    }

    // The first command of a script class's destructor: a marker that runs as nothing.
    case Z30C_STARTDESTRUCTOR:
        return true;
    case Z30C_BMPDRAWSCREENCOMBOFR: z30_bmp_draw_screen_flags(); return true;
    case Z30C_BMPDRAWSTRINGR2: z30_bmp_draw_string2(); return true;

    // -- lights for the dark rooms: drawn with the darkness (q30_scripts_light.h) --------------
    case Z30C_DRAWLIGHT_CIRCLE:
    case Z30C_DRAWLIGHT_SQUARE:
    case Z30C_DRAWLIGHT_CONE:
        z30_drawlight_command(cmd);
        return true;

    // -- itemdata->GetDisplayName/SetDisplayName/GetShownName ----------------------------------
    case Z30C_ITEMGETDISPLAYNAME:
    case Z30C_ITEMSETDISPLAYNAME:
    case Z30C_ITEMGETSHOWNNAME:
    {
        const long id = ri->idata;
        const long ptr = zasm30_aptr(get_register(sarg1));

        if(id < 0 || id >= q30_items_end())
            return true;

        if(cmd == Z30C_ITEMSETDISPLAYNAME)
        {
            std::string s;
            ArrayH::getString(ptr, s, 255);
            q30_set_item_display_name(id, s.c_str());
        }
        else
        {
            const std::string s = cmd == Z30C_ITEMGETSHOWNNAME ? q30_item_shown_name(id) : z30_item_display_name(id);
            if(ArrayH::setArray(ptr, s) == SH::_Overflow)
                Z_scripterrlog("Array supplied to 'itemdata->GetDisplayName' not large enough.\n");
        }
        return true;
    }

    // -- npc->SummonMinion(id, limit): one enemy where the summoner is, belonging to its screen ---
    case Z30C_NPC_SUMMON_MINION:
    {
        const long limit = get_register(sarg1) / 10000;
        const long id = get_register(sarg2) / 10000;
        enemy *e = z30_npc_ref();
        long ret = 0;

        if(id <= 0 || id >= MAXGUYS)
            Z_scripterrlog("Invalid enemy ID passed to npc->SummonMinion: %ld\n", id);
        else if(e && q30_summon_enemy(e, (int)id, 1, (int)limit, false))
            ret = guys.spr(guys.Count() - 1)->getUID();

        set_register(sarg1, ret);
        return true;
    }

    // -- combodata->GetTrigger(label), combotrigger->GetLabel/SetLabel ----------------------------
    case Z30C_COMBOD_GET_TRIGGER:   // the combo's first trigger with that label (0: none)
    {
        const long cid = Z30_REF(COMBODATA);

        if(cid < 0 || cid >= MAXCOMBOS)
        {
            Z_scripterrlog("Invalid Combo ID passed to combodata->GetTrigger: %ld\n", cid);
            return true;
        }

        std::string name;
        ArrayH::getString(zasm30_aptr(get_register(sarg1)), name, 256);
        const Q30Combo *c = q30_combo((int)cid);
        long ref = 0;

        for(size_t i = 0; c && i < c->triggers.size(); ++i)
            if(c->triggers[i].label == name)
            {
                ref = (long)(dword(cid) | (dword(i) << 24));
                break;
            }

        set_register(sarg1, ref);
        return true;
    }
    case Z30C_CMBTRIG_GET_LABEL:
    case Z30C_CMBTRIG_SET_LABEL:
    {
        Q30Trigger *t = z30_trigger_by_ref(Z30_REF(COMBOTRIGGER), NULL);

        if(!t)
            return true;

        const long ptr = zasm30_aptr(get_register(sarg1));

        if(cmd == Z30C_CMBTRIG_SET_LABEL)
            ArrayH::getString(ptr, t->label, 4096);
        else
            z30_set_string(ptr, t->label);
        return true;
    }

    // sprintf(dest, format, ...): the arguments are the ones PUSHVARG collected.
    case Z30C_SPRINTFVARG:
    {
        Zasm30Frame &f = zasm30_frame();
        const long dest = zasm30_aptr(SH::read_stack(SPR + 1));
        std::string format;
        ArrayH::getString(zasm30_aptr(SH::read_stack(SPR)), format, 65535);
        std::vector<long> args;
        zasm30_take_vargs(args);
        const std::string out = z30_format(format, args);

        if(z30_set_string(dest, out) == SH::_Overflow)
        {
            std::string kept;
            ArrayH::getString(dest, kept, 65535);
            ri->d[2] = (long)kept.size() * 10000;
        }
        else
            ri->d[2] = (long)out.size() * 10000;

        return true;
    }

    // run_script reaches here with the end marker only when it stopped the script itself (the
    // game is quitting during a long script): nothing to do.
    case 0xFFFF:
        return true;

    // -- misc no-effect commands: these only tell the engine about objects it doesn't keep ------
    case Z30C_ZCLASS_FREE:      // (delete does nothing in upstream either: an object goes when nothing refers to it)
        ri->d[2] = 0;
        return true;

    // -- files and directories -----------------------------------------------------------------
    case Z30C_FILEOPEN:
        z30_file_open(get_register(sarg1), "rb+");
        return true;
    case Z30C_FILECREATE:
        z30_file_open(get_register(sarg1), "wb+");
        return true;
    case Z30C_FILEOPENMODE:
    {
        string mode;
        ArrayH::getString(zasm30_aptr(get_register(sarg2)), mode, 16);
        z30_file_open(get_register(sarg1), mode.c_str());
        return true;
    }
    case Z30C_FILECLOSE:
    {
        if(Z30File *f = z30_file(Z30_REF(FILE), false))
            z30_file_close(f);
        return true;
    }
    case Z30C_FILEFREE:
    {
        if(z30_counted())       // (it lives, and stays open, while something refers to it)
            return true;

        if(Z30File *f = z30_file(Z30_REF(FILE), false))
        {
            z30_file_release(f);
        }
        return true;
    }
    case Z30C_FILEISALLOCATED:
        ri->d[2] = z30_file(Z30_REF(FILE), false) ? 10000 : 0;
        return true;
    case Z30C_FILEISVALID:
        ri->d[2] = z30_file(Z30_REF(FILE), true) ? 10000 : 0;
        return true;
    case Z30C_FILEALLOCATE:
        Z30_REF(FILE) = z30_new_file();
        ri->d[3] = Z30_REF(FILE);
        ri->d[2] = Z30_REF(FILE) ? 10000 : 0;
        return true;
    case Z30C_FILEFLUSH:
    {
        Z30File *f = z30_file(Z30_REF(FILE), true);
        ri->d[2] = f && !fflush(f->f) ? 10000 : 0;
        return true;
    }
    case Z30C_FILEGETCHAR:
    {
        Z30File *f = z30_file(Z30_REF(FILE), true);
        ri->d[2] = f ? fgetc(f->f) * 10000 : -10000;
        return true;
    }
    // A string's characters are 0-255 (upstream 2.55.19, 074995ea8): those and -128 to -1 (from
    // scripts written when they were negative) go in as they are, so 255 is no longer taken for
    // EOF; anything else is logged and cut to a byte.
    case Z30C_FILEPUTCHAR:
    {
        Z30File *f = z30_file(Z30_REF(FILE), true);
        ri->d[2] = f ? fputc(z30_file_char(get_register(sarg1) / 10000, "PutChar"), f->f) * 10000 : -10000;
        return true;
    }
    case Z30C_FILEUNGETCHAR:
    {
        Z30File *f = z30_file(Z30_REF(FILE), true);
        ri->d[2] = f ? ungetc(z30_file_char(get_register(sarg1) / 10000, "UngetChar"), f->f) * 10000 : -10000;
        return true;
    }
    case Z30C_FILEREWIND:
    {
        if(Z30File *f = z30_file(Z30_REF(FILE), true))
            rewind(f->f);
        return true;
    }
    case Z30C_FILECLEARERR:
    {
        if(Z30File *f = z30_file(Z30_REF(FILE), true))
            clearerr(f->f);
        return true;
    }
    case Z30C_FILESEEK:
    {
        Z30File *f = z30_file(Z30_REF(FILE), true);
        ri->d[2] = f && !fseek(f->f, get_register(sarg1), get_register(sarg2) ? SEEK_CUR : SEEK_SET) ? 10000 : 0;
        return true;
    }
    case Z30C_FILEGETERROR:
    {
        if(Z30File *f = z30_file(Z30_REF(FILE), true))
        {
            const int err = ferror(f->f);
            ArrayH::setArray(zasm30_aptr(get_register(sarg1)), string(err ? strerror(err) : ""));
        }
        return true;
    }
    case Z30C_FILEREMOVE:
    {
        Z30File *f = z30_file(Z30_REF(FILE), true);
        ri->d[2] = 0;
        if(f)
        {
            const std::string path = f->path;
            z30_file_close(f);
            ri->d[2] = remove(path.c_str()) ? 0 : 10000;
        }
        return true;
    }
    case Z30C_FILEREADCHARS:
        z30_file_read_chars();
        return true;
    case Z30C_FILEREADBYTES:
        z30_file_read_bytes();
        return true;
    case Z30C_FILEREADINTS:
        z30_file_read_ints();
        return true;
    case Z30C_FILEREADSTR:
        z30_file_read_line();
        return true;
    case Z30C_FILEWRITECHARS:
        z30_file_write_chars();
        return true;
    case Z30C_FILEWRITEBYTES:
        z30_file_write_bytes();
        return true;
    case Z30C_FILEWRITEINTS:
        z30_file_write_ints();
        return true;
    case Z30C_FILEWRITESTR:
    {
        Z30File *f = z30_file(Z30_REF(FILE), true);
        const long ptr = zasm30_aptr(get_register(sarg1));   // (read first: the result goes in the same register)
        ri->d[2] = 0;
        if(f)
        {
            string out;
            ArrayH::getString(ptr, out, 65535);
            ri->d[2] = (long)fwrite(out.data(), 1, out.size(), f->f) * 10000;
        }
        return true;
    }
    case Z30C_FILESYSREMOVE:
    case Z30C_DIREXISTS:
    case Z30C_FILEEXISTS:
    {
        string user;
        std::string path;
        ArrayH::getString(zasm30_aptr(get_register(sarg1)), user, 2048);
        if(cmd == Z30C_FILESYSREMOVE)
        {
            z30_collect_open_files();
            const bool ok = z30_resolve_path(user, true, path) && !z30_opens_device(path);
            set_register(sarg1, ok && !remove(path.c_str()) ? 10000 : 0);
        }
        else
        {
            // FileExists and DirExists look in the quest's folder only with the quest rule "All
            // bitmap-> and FileSystem-> paths relative to quest 'Files' folder" (678); without
            // it the path is relative to the program's folder, as in older versions. Either
            // way any name may be asked about (upstream do_checkdir: is_file false).
            const bool ok = q30_quest_rule(678) ? z30_resolve_path(user, false, path) : z30_legacy_path(user, path);
            set_register(sarg1, ok && !path.empty() && z30_path_is(path, cmd == Z30C_DIREXISTS) ? 10000 : 0);
        }
        return true;
    }
    case Z30C_LOADDIRECTORYR:
    {
        string user;
        ArrayH::getString(zasm30_aptr(get_register(sarg1)), user, 2048);
        Z30_REF(DIRECTORY) = z30_load_dir(user);
        set_register(sarg1, Z30_REF(DIRECTORY));
        return true;
    }
    case Z30C_DIRECTORYGET:
    {
        Z30Dir *d = z30_dir(Z30_REF(DIRECTORY));
        const long idx = get_register(sarg1) / 10000, ptr = zasm30_aptr(get_register(sarg2));
        const bool has = d && idx >= 0 && idx < (long)d->names.size();
        if(d)
            ArrayH::setArray(ptr, has ? d->names[idx] : string());
        set_register(sarg1, has ? 10000 : 0);
        return true;
    }
    case Z30C_DIRECTORYRELOAD:
    {
        if(Z30Dir *d = z30_dir(Z30_REF(DIRECTORY)))
            z30_dir_load(*d);
        return true;
    }
    case Z30C_DIRECTORYFREE:
    {
        if(z30_counted())
            return true;

        if(Z30Dir *d = z30_dir(Z30_REF(DIRECTORY)))
        {
            z30_dir_release(d);
        }
        return true;
    }

    default:
        return false;
    }
}

#endif
