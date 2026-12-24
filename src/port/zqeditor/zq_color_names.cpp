// The names of colors (zq_color_names.h).
//
// Written for the port (behavior from upstream ZQuest Classic 2.55/3.0, GPL; no jwin or Allegro code).

#include "precompiled.h" //always first

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "zdefs.h"
#include "zquest.h"
#include "tiles.h"
#include "zq_q255.h"            // zq_tile_limit()
#include "zq_color_names.h"

namespace
{
struct Named { int rgb; const char *name; };

const Named kNames[] =
{
#include "zq_color_names_data.h"
};

typedef std::map<std::string, int> Counts;

std::string name_of(int r, int g, int b)
{
    static std::map<int, std::string> known;
    const int rgb = (r << 16) | (g << 8) | b;
    const std::map<int, std::string>::iterator it = known.find(rgb);

    if(it != known.end())
        return it->second;

    int best = 1 << 30;
    const char *name = "";

    for(size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); ++i)
    {
        const int dr = r - (kNames[i].rgb >> 16), dg = g - (kNames[i].rgb >> 8 & 63), db = b - (kNames[i].rgb & 63);
        const int off = dr * dr + dg * dg + db * db;

        if(off < best)
        {
            best = off;
            name = kNames[i].name;
        }
    }

    std::string s = name;
    int marks = 0;

    for(int far_off = 10; far_off * far_off < best && marks < 8; far_off += 5)
        ++marks;

    if(marks)
        s += " " + std::string(marks, '?');

    known[rgb] = s;
    return s;
}

void count(const unsigned char *pixels, int offset, bool eight_bit, Counts &res)
{
    int n[256] = { 0 };

    for(int i = 0; i < 256; ++i)
        ++n[pixels[i]];

    for(int i = 0; i < 256; ++i)
        if(n[i])
            res[zq_color_name((offset + i) & 255, eight_bit)] += n[i];
}

bool more(const std::pair<std::string, int> &a, const std::pair<std::string, int> &b)
{
    return a.second > b.second;
}

std::string lines(const Counts &res)
{
    std::vector<std::pair<std::string, int> > v(res.begin(), res.end());
    std::stable_sort(v.begin(), v.end(), more);
    std::string s;

    for(size_t i = 0; i < v.size(); ++i)
        s += (i ? "\n" : "") + v[i].first + ": " + std::to_string(v[i].second);

    return s;
}

} // namespace

std::string zq_color_name(int index, bool eight_bit)
{
    const RGB &c = RAMpal[index & 255];
    std::string s = name_of(c.r & 63, c.g & 63, c.b & 63);

    if(!(eight_bit ? index : index & 15))
        s += " (Trans)";

    return s;
}

std::string zq_pixels_color_names(const unsigned char *pixels, int offset, bool eight_bit)
{
    Counts res;
    count(pixels, offset, eight_bit, res);
    return lines(res);
}

std::string zq_combo_color_names(int combo, int cset)
{
    const newcombo &c = combobuf[combo];
    Counts res;
    int t = (int)c.tile;

    for(int k = 0; k < (c.frames > 1 ? c.frames : 1); ++k)
    {
        if(t < 0 || t >= zq_tile_limit())
            break;

        const bool eight_bit = newtilebuf[t].format > tf4Bit;
        unpack_tile(newtilebuf, t, 0, true);
        count(unpackbuf, eight_bit ? 0 : CSET(cset), eight_bit, res);

        const int row = t / TILES_PER_ROW;
        t += 1 + c.skipanim;

        if(t / TILES_PER_ROW != row)
            t += c.skipanimy * TILES_PER_ROW;
    }

    return lines(res);
}
