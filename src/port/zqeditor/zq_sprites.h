// Weapon sprites past 2.53's 256 (zq_sprites.cpp): a 2.55 or 3.0 quest may have up to 8192. Their data is in
// wpnsbuf as the others' is, their names are here.

#ifndef ZQ_SPRITES_H
#define ZQ_SPRITES_H

#include <string>

// How many the open quest has: 256, or in a newer quest up to its last one with anything in it.
int zq_sprite_count();
// How many it can have.
int zq_sprite_limit();

std::string zq_sprite_name(int i);
void zq_set_sprite_name(int i, const std::string &name);    // (63 characters of it are kept, as 2.53 does)
std::string zq_default_sprite_name(int i);                  // what an unused one is called

// None past 256, as in a 2.53 quest.
void zq_forget_more_sprites();

#endif
