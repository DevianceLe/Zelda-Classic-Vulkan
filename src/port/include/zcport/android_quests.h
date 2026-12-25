/*
 * zplayer on Android: quests the user adds from the device (file picker,
 * "Open with", "Share"). The app reads only its own folder, so the Java side
 * (android/.../QuestImport.java) copies them into the game folder's "quests";
 * this is what the player sees of it. Implemented in
 * src/port/entry/android_quests.cpp; Android only.
 */

#ifndef ZCPORT_ANDROID_QUESTS_H
#define ZCPORT_ANDROID_QUESTS_H

#if defined(__ANDROID__)

#define ZCPORT_ANDROID_QUEST_DIR "quests"

/* Shows Android's file picker (any thread); false if it can't be asked for. */
bool zcport_android_pick_quests();

/* The quest added since the last call, relative to the game folder ("quests/x.qst");
 * false = none. For the open file window. */
bool zcport_android_take_added(char *path, int size);

/* Where a save without a quest yet starts to choose: at the quest added last in this
 * run, else in the folder of added quests ("quests/"); false = there are none. */
bool zcport_android_start_path(char *path, int size);

#endif /* __ANDROID__ */

#endif /* ZCPORT_ANDROID_QUESTS_H */
