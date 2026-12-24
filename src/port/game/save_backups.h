// The saved games' backups (save_backups.cpp).
#ifndef SAVE_BACKUPS_H
#define SAVE_BACKUPS_H

void save_backups_add(const char *file);        // the file as it is now, before a new one takes its place
bool save_copy_file(const char *from, const char *to);
bool save_make_folder(const char *folder);      // true when it is there (now or before) and can be written to
void save_backups_prune(const char *file);      // the oldest past the setting, once the new one is there

#endif
