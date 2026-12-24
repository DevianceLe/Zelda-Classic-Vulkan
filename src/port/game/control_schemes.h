// control_schemes.h - several sets of controls, one for each quest or gamepad (3.0's control schemes),
// and the cheats' keys (Settings > Controls > Control Schemes...).
//
// The scheme "Standard" is the controls 2.53 keeps in zc.cfg; the others are in control_schemes.cfg.
// The game's variables (Akey, Abtn, ...) always hold the scheme in use, so the older key windows
// change that one.

#ifndef ZC_CONTROL_SCHEMES_H
#define ZC_CONTROL_SCHEMES_H

// The cheats that have keys. Without a scheme that says otherwise the keys are 2.53's.
enum ZcCheatKey
{
    CK_LIFE, CK_MAGIC, CK_MONEY, CK_BOMBS, CK_ARROWS,                       // level 1
    CK_CLOCK, CK_MAXLIFE, CK_MAXMAGIC, CK_MAXBOMBS,                         // 2
    CK_HERODATA,                                                            // 3
    CK_WALLS, CK_FAST, CK_FREEZE, CK_GOTO, CK_LIGHT, CK_SIDEVIEW, CK_KILL,  // 4
    CK_L0, CK_L1, CK_L2, CK_L3, CK_L4, CK_L5, CK_L6, CK_OVERHEAD, CK_PUSH, CK_FFC, CK_SPRITES,
    CK_WALKABLE, CK_HITBOX, CK_FFSCRIPTS,
    CK_SECRETS, CK_SECRETSPERM, CK_EFFECTS, CK_PROXIMITY, CK_TRIGLOG, CK_VIEWPORT, CK_OPACITY,  // 2.55/3.0 quests
    CK_COUNT
};

extern int zc_cheat_keys[CK_COUNT][2];

// A key of this cheat was pressed (and is taken, as ReadKey does). The modifier keys are the caller's.
bool zc_cheat_key(ZcCheatKey c);

// The cheats 2.53 has no key for: runs those pressed. level: the cheat level, 4 with debug on.
void zc_more_cheat_keys(int level);

void zc_schemes_load();             // the end of load_game_configs()
void zc_schemes_save_begin();       // around save_game_configs()'s control settings: the
void zc_schemes_save_end();         //   standard scheme's values are in the variables between them

// A quest starts (its path), or none is running (NULL: the title and file screens).
void zc_schemes_quest(const char *path);

// Every frame: another gamepad may have been picked up.
void zc_schemes_poll();

// The window. The caller saves the config afterwards.
void zc_schemes_window();

#endif
