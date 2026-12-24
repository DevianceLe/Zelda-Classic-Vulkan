// The quests opened lately, and 3.0's window to pick a quest from (zq_quest_browser.cpp).

#ifndef ZQ_QUEST_BROWSER_H
#define ZQ_QUEST_BROWSER_H

typedef struct MENU MENU;

// File > Recent of 2.55's and 3.0's menus: the ten quests opened last ([recent] in zquest.cfg, as upstream's).
extern MENU zq_recent_menu[];
void zq_recent_load();                      // at the start, once the settings can be read
void zq_recent_note(const char *path);      // a quest was opened or saved under this name

// Whether the shown interface has the browser: 2.55.17 and later, 3.0 from September 2026 on.
bool zq_has_quest_browser();

// The browser. True once a quest is open, or a new one was made; false when it was closed. The question about
// unsaved changes comes before it.
bool zq_quest_browser();

// zq_files.cpp
int zq_open_quest(const char *path);        // load_quest's answer, after its message
bool zq_new_quest();                        // the list of builds; false: cancelled
bool zq_pick_quest_file();                  // the file window; the name is in temppath

#endif
