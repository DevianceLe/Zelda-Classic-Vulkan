// A quest file's title, author, version and icon, for the quest browser: see zq_quest_peek.h.
//
// Written for the port (no jwin or Allegro code); which tile and colours make the icon follows upstream ZQuest
// Classic 3.0 (quest_browser_data.cpp, GPL).

#include "precompiled.h" //always first

#include <allegro.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "zdefs.h"
#include "zsys.h"
#include "colors.h"
#include "qst.h"
#include "port/game/q255.h"
#include "port/game/quest_version.h"
#include "zq_quest_peek.h"

PACKFILE *open_quest_file(int *open_error, const char *filename, char *deletefilename, bool compressed, bool encrypted,
                          bool show_progress);          // qst.cpp
extern int qst_open_enc_method;
extern bool qst_open_compressed;
extern bool box_quiet;                                  // zsys.cpp
extern char q255_quest_built_with[48];                  // q255_basic.cpp, what the open quest's header said
extern int q255_header_build;
extern int q255_header_version[3];
extern int q255_header_version_ids[8];
extern bool q255_header_nightly;
extern std::string q255_header_version_text;
int q255_read_header(Q255Section &s, byte *map_count, byte *midi_flags);

namespace
{

// The file, unpacked; what ZQuest noted about the open quest's own file is put back.
struct File
{
    PACKFILE *f;
    char temp[1024];

    explicit File(const char *path) : f(NULL)
    {
        const int method = qst_open_enc_method;
        const bool compressed = qst_open_compressed, quiet = box_quiet;
        int error = 0;
        temp[0] = 0;
        box_quiet = true;
        f = open_quest_file(&error, path, temp, true, true, false);
        box_quiet = quiet;
        qst_open_enc_method = method;
        qst_open_compressed = compressed;
    }

    ~File()
    {
        if(f)
            pack_fclose(f);

        if(temp[0])
            delete_file(temp);
    }

private:
    File(const File &);
    File &operator=(const File &);
};

// What the 2.55 header reader notes about the quest it reads, kept while it reads another one.
struct Notes
{
    char built[sizeof(q255_quest_built_with)];
    int build, version[3], ids[8];
    bool nightly;
    std::string text;

    Notes() : build(q255_header_build), nightly(q255_header_nightly), text(q255_header_version_text)
    {
        memcpy(built, q255_quest_built_with, sizeof(built));
        memcpy(version, q255_header_version, sizeof(version));
        memcpy(ids, q255_header_version_ids, sizeof(ids));
    }

    ~Notes()
    {
        memcpy(q255_quest_built_with, built, sizeof(built));
        memcpy(q255_header_version, version, sizeof(version));
        memcpy(q255_header_version_ids, ids, sizeof(ids));
        q255_header_build = build;
        q255_header_nightly = nightly;
        q255_header_version_text = text;
    }
};

struct Head
{
    int zelda_version, build;       // 0x250 and the like
    std::string title, author, version;
    uint64_t key;
    bool sections;                  // from 1.93 on: sections follow
};

bool is_utf8(const std::string &s)
{
    for(size_t i = 0; i < s.size();)
    {
        const byte c = (byte)s[i];
        const size_t n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;

        if(!n || i + n > s.size())
            return false;

        for(size_t k = 1; k < n; ++k)
            if(((byte)s[i + k] & 0xC0) != 0x80)
                return false;

        i += n;
    }

    return true;
}

std::string clean(const byte *text, size_t size)
{
    std::string in, out;

    for(size_t i = 0; i < size && text[i]; ++i)
    {
        if(!isspace(text[i]) && text[i] >= 0x20 && text[i] != 0x7F)
            in += (char)text[i];
        else if(!in.empty() && in[in.size() - 1] != ' ')
            in += ' ';
    }

    while(!in.empty() && in[in.size() - 1] == ' ')
        in.erase(in.size() - 1);

    if(is_utf8(in))
        return in;

    for(size_t i = 0; i < in.size(); ++i)       // Latin-1
    {
        const byte c = (byte)in[i];

        if(c < 0x80)
            out += (char)c;
        else
        {
            out += (char)(0xC0 | (c >> 6));
            out += (char)(0x80 | (c & 63));
        }
    }

    return out;
}

const int TEXT = 65;        // the title's and the author's size in every version

void name_version(Head &h)
{
    h.version = zc_quest_built_with(h.zelda_version, h.build);
    h.key = ((uint64_t)(word)h.zelda_version << 8) | (byte)h.build;
}

bool old_head(PACKFILE *f, Head &h)
{
    // after the first text: a byte, the version, internal, quest number, rules, maps, strings, tiles, midi flags,
    // cheats, 14 bytes, rules, a byte, the quest's own version; then the texts, a byte, the password, minver, build
    byte b[42 + 2 * TEXT + 33 + 10];
    memset(b, 0, sizeof(b));

    if(!pfread(b, 42 + 2 * TEXT + 33, f, true))
        return false;

    h.sections = false;
    h.zelda_version = b[1] | (b[2] << 8);
    h.build = 0;

    if(h.zelda_version < 0x100 || h.zelda_version > 0x192)
        return false;

    if(h.zelda_version >= 0x177 && pfread(b + 42 + 2 * TEXT + 33, 10, f, true))
        h.build = b[42 + 2 * TEXT + 33 + 9];

    h.title = clean(b + 42, TEXT);
    h.author = clean(b + 42 + TEXT, TEXT);
    name_version(h);
    return true;
}

bool new_head(PACKFILE *f, Head &h)
{
    dword id, size;
    word version, cversion;

    if(!p_mgetl(&id, f, true) || !p_igetw(&version, f, true) || !p_igetw(&cversion, f, true) || !p_igetl(&size, f, true))
        return false;

    if(id != ID_HEADER || size < 200 || size > 0x100000)
        return false;

    std::vector<byte> b(size);

    if(!pfread(&b[0], (long)size, f, true))
        return false;

    h.sections = true;
    h.zelda_version = b[0] | (b[1] << 8);
    h.build = b[2];

    if(h.zelda_version < 0x255)
    {
        const size_t at = 3 + (version < 3 ? 32 : 16) + 2 + 1 + 9 + 9;

        if(at + 2 * TEXT > b.size())
            return false;

        h.title = clean(&b[at], TEXT);
        h.author = clean(&b[at + TEXT], TEXT);
        name_version(h);
        return true;
    }

    Notes notes;
    zquestheader header;
    memset(&header, 0, sizeof(header));
    Q255Section s;
    s.data = &b[2];
    s.size = b.size() - 2;
    s.version = version;
    s.keep = true;
    s.header = &header;

    if(q255_read_header(s, NULL, NULL))
        return false;

    const size_t at = 2 + 1 + 16 + 2 + 1 + (version >= 8 ? 32 : 18);

    if(at + 2 * TEXT > b.size())
        return false;

    h.title = clean(&b[at], TEXT);
    h.author = clean(&b[at + TEXT], TEXT);
    h.version = zc_quest_built_with(h.zelda_version, h.build);
    h.key = ((uint64_t)(word)h.zelda_version << 8) | (byte)h.build;

    // The version's numbers, then its build date: every prerelease of 3.0 has the same numbers.
    const size_t date = at + 2 * TEXT + 1 + 1 + 4 + 1 + 14 + 2048 + 1 + 32;

    if(q255_header_version[0] > 0 && date + 6 <= b.size())
    {
        const byte *d = &b[date];
        const uint64_t minutes = ((((uint64_t)(d[0] | (d[1] << 8)) * 12 + d[2]) * 31 + d[3]) * 24 + d[4]) * 60 + d[5];
        h.key = ((uint64_t)1 << 62) | ((uint64_t)(q255_header_version[0] & 0xFF) << 54) |
                ((uint64_t)(q255_header_version[1] & 0xFF) << 46) | ((uint64_t)(q255_header_version[2] & 0xFF) << 38) |
                (minutes & (((uint64_t)1 << 38) - 1));
    }

    return true;
}

bool read_head(PACKFILE *f, Head &h)
{
    char id[sizeof(((zquestheader *)0)->id_str)];

    if(!pfread(id, sizeof(id), f, true))
        return false;

    id[sizeof(id) - 1] = 0;
    return !strcmp(id, QH_IDSTR) ? old_head(f, h) : !strcmp(id, QH_NEWIDSTR) && new_head(f, h);
}

struct Body
{
    int version;                    // -1: not in the file
    std::vector<byte> data;

    Body() : version(-1) {}
    int w(size_t at) const { return at + 2 <= data.size() ? data[at] | (data[at + 1] << 8) : 0; }
    dword l(size_t at) const { return at + 4 <= data.size() ? (dword)w(at) | ((dword)w(at + 2) << 16) : 0; }
};

bool known_section(dword id)
{
    static const dword ids[] =
    {
        ID_RULES, ID_STRINGS, ID_MISC, ID_TILES, ID_COMBOS, ID_CSETS, ID_MAPS, ID_DMAPS, ID_DOORS, ID_ITEMS,
        ID_WEAPONS, ID_COLORS, ID_ICONS, ID_INITDATA, ID_GUYS, ID_MIDIS, ID_CHEATS, ID_COMBOALIASES, ID_LINKSPRITES,
        ID_SUBSCREEN, ID_ITEMDROPSETS, ID_FAVORITES, ID_FFSCRIPT, ID_SFX
    };

    for(size_t i = 0; i < sizeof(ids) / sizeof(*ids); ++i)
        if(ids[i] == id)
            return true;

    return false;
}

// The next section's id. Old versions wrote some sections longer than they said (2.10's miscellaneous data): the
// bytes up to the next id are passed over then, as the quest loader does.
bool next_section(PACKFILE *f, const Head &h, dword &id)
{
    if(!p_mgetl(&id, f, true))
        return false;

    for(int i = 0; h.zelda_version < 0x255 && !known_section(id) && i < 0x10000; ++i)
    {
        byte c;

        if(!p_getc(&c, f, true))
            return false;

        id = (id << 8) | c;
    }

    return true;
}

// the tile's 128 bytes in the tiles section, NULL when it isn't a 4-bit one
const byte *find_tile(const Body &b, const Head &h, dword tile)
{
    const bool newer = h.zelda_version >= 0x255, wide = newer && h.build >= 41;
    const bool format_byte = h.zelda_version > 0x211 || (h.zelda_version == 0x211 && h.build > 4);
    const dword count = wide ? b.l(0) : (dword)b.w(0);
    size_t at = wide ? 4 : 2;

    if(tile >= count)
        return NULL;

    for(dword i = 0; i <= tile; ++i)
    {
        int format = tf4Bit;

        if(format_byte)
        {
            if(at >= b.data.size())
                return NULL;

            format = b.data[at++];

            if(newer && b.version > 2 && format == tfInvalid)       // a blank tile, without bytes
            {
                if(i == tile)
                    return NULL;

                continue;
            }
        }

        const size_t size = format == tf4Bit ? 128 : format == tf16Bit ? 512 : format == tf24Bit ? 768 :
                            format == tf32Bit ? 1024 : 256;

        if(at + size > b.data.size())
            return NULL;

        if(i == tile)
            return format == tf4Bit ? &b.data[at] : NULL;

        at += size;
    }

    return NULL;
}

} // namespace

bool zq_peek_head(const char *path, ZqQuestHead &out)
{
    File file(path);
    Head h;

    if(!file.f || !read_head(file.f, h))
        return false;

    out.title = h.title;
    out.author = h.author;
    out.version = h.version;
    out.version_key = h.key;
    return true;
}

bool zq_peek_icon(const char *path, std::vector<unsigned> &out)
{
    out.clear();
    File file(path);
    Head h;

    if(!file.f || !read_head(file.f, h) || !h.sections)
        return false;

    PACKFILE *f = file.f;
    Body tiles, csets, icons;
    dword id;

    // (the icons' numbers come before both; 2.10 kept none of its own, and shows the usual tile)
    while((tiles.version < 0 || csets.version < 0) && next_section(f, h, id))
    {
        word version, cversion, two;
        dword size, four;

        if(!p_igetw(&version, f, true) || !p_igetw(&cversion, f, true))
            return false;

        // two sections grew a field between the versions and the size
        if((id == ID_RULES && version > 16 && !p_igetl(&four, f, true)) ||
           (id == ID_FFSCRIPT && version >= 18 && !p_igetw(&two, f, true)) ||
           !p_igetl(&size, f, true) || size > 0x20000000)
            return false;

        Body *b = id == ID_TILES ? &tiles : id == ID_CSETS ? &csets : id == ID_ICONS ? &icons : NULL;

        if(!b)
        {
            if(pack_fseek(f, (long)size))
                return false;

            continue;
        }

        b->version = version;
        b->data.resize(size);

        if(size && !pfread(&b->data[0], (long)size, f, true))
            return false;
    }

    if(tiles.version < 0 || csets.version < 0)
        return false;

    const dword tile = icons.version >= 10 ? icons.l(0) : (dword)icons.w(0);
    const byte *px = find_tile(tiles, h, tile ? tile : 28);

    // where the file has the sprites' CSets: from 2.55 on after 17 CSets for each of 512 levels
    const int sprites = csets.version >= 5 ? pdFULL + 17 * 512 : csets.version == 4 ? newerpoSPRITE : newpoSPRITE;
    const size_t pal = (size_t)(tile ? sprites + spICON1 : 6) * 48;

    if(!px || pal + 48 > csets.data.size())
        return false;

    std::vector<unsigned> picture(256, 0);
    bool any = false;

    for(int i = 0; i < 256; ++i)
    {
        const int color = (px[i >> 1] >> ((i & 1) * 4)) & 15;

        if(!color)
            continue;

        unsigned c[3];

        for(int k = 0; k < 3; ++k)
        {
            c[k] = csets.data[pal + color * 3 + k];

            if(csets.version < 6)       // six-bit values
                c[k] = (c[k] & 63) * 255 / 63;
        }

        picture[i] = 0xFF000000u | (c[2] << 16) | (c[1] << 8) | c[0];
        any = true;
    }

    if(any)
        out.swap(picture);

    return any;
}
