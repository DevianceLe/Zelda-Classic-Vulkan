// The game's random numbers.
//
// 2.53 quests draw from the platform's rand() as before (Microsoft's sequence on every system, see
// zcport/lp64.h), so they stay bit-exact. 2.55 and 3.0 quests draw as upstream ZC 3.0 does (its
// src/base/random.cpp): a std::mt19937 seeded once per game start with the seed srand() gets. Where the game
// calls rand(), they take upstream's zc_oldrand() (mt % 32768); where upstream calls zc_rand() or
// zc_rand(upper, lower), the 32-bit forms below. Upstream keeps a generator of its own for the drunk inputs
// (rolled once a frame) and 256 for scripts' randgen objects; init_game seeds them all with the same value,
// as upstream's replays do (its R steps for indices 0 to 257).
// zc_rng_upstream says which kind the loaded quest uses; init_game sets it once the quest is loaded.
//
// Written from scratch for zcport. MT19937 is written out here (the game sources are C++98); it gives
// std::mt19937's sequence.

#ifndef ZC_RNG_H
#define ZC_RNG_H

#include <stdlib.h>

#ifdef ZC_PORT

struct zc_mt
{
    unsigned int s[624];
    int i;
    int seeded;         // 0: still std::mt19937's default state (seed 5489), made on first use
};

#define ZC_USER_RNGS 256

extern zc_mt zc_rng_main;                       // upstream's default_rng
extern zc_mt zc_rng_drunk;                      // upstream's drunk_rng
extern zc_mt zc_rng_user[ZC_USER_RNGS];         // upstream's script_rnggens
extern bool zc_rng_upstream;                    // the loaded quest is 2.55 or 3.0: the generators above

void zc_mt_seed(zc_mt *m, unsigned int seed);
unsigned int zc_mt_next(zc_mt *m);

// the game's rand(): upstream's zc_oldrand() for 2.55/3.0 quests, the platform's rand() for 2.53 ones.
// The game's calls carry their source line (the macro below) for the draw trace.
int zc_game_rand();
int zc_game_rand_at(const char *file, int line);
// upstream's zc_rand(): the whole 32-bit value (2.55/3.0 quests; rand() for 2.53 ones when m is 0)
int zc_rand32(zc_mt *m = 0);
// upstream's zc_rand(upper, lower): upper and lower included, swapped when lower > upper
int zc_rand_range(int upper, int lower = 0, zc_mt *m = 0);
// a game start's seed: srand() and every upstream generator
void zc_game_srand(unsigned int seed);
// upstream's drunk inputs, rolled once a frame from zc_rng_drunk (zc_sys.cpp; game_loop calls it)
void zc_run_drunk_rng();

// The draw trace, for lining our draws up with upstream's: with ZC_RNG_TRACE=<file> every draw from the main
// generator of a 2.55/3.0 quest is written there as "<frame> <source:line> <kind> <value>" (kind: old for
// zc_oldrand, 32 for zc_rand, r<lo>..<hi> for zc_rand(hi, lo)), seeds as "<frame> seed <value>". The frame is
// the replay's (the -framedump numbering) once the player sets zc_rng_frame.
extern int (*zc_rng_frame)();
#ifndef ZC_RNG_IMPL
#define zc_game_rand() zc_game_rand_at(__FILE__, __LINE__)
#endif

#else   // the Allegro reference build: the platform's rand() everywhere

#define zc_rng_upstream false
inline int zc_game_rand() { return rand(); }
inline int zc_rand32() { return rand(); }
inline int zc_rand_range(int upper, int lower = 0)
{
    if(lower > upper) { int t = lower; lower = upper; upper = t; }
    return rand() % (upper - lower + 1) + lower;
}
inline void zc_game_srand(unsigned int seed) { srand(seed); }

#endif

#endif
