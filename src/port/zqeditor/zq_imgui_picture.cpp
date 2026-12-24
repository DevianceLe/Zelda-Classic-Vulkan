// A Dear ImGui drawing as a picture file (zq_imgui_picture.h): its triangles filled here as a graphics card
// would (textures smoothed, colours blended, no pixel twice where triangles meet), and a PNG writer for
// pictures with large even areas.

#include "precompiled.h" //always first

#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

#include "zq_imgui_picture.h"

#include <imgui.h>

namespace
{

struct Texel
{
    float r, g, b, a;
};

struct Sampler
{
    const ImTextureData *t;

    void at(int x, int y, float k, Texel &o) const
    {
        x = x < 0 ? 0 : x >= t->Width ? t->Width - 1 : x;
        y = y < 0 ? 0 : y >= t->Height ? t->Height - 1 : y;
        const unsigned char *p = t->Pixels + ((size_t)y * t->Width + x) * t->BytesPerPixel;

        if(t->BytesPerPixel == 1)
        {
            o.r += k;
            o.g += k;
            o.b += k;
            o.a += k * (p[0] / 255.0f);
            return;
        }

        o.r += k * (p[0] / 255.0f);
        o.g += k * (p[1] / 255.0f);
        o.b += k * (p[2] / 255.0f);
        o.a += k * (p[3] / 255.0f);
    }

    Texel get(float u, float v) const
    {
        Texel o = { 1, 1, 1, 1 };

        if(!t || !t->Pixels)
            return o;

        const float x = u * t->Width - 0.5f, y = v * t->Height - 0.5f, fx = floorf(x), fy = floorf(y), kx = x - fx, ky = y - fy;
        o.r = o.g = o.b = o.a = 0;
        at((int)fx, (int)fy, (1 - kx) * (1 - ky), o);
        at((int)fx + 1, (int)fy, kx * (1 - ky), o);
        at((int)fx, (int)fy + 1, (1 - kx) * ky, o);
        at((int)fx + 1, (int)fy + 1, kx * ky, o);
        return o;
    }
};

// Corners in 1/256 pixels, so that two triangles agree exactly on the side they share.
struct Corner
{
    int64_t x, y;
};

int64_t side(const Corner &a, const Corner &b, int64_t x, int64_t y)
{
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

// A pixel right on a side belongs to the triangle it is the top or left side of.
bool takes_side(const Corner &a, const Corner &b)
{
    return a.y == b.y ? b.x > a.x : b.y < a.y;
}

void triangle(const ImDrawVert *v[3], const Sampler &tex, const ImVec4 &clip, int w, int h, std::vector<unsigned> &out)
{
    Corner c[3];

    for(int i = 0; i < 3; ++i)
    {
        c[i].x = (int64_t)floor(v[i]->pos.x * 256.0 + 0.5);
        c[i].y = (int64_t)floor(v[i]->pos.y * 256.0 + 0.5);
    }

    int64_t area = side(c[0], c[1], c[2].x, c[2].y);

    if(!area)
        return;

    if(area < 0)
    {
        std::swap(c[1], c[2]);
        std::swap(v[1], v[2]);
        area = -area;
    }

    const double x0 = floor((std::min)(v[0]->pos.x, (std::min)(v[1]->pos.x, v[2]->pos.x))), x1 = ceil((std::max)(v[0]->pos.x, (std::max)(v[1]->pos.x, v[2]->pos.x)));
    const double y0 = floor((std::min)(v[0]->pos.y, (std::min)(v[1]->pos.y, v[2]->pos.y))), y1 = ceil((std::max)(v[0]->pos.y, (std::max)(v[1]->pos.y, v[2]->pos.y)));
    const int left = (int)(std::max)((std::max)(x0, 0.0), (double)floorf(clip.x)), right = (int)(std::min)((std::min)(x1, (double)w), (double)ceilf(clip.z));
    const int top = (int)(std::max)((std::max)(y0, 0.0), (double)floorf(clip.y)), bottom = (int)(std::min)((std::min)(y1, (double)h), (double)ceilf(clip.w));
    const bool own[3] = { takes_side(c[1], c[2]), takes_side(c[2], c[0]), takes_side(c[0], c[1]) };
    const bool even = v[0]->col == v[1]->col && v[1]->col == v[2]->col;

    for(int y = top; y < bottom; ++y)
        for(int x = left; x < right; ++x)
        {
            const int64_t px = (int64_t)x * 256 + 128, py = (int64_t)y * 256 + 128;
            const int64_t e[3] = { side(c[1], c[2], px, py), side(c[2], c[0], px, py), side(c[0], c[1], px, py) };

            if(e[0] < 0 || e[1] < 0 || e[2] < 0 || (!e[0] && !own[0]) || (!e[1] && !own[1]) || (!e[2] && !own[2]))
                continue;

            const float k0 = (float)((double)e[0] / area), k1 = (float)((double)e[1] / area), k2 = 1.0f - k0 - k1;
            const Texel t = tex.get(k0 * v[0]->uv.x + k1 * v[1]->uv.x + k2 * v[2]->uv.x, k0 * v[0]->uv.y + k1 * v[1]->uv.y + k2 * v[2]->uv.y);
            float col[4];

            for(int i = 0; i < 4; ++i)
            {
                const int s = i * 8;
                col[i] = even ? (v[0]->col >> s & 255) / 255.0f :
                         (k0 * (v[0]->col >> s & 255) + k1 * (v[1]->col >> s & 255) + k2 * (v[2]->col >> s & 255)) / 255.0f;
            }

            const float a = col[3] * t.a, src[3] = { col[0] * t.r, col[1] * t.g, col[2] * t.b };

            if(a <= 0)
                continue;

            unsigned &d = out[(size_t)y * w + x];
            unsigned n = 0xFF000000u;

            for(int i = 0; i < 3; ++i)
            {
                const float m = src[i] * 255.0f * a + (d >> (i * 8) & 255) * (1 - a);
                n |= (unsigned)(m < 0 ? 0 : m > 255 ? 255 : (int)(m + 0.5f)) << (i * 8);
            }

            d = n;
        }
}

// ---- the file -----------------------------------------------------------------------------------

typedef std::vector<unsigned char> Bytes;

void put32(Bytes &o, uint32_t v)
{
    for(int s = 24; s >= 0; s -= 8)
        o.push_back((unsigned char)(v >> s));
}

void chunk(Bytes &o, const char *type, const Bytes &data)
{
    put32(o, (uint32_t)data.size());
    const size_t from = o.size();
    o.insert(o.end(), type, type + 4);
    o.insert(o.end(), data.begin(), data.end());
    uint32_t crc = 0xFFFFFFFFu;

    for(size_t i = from; i < o.size(); ++i)
    {
        crc ^= o[i];

        for(int k = 0; k < 8; ++k)
            crc = crc & 1 ? 0xEDB88320u ^ (crc >> 1) : crc >> 1;
    }

    put32(o, ~crc);
}

// A deflate stream of one block with the format's own fixed codes.
struct Packer
{
    Bytes &o;
    uint32_t bits;
    int held;

    explicit Packer(Bytes &out) : o(out), bits(0), held(0) {}

    void put(uint32_t v, int n)
    {
        bits |= v << held;
        held += n;

        while(held >= 8)
        {
            o.push_back((unsigned char)bits);
            bits >>= 8;
            held -= 8;
        }
    }

    void code(uint32_t v, int n)        // (these go in with their high bit first)
    {
        uint32_t r = 0;

        for(int i = 0; i < n; ++i)
            r |= (v >> i & 1) << (n - 1 - i);

        put(r, n);
    }

    void symbol(int s)
    {
        if(s < 144) code(0x30 + s, 8);
        else if(s < 256) code(0x190 + s - 144, 9);
        else if(s < 280) code(s - 256, 7);
        else code(0xC0 + s - 280, 8);
    }

    // The same 'length' bytes (3 to 258) as 'back' bytes before.
    void again(int length, int back)
    {
        int s = 257, base = 3, extra = 0;

        if(length == 258)
            s = 285;
        else
            for(int k = 0; length >= base + (1 << extra); ++k)
            {
                base += 1 << extra;
                ++s;
                extra = k + 1 < 8 ? 0 : (k + 1 - 4) / 4;
            }

        symbol(s);

        if(length != 258 && extra)
            put(length - base, extra);

        int d = 0, from = 1, more = 0;

        while(back >= from + (1 << more))
        {
            from += 1 << more;
            ++d;
            more = d < 4 ? 0 : d / 2 - 1;
        }

        code(d, 5);

        if(more)
            put(back - from, more);
    }

    void end()
    {
        symbol(256);

        if(held > 0)
            o.push_back((unsigned char)bits);
    }
};

} // namespace

void zq_draw_list_picture(const ImDrawList &list, int w, int h, unsigned background, std::vector<unsigned> &out)
{
    out.assign((size_t)w * h, background | 0xFF000000u);

    for(int i = 0; i < list.CmdBuffer.Size; ++i)
    {
        const ImDrawCmd &cmd = list.CmdBuffer[i];

        if(cmd.UserCallback)
            continue;

        Sampler tex = { cmd.TexRef._TexData };

        for(unsigned k = 0; k + 2 < cmd.ElemCount; k += 3)
        {
            const ImDrawVert *v[3];

            for(int j = 0; j < 3; ++j)
                v[j] = &list.VtxBuffer[cmd.VtxOffset + list.IdxBuffer[cmd.IdxOffset + k + j]];

            triangle(v, tex, cmd.ClipRect, w, h, out);
        }
    }
}

bool zq_save_png(const std::string &path, int w, int h, const std::vector<unsigned> &px, std::string &why)
{
    const size_t row = (size_t)w * 3 + 1;
    Bytes raw, z, out, head;
    raw.reserve(row * h);

    for(int y = 0; y < h; ++y)
    {
        raw.push_back(0);

        for(int x = 0; x < w; ++x)
        {
            const unsigned c = px[(size_t)y * w + x];
            raw.push_back((unsigned char)c);
            raw.push_back((unsigned char)(c >> 8));
            raw.push_back((unsigned char)(c >> 16));
        }
    }

    z.push_back(0x78);
    z.push_back(0x01);
    Packer p(z);
    p.put(1, 1);
    p.put(1, 2);

    for(size_t i = 0; i < raw.size();)
    {
        // as the pixel before, or as the row above
        size_t best = 0, back = 0;
        const size_t backs[2] = { 3, row }, most = std::min<size_t>(258, raw.size() - i);

        for(int k = 0; k < 2; ++k)
        {
            if(backs[k] > i || backs[k] > 32768)
                continue;

            size_t n = 0;

            while(n < most && raw[i + n] == raw[i + n - backs[k]])
                ++n;

            if(n > best)
            {
                best = n;
                back = backs[k];
            }
        }

        if(best >= 4)
        {
            p.again((int)best, (int)back);
            i += best;
        }
        else
            p.symbol(raw[i++]);
    }

    p.end();
    uint32_t a = 1, b = 0;

    for(size_t i = 0; i < raw.size(); ++i)
    {
        a = (a + raw[i]) % 65521;
        b = (b + a) % 65521;
    }

    put32(z, b << 16 | a);
    static const unsigned char sig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    out.insert(out.end(), sig, sig + 8);
    put32(head, w);
    put32(head, h);
    head.push_back(8);      // 8 bits each of red, green and blue
    head.push_back(2);
    head.insert(head.end(), 3, 0);
    chunk(out, "IHDR", head);
    chunk(out, "IDAT", z);
    chunk(out, "IEND", Bytes());

    FILE *f = fopen(path.c_str(), "wb");

    if(!f)
    {
        why = "The file can't be written: " + std::string(strerror(errno)) + ".";
        return false;
    }

    const bool ok = fwrite(&out[0], 1, out.size(), f) == out.size();

    if(fclose(f) != 0 || !ok)
    {
        why = "The file couldn't be written whole. Is the disk full?";
        return false;
    }

    return true;
}
