// The game's random numbers: upstream ZC 3.0's generators for 2.55/3.0 quests (see zc_rng.h).
//
// Written from scratch for zcport (MT19937 after Matsumoto and Nishimura, the parameters of std::mt19937).

#define ZC_RNG_IMPL       // (no source-line macro for the definitions here)
#include "zc_rng.h"

#include <stdio.h>
#include <string.h>

zc_mt zc_rng_main;
zc_mt zc_rng_drunk;
zc_mt zc_rng_user[ZC_USER_RNGS];
bool zc_rng_upstream = false;
int (*zc_rng_frame)() = NULL;

// ---- the draw trace (ZC_RNG_TRACE) -------------------------------------------------------------------
static FILE *g_trace = NULL;
static int g_trace_state = 0;       // 0: not looked at yet, 1: on, -1: off

static bool trace_on()
{
    if(g_trace_state == 0)
    {
        const char *p = getenv("ZC_RNG_TRACE");
        g_trace = p && *p ? fopen(p, "w") : NULL;
        g_trace_state = g_trace ? 1 : -1;
    }

    return g_trace_state > 0;
}

static void trace(const char *file, int line, const char *kind, int value)
{
    if(!trace_on())
        return;

    const char *base = file ? file : "?";

    for(const char *q = base; file && *q; ++q)
        if(*q == '/' || *q == '\\')
            base = q + 1;

    fprintf(g_trace, "%d %s:%d %s %d\n", zc_rng_frame ? zc_rng_frame() : -1, base, line, kind, value);
    fflush(g_trace);
}

void zc_mt_seed(zc_mt *m, unsigned int seed)
{
    m->s[0] = seed;

    for(int k = 1; k < 624; ++k)
        m->s[k] = 1812433253u * (m->s[k - 1] ^ (m->s[k - 1] >> 30)) + (unsigned int)k;

    m->i = 624;
    m->seeded = 1;
}

unsigned int zc_mt_next(zc_mt *m)
{
    if(!m->seeded)
        zc_mt_seed(m, 5489u);       // a default-constructed std::mt19937

    if(m->i >= 624)
    {
        for(int k = 0; k < 624; ++k)
        {
            const unsigned int y = (m->s[k] & 0x80000000u) | (m->s[(k + 1) % 624] & 0x7fffffffu);
            m->s[k] = m->s[(k + 397) % 624] ^ (y >> 1) ^ ((y & 1u) ? 0x9908b0dfu : 0u);
        }

        m->i = 0;
    }

    unsigned int y = m->s[m->i++];
    y ^= y >> 11;
    y ^= (y << 7) & 0x9d2c5680u;
    y ^= (y << 15) & 0xefc60000u;
    y ^= y >> 18;
    return y;
}

int zc_game_rand_at(const char *file, int line)
{
    if(zc_rng_upstream)
    {
        const int v = (int)(zc_mt_next(&zc_rng_main) % 32768u);    // zc_oldrand(): zc_rand(0x7fff, 0)

        if(g_trace_state >= 0)
            trace(file, line, "old", v);

        return v;
    }

    return rand();
}

int zc_game_rand()
{
    return zc_game_rand_at(NULL, 0);
}

int zc_rand32(zc_mt *m)
{
    if(!m && !zc_rng_upstream)
        return rand();

    const int v = (int)zc_mt_next(m ? m : &zc_rng_main);

    if((!m || m == &zc_rng_main) && g_trace_state >= 0)     // (the main generator, named or not)
        trace(NULL, 0, "32", v);

    return v;
}

int zc_rand_range(int upper, int lower, zc_mt *m)
{
    if(!m && !zc_rng_upstream)
    {
        if(lower > upper) { int t = lower; lower = upper; upper = t; }
        return rand() % (upper - lower + 1) + lower;
    }

    if(lower > upper)
    {
        int t = lower;
        lower = upper;
        upper = t;
    }

    // as upstream: signed(unsigned(zc_rand(rng)) % unsigned((upper - lower) + 1)) + lower
    const int v = (int)(zc_mt_next(m ? m : &zc_rng_main) % (unsigned int)((upper - lower) + 1)) + lower;

    if((!m || m == &zc_rng_main) && g_trace_state >= 0)     // (the main generator, named or not)
    {
        char k[48];
        snprintf(k, sizeof(k), "r%d..%d", lower, upper);
        trace(NULL, 0, k, v);
    }

    return v;
}

void zc_game_srand(unsigned int seed)
{
    srand(seed);
    zc_mt_seed(&zc_rng_main, seed);

    if(g_trace_state >= 0)
        trace("seed", 0, "seed", (int)seed);
    zc_mt_seed(&zc_rng_drunk, seed);

    for(int k = 0; k < ZC_USER_RNGS; ++k)
        zc_mt_seed(&zc_rng_user[k], seed);
}
