// The saved games' backups (save_backups.cpp).
#ifndef SAVE_BACKUPS_H
#define SAVE_BACKUPS_H

void save_backups_add(const char *file);        // the file as it is now, before a new one takes its place
void save_backups_prune(const char *file);      // the oldest past the setting, once the new one is there

#endif
