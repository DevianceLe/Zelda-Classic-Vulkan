// The doors of a screen in 2.55 and 3.0 quests and 3.0's interface, after 3.0's window (zq/dialog/door_sel.cpp): the four
// sides and the door set at once, shown on the map as they are picked, with "(None)" for no dungeon door at all.
//
// Written for the port (behavior from upstream ZQuest Classic, GPL; no jwin or Allegro code).

#ifndef ZQ_DOOR_WINDOW_H
#define ZQ_DOOR_WINDOW_H

// false: 2.53's dialog is to be shown (a 2.53 quest in an older interface, or no window could open).
bool zq_door_window();

// zqw_maps.cpp: a side's door as a newer quest saves it (16: none, which ZQuest's own screen holds as a wall), or -1 where
// there is no place for it. door >= 0 sets it, after ZQuest's screen has it.
int zq255_screen_door(int index, int side, int door);

#endif
