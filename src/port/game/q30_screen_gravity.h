// A screen's own gravity in the map section, for the player's reader (q255_maps.cpp) and ZQuest's.
//
// A screen's flags10 holds two maze flags (upstream's fMAZE_CAN_GET_LOST 0x01, fMAZE_LOOPY 0x02) and,
// from map version 42 (3.0 prerelease 244), a gravity flag (fSCREEN_GRAVITY 0x04): with it the
// screen's gravity and terminal velocity follow its notes. Versions 35-41 had 0x03 for that flag, so
// either maze flag wrote the two values and turned the screen's gravity on, as 0 when nobody set it.
// Upstream (9f08ed4dd) tells the two apart as it reads them, by the maze flag and the values.

#ifndef Q30_SCREEN_GRAVITY_H
#define Q30_SCREEN_GRAVITY_H

enum
{
    Q30_MAPS_NEWEST = 42,           // upstream's V_MAPS
    Q30_FLAGS10_MAZE = 0x03,        // fMAZE_CAN_GET_LOST | fMAZE_LOOPY
    Q30_FLAGS10_GRAVITY = 0x04,     // fSCREEN_GRAVITY
    Q30_FLAGS_MAZE = 0x40           // fMAZE, in the screen's first flags
};

// Whether map version v has a screen's gravity and terminal velocity after its notes.
inline bool q30_screen_gravity_stored(int v, int flags10)
{
    return v >= 42 ? (flags10 & Q30_FLAGS10_GRAVITY) != 0 : v >= 35 && (flags10 & Q30_FLAGS10_MAZE) != 0;
}

// The flags10 of a screen read from map version v as version 42 holds it, by upstream's rule; the
// two values (0 when the file has none) go to 0 when the screen has no gravity of its own.
inline int q30_screen_gravity_42(int v, int flags, int flags10, long &gravity, long &terminal_v)
{
    if(v >= 42)
        return flags10;

    const int old_bits = flags10 & Q30_FLAGS10_MAZE;
    const bool maze = (flags & Q30_FLAGS_MAZE) != 0, values = gravity != 0 || terminal_v != 0;
    flags10 &= ~Q30_FLAGS10_GRAVITY;

    if(v >= 35 && old_bits && (maze ? old_bits == Q30_FLAGS10_MAZE && values : old_bits == Q30_FLAGS10_MAZE || values))
        return maze ? flags10 | Q30_FLAGS10_GRAVITY : (flags10 & ~Q30_FLAGS10_MAZE) | Q30_FLAGS10_GRAVITY;

    gravity = terminal_v = 0;
    return flags10;
}

#endif
