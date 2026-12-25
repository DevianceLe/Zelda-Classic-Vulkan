//--------------------------------------------------------
//  Zelda Classic
//  by Jeremy Craner, 1999-2000
//
//  zquest_menus.cpp
//
//  The menus, the keys and what they call: views, options, paste, defaults, tunes.
//  (part of zquest.cpp until X.18)
//
//--------------------------------------------------------

#include "zquest_local.h"

void update_combo_cycling();

static MENU import_menu[] =
{
    { (char *)"&Map",                       onImport_Map,              NULL,                     0,            NULL   },
    { (char *)"&DMaps",                     onImport_DMaps,            NULL,                     0,            NULL   },
    { (char *)"&Tiles",                     onImport_Tiles,            NULL,                     0,            NULL   },
    { (char *)"&Enemies",                   onImport_Guys,             NULL,                     0,            NULL   },
    { (char *)"Su&bscreen",                 onImport_Subscreen,        NULL,                     0,            NULL   },
    { (char *)"&Palettes",                  onImport_Pals,             NULL,                     0,            NULL   },
    { (char *)"&String Table",              onImport_Msgs,             NULL,                     0,            NULL   },
    { (char *)"&Combo Table",               onImport_Combos,           NULL,                     0,            NULL   },
    { (char *)"&Combo Alias",               onImport_ComboAlias,       NULL,                     0,            NULL   },
    { (char *)"&Graphics Pack",             onImport_ZGP,              NULL,                     0,            NULL   },
    { (char *)"&Quest Template",            onImport_ZQT,              NULL,                     0,            NULL   },
    { (char *)"&Unencoded Quest",           onImport_UnencodedQuest,   NULL,                     0,            NULL   },
   // { (char *)"ZASM to Allegro.log",           onExport_ZASM,   NULL,                     0,            NULL   },
   
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

static MENU export_menu[] =
{
    { (char *)"&Map",                       onExport_Map,              NULL,                     0,            NULL   },
    { (char *)"&DMaps",                     onExport_DMaps,            NULL,                     0,            NULL   },
    { (char *)"&Tiles",                     onExport_Tiles,            NULL,                     0,            NULL   },
    { (char *)"&Enemies",                   onExport_Guys,             NULL,                     0,            NULL   },
    { (char *)"Su&bscreen",                 onExport_Subscreen,        NULL,                     0,            NULL   },
    { (char *)"&Palettes",                  onExport_Pals,             NULL,                     0,            NULL   },
    { (char *)"&String Table",              onExport_Msgs,             NULL,                     0,            NULL   },
    { (char *)"Text Dump",                  onExport_MsgsText,         NULL,                     0,            NULL   },
    { (char *)"&Combo Table",               onExport_Combos,           NULL,                     0,            NULL   },
    { (char *)"&Combo Alias",               onExport_ComboAlias,       NULL,                     0,            NULL   },
    { (char *)"&Graphics Pack",             onExport_ZGP,              NULL,                     0,            NULL   },
    { (char *)"&Quest Template",            onExport_ZQT,              NULL,                     0,            NULL   },
    { (char *)"&Unencoded Quest",           onExport_UnencodedQuest,   NULL,                     0,            NULL   },
    { (char *)"Pac&kage",                   onExport_Package,          NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

int onLoadTileset();     // port/zqeditor/zq_load_tileset.cpp

MENU file_menu[] =
{
    { (char *)"&New",                       onNew,                     NULL,                     0,            NULL   },
    { (char *)"&Open\tF3",                  onOpen,                    NULL,                     0,            NULL   },
    { (char *)"&Save\tF2",                  onSave,                    NULL,                     0,            NULL   },
    { (char *)"Save &as...",                onSaveAs,                  NULL,                     0,            NULL   },
    { (char *)"&Revert",                    onRevert,                  NULL,                     0,            NULL   },
    { (char *)"Quest &Templates...",        onQuestTemplates,          NULL,                     0,            NULL   },
    { (char *)"&Load Tileset...",           onLoadTileset,             NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"&Import\t ",                 NULL,                      import_menu,              0,            NULL   },
    { (char *)"&Export\t ",                 NULL,                      export_menu,              0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"E&xit\tESC",                 onExit,                    NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

// 2.55.17 and 3.0 quests: scrolling regions, combo pools and autocombos (port/zqeditor:
// zq_cpool_editor.cpp holds the editors, zq_cpool.cpp what the quest's format can hold).
bool zq_cpool_quest_holds_pools();
bool zq_cpool_quest_holds_autos();
bool zq_region_quest_holds_regions();
bool zq_edit_regions(int map);
bool zq_edit_cpools(int index, int *picked);
bool zq_edit_autocombos(int index, int *picked);

// What the quest's own format can't hold is offered as Save As a newer version (which keeps it).
std::string zc_quest_built_with(int zelda_version, int build);     // port/game/quest_version.cpp
bool zq_zinfo_external();                                          // port/zqeditor/zq_zinfo.h

// A feature the open quest's file format has no place for (whatever version it was made in): says
// which version that is and what holds the feature, and offers Save As, which asks for the version
// (the quest's own or a newer one, never an older one). what: the feature, as "has no ..." reads;
// the lines are kept short, as a box doesn't wrap them and the window can be small;
// needs: the versions whose format holds it.
static int newer_feature_refused(const char *title, const char *what, const char *needs)
{
    std::string made = zc_quest_built_with(header.zelda_version, header.build);
    std::string l1 = "This quest was made in " + (made.empty() ? std::string("an older version of ZC") : "ZC " + made) + ".";
    std::string l2 = std::string("Its file format has no ") + what + ".";
    std::string l3 = std::string("Save it as ") + needs + " to use them?";

    if(jwin_alert(title,l1.c_str(),l2.c_str(),l3.c_str(),"&Save As...","&Cancel",'s','c',lfont)==1)
        onSaveAs();

    return D_O_K;
}

static const char *const needs_255_or_30 = "2.55.19 or 3.0 Nightly";
static const char *const needs_30 = "3.0 Nightly";

// Edit > Maps > Scrolling Regions: the current map's region ids (3.0 quests whose map section
// holds them; upstream's Map Settings > Regions).
int onMapRegions()
{
    if(!zq_region_quest_holds_regions())
        return newer_feature_refused("Scrolling Regions","scrolling regions",needs_30);

    if(zq_edit_regions(Map.getCurrMap()))
        loadlvlpal(Map.getcolor());         // (an unused screen can have another palette now)

    refresh(rALL);
    return D_O_K;
}

// Quest > Graphics > Combo Pools / Autocombos (2.55.17 and 3.0 quests whose combo alias section
// holds them). The one picked in the editor becomes the one the drawing mode draws with.
int onComboPools()
{
    if(!zq_cpool_quest_holds_pools())
        return newer_feature_refused("Combo Pools","combo pools",needs_255_or_30);

    int picked = combo_pool_pos;

    if(zq_edit_cpools(combo_pool_pos, &picked))
        combo_pool_pos = picked;

    refresh(rALL);
    return D_O_K;
}

int onAutocombos()
{
    if(!zq_cpool_quest_holds_autos())
        return newer_feature_refused("Autocombos","autocombos",needs_255_or_30);

    int picked = combo_auto_pos;

    if(zq_edit_autocombos(combo_auto_pos, &picked))
        combo_auto_pos = picked;

    refresh(rALL);
    return D_O_K;
}

int onComboAliases()
{
    if(!zq_opt_on())
        return onEditComboAlias();

    open_object_pages(PAGES_ALIASES,false);
    return D_O_K;
}

int onComboPoolPages()
{
    if(!zq_opt_on() || !zq_cpool_quest_holds_pools())
        return onComboPools();

    open_object_pages(PAGES_POOLS,false);
    return D_O_K;
}

int onAutocomboPages()
{
    if(!zq_opt_on() || !zq_cpool_quest_holds_autos())
        return onAutocombos();

    open_object_pages(PAGES_AUTOS,false);
    return D_O_K;
}

MENU maps_menu[] =
{
    { (char *)"&Goto Map...",               onGotoMap,                 NULL,                     0,            NULL   },
    { (char *)"Next Map\t.",                onIncMap,                  NULL,                     0,            NULL   },
    { (char *)"Previous Map\t,",            onDecMap,                  NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"D&elete Map",                onDeleteMap,               NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"Scrolling &Regions...",      onMapRegions,              NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

bool zq_edit_misc_newer(const char *tab, bool *shown);     // port/zqeditor/zq_record_editor.cpp

// Quest > Misc Data > 2.55/3.0 Misc Data: what 2.53's misc data dialogs don't have (misc
// sounds and sprites, bottle types and shops, the shops' item strings).
int onMiscDataNewer()
{
    bool shown = false;

    if(zq255_quest_is_newer())
        zq_edit_misc_newer(NULL, &shown);

    if(!shown)
        return newer_feature_refused("2.55/3.0 Misc Data","bottle types, bottle shops or the newer misc sounds",needs_255_or_30);

    return D_O_K;
}
bool zq_edit_screen_notes(int index);       // port/zqeditor/zq_record_editor.cpp
void zq_browse_screen_notes(bool *shown);   // port/zqeditor/zq_screen_notes.cpp

// Screen > Notes: the screen data editor at the notes.
int onScreenNotes()
{
    if(zq255_map_version()<30)
        return newer_feature_refused("Screen Notes","notes for its screens",needs_255_or_30);

    if(!(Map.CurrScr()->valid&mVALID))      // (as upstream: a screen with notes is a used one)
        Map.CurrScr()->valid |= mVALID;

    if(zq_edit_screen_notes(Map.getCurrMap()*MAPSCRS+Map.getCurrScr()))
        saved = false;

    return D_O_K;
}

int onBrowseNotes()
{
    bool shown = false;
    zq_browse_screen_notes(&shown);

    if(!shown)
        return newer_feature_refused("Browse Notes","notes for its screens",needs_255_or_30);

    return D_O_K;
}

bool zq_edit_save_menus(bool *shown);       // port/zqeditor/zq_save_menus.cpp
bool zq_edit_global_initd(bool *shown);     // port/zqeditor/zq_record_editor.cpp

// Quest > Misc Data > 3.0 Save Menus: the menus scripts open, and those used for Game Over and F6.
int onSaveMenus()
{
    bool shown = false;

    if(zq255_quest_is_newer())
        zq_edit_save_menus(&shown);

    if(!shown)
        return newer_feature_refused("3.0 Save Menus","save menus of its own",needs_30);

    return D_O_K;
}

// Quest > Scripts > 3.0 Global InitD: what the global and Hero scripts start with.
int onGlobalInitD()
{
    bool shown = false;

    if(zq255_quest_is_newer())
        zq_edit_global_initd(&shown);

    if(!shown)
        return newer_feature_refused("3.0 Global InitD","InitD for global and Hero scripts",needs_30);

    return D_O_K;
}

bool zq_edit_strings_newer(int string, bool *shown);     // port/zqeditor/zq_record_editor.cpp

// Quest > 2.55/3.0 String Data: what 2.53's string editor doesn't have (margins, portraits,
// shadows, draw layers, icons, scrolling and menu sounds).
int onStringsNewer()
{
    bool shown = false;

    if(zq255_quest_is_newer())
        zq_edit_strings_newer(1, &shown);

    if(!shown)
        return newer_feature_refused("2.55/3.0 String Data","string margins, portraits, shadows or layers",needs_255_or_30);

    return D_O_K;
}

bool zq_edit_subs_newer(bool *shown);     // port/zqeditor/zq_record_editor.cpp

// Quest > Misc Data > 2.55/3.0 Subscreen Data: what 2.53's subscreen editor doesn't have (the
// subscreens' settings and page changes, every page's widgets, conditions, cursor links).
int onSubsNewer()
{
    bool shown = false;

    if(zq255_quest_is_newer())
        zq_edit_subs_newer(&shown);

    if(!shown)
        return newer_feature_refused("2.55/3.0 Subscreen Data","subscreen pages, widget conditions or cursor links",needs_255_or_30);

    return D_O_K;
}

bool zq_edit_music_newer(int start, bool *shown, std::map<int, int> *moved);    // port/zqeditor/zq_music_editor.cpp

// Quest > Audio > 3.0 Music: a 3.0 Nightly quest's music objects (named music with a MIDI and an
// enhanced music file, which DMaps and screens play by number).
int onMusicNewer()
{
    bool shown = false;

    if(zq255_quest_is_newer())
        zq_edit_music_newer(0, &shown, NULL);

    if(!shown)
        return newer_feature_refused("3.0 Music","music objects (each DMap has its own music)",needs_30);

    return D_O_K;
}

bool zq_edit_zinfo_newer(bool *shown);     // port/zqeditor/zq_zinfo_editor.cpp

// Quest > 2.55/3.0 ZInfo: the quest's own names and help for item classes, combo types, map
// flags, weapons, counters (and in 3.0 enemy types and level items).
int onZInfoNewer()
{
    bool shown = false;

    if(zq255_quest_is_newer())
        zq_edit_zinfo_newer(&shown);

    if(!shown)
    {
        // names kept in a file beside the quest: that is where they are edited from, in any version
        if(zq255_quest_is_newer() && zq_zinfo_external())
            jwin_alert("2.55/3.0 ZInfo","This quest keeps its ZInfo (its own names for item classes, combo types",
                       "and so on) in a .zinfo file beside it, which this editor doesn't change.",NULL,"O&K",NULL,'k',0,lfont);
        else
            return newer_feature_refused("2.55/3.0 ZInfo","ZInfo (the quest's own names for item classes and so on)",needs_255_or_30);
    }

    return D_O_K;
}

static MENU misc_menu[] =
{
    { (char *)"S&ubscreens",                onEditSubscreens,          NULL,                     0,            NULL   },
    { (char *)"&Master Subscreen Type",     onSubscreen,               NULL,                     0,            NULL   },
    { (char *)"&Shop Types",                onShopTypes,               NULL,                     0,            NULL   },
    { (char *)"&Info Types",                onInfoTypes,               NULL,                     0,            NULL   },
    { (char *)"&Warp Rings",                onWarpRings,               NULL,                     0,            NULL   },
    { (char *)"&Triforce Pieces",           onTriPieces,               NULL,                     0,            NULL   },
    { (char *)"&End String",                onEndString,               NULL,                     0,            NULL   },
    { (char *)"Item &Drop Sets",            onItemDropSets,            NULL,                     0,            NULL   },
    { (char *)"2.55/3.0 Misc Data...",      onMiscDataNewer,           NULL,                     0,            NULL   },
    { (char *)"2.55/3.0 Subscreen Data...", onSubsNewer,               NULL,                     0,            NULL   },
    { (char *)"3.0 Save Menus...",         onSaveMenus,               NULL,                     0,            NULL   },
//{ (char *)"Screen &Opening/Closing",    onScreenOpeningClosing,    NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

static MENU spr_menu[] =
{
    { (char *)"&Weapons/Misc",              onCustomWpns,              NULL,                     0,            NULL   },
    { (char *)"&Link",                      onCustomLink,              NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

MENU colors_menu[] =
{
    { (char *)"&Main   ",                   onColors_Main,             NULL,                     0,            NULL   },
    { (char *)"&Levels   ",                 onColors_Levels,           NULL,                     0,            NULL   },
    { (char *)"&Sprites   ",                onColors_Sprites,          NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

MENU defs_menu[] =
{
    { (char *)"&Palettes",                  onDefault_Pals,            NULL,                     0,            NULL   },
    { (char *)"&Tiles",                     onDefault_Tiles,           NULL,                     0,            NULL   },
    { (char *)"&Combos",                    onDefault_Combos,          NULL,                     0,            NULL   },
    { (char *)"&Items",                     onDefault_Items,           NULL,                     0,            NULL   },
    { (char *)"&Enemies",                   onDefault_Guys,            NULL,                     0,            NULL   },
    { (char *)"&Weapon Sprites",            onDefault_Weapons,         NULL,                     0,            NULL   },
    { (char *)"&Map Styles",                onDefault_MapStyles,       NULL,                     0,            NULL   },
    { (char *)"SF&X Data",                  onDefault_SFX,             NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

static MENU graphics_menu[] =
{
    { (char *)"&Palettes\t ",               NULL,                      colors_menu,              0,            NULL   },
    { (char *)"&Sprites\t ",                NULL,                      spr_menu,                 0,            NULL   },
    { (char *)"&Combos",                    onCombos,                  NULL,                     0,            NULL   },
    { (char *)"&Tiles",                     onTiles,                   NULL,                     0,            NULL   },
    { (char *)"&Game icons",                onIcons,                   NULL,                     0,            NULL   },
    { (char *)"Misc co&lors",               onMiscColors,              NULL,                     0,            NULL   },
    { (char *)"&Map styles",                onMapStyles,               NULL,                     0,            NULL   },
    { (char *)"&Door Combo Sets",           onDoorCombos,              NULL,                     0,            NULL   },
    { (char *)"Combo &Aliases",             onComboAliases,            NULL,                     0,            NULL   },
    { (char *)"Combo P&ools...",            onComboPoolPages,          NULL,                     0,            NULL   },
    { (char *)"Auto&combos...",             onAutocomboPages,          NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

static MENU audio_menu[] =
{
    { (char *)"SF&X Data",                  onSelectSFX,               NULL,                     0,            NULL   },
    { (char *)"&MIDIs",                     onMidis,                   NULL,                     0,            NULL   },
    { (char *)"3.0 Music...",               onMusicNewer,              NULL,                     0,            NULL   },
//{ (char *)"&Enhanced Music",            onEnhancedMusic,           NULL,                     D_DISABLED,   NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

int onImportZASM();      // port/zqeditor/zq_zasm_files.cpp
int onExportZASM();

static MENU script_menu[] =
{
    { (char *)"Import ASM &FFC Script",     onImportFFScript,          NULL,                     0,            NULL   },
    { (char *)"Import ASM &Item Script",    onImportItemScript,        NULL,                     0,            NULL   },
    { (char *)"Import ASM &Global Script",  onImportGScript,           NULL,                     0,            NULL   },
    { (char *)"Compile &ZScript...",        onCompileScript,           NULL,                     0,            NULL   },
    { (char *)"3.0 Global InitD...",       onGlobalInitD,             NULL,                     0,            NULL   },
    { (char *)"I&mport ZASM Script...",     onImportZASM,              NULL,                     0,            NULL   },
    { (char *)"&Export ZASM Script...",     onExportZASM,              NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

static MENU rules_menu[] =
{
    { (char *)"&Animation",                 onAnimationRules,          NULL,                     0,            NULL   },
    { (char *)"&Combos",                    onComboRules,              NULL,                     0,            NULL   },
    { (char *)"&Items",                     onItemRules,               NULL,                     0,            NULL   },
    { (char *)"&Enemies",                   onEnemyRules,              NULL,                     0,            NULL   },
    { (char *)"&NES Fixes ",                onFixesRules,              NULL,                     0,            NULL   },
    { (char *)"&Other",                     onMiscRules,               NULL,                     0,            NULL   },
    { (char *)"&Backward compatibility",    onCompatRules,             NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

int onTestQst();     // port/zqeditor/zq_test_quest.cpp

static MENU quest_menu[] =
{
    { (char *)"&Header",                    onHeader,                  NULL,                     0,            NULL   },
    { (char *)"&Rules\t ",                  NULL,                      rules_menu,               0,            NULL   },
    { (char *)"Ma&p Count",                 onMapCount,                NULL,                     0,            NULL   },
    { (char *)"Ch&eats",                    onCheats,                  NULL,                     0,            NULL   },
    { (char *)"&Items",                     onCustomItems,             NULL,                     0,            NULL   },
    { (char *)"Ene&mies",                   onCustomEnemies,           NULL,                     0,            NULL   },
    { (char *)"&Strings",                   onStrings,                 NULL,                     0,            NULL   },
    { (char *)"2.55/3.0 String Data...",    onStringsNewer,            NULL,                     0,            NULL   },
    { (char *)"&DMaps",                     onDmaps,                   NULL,                     0,            NULL   },
    { (char *)"I&nit Data",                 onInit,                    NULL,                     0,            NULL   },
    { (char *)"Misc D&ata\t ",              NULL,                      misc_menu,                0,            NULL   },
    { (char *)"2.55/3.0 ZInfo...",          onZInfoNewer,              NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"&Graphics\t ",               NULL,                      graphics_menu,            0,            NULL   },
    { (char *)"A&udio\t ",                  NULL,                      audio_menu,               0,            NULL   },
    { (char *)"S&cripts\t ",                NULL,                      script_menu,              0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"&Template",                  onTemplates,               NULL,                     0,            NULL   },
    { (char *)"De&faults\t ",               NULL,                      defs_menu,                0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"Test...",                    onTestQst,                 NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

MENU paste_menu[] =
{
    { (char *)"Paste &To All",              onPasteToAll,              NULL,                     0,            NULL   },
    { (char *)"Paste &All To All",          onPasteAllToAll,           NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

MENU paste_item_menu[] =
{
    { (char *)"&Undercombo",                onPasteUnderCombo,         NULL,                     0,            NULL   },
    { (char *)"&Secret Combos",             onPasteSecretCombos,       NULL,                     0,            NULL   },
    { (char *)"&Freeform Combos",           onPasteFFCombos,           NULL,                     0,            NULL   },
    { (char *)"Screen &Data",               onPasteScreenData,         NULL,                     0,            NULL   },
    { (char *)"&Warps",                     onPasteWarps,              NULL,                     0,            NULL   },
    { (char *)"Warp &Return",               onPasteWarpLocations,      NULL,                     0,            NULL   },
    { (char *)"&Enemies",                   onPasteEnemies,            NULL,                     0,            NULL   },
    { (char *)"Room &Type Data",            onPasteRoom,               NULL,                     0,            NULL   },
    { (char *)"&Guy/String",                onPasteGuy,                NULL,                     0,            NULL   },
    { (char *)"Doo&rs",                     onPasteDoors,              NULL,                     0,            NULL   },
    { (char *)"&Layers",                    onPasteLayers,             NULL,                     0,            NULL   },
    { (char *)"&Palette",                   onPastePalette,            NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

MENU edit_menu[] =
{
    { (char *)"&Undo\tU",                   onUndo,                    NULL,                     0,            NULL   },
    { (char *)"&Redo\tShift+U",             onRedo,                    NULL,                     0,            NULL   },
    { (char *)"&Copy\tC",                   onCopy,                    NULL,                     0,            NULL   },
    { (char *)"&Paste\tV",                  onPaste,                   NULL,                     0,            NULL   },
    { (char *)"Paste A&ll",                 onPasteAll,                NULL,                     0,            NULL   },
    { (char *)"&Adv. Paste\t ",             NULL,                      paste_menu,               0,            NULL   },
    { (char *)"Paste &Spec.\t ",            NULL,                      paste_item_menu,          0,            NULL   },
    { (char *)"&Delete\tDel",               onDelete,                  NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"&Maps\t ",                   NULL,                      maps_menu,                0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

int onDrawingModePool();
int onDrawingModeAuto();

MENU drawing_mode_menu[] =
{
    { (char *)"&Normal",                    onDrawingModeNormal,       NULL,                     0,            NULL   },
    { (char *)"&Relational",                onDrawingModeRelational,   NULL,                     0,            NULL   },
    { (char *)"&Dungeon Carving",           onDrawingModeDungeon,      NULL,                     0,            NULL   },
    { (char *)"&Combo Alias",               onDrawingModeAlias,        NULL,                     0,            NULL   },
    // Pool and Autocombo: named (so shown) by fix_drawing_mode_menu only while the open quest's
    // format holds combo pools / autocombos; otherwise the menu ends here, as in 2.53
    {  NULL,                                onDrawingModePool,         NULL,                     0,            NULL   },
    {  NULL,                                onDrawingModeAuto,         NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

static MENU integrity_check_menu[] =
{
    { (char *)"&All ",                      onIntegrityCheckAll,       NULL,                     0,            NULL   },
    { (char *)"&Warps ",                    onIntegrityCheckWarps,     NULL,                     0,            NULL   },
    { (char *)"&Screens ",                  onIntegrityCheckRooms,     NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

int onBuggedNextComboLocationReport();       // questReport.cpp
int onDMapLevelsReport();
int onWaterSolidity();                       // port/zqeditor/zq_fix_tools.cpp
int onEffectFix();
int onPalFix();
int onPitFix();
int onStrFix();
int onRemoveOldArrivalSquare();

static MENU fixtools_menu[] =
{
    { (char *)"&Liquid Solidity Fix",       onWaterSolidity,           NULL,                     0,            NULL   },
    { (char *)"&Effect Square Fix",         onEffectFix,               NULL,                     0,            NULL   },
    { (char *)"Level &Palette Fix",         onPalFix,                  NULL,                     0,            NULL   },
    { (char *)"Pit and Liquid &Damage Fix", onPitFix,                  NULL,                     0,            NULL   },
    { (char *)"&Old Strings Fix",           onStrFix,                  NULL,                     0,            NULL   },
    { (char *)"&Green Arrival Square Fix",  onRemoveOldArrivalSquare,  NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

static MENU quest_reports_menu[] =
{
    { (char *)"&Bugged Next-> Combo Locations", onBuggedNextComboLocationReport, NULL,           0,            NULL   },
    { (char *)"&Combo Locations",           onComboLocationReport,     NULL,                     0,            NULL   },
    { (char *)"&Combo Type Locations",      onComboTypeLocationReport, NULL,                     0,            NULL   },
    { (char *)"&Enemy Locations",           onEnemyLocationReport,     NULL,                     0,            NULL   },
    { (char *)"&Item Locations",            onItemLocationReport,      NULL,                     0,            NULL   },
    { (char *)"&Script Locations",          onScriptLocationReport,    NULL,                     0,            NULL   },
    { (char *)"&What Links Here",           onWhatWarpsReport,         NULL,                     0,            NULL   },
    { (char *)"&DMap Levels",               onDMapLevelsReport,        NULL,                     0,            NULL   },
    { (char *)"In&tegrity Check\t ",        NULL,                      integrity_check_menu,     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

MENU tool_menu[] =
{
    { (char *)"Combo &Flags\tF8",           onFlags,                   NULL,                     0,            NULL   },
    { (char *)"&Color Set Fix",             onCSetFix,                 NULL,                     0,            NULL   },
    { (char *)"Fi&x Tools\t ",               NULL,                      fixtools_menu,            0,            NULL   },
    { (char *)"&NES Dungeon Template",      onTemplate,                NULL,                     0,            NULL   },
    { (char *)"&Apply Template to All",     onReTemplate,              NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"&Preview Mode\tX",           onPreviewMode,             NULL,                     0,            NULL   },
    { (char *)"Drawing &Mode\t ",           NULL,                      drawing_mode_menu,        0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"&List Combos Used\t'",       onUsedCombos,              NULL,                     0,            NULL   },
    { (char *)"&Quest Reports\t ",          NULL,                      quest_reports_menu,       0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

MENU view_menu[] =
{
    { (char *)"View &Map...",               onViewMap,                 NULL,                     0,            NULL   },
    { (char *)"View &Palette",              onShowPal,                 NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"Show &Walkability\tW",       onShowWalkability,         NULL,                     0,            NULL   },
    { (char *)"Show &Flags\tF",             onShowFlags,               NULL,                     0,            NULL   },
    { (char *)"Show &CSets",                onShowCSet,                NULL,                     0,            NULL   },
    { (char *)"Show &Types",                onShowCType,               NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"Show Screen &Info\tN",       onToggleShowInfo,          NULL,                     0,            NULL   },
    { (char *)"Show &Squares",              onToggleShowSquares,       NULL,                     0,            NULL   },
    { (char *)"Show Script &Names",         onToggleShowScripts,       NULL,                     0,            NULL   },
    { (char *)"Show &Grid\t~",              onToggleGrid,              NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

// Screen > 2.55/3.0 Screen Data: what a 2.55 or 3.0 Nightly screen has that 2.53's dialogs
// don't show (port/zqeditor/zq_record_editor.cpp).
bool zq_edit_screen_newer(int index, bool *shown);

int onScrDataNewer()
{
    if(!zq255_quest_is_newer())
        return newer_feature_refused("2.55/3.0 Screen Data","screen scripts, screen music or lens layers",needs_255_or_30);

    bool shown = false;
    zq_edit_screen_newer(Map.getCurrMap()*MAPSCRS+Map.getCurrScr(), &shown);

    if(!shown)
        jwin_alert("2.55/3.0 Screen Data","This screen isn't in use.",NULL,NULL,"O&K",NULL,'k',0,lfont);

    return D_O_K;
}

int zq_combo_triggers();     // port/zqeditor/zq_screen_triggers.cpp

int onComboTriggersNewer()
{
    if(!zq255_quest_is_newer())
        return newer_feature_refused("2.55/3.0 Combo Triggers","combo triggers",needs_255_or_30);

    return zq_combo_triggers();
}

MENU data_menu[] =
{
    { (char *)"&Screen Data\tF9",           onScrData,                 NULL,                     0,            NULL   },
    { (char *)"&Freeform Combos\tF7",       onSelectFFCombo,           NULL,                     0,            NULL   },
    { (char *)"La&yers\tF12",               onLayers,                  NULL,                     0,            NULL   },
    { (char *)"&Tile Warp\tF10",            onTileWarp,                NULL,                     0,            NULL   },
    { (char *)"Side &Warp\tF11",            onSideWarp,                NULL,                     0,            NULL   },
    { (char *)"Secret &Combos\tF5",         onSecretCombo,             NULL,                     0,            NULL   },
    { (char *)"&Under Combo",               onUnderCombo,              NULL,                     0,            NULL   },
    { (char *)"&Doors\tF6",                 onDoors,                   NULL,                     0,            NULL   },
    { (char *)"Ma&ze Path",                 onPath,                    NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"&Guy\tG",                    onGuy,                     NULL,                     0,            NULL   },
    { (char *)"&Message String\tS",         onString,                  NULL,                     0,            NULL   },
    { (char *)"&Room Type\tR",              onRType,                   NULL,                     0,            NULL   },
    { (char *)"Catch &All\tA",              onCatchall,                NULL,                     0,            NULL   }, //Allow setting a generic catch-a;;. or clearing it mamnually.
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"&Item\tI",                   onItem,                    NULL,                     0,            NULL   },
    { (char *)"&Enemies\tE",                onEnemies,                 NULL,                     0,            NULL   },
    { (char *)"&Palette\tF4",               onScreenPalette,           NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"2.55/3.0 Screen Data...",    onScrDataNewer,            NULL,                     0,            NULL   },
    { (char *)"2.55/3.0 Combo Triggers...", onComboTriggersNewer,      NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

static MENU tunes_menu[] =
{
    { (char *)"Wind Fish",				  playTune1,                 NULL,                     0,            NULL   },
    { (char *)"Overworld",				  playTune2,                 NULL,                     0,            NULL   },
    { (char *)"Hyrule Castle",			  playTune3,                 NULL,                     0,            NULL   },
    { (char *)"Lost Woods",			      playTune4,                 NULL,                     0,            NULL   },
    { (char *)"Great Sea",				  playTune5,                 NULL,                     0,            NULL   },
    { (char *)"East Hyrule",				  playTune6,                 NULL,                     0,            NULL   },
    { (char *)"Dancing Dragon",			  playTune7,                 NULL,                     0,            NULL   },
    { (char *)"Stone Tower",				  playTune8,                 NULL,                     0,            NULL   },
    { (char *)"Villages",				      playTune9,                 NULL,                     0,            NULL   },
    { (char *)"Swamp + Desert",		      playTune10,                NULL,                     0,            NULL   },
    { (char *)"Outset Island",			  playTune11,                NULL,                     0,            NULL   },
    { (char *)"Kakariko Village",			  playTune12,                NULL,                     0,            NULL   },
    { (char *)"Clock Town",				  playTune13,                NULL,                     0,            NULL   },
    { (char *)"Temple",				      playTune14,                NULL,                     0,            NULL   },
    { (char *)"Dark World",				  playTune15,                NULL,                     0,            NULL   },
    { (char *)"Dragon Roost",				  playTune16,                NULL,                     0,            NULL   },
    { (char *)"Horse Race",				  playTune17,                NULL,                     0,            NULL   },
    { (char *)"Credits",				      playTune18,                NULL,                     0,            NULL   },
    { (char *)"Zelda's Lullaby",			  playTune19,                NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

MENU etc_menu[] =
{
    { (char *)"&Help",                      onOldHelp,                 NULL,                     0,            NULL   },
    { (char *)"&About",                     onAbout,                   NULL,                     0,            NULL   },
    { (char *)"&Video Settings...",         onZQVidMode,               NULL,                     0,            NULL   },
    { (char *)"&Options...",                onOptions,                 NULL,                     0,            NULL   },
    { (char *)"&Fullscreen",                onFullScreen,              NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"&View Pic...",               onViewPic,                 NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"The Travels of Link",        NULL,                      tunes_menu,               0,            NULL   },
    { (char *)"&Play music",                playMusic,                 NULL,                     0,            NULL   },
    { (char *)"&Change track",              changeTrack,               NULL,                     0,            NULL   },
    { (char *)"&Stop tunes",                stopMusic,                 NULL,                     0,            NULL   },
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"Save ZQuest Configuraton",          onSaveZQuestSettings,                NULL,                     0,            NULL   },
    { (char *)"Clear Quest Filepath",          onClearQuestFilepath,                NULL,                     0,            NULL   },
    { (char *)"&Take Snapshot\tZ",          onSnapshot,                NULL,                     0,            NULL   },
    // which build's interface is shown (port/zqeditor/zq_ui_profile.cpp); kept last, as the
    // entries above are known by their places
    { (char *)"",                           NULL,                      NULL,                     0,            NULL   },
    { (char *)"&Interface...",              onInterfaceOptions,        NULL,                     0,            NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

static MENU the_menu[] =
{
    { (char *)"&File",                      NULL, (MENU *) file_menu,       0,            NULL   },
    { (char *)"&Quest",                     NULL, (MENU *) quest_menu,      0,            NULL   },
    { (char *)"&Edit",                      NULL, (MENU *) edit_menu,       0,            NULL   },
    { (char *)"&View",                      NULL, (MENU *) view_menu,       0,            NULL   },
    { (char *)"&Tools",                     NULL, (MENU *) tool_menu,       0,            NULL   },
    { (char *)"&Screen",                    NULL, (MENU *) data_menu,       0,            NULL   },
    { (char *)"Et&c",                       NULL, (MENU *) etc_menu,        0,            NULL   },
    { (char *)"&Interface",                 NULL, (MENU *) zq_ui_quick_menu, 0,           NULL   },
    {  NULL,                                NULL,                      NULL,                     0,            NULL   }
};

// The menu audit (a test driver, port/zqeditor/zq_audit.cpp): a menu entry's procedure by its
// path ("Quest/Misc Data/Shop Types": the menus' texts without '&' and the shortcut), or every
// entry's path when 'all' is given.
static std::string audit_menu_text(const char *text)
{
    std::string out;

    for(const char *c = text; c && *c && *c != '\t'; ++c)
        if(*c != '&')
            out += *c;

    while(!out.empty() && out[out.size() - 1] == ' ')
        out.erase(out.size() - 1);

    return out;
}

static MENU *audit_menu_walk(MENU *m, const std::string &prefix, const char *want, std::vector<std::string> *all)
{
    for(; m && m->text; ++m)
    {
        // the catch-all entry is renamed after the screen's room type
        std::string here = prefix + (m->proc == onCatchall ? std::string("Catch All") : audit_menu_text(m->text));

        if(m->child)
        {
            MENU *found = audit_menu_walk(m->child, here + "/", want, all);

            if(found)
                return found;
        }
        else if(m->proc)
        {
            if(all)
                all->push_back(here);
            else if(want && here == want)
                return m;
        }
    }

    return NULL;
}

int (*zq_audit_menu(const char *path, bool *disabled, std::vector<std::string> *all))()
{
    MENU *m = audit_menu_walk(the_menu, "", path, all);

    if(disabled)
        *disabled = m && (m->flags & D_DISABLED);

    return m ? m->proc : NULL;
}

// The interface profiles (port/zqeditor/zq_ui_profile.cpp): today's menu bar, the bar shown.
MENU *zq_ui_menu_253()
{
    return the_menu;
}

int onResetTransparency()
{
    restore_mouse();
    rebuild_trans_table();
    jwin_alert("Notice","Translucency Table Rebuilt",NULL,NULL,"OK",NULL,13,27,lfont);
    
    refresh(rALL);
    return D_O_K;
}

// What zquest.cfg says, and what it will say: see zplayer_video_save_config().
int fullscreen = 0;

int onFullScreen()
{
    // The window switches, as Alt+Enter does. The editor's screen and
    // graphics mode stay as they are; the presenter scales them.
    zplayer_toggle_fullscreen();
    fullscreen = isFullScreen();
    return D_O_K;
    int old_scale = zqwin_scale;
#ifdef ALLEGRO_DOS
    return D_O_K;
#endif
    get_palette(RAMpal);
    show_mouse(NULL);
    scrtmp = screen;
    screen = hw_screen;
    hw_screen = scrtmp;
    bool windowed=is_windowed_mode()!=0;
    
    if(windowed)
    {
        zqwin_set_scale(1);
    }
    else
    {
        zqwin_set_scale(scale_arg);
    }
    
    int ret=set_gfx_mode(windowed?GFX_AUTODETECT_FULLSCREEN:GFX_AUTODETECT_WINDOWED,zq_screen_w*zqwin_scale,zq_screen_h*zqwin_scale,0,0);
    
    if(ret!=0)
    {
        if(zqwin_scale==1&&windowed)
        {
            zqwin_set_scale(2);
            ret=set_gfx_mode(windowed?GFX_AUTODETECT_FULLSCREEN:GFX_AUTODETECT_WINDOWED,zq_screen_w*zqwin_scale,zq_screen_h*zqwin_scale,0,0);
            
            if(ret!=0)
            {
                zqwin_set_scale(scale_arg);
                ret=set_gfx_mode(GFX_AUTODETECT_WINDOWED,zq_screen_w*zqwin_scale,zq_screen_h*zqwin_scale,0,0);
                
                if(ret!=0)
                {
                    Z_message("Can't set video mode (%d).\n", ret);
                    Z_message(allegro_error);
                    //quit_game();
                    exit(1);
                }
            }
        }
        else
        {
            zqwin_set_scale(old_scale);
            ret=set_gfx_mode(GFX_AUTODETECT_FULLSCREEN,zq_screen_w*zqwin_scale,zq_screen_h*zqwin_scale,0,0);
            
            if(ret!=0)
            {
                Z_message("Can't set video mode (%d).\n", ret);
                Z_message(allegro_error);
                // quit_game();
                exit(1);
            }
        }
    }

    zc_place_window_on_display(get_config_int("zquest","window_display",0));

    scrtmp = hw_screen;
    hw_screen = screen;
    screen = scrtmp;
    set_palette(RAMpal);
    gui_mouse_focus=0;
    gui_bg_color=jwin_pal[jcBOX];
    gui_fg_color=jwin_pal[jcBOXFG];
    gui_mg_color=jwin_pal[jcMEDDARK];
    set_mouse_sprite(mouse_bmp[MOUSE_BMP_NORMAL][0]);
    //zqwin_set_scale(zq_scale);
    set_palette(RAMpal);
    position_mouse(zq_screen_w/2,zq_screen_h/2);
    show_mouse(screen);
    set_display_switch_mode(SWITCH_BACKGROUND);
    set_display_switch_callback(SWITCH_OUT, switch_out);
    set_display_switch_callback(SWITCH_IN, switch_in);
    return D_REDRAW;
}

int onEnter()
{
#ifdef ALLEGRO_DOS
#else

    if(key[KEY_ALT]||key[KEY_ALTGR])
    {
        return onFullScreen();
    }

#endif
    return D_O_K;
}

//PROC, x, y, w, h, fg, bg, key, flags, d1, d2, *dp, *dp2, *dp3

//*text, (*proc), *child, flags, *dp



/*int onY()
{
  return D_O_K;
}*/

int onToggleGrid()
{
    if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
    {
        GridColor=(GridColor+8)%16;
    }
    else
    {
        ShowGrid=!ShowGrid;
    }
    
    return D_O_K;
}

int onToggleShowScripts()
{
    ShowFFScripts=!ShowFFScripts;
    return D_O_K;
}

int onToggleShowSquares()
{
    ShowSquares=!ShowSquares;
    return D_O_K;
}

int onToggleShowInfo()
{
    ShowInfo=!ShowInfo;
    return D_O_K;
}

// 2.55 and 3.0's View options, shown in their interfaces only (under upstream's setting names).
int ShowFFCs=0, ActiveLayerHighlight=0;
bool NoHighlightLayer0=false;
byte ViewLayer2BG=0, ViewLayer3BG=0;

bool zq_newer_view()
{
    return zq_ui_profile_gen()>=0x255;
}

int onToggleShowFFCs()
{
    ShowFFCs=!ShowFFCs;
    set_config_int("zquest","showffcs",ShowFFCs);
    refresh(rALL);
    return D_O_K;
}

int onLayer2BG()
{
    ViewLayer2BG=ViewLayer2BG?0:1;
    set_config_int("zquest","layer2_bg",ViewLayer2BG);
    refresh(rALL);
    return D_O_K;
}

int onLayer3BG()
{
    ViewLayer3BG=ViewLayer3BG?0:1;
    set_config_int("zquest","layer3_bg",ViewLayer3BG);
    refresh(rALL);
    return D_O_K;
}

int onToggleHighlightLayer()
{
    ActiveLayerHighlight=ActiveLayerHighlight?0:1;
    set_config_int("zquest","hl_active_lyr",ActiveLayerHighlight);
    refresh(rALL);
    return D_O_K;
}

bool zq_view_state(int which)       // for the menus' marks
{
    switch(which)
    {
    case 0: return ShowFFCs!=0;
    case 1: return ViewLayer2BG!=0;
    case 2: return ViewLayer3BG!=0;
    case 3: return ActiveLayerHighlight!=0;
    case 4: return ShowScreenGrid!=0;
    case 5: return ShowRegionGrid!=0;
    case 6: return ShowCurScreenOutline!=0;
    }
    
    return false;
}

void onSKey()
{
	if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
	{

		if(key[KEY_LSHIFT] || key[KEY_RSHIFT])
		{
			onSaveAs();
		}
		else
		{
			onSave();
		}
	}
	else onString();
}

// ] and [ change the flag. In the Autocombo mode with a Pancake or Complex Mountain, Shift+] and
// Shift+[ change its height instead (upstream's change_autocombo_height, bound to those keys
// only; the flag's other keys and its mouse wheel keep changing the flag).

static int onCloseBrace()
{
    if(zq_autocombo_height_key(1))
        return D_O_K;
        
    return onIncreaseFlag();
}

static int onOpenBrace()
{
    if(zq_autocombo_height_key(-1))
        return D_O_K;
        
    return onDecreaseFlag();
}

// 2.53's own keys: U undo and Shift+U redo, and what other programs use for them, Ctrl+Z, and
// Ctrl+Y or Ctrl+Shift+Z (with Ctrl held these took a snapshot and opened the script compiler).
// 2.55's and 3.0's interfaces have keys of their own (port/zqeditor/zq_hotkeys.cpp).
static int onUKey()
{
    return key[KEY_LSHIFT] || key[KEY_RSHIFT] ? onRedo() : onUndo();
}

static int onZKey()
{
    if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
        return onUKey();
        
    return onSnapshot();
}

static int onYKey()
{
    if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
        return onRedo();
        
    return onCompileScript();
}

DIALOG dialogs[] =
{
    // still unused:  jm
    /* (dialog proc)     (x)   (y)   (w)   (h)   (fg)  (bg)  (key)    (flags)  (d1)         (d2)     (dp) */
    { d_nbmenu_proc,     0,    0,    0,    13,    0,    0,    0,       D_USER,  0,             0, (void *) the_menu, NULL, NULL },
    
    
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '*',     0,       0,              0, (void *) onIncreaseFlag, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_CLOSEBRACE, 0, (void *) onCloseBrace,   NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '/',     0,       0,              0, (void *) onDecreaseFlag, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_OPENBRACE,  0, (void *) onOpenBrace,    NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_UP,         0, (void *) onUp, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_DOWN,       0, (void *) onDown, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_LEFT,       0, (void *) onLeft, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_RIGHT,      0, (void *) onRight, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_PGUP,       0, (void *) onPgUp, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_PGDN,       0, (void *) onPgDn, NULL, NULL },
    //{ d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_PLUS_PAD,   0, (void *) onIncreaseCSet, NULL, NULL },
    //{ d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_MINUS_PAD,  0, (void *) onDecreaseCSet, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_ASTERISK,   0, (void *) onIncreaseFlag, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_SLASH_PAD,  0, (void *) onDecreaseFlag, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F1,         0, (void *) onHelp, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F2,         0, (void *) onSave, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F3,         0, (void *) onOpen, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F4,         0, (void *) onScreenPalette, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F5,         0, (void *) onSecretCombo, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F6,         0, (void *) onDoors, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F7,         0, (void *) onSelectFFCombo, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F8,         0, (void *) onFlags, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F9,         0, (void *) onScrData, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F10,        0, (void *) onTileWarp, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F11,        0, (void *) onSideWarp, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F12,        0, (void *) onLayers, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_ESC,        0, (void *) onEscape, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_A,          0, (void *) onCatchall, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_B,          0, (void *) onResetTransparency, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_C,          0, (void *) onCopy, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_D,          0, (void *) onToggleDarkness, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_E,          0, (void *) onEnemies, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_F,          0, (void *) onShowFlags, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_G,          0, (void *) onGuy, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_H,          0, (void *) onH, NULL, NULL },      //Flip
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_I,          0, (void *) onItem, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_J,          0, (void *) onJ, NULL, NULL },      //This does nothing
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_K,          0, (void *) onCombos, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_L,          0, (void *) onShowDarkness, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_M,          0, (void *) onM, NULL, NULL },      // This does nothing
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_N,          0, (void *) onToggleShowInfo, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_O,          0, (void *) onDrawingMode, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_P,          0, (void *) onGotoPage, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_Q,          0, (void *) onShowComboInfoCSet, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_R,          0, (void *) onRType, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_S,          0, (void *) onSKey, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_T,          0, (void *) onTiles, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_U,          0, (void *) onUKey, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_V,          0, (void *) onPaste, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_W,          0, (void *) onShowWalkability, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_X,          0, (void *) onPreviewMode, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_Y,          0, (void *) onYKey, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_Z,          0, (void *) onZKey, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '0',     0,       0,              0, (void *) on0, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '1',     0,       0,              0, (void *) on1, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '2',     0,       0,              0, (void *) on2, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '3',     0,       0,              0, (void *) on3, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '4',     0,       0,              0, (void *) on4, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '5',     0,       0,              0, (void *) on5, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '6',     0,       0,              0, (void *) on6, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '7',     0,       0,              0, (void *) on7, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '8',     0,       0,              0, (void *) on8, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '9',     0,       0,              0, (void *) on9, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    ')',     0,       0,              0, (void *) on10, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '!',     0,       0,              0, (void *) on11, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '@',     0,       0,              0, (void *) on12, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '#',     0,       0,              0, (void *) on13, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '$',     0,       0,              0, (void *) on14, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '%',     0,       0,              0, (void *) on15, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    ',',     0,       0,              0, (void *) onDecMap, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '.',     0,       0,              0, (void *) onIncMap, NULL, NULL },
    
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_MINUS,          0, (void *) onDecColour, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_EQUALS,          0, (void *) onIncColour, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_MINUS_PAD,          0, (void *) onDecColour, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_PLUS_PAD,          0, (void *) onIncColour, NULL, NULL },
    //{ d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '=',     0,       0,              0, (void *) onIncreaseCSet, NULL, NULL },
    //{ d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '-',     0,       0,              0, (void *) onDecreaseCSet, NULL, NULL },
    
    //{ d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '<',     0,       0,              0, (void *) onDecScrPal, NULL, NULL },
    //{ d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '>',     0,       0,              0, (void *) onIncScrPal, NULL, NULL },
    //{ d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '_',     0,       0,              0, (void *) onDecScrPal16, NULL, NULL },
    //{ d_keyboard_proc,   0,    0,    0,    0,    0,    0,    '+',     0,       0,              0, (void *) onIncScrPal16, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_TILDE,      0, (void *) onToggleGrid, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    39,      0,       0,              0, (void *) onUsedCombos, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_SPACE,      0, (void *) onSpacebar, NULL, NULL },
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_DEL,        0, (void *) onDelete, NULL, NULL },      //
    { d_keyboard_proc,   0,    0,    0,    0,    0,    0,    0,       0,       KEY_ENTER,      0, (void *) onEnter, NULL, NULL },
    { NULL,              0,    0,    0,    0,    0,    0,    0,       0,       0,              0,       NULL, NULL, NULL }
};

// The interface profiles: the bar the editor's menu shows, and a full redraw after a switch.
void zq_ui_set_menu_bar(MENU *bar)
{
    dialogs[0].dp = (void *)bar;
}

DIALOG *zq_ui_main_dialog()
{
    return dialogs;
}

void zq_ui_redraw()
{
    refresh(rALL);
}


int onDecColour()
{
	if ( key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL] )
	{
		return onDecScrPal16();
	}
	
	else if ( key[KEY_LSHIFT] || key[KEY_RSHIFT] )
	{
		return onDecScrPal();
	}
	
	else
	{
		return onDecreaseCSet();
	}
}

int onIncColour()
{
	
	if ( key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL] )
	{
		return onIncScrPal16();
	}
	
	else if ( key[KEY_LSHIFT] || key[KEY_RSHIFT] )
	{
		return onIncScrPal();
	}
	
	else
	{
		return onIncreaseCSet();
	}
 }


DIALOG getnum_dlg[] =
{
    // (dialog proc)       (x)   (y)    (w)     (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,        80,   80,     160,    72,   vc(0),              vc(11),           0,       D_EXIT,     0,             0,       NULL, NULL, NULL },
    { jwin_rtext_proc,      114,  104+4,  48,     8,    jwin_pal[jcBOXFG],  jwin_pal[jcBOX],  0,       0,          0,             0, (void *) "Value:", NULL, NULL },
    { jwin_edit_proc,       168,  104,    48,     16,    0,                 0,                0,       0,          6,             0,       NULL, NULL, NULL },
    { jwin_button_proc,     90,   126,    61,     21,   vc(0),              vc(11),           13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,     170,  126,    61,     21,   vc(0),              vc(11),           27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};

int getnumber(const char *prompt,int initialval)
{
    cancelgetnum=true;
    char buf[20];
    sprintf(buf,"%d",initialval);
    getnum_dlg[0].dp=(void *)prompt;
    getnum_dlg[0].dp2=lfont;
    getnum_dlg[2].dp=(void *)buf;
    
    if(is_large)
        large_dialog(getnum_dlg);
        
    int ret=zc_popup_dialog(getnum_dlg,2);
    
    if(ret!=0&&ret!=4)
    {
        cancelgetnum=false;
    }
    
    if(ret==3)
        return atoi(buf);
        
    return initialval;
}

int gettilepagenumber(const char *prompt, int initialval)
{
    char buf[20];
    sprintf(buf,"%d",initialval);
    getnum_dlg[0].dp=(void *)prompt;
    getnum_dlg[0].dp2=lfont;
    getnum_dlg[2].dp=buf;
    
    if(is_large)
        large_dialog(getnum_dlg);
        
    int ret = zc_popup_dialog(getnum_dlg,2);
    
    if(ret==3)
        return atoi(buf);
        
    return -1;
}

int gethexnumber(const char *prompt,int initialval)
{
    cancelgetnum=true;
    char buf[20];
    sprintf(buf,"%X",initialval);
    getnum_dlg[0].dp=(void *)prompt;
    getnum_dlg[0].dp2=lfont;
    getnum_dlg[2].dp=(void *)buf;
    
    if(is_large)
        large_dialog(getnum_dlg);
        
    int ret=zc_popup_dialog(getnum_dlg,2);
    
    if(ret!=0&&ret!=4)
    {
        cancelgetnum=false;
    }
    
    if(ret==3)
        return xtoi(buf);
        
    return initialval;
}

void update_combo_cycling()
{
    Map.update_combo_cycling();
}

void update_freeform_combos()
{
    Map.update_freeform_combos();
}

bool layers_valid(mapscr *tempscr)
{
    for(int i=0; i<6; i++)
    {
        if(tempscr->layermap[i]>map_count)
        {
            return false;
        }
    }
    
    return true;
}

void fix_layers(mapscr *tempscr, bool showwarning)
{
    char buf[80]="layers have been changed: ";
    
    for(int i=0; i<6; i++)
    {
        if(tempscr->layermap[i]>map_count)
        {
            strcat(buf, "%d ");
            sprintf(buf, buf, i+1);
            tempscr->layermap[i]=0;
        }
    }
    
    if(showwarning)
    {
        jwin_alert("Invalid layers detected",
                   "One or more layers on this screen used",
                   "maps that do not exist. The settings of these",
                   buf, "O&K", NULL, 'o', 0, lfont);
    }
}

/***********************/
/*** dialog handlers ***/
/***********************/

extern const char *colorlist(int index, int *list_size);

static char autobackup_str_buf[32];
const char *autobackuplist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,10);
        
        if(index==0)
        {
            sprintf(autobackup_str_buf,"Disabled");
        }
        else
        {
            sprintf(autobackup_str_buf,"%2d",index);
        }
        
        return autobackup_str_buf;
    }
    
    *list_size=11;
    return NULL;
}

static char autosave_str_buf[32];
const char *autosavelist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,10);
        
        if(index==0)
        {
            sprintf(autosave_str_buf,"Disabled");
        }
        else
        {
            sprintf(autosave_str_buf,"%2d Minute%c",index,index>1?'s':0);
        }
        
        return autosave_str_buf;
    }
    
    *list_size=11;
    return NULL;
}

const char *autosavelist2(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,9);
        sprintf(autosave_str_buf,"%2d",index+1);
        return autosave_str_buf;
    }
    
    *list_size=10;
    return NULL;
}


static int options_1_list[] =
{
    // dialog control number
    4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, -1
};

static int options_2_list[] =
{
    // dialog control number
    31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, -1
};

static TABPANEL options_tabs[] =
{
    // (text)
    { (char *)" 1 ",       D_SELECTED,   options_1_list,  0, NULL },
    { (char *)" 2 ",       0,            options_2_list,  0, NULL },
    { NULL,                0,            NULL, 0, NULL }
};

static ListData autobackup_list(autobackuplist, &font);
static ListData autosave_list(autosavelist, &font);
static ListData autosave_list2(autosavelist2, &font);
static ListData color_list(colorlist, &font);
static ListData snapshotformat_list(snapshotformatlist, &font);

DIALOG options_dlg[] =
{
    /* (dialog proc)           (x)     (y)     (w)     (h)    (fg)        (bg)      (key)    (flags)    (d1)  (d2) (dp) */
    { jwin_win_proc,            0,      0,    260,    238,    vc(14),     vc(1),       0,    D_EXIT,     0,    0, (void *) "ZQuest Options",                                              NULL,   NULL                },
    { jwin_tab_proc,            4,     23,    252,    182,    vc(0),      vc(15),      0,    0,          0,    0, (void *) options_tabs,                                                  NULL, (void *)options_dlg },
    { jwin_button_proc,        60,    212,     61,     21,    vc(14),     vc(1),      13,    D_EXIT,     0,    0, (void *) "OK",                                                          NULL,   NULL                },
    { jwin_button_proc,       140,    212,     61,     21,    vc(14),     vc(1),      27,    D_EXIT,     0,    0, (void *) "Cancel",                                                      NULL,   NULL                },
    // 4
    { jwin_check_proc,         12,     44,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Mouse scroll",                                                NULL,   NULL                },
    { jwin_check_proc,         12,     54,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Save paths",                                                  NULL,   NULL                },
    { jwin_check_proc,         12,     64,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Palette cycle",                                               NULL,   NULL                },
    { jwin_check_proc,         12,     74,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Vsync",                                                       NULL,   NULL                },
    { jwin_check_proc,         12,     84,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Show Frames Per Second",                                      NULL,   NULL                },
    { jwin_check_proc,         12,     94,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Combo Brush",                                                 NULL,   NULL                },
    { jwin_check_proc,         12,    104,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Floating Brush",                                              NULL,   NULL                },
    { jwin_check_proc,         12,    114,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Reload Last Quest",                                                 NULL,   NULL                },
    { jwin_check_proc,         12,    124,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Show Misaligns",                                              NULL,   NULL                },
    { jwin_check_proc,         12,    134,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Animate Combos",                                              NULL,   NULL                },
    { jwin_check_proc,         12,    144,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Overwrite Protection",                                        NULL,   NULL                },
    { jwin_check_proc,         12,    154,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Tile Protection",                                             NULL,   NULL                },
    { jwin_check_proc,         12,    164,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Use Static for Invalid Data",                                 NULL,   NULL                },
    { jwin_check_proc,         12,    174,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Use Small Mode",                                              NULL,   NULL                },
    { jwin_check_proc,         12,    184,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Show Ruleset Dialog When Creating New Quests",                NULL,   NULL                },
    { jwin_check_proc,         12,    194,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Enable Tooltips",                                             NULL,   NULL                },
    
    // 20
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    
    // 31
    { jwin_text_proc,          12,     48,    129,      9,    0,          0,           0,    0,          0,    0, (void *) "Auto-backup Retention:",                                      NULL,   NULL                },
    { jwin_droplist_proc,     120,     44,     73,     16,    0,          0,           0,    0,          0,    0, (void *) &autobackup_list,                                              NULL,   NULL                },
    { jwin_text_proc,          12,     66,    129,      9,    0,          0,           0,    0,          0,    0, (void *) "Auto-save Interval:",                                         NULL,   NULL                },
    { jwin_droplist_proc,     105,     62,     86,     16,    0,          0,           0,    0,          0,    0, (void *) &autosave_list,                                                NULL,   NULL                },
    { jwin_text_proc,          12,     84,    129,      9,    0,          0,           0,    0,          0,    0, (void *) "Auto-save Retention:",                                        NULL,   NULL                },
    { jwin_droplist_proc,     111,     80,     49,     16,    0,          0,           0,    0,          0,    0, (void *) &autosave_list2,                                               NULL,   NULL                },
    { jwin_check_proc,         12,     98,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Uncompressed Auto-saves",                                     NULL,   NULL                },
    { jwin_text_proc,          12,    112,    129,      9,    0,          0,           0,    0,          0,    0, (void *) "Grid Color:",                                                 NULL,   NULL                },
    { jwin_droplist_proc,      64,    108,    100,     16,    0,          0,           0,    0,          0,    0, (void *) &color_list,                                                   NULL,   NULL                },
    { jwin_text_proc,          12,    130,    129,      9,    0,          0,           0,    0,          0,    0, (void *) "Snapshot Format:",                                            NULL,   NULL                },
    { jwin_droplist_proc,      93,    126,     55,     16,    0,          0,           0,    0,          0,    0, (void *) &snapshotformat_list,                                          NULL,   NULL                },
    
    // 42
    { jwin_text_proc,          12,    148,    129,      9,    0,          0,           0,    0,          0,    0, (void *) "Keyboard Repeat Delay:",                                      NULL,   NULL                },
    { jwin_edit_proc,         121,    144,     36,     16,    0,          0,           0,    0,          5,    0,  NULL,                                                                   NULL,   NULL                },
    { jwin_text_proc,          12,    166,    129,      9,    0,          0,           0,    0,          0,    0, (void *) "Keyboard Repeat Rate:",                                       NULL,   NULL                },
    { jwin_edit_proc,         121,    162,     36,     16,    0,          0,           0,    0,          5,    0,  NULL,                                                                   NULL,   NULL                },
    { jwin_check_proc,         12,    184,    129,      9,    vc(14),     vc(1),       0,    0,          1,    0, (void *) "Undo in Steps",                                               NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { d_dummy_proc,             0,      0,      0,      0,    vc(14),     vc(1),       0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    
    { d_timer_proc,             0,      0,      0,      0,    0,          0,           0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                },
    { NULL,                     0,      0,      0,      0,    0,          0,           0,    0,          0,    0,  NULL,                                                                   NULL,   NULL                }
};

int onOptions()
{
    int OldAutoSaveInterval=AutoSaveInterval;
    // 2.55's and 3.0's own window (port/zqeditor/zq_options.cpp)
    if(zq_opt_on())
    {
        const int old_small = UseSmall;
        reset_combo_animations();
        reset_combo_animations2();
        const bool shown = zq_options_window();
        setup_combo_animations();
        setup_combo_animations2();
        
        if(shown)
        {
            set_keyboard_rate(KeyboardRepeatDelay,KeyboardRepeatRate);
            
            if(AutoSaveInterval!=OldAutoSaveInterval)
                time(&auto_save_time_start);
                
            save_config_file();
            refresh(rALL);
            
            if(UseSmall!=old_small)
                zq_switch_layout(UseSmall==0);
                
            return D_O_K;
        }
    }
    char kbdelay[80], kbrate[80];
    sprintf(kbdelay, "%d", KeyboardRepeatDelay);
    sprintf(kbrate, "%d", KeyboardRepeatRate);
    options_dlg[0].dp2=lfont;
    reset_combo_animations();
    reset_combo_animations2();
    go();
    options_dlg[4].flags = MouseScroll ? D_SELECTED : 0;
    options_dlg[5].flags = SavePaths ? D_SELECTED : 0;
    options_dlg[6].flags = CycleOn ? D_SELECTED : 0;
    options_dlg[7].flags = Vsync ? D_SELECTED : 0;
    options_dlg[8].flags = ShowFPS ? D_SELECTED : 0;
    options_dlg[9].flags = ComboBrush ? D_SELECTED : 0;
    options_dlg[10].flags = FloatBrush ? D_SELECTED : 0;
    options_dlg[11].flags = OpenLastQuest ? D_SELECTED : 0;
    options_dlg[12].flags = ShowMisalignments ? D_SELECTED : 0;
    options_dlg[13].flags = AnimationOn ? D_SELECTED : 0;
    options_dlg[14].flags = OverwriteProtection ? D_SELECTED : 0;
    options_dlg[15].flags = TileProtection ? D_SELECTED : 0;
    options_dlg[16].flags = InvalidStatic ? D_SELECTED : 0;
    options_dlg[17].flags = UseSmall ? D_SELECTED : 0;
    int OldUseSmall = UseSmall;
    options_dlg[18].flags = RulesetDialog ? D_SELECTED : 0;
    options_dlg[19].flags = EnableTooltips ? D_SELECTED : 0;
    options_dlg[32].d1 = vbound(AutoBackupRetention,0,10);
    options_dlg[34].d1 = AutoSaveInterval;
    options_dlg[36].d1 = vbound(AutoSaveRetention,0,9);
    options_dlg[37].flags = UncompressedAutoSaves ? D_SELECTED : 0;
    options_dlg[39].d1 = GridColor;
    options_dlg[41].d1 = SnapshotFormat;
    options_dlg[43].dp = kbdelay;
    options_dlg[45].dp = kbrate;
    options_dlg[46].flags = zq_opt.undo_steps ? D_SELECTED : 0;
    
    if(is_large)
        large_dialog(options_dlg);
        
    if(zc_popup_dialog(options_dlg,-1) == 2)
    {
        MouseScroll                = options_dlg[4].flags & D_SELECTED ? 1 : 0;
        SavePaths                  = options_dlg[5].flags & D_SELECTED ? 1 : 0;
        CycleOn                    = options_dlg[6].flags & D_SELECTED ? 1 : 0;
        Vsync                      = options_dlg[7].flags & D_SELECTED ? 1 : 0;
        ShowFPS                    = options_dlg[8].flags & D_SELECTED ? 1 : 0;
        ComboBrush                 = options_dlg[9].flags & D_SELECTED ? 1 : 0;
        FloatBrush                 = options_dlg[10].flags & D_SELECTED ? 1 : 0;
        OpenLastQuest              = options_dlg[11].flags & D_SELECTED ? 1 : 0;
        ShowMisalignments          = options_dlg[12].flags & D_SELECTED ? 1 : 0;
        AnimationOn                = options_dlg[13].flags & D_SELECTED ? 1 : 0;
        OverwriteProtection        = options_dlg[14].flags & D_SELECTED ? 1 : 0;
        TileProtection             = options_dlg[15].flags & D_SELECTED ? 1 : 0;
        InvalidStatic              = options_dlg[16].flags & D_SELECTED ? (InvalidStatic==2 ? 2 : 1) : 0;   // (2: the newer window's checkerboard)
        UseSmall                   = options_dlg[17].flags & D_SELECTED ? 1 : 0;
        RulesetDialog              = options_dlg[18].flags & D_SELECTED ? 1 : 0;
        EnableTooltips             = options_dlg[19].flags & D_SELECTED ? 1 : 0;
        if(options_dlg[32].d1!=vbound(AutoBackupRetention,0,10))
            AutoBackupRetention    = options_dlg[32].d1;
            
        AutoSaveInterval           = options_dlg[34].d1;
        
        if(options_dlg[36].d1!=vbound(AutoSaveRetention,0,9))
            AutoSaveRetention      = options_dlg[36].d1;
            
        UncompressedAutoSaves      = options_dlg[37].flags & D_SELECTED ? 1 : 0;
        GridColor                  = options_dlg[39].d1;
        SnapshotFormat             = options_dlg[41].d1;
        KeyboardRepeatDelay        = atoi(kbdelay);
        KeyboardRepeatRate         = atoi(kbrate);
        
        const int undo_steps = options_dlg[46].flags & D_SELECTED ? 1 : 0;
        
        if(undo_steps!=zq_opt.undo_steps)
        {
            zq_opt.undo_steps = undo_steps;
            Map.setCanPaste(false);         // (what was kept for the other way; it's undo's, whatever its name)
        }
        
        set_keyboard_rate(KeyboardRepeatDelay,KeyboardRepeatRate);
    }
    
    if(AutoSaveInterval!=OldAutoSaveInterval)
    {
        time(&auto_save_time_start);
    }
    
    save_config_file();
    setup_combo_animations();
    setup_combo_animations2();
    refresh(rALL);
    comeback();
    if(UseSmall!=OldUseSmall)
        zq_switch_layout(UseSmall==0);
    return D_O_K;
}
const char *dm_names[dm_max]=
{
    "Normal",
    "Relational",
    "Dungeon",
    "Alias",
    "Pool",
    "Auto"
};

// 2.55.17 and 3.0 quests: the Pool and Autocombo modes (upstream's dm_cpool and dm_auto), offered
// while the open quest's combo alias section holds combo pools (version 4) or autocombos (5).
// In them the alias list shows the quest's pools or autocombos in place of its aliases, and the
// map editor places a weighted random pick of the pool, or runs the autocombo's pattern
// (port/zqeditor/zq_autocombo_draw.cpp). 2.53 quests never see them.
static bool draw_mode_offered(int m)
{
    if(m==dm_cpool) return zq_cpool_quest_holds_pools();
    if(m==dm_auto) return zq_cpool_quest_holds_autos();
    return m>=0 && m<dm_max;
}

// The modes whose list is the alias list, the list's first entries per pane and its selection,
// and how many entries it has.
bool alias_list_mode()
{
    return draw_mode==dm_alias || draw_mode==dm_cpool || draw_mode==dm_auto;
}

int *alias_listpos()
{
    return draw_mode==dm_cpool ? combo_pool_listpos : draw_mode==dm_auto ? combo_auto_listpos : combo_alistpos;
}

int &alias_sel()
{
    return draw_mode==dm_cpool ? combo_pool_pos : draw_mode==dm_auto ? combo_auto_pos : combo_apos;
}

const int ZQ_MAXCOMBOPOOLS=8192, ZQ_MAXAUTOCOMBOS=8192;    // as zq_autocombo.h

int alias_list_max()
{
    return draw_mode==dm_cpool ? ZQ_MAXCOMBOPOOLS : draw_mode==dm_auto ? ZQ_MAXAUTOCOMBOS : MAXCOMBOALIASES;
}

// What a pool's or autocombo's cell shows (port/zqeditor/zq_autocombo_draw.cpp): a pool's
// first combo, an autocombo's display combo (cid -1: nothing), and a mark: -1 an autocombo that
// isn't valid, 1-9 Pancake and Complex Mountains' height.

void draw_cpool_list_cell(BITMAP *dest, int index, int x, int y)
{
    int cid=-1, cs=CSet, mark=0;
    zq_cpool_list_cell(draw_mode==dm_auto ? 1 : 0, index, cid, cs, mark);

    if(cid>=0)
        put_combo(dest,x,y,cid,cs,Flags&(cFLAGS|cWALK),0);
    else
        rectfill(dest,x,y,x+15,y+15,vc(0));

    if(mark<0)
        textprintf_shadowed_ex(dest,sfont,x+11,y+1,vc(12),vc(0),-1,"!");
    else if(mark>0)
        textprintf_shadowed_ex(dest,sfont,x+1,y+9,vc(15),vc(0),-1,"%d",mark);
}

// The combo preview in the Pool and Autocombo modes.
int cpool_preview_combo(int *cset)
{
    int cid=-1, cs=CSet, mark=0;
    zq_cpool_list_cell(draw_mode==dm_auto ? 1 : 0, alias_sel(), cid, cs, mark);

    if(cset)
        *cset=cs;

    return cid<0 ? 0 : cid;
}

int cpool_preview_cset()
{
    int cs=CSet;
    cpool_preview_combo(&cs);
    return cs;
}

void cpool_preview_text(char *l1, char *l2, char *l3, int n)
{
    zq_cpool_describe(draw_mode==dm_auto ? 1 : 0, alias_sel(), l1, l2, l3, n);
}

byte relational_tile_grid[11+(rtgyo*2)][16+(rtgxo*2)];

void fix_drawing_mode_menu()
{
    // the Pool and Autocombo entries only for a quest whose format holds them (a nameless entry
    // ends the menu)
    drawing_mode_menu[dm_cpool].text = draw_mode_offered(dm_cpool) ? (char *)"Combo &Pool" : NULL;
    drawing_mode_menu[dm_auto].text = draw_mode_offered(dm_cpool) && draw_mode_offered(dm_auto) ? (char *)"&Autocombo" : NULL;

    if(!draw_mode_offered(draw_mode))
        draw_mode=dm_normal;

    for(int i=0; i<dm_max; ++i)
    {
        drawing_mode_menu[i].flags=0;
    }
    
    drawing_mode_menu[draw_mode].flags=D_SELECTED;
}

// After every load (port/zqeditor/zq_cpool.cpp): the modes the quest's format offers.
void zq_fix_drawing_modes()
{
    fix_drawing_mode_menu();
    
    // (a flag picked in a newer quest, which this one hasn't)
    if(!zq255_quest_is_newer() && Flag>=mfMAX)
    {
        Flag=1;
        setFlagColor();
    }
}

int onDrawingMode()
{
    do
    {
        draw_mode=(draw_mode+1)%dm_max;
    }
    while(!draw_mode_offered(draw_mode));

    if(draw_mode==dm_auto)
        zq_autocombo_height=zq_autocombo_default_height(combo_auto_pos);

    memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
    fix_drawing_mode_menu();
    restore_mouse();
    return D_O_K;
}

int onDrawingModeNormal()
{
    draw_mode=dm_normal;
    memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
    fix_drawing_mode_menu();
    restore_mouse();
    return D_O_K;
}

int onDrawingModeRelational()
{
    if(draw_mode==dm_relational)
    {
        return onDrawingModeNormal();
    }
    
    draw_mode=dm_relational;
    memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
    fix_drawing_mode_menu();
    restore_mouse();
    return D_O_K;
}

int onDrawingModeDungeon()
{
    if(draw_mode==dm_dungeon)
    {
        return onDrawingModeNormal();
    }
    
    draw_mode=dm_dungeon;
    memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
    fix_drawing_mode_menu();
    restore_mouse();
    return D_O_K;
}

int onDrawingModeAlias()
{
    if(draw_mode==dm_alias)
    {
        return onDrawingModeNormal();
    }
    
    draw_mode=dm_alias;
    alias_cset_mod=0;
    memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
    fix_drawing_mode_menu();
    restore_mouse();
    return D_O_K;
}

int onDrawingModePool()
{
    if(draw_mode==dm_cpool || !draw_mode_offered(dm_cpool))
    {
        return onDrawingModeNormal();
    }

    draw_mode=dm_cpool;
    memset(relational_tile_grid,0,(11+(rtgyo*2))*(16+(rtgxo*2)));
    fix_drawing_mode_menu();
    restore_mouse();
    return D_O_K;
}

int onDrawingModeAuto()
{
    if(draw_mode==dm_auto || !draw_mode_offered(dm_auto))
    {
        return onDrawingModeNormal();
    }

    draw_mode=dm_auto;
    zq_autocombo_height=zq_autocombo_default_height(combo_auto_pos);
    memset(relational_tile_grid,0,(11+(rtgyo*2))*(16+(rtgxo*2)));
    fix_drawing_mode_menu();
    restore_mouse();
    return D_O_K;
}

int onReTemplate()
{
    if(jwin_alert("Confirm Overwrite","Apply NES Dungeon template to","all screens on this map?",NULL,"&Yes","&No",'y','n',lfont)==1)
    {
        Map.TemplateAll();
        refresh(rALL);
    }
    
    return D_O_K;
}

bool zq_undo_in_steps();     // port/zqeditor/zq_undo.cpp

int onUndo()
{
    if(zq_undo_in_steps())
    {
        if(Map.UndoStep(false))
            saved=false;
    }
    else
        Map.Uhuilai();
        
    refresh(rALL);
    return D_O_K;
}

// Edit > Redo. With undo in steps turned off (Etc > Options in 2.53's interface), where Undo pressed
// again makes the change again, that.
int onRedo()
{
    if(!zq_undo_in_steps())
        return onUndo();
        
    if(Map.UndoStep(true))
        saved=false;
        
    refresh(rALL);
    return D_O_K;
}

extern short ffposx[Q30_MAXFFCS];
extern short ffposy[Q30_MAXFFCS];
extern long ffprvx[Q30_MAXFFCS];
extern long ffprvy[Q30_MAXFFCS];

int onCopy()
{
    if(prv_mode)
    {
        Map.set_prvcmb(Map.get_prvcmb()==0?1:0);
        
        for(int i=0; i<Q30_MAXFFCS; i++)
        {
            ffposx[i]=-1000;
            ffposy[i]=-1000;
            ffprvx[i]=-10000000;
            ffprvy[i]=-10000000;
        }
        
        return D_O_K;
    }
    
    Map.Copy();
    return D_O_K;
}

int onH()
{
    return D_O_K;
}

int onPaste()
{
    {
        Map.Paste();
        refresh(rALL);
    }
    return D_O_K;
}

int onPasteAll()
{
    Map.PasteAll();
    refresh(rALL);
    return D_O_K;
}

int onPasteToAll()
{
    Map.PasteToAll();
    refresh(rALL);
    return D_O_K;
}

int onPasteAllToAll()
{
    Map.PasteAllToAll();
    refresh(rALL);
    return D_O_K;
}

int onPasteUnderCombo()
{
    Map.PasteUnderCombo();
    refresh(rALL);
    return D_O_K;
}

int onPasteSecretCombos()
{
    Map.PasteSecretCombos();
    refresh(rALL);
    return D_O_K;
}

int onPasteFFCombos()
{
    Map.PasteFFCombos();
    refresh(rALL);
    return D_O_K;
}

int onPasteWarps()
{
    Map.PasteWarps();
    refresh(rALL);
    return D_O_K;
}

int onPasteScreenData()
{
    Map.PasteScreenData();
    refresh(rALL);
    return D_O_K;
}

int onPasteWarpLocations()
{
    Map.PasteWarpLocations();
    refresh(rALL);
    return D_O_K;
}

int onPasteDoors()
{
    Map.PasteDoors();
    refresh(rALL);
    return D_O_K;
}

int onPasteLayers()
{
    Map.PasteLayers();
    refresh(rALL);
    return D_O_K;
}

int onPastePalette()
{
    Map.PastePalette();
    refresh(rALL);
    return D_O_K;
}

int onPasteRoom()
{
    Map.PasteRoom();
    refresh(rALL);
    return D_O_K;
}

int onPasteGuy()
{
    Map.PasteGuy();
    refresh(rALL);
    return D_O_K;
}

int onPasteEnemies()
{
    Map.PasteEnemies();
    refresh(rALL);
    return D_O_K;
}

int onDelete()
{
    restore_mouse();
    
    if(Map.CurrScr()->valid&mVALID)
    {
        if(jwin_alert("Confirm Delete","Delete this screen?", NULL, NULL, "Yes", "Cancel", 'y', 27,lfont) == 1)
        {
            Map.Ugo();
            Map.clearscr(Map.getCurrScr());
            refresh(rALL);
        }
    }
    
    memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
    saved=false;
    return D_O_K;
    
}

int onDeleteMap()
{
    if(jwin_alert("Confirm Delete","Clear this entire map?", NULL, NULL, "Yes", "Cancel", 'y', 27,lfont) == 1)
    {
        Map.clearmap(false);
        refresh(rALL);
        saved=false;
    }
    
    return D_O_K;
}

int onToggleDarkness()
{
    Map.CurrScr()->flags^=4;
    refresh(rMAP+rMENU);
    saved=false;
    return D_O_K;
}

int onIncMap()
{	
    int m=Map.getCurrMap();
    int oldcolor=Map.getcolor();
    Map.setCurrMap(m+1>=map_count?0:m+1);
    Map.setCurrScr(Map.getCurrScr()); //Needed to refresh the screen info. -Z ( 26th March, 2019 )
    Map.setlayertarget(); //Needed to refresh the screen info. -Z ( 26th March, 2019 )

    if(m!=Map.getCurrMap())
    {
        memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
    }
    
    int newcolor=Map.getcolor();
    
    if(newcolor!=oldcolor)
    {
        rebuild_trans_table();
    }
    refresh(rALL);
    return D_O_K;
}

int onDecMap()
{

    int m=Map.getCurrMap();
	
    int oldcolor=Map.getcolor();
    Map.setCurrMap((m-1<0)?map_count-1:zc_min(m-1,map_count-1));
    Map.setCurrScr(Map.getCurrScr()); //Needed to refresh the screen info. -Z ( 26th March, 2019 )
    Map.setlayertarget(); //Needed to refresh the screen info. -Z ( 26th March, 2019 )

    if(m!=Map.getCurrMap())
    {
        memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
    }
    
    int newcolor=Map.getcolor();
    
    if(newcolor!=oldcolor)
    {
        rebuild_trans_table();
    }
    
    refresh(rALL);
    return D_O_K;
}


int onDefault_Pals()
{
    if(jwin_alert("Confirm Reset","Reset all palette data?", NULL, NULL, "Yes", "Cancel", 'y', 27,lfont) == 1)
    {
        saved=false;
        
        if(!init_colordata(true, &header, &misc))
        {
            jwin_alert("Error","Palette reset failed.",NULL,NULL,"O&K",NULL,'k',0,lfont);
        }
        
        refresh_pal();
    }
    
    return D_O_K;
}

int onDefault_Combos()
{
    if(jwin_alert("Confirm Reset","Reset combo data?", NULL, NULL, "Yes", "Cancel", 'y', 27,lfont) == 1)
    {
        saved=false;
        
        if(!init_combos(true, &header))
        {
            jwin_alert("Error","Combo reset failed.",NULL,NULL,"O&K",NULL,'k',0,lfont);
        }
        
        refresh(rALL);
    }
    
    return D_O_K;
}

void zq255_forget_item_edits();     // port/zqeditor/zqw_items.cpp
void zq255_forget_guy_edits();      // port/zqeditor/zqw_guys.cpp

int onDefault_Items()
{
    if(jwin_alert("Confirm Reset","Reset all items?", NULL, NULL, "Yes", "Cancel", 'y', 27,lfont) == 1)
    {
        saved=false;
        zq255_forget_item_edits();     // a newer quest's edited records would override the reset
        reset_items(true, &header);
    }
    
    return D_O_K;
}

int onDefault_Weapons()
{
    if(jwin_alert("Confirm Reset","Reset weapon/misc. sprite data?", NULL, NULL, "Yes", "Cancel", 'y', 27,lfont) == 1)
    {
        saved=false;
        reset_wpns(true, &header);
    }
    
    return D_O_K;
}

int onDefault_Guys()
{
    if(jwin_alert("Confirm Reset","Reset all enemy/NPC data?", NULL, NULL, "Yes", "Cancel", 'y', 27,lfont) == 1)
    {
        saved=false;
        zq255_forget_guy_edits();
        reset_guys();
    }
    
    return D_O_K;
}


int onDefault_Tiles()
{
    if(jwin_alert("Confirm Reset","Reset all tiles?", NULL, NULL, "Yes", "Cancel", 'y', 27,lfont) == 1)
    {
        saved=false;
        
        if(!init_tiles(true, &header))
        {
            jwin_alert("Error","Tile reset failed.",NULL,NULL,"O&K",NULL,'k',0,lfont);
        }
        
        refresh(rALL);
    }
    
    return D_O_K;
}

int onDefault_SFX()
{
    if(jwin_alert("Confirm Reset","Reset all sound effects?", NULL, NULL, "Yes", "Cancel", 'y', 27,lfont) == 1)
    {
        saved=false;
        if(zq_sounds_default())     // (a quest that says how many sounds it has)
            return D_O_K;
        SAMPLE *temp_sample;
        
        for(int i=1; i<WAV_COUNT; i++)
        {
            temp_sample = (SAMPLE *)sfxdata[zc_min(i,Z35)].dat;
            change_sfx(&customsfxdata[i], temp_sample);
            sprintf(sfx_string[i],"s%03d",i);
            
            if(i<Z35)
                strcpy(sfx_string[i], old_sfx_string[i-1]);
                
            memset(customsfxflag, 0, WAV_COUNT>>3);
        }
    }
    
    return D_O_K;
}


int onDefault_MapStyles()
{
    if(jwin_alert("Confirm Reset","Reset all map styles?", NULL, NULL, "Yes", "Cancel", 'y', 27,lfont) == 1)
    {
        saved=false;
        reset_mapstyles(true, &misc);
    }
    
    return D_O_K;
}


// The keys that change the screen's level palette, off in 2.55 and 3.0 until Etc > Options turns them on.
bool lpal_keys_off()
{
    if(!zq_opt_on() || !zq_opt.lpal_keys_off)
        return false;
        
    restore_mouse();
    jwin_alert("Level Palette Shortcuts","You currently have level palette shortcuts disabled.","These can be re-enabled in 'Etc->Options', on the","toggle 'Disable Level Palette Shortcuts'.","O&K",NULL,'k',0,lfont);
    return true;
}

int on0()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(0);
    refresh(rSCRMAP);
    return D_O_K;
}
int on1()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(1);
    refresh(rSCRMAP);
    return D_O_K;
}
int on2()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(2);
    refresh(rSCRMAP);
    return D_O_K;
}
int on3()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(3);
    refresh(rSCRMAP);
    return D_O_K;
}
int on4()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(4);
    refresh(rSCRMAP);
    return D_O_K;
}
int on5()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(5);
    refresh(rSCRMAP);
    return D_O_K;
}

int on6()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(6);
    refresh(rSCRMAP);
    return D_O_K;
}
int on7()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(7);
    refresh(rSCRMAP);
    return D_O_K;
}
int on8()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(8);
    refresh(rSCRMAP);
    return D_O_K;
}
int on9()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(9);
    refresh(rSCRMAP);
    return D_O_K;
}
int on10()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(10);
    refresh(rSCRMAP);
    return D_O_K;
}
int on11()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(11);
    refresh(rSCRMAP);
    return D_O_K;
}
int on12()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(12);
    refresh(rSCRMAP);
    return D_O_K;
}
int on13()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(13);
    refresh(rSCRMAP);
    return D_O_K;
}
int on14()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(14);
    refresh(rSCRMAP);
    return D_O_K;
}

int on15()
{
    if(lpal_keys_off())
        return D_O_K;
        
    saved=false;
    Map.setcolor(15);
    refresh(rSCRMAP);
    return D_O_K;
}

int onLeft()
{
    int tempcurrscr=Map.getCurrScr();
    
    if(!key[KEY_LSHIFT] && !key[KEY_RSHIFT])
    {
        Map.scroll(2);
        
        if(tempcurrscr!=Map.getCurrScr())
        {
            memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
        }
        
        refresh(rALL);
    }
    else if((First[current_combolist]>0)&&(!alias_list_mode()))
    {
        First[current_combolist]-=1;
        clear_tooltip();
        refresh(rCOMBOS);
    }
    else if((alias_listpos()[current_comboalist]>0)&&(alias_list_mode()))
    {
        alias_listpos()[current_comboalist]-=1;
        clear_tooltip();
        refresh(rCOMBOS);
    }
    
    clear_keybuf();
    return D_O_K;
}

int onRight()
{
    int tempcurrscr=Map.getCurrScr();
    
    if(!key[KEY_LSHIFT] && !key[KEY_RSHIFT])
    {
        Map.scroll(3);
        
        if(tempcurrscr!=Map.getCurrScr())
        {
            memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
        }
        
        refresh(rALL);
    }
    else if((First[current_combolist]<(MAXCOMBOS-(combolist[0].w*combolist[0].h)))&&(!alias_list_mode()))
    {
        First[current_combolist]+=1;
        clear_tooltip();
        refresh(rCOMBOS);
    }
    else if((alias_listpos()[current_comboalist]<(alias_list_max()-(combolist[0].w*combolist[0].h)))&&(alias_list_mode()))
    {
        alias_listpos()[current_comboalist]+=1;
        clear_tooltip();
        refresh(rCOMBOS);
    }
    
    clear_keybuf();
    return D_O_K;
}

int onUp()
{
    int tempcurrscr=Map.getCurrScr();
    
    if(!key[KEY_LSHIFT] && !key[KEY_RSHIFT])
    {
        Map.scroll(0);
        
        if(tempcurrscr!=Map.getCurrScr())
        {
            memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
        }
        
        refresh(rALL);
    }
    else if((First[current_combolist]>0)&&(!alias_list_mode()))
    {
        First[current_combolist]-=zc_min(First[current_combolist],combolist[0].w);
        clear_tooltip();
        
        refresh(rCOMBOS);
    }
    else if((alias_listpos()[current_comboalist]>0)&&(alias_list_mode()))
    {
        alias_listpos()[current_comboalist]-=zc_min(alias_listpos()[current_comboalist],combolist[0].w);
        clear_tooltip();
        refresh(rCOMBOS);
    }
    
    clear_keybuf();
    return D_O_K;
}

int onDown()
{
    int tempcurrscr=Map.getCurrScr();
    
    if(!key[KEY_LSHIFT] && !key[KEY_RSHIFT])
    {
        Map.scroll(1);
        
        if(tempcurrscr!=Map.getCurrScr())
        {
            memset(relational_tile_grid,(draw_mode==dm_relational?1:0),(11+(rtgyo*2))*(16+(rtgxo*2)));
        }
        
        refresh(rALL);
    }
    else if((First[current_combolist]<(MAXCOMBOS-(combolist[0].w*combolist[0].h)))&&(!alias_list_mode()))
    {
        First[current_combolist]+=zc_min((MAXCOMBOS-combolist[0].w)-First[current_combolist],combolist[0].w);
        clear_tooltip();
        refresh(rCOMBOS);
    }
    else if((alias_listpos()[current_comboalist]<(alias_list_max()-(comboaliaslist[0].w*comboaliaslist[0].h)))&&(alias_list_mode()))
    {
        alias_listpos()[current_comboalist]+=zc_min((alias_list_max()-combolist[0].w)-alias_listpos()[current_comboalist],combolist[0].w);
        clear_tooltip();
        refresh(rCOMBOS);
    }
    
    clear_keybuf();
    return D_O_K;
}

int onPgUp()
{
    if(!key[KEY_LSHIFT] && !key[KEY_RSHIFT] &&
            !key[KEY_ZC_LCONTROL] && !key[KEY_ZC_RCONTROL] && !is_large)
    {
        menutype=wrap(menutype-1,0,m_menucount-1);
        refresh(rMENU);
    }
    else if((First[current_combolist]>0)&&(!alias_list_mode()))
    {
        if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
        {
            First[current_combolist]-=zc_min(First[current_combolist],256);
            clear_tooltip();
        }
        else
        {
            First[current_combolist]-=zc_min(First[current_combolist],(combolist[0].w*combolist[0].h));
            clear_tooltip();
        }
        
        refresh(rCOMBOS);
    }
    else if((alias_listpos()[current_comboalist]>0)&&(alias_list_mode()))
    {
        if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
        {
            alias_listpos()[current_comboalist]=0;
            clear_tooltip();
        }
        else
        {
            alias_listpos()[current_comboalist]-=zc_min(alias_listpos()[current_comboalist],(comboaliaslist[0].w*comboaliaslist[0].h));
            clear_tooltip();
        }
        
        refresh(rCOMBOS);
    }
    
    return D_O_K;
}

int onPgDn()
{
    if(!key[KEY_LSHIFT] && !key[KEY_RSHIFT] &&
            !key[KEY_ZC_LCONTROL] && !key[KEY_ZC_RCONTROL] && !is_large)
    {
        menutype=wrap(menutype+1,0,m_menucount-1);
        refresh(rMENU);
    }
    else if((First[current_combolist]<(MAXCOMBOS-(combolist[0].w*combolist[0].h)))&&(!alias_list_mode()))
    {
        if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
        {
            First[current_combolist]=zc_min((MAXCOMBOS-combolist[0].w*combolist[0].h),First[current_combolist]+256);
            clear_tooltip();
        }
        else
        {
            First[current_combolist]=zc_min((MAXCOMBOS-(combolist[0].w*combolist[0].h)),First[current_combolist]+(combolist[0].w*combolist[0].h));
            clear_tooltip();
        }
        
        refresh(rCOMBOS);
    }
    else if((alias_listpos()[current_comboalist]<(alias_list_max()-(comboaliaslist[0].w*comboaliaslist[0].h)))&&(alias_list_mode()))
    {
        if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
        {
            alias_listpos()[current_comboalist]=alias_list_max()-(comboaliaslist[0].w*comboaliaslist[0].h);
            clear_tooltip();
        }
        else
        {
            alias_listpos()[current_comboalist]=zc_min((alias_list_max()-(comboaliaslist[0].w*comboaliaslist[0].h)),alias_listpos()[current_comboalist]+(comboaliaslist[0].w*comboaliaslist[0].h));
            clear_tooltip();
        }
        
        refresh(rCOMBOS);
    }
    
    return D_O_K;
}

int onIncreaseCSet()
{
    if(!key[KEY_LSHIFT] && !key[KEY_RSHIFT] &&
            !key[KEY_ZC_LCONTROL] && !key[KEY_ZC_RCONTROL] &&
            !key[KEY_ALT] && !key[KEY_ALTGR])
    {
        if(draw_mode!=dm_alias)
        {
            CSet=wrap(CSet+1,0,zq_last_cset());
            refresh(rCOMBOS+rMENU+rCOMBO);
        }
        else
        {
            alias_cset_mod=wrap(alias_cset_mod+1,0,zq_last_cset());
        }
    }
    else if(key[KEY_LSHIFT] || key[KEY_RSHIFT])
    {
        int drawmap, drawscr;
        
        if(CurrentLayer==0)
        {
            drawmap=Map.getCurrMap();
            drawscr=Map.getCurrScr();
        }
        else
        {
            drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
            drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
            
            if(drawmap<0)
            {
                return D_O_K;
            }
        }
        
        if(!(Map.AbsoluteScr(drawmap, drawscr)->valid&mVALID))
        {
            return D_O_K;
        }
        
        saved=false;
        Map.Ugo();
        int changeby=1;
        
        if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
        {
            changeby*=16;
        }
        
        if(key[KEY_ALT] || key[KEY_ALTGR])
        {
            changeby*=256;
        }
        
        for(int i=0; i<176; i++)
        {
            int temp=Map.AbsoluteScr(drawmap, drawscr)->data[i];
            
            temp+=changeby;
            
            if(temp>=MAXCOMBOS)
            {
                temp=temp-MAXCOMBOS;
            }
            
            Map.AbsoluteScr(drawmap, drawscr)->data[i]=temp;
        }
        
        refresh(rMAP+rSCRMAP);
    }
    
    return D_O_K;
}

int onDecreaseCSet()
{
    if(!key[KEY_LSHIFT] && !key[KEY_RSHIFT] &&
            !key[KEY_ZC_LCONTROL] && !key[KEY_ZC_RCONTROL] &&
            !key[KEY_ALT] && !key[KEY_ALTGR])
    {
        if(draw_mode!=dm_alias)
        {
            CSet=wrap(CSet-1,0,zq_last_cset());
            refresh(rCOMBOS+rMENU+rCOMBO);
        }
        else
        {
            alias_cset_mod=wrap(alias_cset_mod-1,0,zq_last_cset());
        }
    }
    else if(key[KEY_LSHIFT] || key[KEY_RSHIFT])
    {
        int drawmap, drawscr;
        
        if(CurrentLayer==0)
        {
            drawmap=Map.getCurrMap();
            drawscr=Map.getCurrScr();
        }
        else
        {
            drawmap=Map.CurrScr()->layermap[CurrentLayer-1]-1;
            drawscr=Map.CurrScr()->layerscreen[CurrentLayer-1];
            
            if(drawmap<0)
            {
                return D_O_K;
            }
        }
        
        if(!(Map.AbsoluteScr(drawmap, drawscr)->valid&mVALID))
        {
            return D_O_K;
        }
        
        saved=false;
        Map.Ugo();
        int changeby=1;
        
        if(key[KEY_ZC_LCONTROL] || key[KEY_ZC_RCONTROL])
        {
            changeby*=16;
        }
        
        if(key[KEY_ALT] || key[KEY_ALTGR])
        {
            changeby*=256;
        }
        
        for(int i=0; i<176; i++)
        {
            int temp=Map.AbsoluteScr(drawmap, drawscr)->data[i];
            temp-=changeby;
            
            if(temp<0)
            {
                temp=MAXCOMBOS+temp;
            }
            
            Map.AbsoluteScr(drawmap, drawscr)->data[i]=temp;
        }
        
        refresh(rMAP+rSCRMAP);
    }
    
    return D_O_K;
}

int onGotoPage()
{
    int choosepage=getnumber("Scroll to Combo Page", 0);
    
    if(!cancelgetnum)
    {
        int page=(zc_min(choosepage,COMBO_PAGES-1));
        First[current_combolist]=page<<8;
    }
    
    return D_O_K;
}

bool getname(const char *prompt,const char *ext,EXT_LIST *list,const char *def,bool usefilename)
{
    go();
    int ret=0;
    ret = getname_nogo(prompt,ext,list,def,usefilename);
    comeback();
    return ret != 0;
}


bool getname_nogo(const char *prompt,const char *ext,EXT_LIST *list,const char *def,bool usefilename)
{
    if(def!=temppath)
        strcpy(temppath,def);
        
    if(!usefilename)
    {
        int i=(int)strlen(temppath);
        
        while(i>=0 && temppath[i]!='\\' && temppath[i]!='/')
            temppath[i--]=0;
    }
    
    //  int ret = file_select_ex(prompt,temppath,ext,255,-1,-1);
    int ret=0;
    int sel=0;
    
    if(list==NULL)
    {
        ret = jwin_file_select_ex(prompt,temppath,ext,2048,-1,-1,lfont);
    }
    else
    {
        ret = jwin_file_browse_ex(prompt, temppath, list, &sel, 2048, -1, -1, lfont);
    }
    
    return ret!=0;
}


static char track_number_str_buf[MIDI_TRACK_BUFFER_SIZE];
const char *tracknumlist(int index, int *list_size)
{
    if(index>=0)
    {
        bound(index,0,255);
        sprintf(track_number_str_buf,"%02d",index+1);
        return track_number_str_buf;
    }
    
    *list_size=zcmusic_get_tracks(zcmusic);
    return NULL;
}

static ListData tracknum_list(tracknumlist, &font);

DIALOG change_track_dlg[] =
{
    // (dialog proc)     (x)   (y)   (w)   (h)   (fg)     (bg)    (key)    (flags)     (d1)           (d2)     (dp)
    { jwin_win_proc,      60-12,   40,   200-16,  72,  vc(14),  vc(1),  0,       D_EXIT,          0,             0, (void *) "Select Track", NULL, NULL },
    { d_timer_proc,         0,    0,     0,    0,    0,       0,       0,       0,          0,          0,         NULL, NULL, NULL },
    { jwin_droplist_proc, 72-12,   60+4,   161,  16,   jwin_pal[jcTEXTFG],  jwin_pal[jcTEXTBG],  0,       0,     0,             0, (void *) &tracknum_list, NULL, NULL },
    { jwin_button_proc,   70,   87,  61,   21,   vc(14),  vc(1),  13,      D_EXIT,     0,             0, (void *) "OK", NULL, NULL },
    { jwin_button_proc,   150,  87,  61,   21,   vc(14),  vc(1),  27,      D_EXIT,     0,             0, (void *) "Cancel", NULL, NULL },
    { NULL,                 0,    0,    0,    0,   0,       0,       0,       0,          0,             0,       NULL,                           NULL,  NULL }
};
//  return list_dlg[2].d1;

int changeTrack()
{
    restore_mouse();
    change_track_dlg[0].dp2=lfont;
    change_track_dlg[2].d1=gme_track;
    
    if(is_large) large_dialog(change_track_dlg);
    
    if(zc_popup_dialog(change_track_dlg,2)==3)
    {
        gme_track=change_track_dlg[2].d1;
        zcmusic_change_track(zcmusic, gme_track);
    }
    
    return D_O_K;
}


int playMusic()
{
    char *ext;
    bool ismidi=false;
    char allmusic_types[256];
    sprintf(allmusic_types, "%s;mid", zcmusic_types);
    
    if(getname("Load Music",(char*)allmusic_types,NULL,midipath,false))
    {
        strcpy(midipath,temppath);
        
        ext=get_extension(midipath);
        
        if(
            (stricmp(ext,"ogg")==0)||
            (stricmp(ext,"mp3")==0)||
            (stricmp(ext,"it")==0)||
            (stricmp(ext,"xm")==0)||
            (stricmp(ext,"s3m")==0)||
            (stricmp(ext,"mod")==0)||
            (stricmp(ext,"spc")==0)||
            (stricmp(ext,"gym")==0)||
            (stricmp(ext,"nsf")==0)||
            (stricmp(ext,"gbs")==0)||
            (stricmp(ext,"vgm")==0)
        )
        {
            ismidi=false;
        }
        else if((stricmp(ext,"mid")==0))
        {
            ismidi=true;
        }
        else
        {
            return D_O_K;
        }
        
        stop_midi();
        
        if(zcmusic != NULL)
        {
            zcmusic_stop(zcmusic);
            zcmusic_unload_file(zcmusic);
            zcmusic = NULL;
        }
        
        if(ismidi)
        {
            packfile_password("");
            if((song=load_midi(midipath))!=NULL)
            {
                if(play_midi(song,true)==0)
                {
                    etc_menu[8].flags =
                        commands[cmdPlayTune].flags = 0;
                        
                    etc_menu[9].flags = D_SELECTED;
                    commands[cmdPlayMusic].flags = 0;
                    
                    etc_menu[10].flags =
                        commands[cmdChangeTrack].flags = D_DISABLED;
                }
            }
        }
        else
        {
            gme_track=0;
            zcmusic = (ZCMUSIC*)zcmusic_load_file(midipath);
            
            if(zcmusic!=NULL)
            {
                etc_menu[8].flags =
                    commands[cmdPlayTune].flags = 0;
                    
                etc_menu[9].flags=D_SELECTED;
                commands[cmdPlayMusic].flags = 0;
                
                etc_menu[10].flags =
                    commands[cmdChangeTrack].flags = (zcmusic_get_tracks(zcmusic)<2)?D_DISABLED:0;
                    
                zcmusic_play(zcmusic, midi_volume);
            }
        }
    }
    
    return D_O_K;
}

// It took awhile to get these values right, so no meddlin'!
int playTune1()
{
    return playTune(0);
}
int playTune2()
{
    return playTune(81);
}
int playTune3()
{
    return playTune(233);
}
int playTune4()
{
    return playTune(553);
}
int playTune5()
{
    return playTune(814);
}
int playTune6()
{
    return playTune(985);
}
int playTune7()
{
    return playTune(1153);
}
int playTune8()
{
    return playTune(1333);
}
int playTune9()
{
    return playTune(1556);
}
int playTune10()
{
    return playTune(1801);
}
int playTune11()
{
    return playTune(2069);
}
int playTune12()
{
    return playTune(2189);
}
int playTune13()
{
    return playTune(2569);
}
int playTune14()
{
    return playTune(2753);
}
int playTune15()
{
    return playTune(2856);
}
int playTune16()
{
    return playTune(3042);
}
int playTune17()
{
    return playTune(3125);
}
int playTune18()
{
    return playTune(3217);
}
int playTune19()
{
    return playTune(3296);
}

int playTune(int pos)
{
    stop_midi();
    
    if(zcmusic != NULL)
    {
        zcmusic_stop(zcmusic);
        zcmusic_unload_file(zcmusic);
        zcmusic = NULL;
    }
    
    if(play_midi((MIDI*)zcdata[THETRAVELSOFLINK_MID].dat,true)==0)
    {
        midi_seek(pos);
        
        etc_menu[8].flags = D_SELECTED;
        commands[cmdPlayTune].flags = 0;
        
        etc_menu[9].flags =
            commands[cmdPlayMusic].flags = 0;
            
        etc_menu[10].flags =
            commands[cmdChangeTrack].flags = D_DISABLED;
    }
    
    return D_O_K;
}

int stopMusic()
{
    stop_midi();
    
    if(zcmusic != NULL)
    {
        zcmusic_stop(zcmusic);
        zcmusic_unload_file(zcmusic);
        zcmusic = NULL;
    }
    
    etc_menu[8].flags =
        etc_menu[9].flags =
            commands[cmdPlayTune].flags =
                commands[cmdPlayMusic].flags = 0;
                
    etc_menu[10].flags =
        commands[cmdChangeTrack].flags = D_DISABLED;
    return D_O_K;
}

int onTemplates()
{
    edit_qt();
    return D_O_K;
}

//  +----------+
//  |          |
//  | View Pic |
//  |          |
//  |          |
//  |          |
//  +----------+

BITMAP *pic=NULL;
BITMAP *bmap=NULL;
PALETTE picpal;
PALETTE mappal;
int  picx=0,picy=0,mapx=0,mapy=0,pblack,pwhite;

double picscale=1.0,mapscale=1.0;
bool vp_showpal=true, vp_showsize=true, vp_center=true;
