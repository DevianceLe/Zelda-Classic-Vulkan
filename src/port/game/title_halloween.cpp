// title_halloween.cpp - the ZQuest Classic title screen at Halloween, as 3.0 has it: on October 31st the
// sky turns burnt orange over a moonlit graveyard, keese flit about, and lightning strikes now and then.
// Settings > More Options... shows it on any other day, or never.
//
// Adapted from upstream ZQuest Classic 3.0 (zc/title_halloween.cpp, GPL) for the port's title screen.

#include "precompiled.h" //always first

#include <math.h>
#include <time.h>
#include <algorithm>
#include <string>
#include <vector>

#include "zc_alleg.h"
#include "zdefs.h"
#include "zelda.h"
#include "zc_sys.h"
#include "sfx.h"
#include "player_options.h"
#include "title_halloween.h"

extern byte epilepsyFlashReduction;
int q30_sfx_voice(int index);

namespace
{

enum { hcSky0, hcSky1, hcSky2, hcSky3, hcMoon, hcCrater, hcShadow, hcGlow, hcBolt, hcBoltHalo, hcCount };

static_assert((int)hcCount == (int)TITLE_SCENE_COLOURS, "a palette entry for each colour");

const double PI_ = 3.14159265358979323846;

const unsigned char halloween_colors[hcCount][3] =
{
    {0x3a, 0x12, 0x08}, // sky, top
    {0x7a, 0x2a, 0x06},
    {0xb8, 0x48, 0x08}, // burnt orange
    {0xd8, 0x66, 0x10}, // sky, horizon
    {0xf6, 0xe6, 0xb0}, // moon
    {0xd6, 0xbe, 0x80}, // moon craters
    {0x16, 0x0a, 0x14}, // silhouettes
    {0xff, 0xcc, 0x30}, // eyes, jack-o'-lantern glow
    {0xff, 0xff, 0xff}, // lightning bolt
    {0xc8, 0xb4, 0xff}  // lightning bolt's glow
};

// What the sky lights up to when lightning strikes.
const unsigned char halloween_flash_color[3] = {0x9c, 0x7c, 0xbc};

// '#' is silhouette, 'o' is glow.
const char* const keese_frames[3][8] = {
    {
        "#..............#",
        "##............##",
        "###...#..#...###",
        ".####.####.####.",
        "..####o##o####..",
        "...##########...",
        ".....######.....",
        "......#..#......",
    },
    {
        "................",
        "................",
        "......#..#......",
        "......####......",
        "######o##o######",
        ".##############.",
        "..###.####.###..",
        "......#..#......",
    },
    {
        "................",
        "......#..#......",
        ".....######.....",
        "....##o##o##....",
        "..############..",
        ".#####.##.#####.",
        "###....##....###",
        "##............##",
    },
};

const char* const pumpkin_sprite[] = {
    "....##.....",
    ".#########.",
    "###########",
    "##o#####o##",
    "#ooo###ooo#",
    "#####o#####",
    "#o#######o#",
    "##ooooooo##",
    "###o#o#o###",
    ".#########.",
};

// Brightness of the flash on each frame of a strike: a flicker, then a fade.
const double strike_intensity[] = {1.0, 0.6, 0.15, 0.9, 0.75, 0.55, 0.4, 0.28, 0.18, 0.1, 0.04};
const int STRIKE_FRAMES = sizeof(strike_intensity) / sizeof(strike_intensity[0]);

double angle_diff(double a, double b)
{
    return atan2(sin(a - b), cos(a - b));
}

} // namespace

class TitleScene
{
public:
    TitleScene(int w_, int h_, int first_)
        : w(w_), h(h_), first(first_), rng((unsigned)time(NULL) * 2654435761u | 1u), strike_timer(0), strike_frame(-1), glow_timer(0), glow(1)
    {
        for(int i = 0; i < 10; i++)
        {
            // Half swoop in from each side.
            const bool from_right = i % 2 != 0;
            Keese k;
            k.x = from_right ? w + 16 + uniform(0, 100) : -32 - uniform(0, 100);
            k.y = uniform(8, h * 0.6);
            k.heading = (from_right ? PI_ : 0) + uniform(-0.4, 0.4);
            k.speed = k.target_speed = uniform(1.0, 1.6);
            k.turn_timer = (int)uniform(20, 60);
            k.flap = uniform(0, 4);
            keese.push_back(k);
        }

        // Tree.
        grow_branch(20, ground_y(20) + 1, PI_ / 2 + 0.05, 30, 5);

        // Counted from the end of the logo's intro, so the first strike follows soon after it.
        strike_timer = (int)uniform(20, 60);
    }

    void update(RGB *pal, bool intro)
    {
        for(size_t i = 0; i < keese.size(); i++)
        {
            Keese &k = keese[i];

            // Flutter about like keese do: every so often, veer off and change speed.
            if(--k.turn_timer <= 0)
            {
                k.heading += uniform(-1.6, 1.6);
                k.target_speed = uniform(0.4, 1.9);
                k.turn_timer = (int)uniform(15, 60);
            }

            // Wander too far and swing back toward the middle of the sky.
            if(k.x < 8 || k.x > w - 24 || k.y < 4 || k.y > h - 64)
                k.heading += angle_diff(atan2(h * 0.4 - k.y, w / 2.0 - k.x), k.heading) * 0.08;

            k.speed += (k.target_speed - k.speed) * 0.05;
            k.x += cos(k.heading) * k.speed;
            k.y += sin(k.heading) * k.speed;
            k.flap += 0.12 + k.speed * 0.1;
        }

        if(strike_frame >= 0 && ++strike_frame >= STRIKE_FRAMES)
            strike_frame = -1;

        // No lightning until the logo's intro is over.
        if(!intro && --strike_timer <= 0)
        {
            if(!epilepsyFlashReduction)
            {
                strike();
                strike_frame = 0;
            }

            // Sometimes a second strike follows right on the first's heels.
            strike_timer = uniform(0, 1) < 0.3 ? (int)uniform(20, 40) : (int)uniform(150, 420);
        }

        if(--glow_timer <= 0)
        {
            glow = 0.75 + 0.0625 * (int)uniform(0, 5);
            glow_timer = 4;
        }

        const double flash = strike_frame >= 0 ? strike_intensity[strike_frame] : 0;

        for(int i = 0; i < hcCount; i++)
        {
            double c[3];

            for(int j = 0; j < 3; j++)
            {
                c[j] = halloween_colors[i][j];

                if(i <= hcSky3)
                    c[j] += (halloween_flash_color[j] - c[j]) * flash;
                else if(i == hcGlow)
                    c[j] *= glow;
            }

            RGB &p = pal[first + i];
            p.r = (unsigned char)((int)c[0] >> 2);
            p.g = (unsigned char)((int)c[1] >> 2);
            p.b = (unsigned char)((int)c[2] >> 2);
        }
    }

    void draw(BITMAP *dest) const
    {
        // The sky: solid bands, with ordered dithering where they meet.
        static const int bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

        for(int y = 0; y < dest->h; y++)
        {
            const double t = (double)y / h * 3;
            const int band = (std::min)(2, (int)t);
            const int threshold = (int)((std::max)(0.0, (std::min)(1.0, (t - band - 0.25) * 2)) * 16);

            for(int x = 0; x < dest->w; x++)
                dest->line[y][x] = (unsigned char)col(hcSky0 + band + (bayer[y & 3][x & 3] < threshold));
        }

        const int moon_x = w - 48, moon_y = 44;
        circlefill(dest, moon_x, moon_y, 20, col(hcMoon));
        circlefill(dest, moon_x - 6, moon_y - 4, 4, col(hcCrater));
        circlefill(dest, moon_x + 7, moon_y + 5, 3, col(hcCrater));
        circlefill(dest, moon_x - 2, moon_y + 10, 2, col(hcCrater));

        if(strike_frame >= 0 && strike_intensity[strike_frame] >= 0.5)
        {
            static const int halo[4][2] = {{-1, 0}, {2, 0}, {0, -1}, {1, 1}};

            for(size_t i = 0; i < bolt.size(); i++)
                for(int j = 0; j < 4; j++)
                    line(dest, bolt[i].x1 + halo[j][0], bolt[i].y1 + halo[j][1], bolt[i].x2 + halo[j][0], bolt[i].y2 + halo[j][1], col(hcBoltHalo));

            for(size_t i = 0; i < bolt.size(); i++)
            {
                const Segment &s = bolt[i];
                line(dest, s.x1, s.y1, s.x2, s.y2, col(hcBolt));

                if(s.thick)
                    line(dest, s.x1 + 1, s.y1, s.x2 + 1, s.y2, col(hcBolt));
            }
        }

        for(size_t i = 0; i < tree.size(); i++)
            for(int t = 0; t < tree[i].thick; t++)
                line(dest, tree[i].x1 + t, tree[i].y1, tree[i].x2 + t, tree[i].y2, col(hcShadow));

        for(int x = 0; x < w; x++)
            vline(dest, x, ground_y(x), h - 1, col(hcShadow));

        // Tombstones, and a cross.
        static const int stones[3] = {46, 74, 198};

        for(int i = 0; i < 3; i++)
        {
            const int x = stones[i], gy = ground_y(x + 4);
            rectfill(dest, x, gy - 9, x + 8, gy + 1, col(hcShadow));
            circlefill(dest, x + 4, gy - 9, 4, col(hcShadow));
        }

        const int cross_x = 228, cross_gy = ground_y(cross_x);
        rectfill(dest, cross_x, cross_gy - 15, cross_x + 1, cross_gy, col(hcShadow));
        rectfill(dest, cross_x - 3, cross_gy - 12, cross_x + 4, cross_gy - 11, col(hcShadow));

        static const int pumpkins[2] = {96, 170};

        for(int i = 0; i < 2; i++)
            sprite_map(dest, pumpkin_sprite, sizeof(pumpkin_sprite) / sizeof(pumpkin_sprite[0]), pumpkins[i], ground_y(pumpkins[i] + 5) - 8);

        for(size_t i = 0; i < keese.size(); i++)
        {
            // Up, level, down, level.
            static const int flap_cycle[4] = {0, 1, 2, 1};
            sprite_map(dest, keese_frames[flap_cycle[(int)keese[i].flap % 4]], 8, (int)keese[i].x, (int)keese[i].y);
        }
    }

private:
    struct Keese
    {
        double x, y, heading, speed, target_speed, flap;
        int turn_timer;
    };

    struct Segment
    {
        int x1, y1, x2, y2, thick;
    };

    int w, h, first;
    unsigned rng;                   // (its own: the game's random numbers stay as they are)
    std::vector<Keese> keese;
    std::vector<Segment> tree, bolt;
    int strike_timer, strike_frame, glow_timer;
    double glow;

    int col(int i) const
    {
        return first + i;
    }

    double uniform(double lo, double hi)
    {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return lo + (hi - lo) * (rng >> 8) / 16777216.0;
    }

    int ground_y(int x) const
    {
        // High enough that "PRESS ANYTHING TO START" sits on the ground, below the graves.
        return (int)(h - 26 + 3 * sin(x * 0.035) + 2 * sin(x * 0.09 + 1.3));
    }

    void sprite_map(BITMAP *dest, const char *const *rows, int num_rows, int x, int y) const
    {
        for(int r = 0; r < num_rows; r++)
            for(int c = 0; rows[r][c]; c++)
            {
                if(rows[r][c] == '#')
                    putpixel(dest, x + c, y + r, col(hcShadow));
                else if(rows[r][c] == 'o')
                    putpixel(dest, x + c, y + r, col(hcGlow));
            }
    }

    static Segment segment(double x1, double y1, double x2, double y2, int thick)
    {
        const Segment s = { (int)x1, (int)y1, (int)x2, (int)y2, thick };
        return s;
    }

    void grow_branch(double x, double y, double angle, double len, int depth)
    {
        const double x2 = x + cos(angle) * len, y2 = y - sin(angle) * len;
        tree.push_back(segment(x, y, x2, y2, (std::max)(1, depth - 1)));

        if(depth == 1)
            return;

        // (one after the other: the order the numbers are drawn in)
        const double a1 = uniform(0.3, 0.7), l1 = uniform(0.6, 0.75);
        grow_branch(x2, y2, angle + a1, len * l1, depth - 1);
        const double a2 = uniform(0.3, 0.7), l2 = uniform(0.6, 0.75);
        grow_branch(x2, y2, angle - a2, len * l2, depth - 1);
    }

    // A jagged bolt from the top of the sky down to the ground, with a fork or two.
    void strike()
    {
        bolt.clear();
        // Clear of the moon.
        double x = uniform(30, w - 90), y = 0;
        // The bomb's sound at 40 % is the thunder.
        sfx(WAV_BOMB, (int)(x * 255 / w), false, true);
        const int voice = q30_sfx_voice(WAV_BOMB);

        if(voice >= 0)
            voice_set_volume(voice, voice_get_volume(voice) * 2 / 5);

        while(y < ground_y((int)x))
        {
            const double nx = x + uniform(-10, 10);
            const double ny = (std::min)(y + uniform(6, 16), (double)ground_y((int)nx));
            bolt.push_back(segment(x, y, nx, ny, 2));

            if(y > 20 && uniform(0, 1) < 0.25)
            {
                double bx = nx, by = ny;
                const double dir = nx < x ? -1 : 1;

                for(int i = 0, n = (int)uniform(2, 5); i < n; i++)
                {
                    const double bnx = bx + dir * uniform(3, 10);
                    const double bny = by + uniform(4, 10);
                    bolt.push_back(segment(bx, by, bnx, bny, 0));
                    bx = bnx;
                    by = bny;
                }
            }

            // (a bolt that has come to a dip in the ground from a rise beside it is there)
            if(ny <= y)
                break;

            x = nx;
            y = ny;
        }
    }
};

TitleScene *title_scene_create(int w, int h, int first)
{
    bool halloween = zc_player_opt.title_look == TITLE_LOOK_HALLOWEEN;

    if(zc_player_opt.title_look == TITLE_LOOK_SEASONAL)
    {
        const time_t now = time(NULL);
        const tm *t = localtime(&now);
        halloween = t && t->tm_mon == 9 && t->tm_mday == 31;
    }

    return halloween ? new TitleScene(w, h, first) : NULL;
}

void title_scene_free(TitleScene *scene)
{
    delete scene;
}

void title_scene_update(TitleScene *scene, RGB *pal, bool intro)
{
    scene->update(pal, intro);
}

void title_scene_draw(const TitleScene *scene, BITMAP *dest)
{
    scene->draw(dest);
}
