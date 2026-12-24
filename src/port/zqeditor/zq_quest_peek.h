// What a quest's file says about itself, read from the file alone: the open quest and everything ZQuest holds
// stay as they are (zq_quest_peek.cpp).

#ifndef ZQ_QUEST_PEEK_H
#define ZQ_QUEST_PEEK_H

#include <stdint.h>
#include <string>
#include <vector>

struct ZqQuestHead
{
    std::string title, author;      // UTF-8, without line breaks and double spaces
    std::string version;            // the ZC it was made in, as File > New lists it
    uint64_t version_key;           // sorts by that version (and, from 2.55 on, its build date)

    ZqQuestHead() : version_key(0) {}
};

bool zq_peek_head(const char *path, ZqQuestHead &out);

// The quest's first icon, which the player shows beside a saved game: 256 pixels, red in the low byte, 0 where
// it is transparent. Empty when the quest has none (or is older than 1.93).
bool zq_peek_icon(const char *path, std::vector<unsigned> &out);

#endif
