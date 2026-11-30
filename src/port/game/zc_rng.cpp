// The game's random numbers: upstream ZC 3.0's generators for 2.55/3.0 quests (see zc_rng.h).
//
// Written from scratch for zcport (MT19937 after Matsumoto and Nishimura, the parameters of std::mt19937).

#include "zc_rng.h"

zc_mt zc_rng_main;
zc_mt zc_rng_drunk;
zc_mt zc_rng_user[ZC_USER_RNGS];
bool zc_rng_upstream = false;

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

int zc_game_rand()
{
    if(zc_rng_upstream)
        return (int)(zc_mt_next(&zc_rng_main) % 32768u);    // zc_oldrand(): zc_rand(0x7fff, 0)

    return rand();
}

int zc_rand32(zc_mt *m)
{
    if(!m && !zc_rng_upstream)
        return rand();

    return (int)zc_mt_next(m ? m : &zc_rng_main);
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
    return (int)(zc_mt_next(m ? m : &zc_rng_main) % (unsigned int)((upper - lower) + 1)) + lower;
}

void zc_game_srand(unsigned int seed)
{
    srand(seed);
    zc_mt_seed(&zc_rng_main, seed);
    zc_mt_seed(&zc_rng_drunk, seed);

    for(int k = 0; k < ZC_USER_RNGS; ++k)
        zc_mt_seed(&zc_rng_user[k], seed);
}
