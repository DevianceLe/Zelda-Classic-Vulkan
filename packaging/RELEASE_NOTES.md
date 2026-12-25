## What's new in X.17.1

The Android app plays your own quests now, and runs about three times faster.

**Android**

- Add your own quests: Browse > Add quests... opens Android's file picker. Take one or several `.qst` files, or the `.zip` a quest was downloaded as: it is unpacked, with the quest's music. From another app, use Open with or Share and choose ZC. No permissions are needed
- About three times faster. Earlier versions were compiled without optimization by mistake
- Runs on devices without Vulkan too
- The MENU button opens the menu every time. Before, the menu often closed again at once
- No green frame around the picture when a gamepad or keyboard is used
- **Remove the old app before you install this one.** Every version until now was signed with a different key, and Android doesn't install over those. Removing the app deletes its saved games

**Playing 2.55 and 3.0 quests**

The newer quest rules were compared with ZC 3.0's own player: the same test scripts in both. What came out different is fixed:

- Ice: Link speeds up, slides and stops exactly as in 3.0
- The stepladder comes out on the same pixel as in 3.0
- When a moving freeform combo takes Link along on the hookshot, the hook and its chain come along
- Fires and glowing sprites light up a room only if it was dark when Link came in, or when its lights were last switched
- What a script changes on a screen (hidden layers, lens layers, entry point, gravity) is gone once Link leaves it
- Thrown pots and blocks have 3.0's size, scripts see them as 3.0's kind of weapon, and what they leave behind lies in the right place
- Places in scripts are rounded as in 3.0, for Link, enemies, weapons and items. Odd speeds no longer drift by tiny amounts
- In sideview, a jumping enemy reaches the ceiling, and items fall no faster than their top speed
- Drowning on a freeform combo sets off its triggers only where 3.0 does

**Fixes**

- Accented letters in a quest's file name are shown right when you choose a custom quest (Linux, macOS, Android and Nintendo Switch)
- Quests made in 1.90: the last three screens of every map, which are never visited in play, no longer load with random secret combos. ZQuest saved those with the quest

**Tested,** on Linux and, for the app, in the Android 15 emulator:

- 2.53 quests are unchanged: four re-saves byte for byte, and the recorded 1st Quest run, all 2,478 frames
- The 93 newer quests open and re-save unchanged in ZQuest. Of the deep sweep's 984 spots, 951 match 3.0 exactly, 30 differ only where the scene is random, and 3 still differ
- Of the 50 test scripts for the newer rules, 35 give the same text as 3.0's own player. Why the others differ is on the [compatibility page](https://github.com/DevianceLe/Zelda-Classic-Vulkan/blob/main/COMPATIBILITY.md)
- The app hasn't been on a real phone yet. In the emulator, a 2.53 quest and the 3.0 quest Cambria were added and started, and it also ran with Vulkan turned off. That was before the fixes to the newer rules went in
- This version was compiled for Windows, but not run there

## What's new in X.17

3.0's script debugger, replays and control schemes in the player, and the last big pieces of 3.0's editor in ZQuest. 2.53 quests are unchanged.

**The player, for every quest**

- Record your games and play them back (Misc > Replay). A replay runs beside your saved games without touching them, and you can take over in the middle of it. It can also save every frame as a picture
- Control schemes: several sets of keys, gamepad buttons and cheat keys, for every quest, for one quest, or for one kind of gamepad
- The menu and the player's windows can be used with a gamepad alone: its right face button (B on an Xbox pad) goes back, and a menu opened with it shows which entry is picked
- A CRT filter, flat or curved (Settings > Video Settings)
- Settings > More Options...: a folder of your choice for the saved games, pause in the background, a frame limit, the time played, starting with a saved game, no sound, the size of snapshots, any font for menus and dialogs, and a window that keeps its shape while you resize it
- Saved games can't be cut short by a full disk any more, and the ten versions before are kept in the `backup` folder
- 3.0's Halloween title

**Playing 2.55 and 3.0 quests**

- 3.0's script debugger (Misc > Show ZScript Debugger): breakpoints, stepping, variables, watches, the call stack and a console. It needs a quest whose scripts 3.0 compiled with debug data
- `allegro.log` has what scripts print with `printf`, and says where in the source a script error happened
- 3.0's Show cheats (effects, trigger proximity and log), its walkability colors, and the Trigger Secrets cheats
- Everything 3.0's prerelease 247 changed for the player

**ZQuest, in the interfaces of 2.55 and 3.0**

- 3.0's tile editor, string editor, door window, Edit CSet window, and its combo and item wizards
- The pages of combo aliases, combo pools and autocombos
- Those versions' four main screens, a larger minimap, and blocks of combos as a brush (AutoBrush)
- 3.0's quest browser, the ten quests opened last, favorite commands, and a searchable editor help
- All six layers of a screen in one window, map defaults, and undercombos for a whole map
- Searching in every list by typing
- 3.0's command-line jobs, such as `-package`, `-smart-assign` and exports and imports

**Fixes**

- A 2.55 or 3.0 quest with only a few scripts could load without them
- game-music-emu 0.6.6 for NSF, GBS, SPC, VGM and GYM music: it fixes crashes with damaged files and plays more Famicom Disk System music

**Tested,** on Linux unless it says Windows:

- 2.53 quests are unchanged, on Linux and on 64-bit Windows: four re-saves byte for byte, and the recorded 1st Quest run, all 2,478 frames. On Windows, ten of the newer quests were also started; nothing else that is new since X.15.1 was tried there
- The 93 newer quests open and re-save unchanged in ZQuest. Of the deep sweep's 984 spots, 943 match 3.0 exactly, 38 differ only where the scene is random, and 3 still differ, as in X.16
- Replays: games recorded at 984 spots in the newer quests and the first minute of every quest in the collection played back exactly as recorded
- Gamepads and their control schemes were tried with an emulated Xbox 360 pad and a second pad, plugged in and taken out while playing, not yet with a real one
- Many of ZQuest's new windows were only tried briefly, so keep a copy of your quest

## What's new in X.16

The biggest update for 2.55 and 3.0 quests so far: the player follows many more of their rules, and ZQuest can edit most of what 3.0's own editor can. 2.53 quests are unchanged.

**Playing 2.55 and 3.0 quests**

- Every quest rule and script variable that 3.0's player reads is now read here too. Many had no effect before
- Freeform combos can be solid, carry Link like a platform, count as water, and be grabbed by the hookshot
- Push blocks have their own speed, push limits and sounds. They push what is in their way, slide on ice, drown, and fall in sideview
- Enemies follow 3.0's defenses and their own flags. Large ones keep their whole body off walls, they can drown, and some stay dead for good
- Items ask for both of their costs, from any counter. If Link can't pay, a lower item steps in
- The stepladder, hookshot (diagonally too), hover boots, raft, bombs and whatever Link carries over his head follow the quest's rules
- Water, ice, pits, damage combos, armos, graves, mirrors and shields go by the settings of the quest, the combo and the item
- 3.0's cutscene combos walk Link and move the camera, and the Map button runs a DMap's map script
- 3.0's newer drawing order, and its second height (FakeZ) for Link, enemies, weapons and items

**Scripts in 2.55 and 3.0 quests**

- Scripts start with the values set for their exported variables
- Many script variables and commands that did nothing now work, among them stunning Link, making him fall or drown, `Game->OverrideItems[]` and everything `Game->Suspend[]` can stop
- `WarpEx` follows its flags, and scripts can use up to 8,192 weapon sprites

**Editing 2.55 and 3.0 quests in ZQuest**

- Several screens at once, with drawing tools that work across all of them (Ctrl with - and +)
- Quest > Test starts the player on a screen you choose, and undo goes back step by step, with Redo
- A window that shows how a screen's combo triggers work together, and an editor that says in words what each one does
- All 128 freeform combos of a 3.0 screen, the weapon data of combos, save menus, level states, screen flags and lens layers
- Moving tiles or combos takes along everything in the quest that uses them, and ZQuest warns before it overwrites one that is in use
- 3.0's keys and right-click menus on the tile and combo pages
- Searchable lists of items, weapon sprites, enemies, DMaps, sounds and MIDIs. A quest in the newest 3.0 format can have more than 256 items and sprites, 1,023 sounds (.wav or .ogg) and 512 MIDIs
- Scripts, sprites and sounds picked by name, with the labels a script gives its own settings
- Each build's own hotkeys, which you can change, favorite commands, and the settings of 3.0's options window
- Every combo flag, the nine pages of favorites, notes on screens, 3.0's Fix Tools, and older saves kept as backups
- Tile, combo, alias and door set packs, strings as a table (.tsv), single scripts as ZASM text, and tilesets loaded into a new quest
- A quest packed together with the player, ready to hand out (File > Export > Package)

These need the 2.55 or 3.0 interface. ZQuest switches to it when you open such a quest, or you can pick it in the Interface menu.

**Fixes**

- In quests made in any version but 2.53, saving after you deleted a MIDI crashed ZQuest and lost the changes since the last save. MIDIs you add to such a quest are saved now too
- ZQuest could refuse to save a 3.0 quest after you added a freeform combo
- The Windows downloads no longer start with a quest folder that only exists on the developer's PC

**Tested,** on Linux only; the Windows version was compiled but not run:

- 2.53 quests are unchanged: four re-saves byte for byte, and the recorded 1st Quest run, all 2,478 frames
- The 93 newer quests open and re-save unchanged in ZQuest. Of the deep sweep's 984 spots, 943 match 3.0 exactly (905 in X.15.1), 38 differ only where the scene is random, and 3 still differ
- Most of the new player features were tried with test scripts, not yet in the quests that use them or against 3.0's own player. Many of ZQuest's new windows were only tried briefly, so keep a copy of your quest

## What's new in X.15.1

A fix release for X.15. 2.53 quests are unchanged.

**Fixes in 2.55 and 3.0 quests**

- Lock blocks that need a certain item, several keys, another counter or their own ExState opened for one plain key, and used that key up, so you could run short of keys later. They now open only for what they ask, and boss lock blocks follow their own settings too. 22 of the 93 newer quests tested have lock blocks like these
- Locks that take several keys, chests included, count the level's own keys and the Magic Key as well
- Lock blocks can show their prompt and wait for their button, and open from the sides the quest allows, as in 3.0
- In Stellar Seas the sky covered the whole room each time the screen scrolled in two of its dungeons, and in Nostalrul Plus the stars showed over the walls. A DMap's "Layer 2 or 3 is background" now also counts while the screen scrolls and on the map

**Scripts in 3.0 quests**

- Copying the screen into a bitmap with BlitTo works
- Scripts can change how many subscreens a quest has, count back from the end of the game's own arrays (`Screen->ComboD[-1]`), and give enemies weapon sprites up to 8191

**Tested:** on Linux: the 2.53 quests are unchanged (four re-saves byte for byte, and the recorded 1st Quest run, all 2,478 frames), the 93 newer quests' openings look as in X.15, and of the deep sweep's 984 spots 905 match 3.0 exactly, 64 differ only where the scene is random, and 15 still differ. Lock blocks were tried with test scripts: items, numbers of keys, other counters, the ExState, the Magic Key, buttons, blocked sides and the boss key all work; the prompt's picture wasn't looked at. They weren't compared with 3.0's own player, and these changes haven't been run on Windows.

## What's new in X.15

**Newer 3.0 quests**

- Quests from 3.0's newest prereleases (240 to 246, up to December 2026) open, play and can be edited, and ZQuest's New and Save As offer those versions too. No quest in the collection is that new, so this was tried with test quests
- 3.0's mazes: "Loopy Maze" (Cambria: Danger in the Darkworld has two), mazes Link can get lost in, and their wipes. ZQuest's Maze Path window sets them
- Item cooldowns, with 3.0's cooldown gauge and cooldown text, and shields that need time to recover
- The Roc's Feather's extra jumps in mid-air, its coyote time, its settings for a held button, "Jump is Power/100", and feathers that jump without being equipped
- Enemies that explode when hit, enemies cloaked or invisible by their own settings, and ropes that dash at their own speed
- "Fade CSet 1", 7, 8 and 9: dark rooms and palette changes fade those colours too

**Playing 2.55 and 3.0 quests as in 3.0**

- Scrolling regions: water, pits, damage combos, traps, light beams, mirrors, the Lens of Truth, the whistle's whirlwind, and weapons that cut or trigger combos now work across the borders between a region's screens
- Screen scrolling keeps 3.0's timing, with the Hero, DMap and subscreen scripts running through it, and the whirlwind moves Link as in 3.0
- Walking, corners, ladders and landing in sideview; hops into and out of water; swimming in sideview; and how enemies stand on ledges, each as the quest's own version has it
- Chests, weapon hits, leevers, Gohma, moldorms, traps and Ganon's placing, enemy shadows and the triforce flash follow 3.0
- Enemies make their own sounds when they shoot, throw bombs and boomerangs, or summon
- The Magic Mirror's portal stays where it belongs when a screen loads, a warp happens or another quest starts
- Accented letters in newer quests' strings show as one letter

**Scripts in 2.55 and 3.0 quests**

- 3.0's new script commands up to prerelease 246: making strings, copying a string's style, functions that take any number of arguments, portals and FFCs with the variables other sprites have
- Script objects (3.0's classes) are cleared when nothing uses them any more, as in 3.0. Their destructors run, and objects kept in a saved game come back when it loads
- Many script variables and commands corrected to work as in 3.0, among them weapon speeds, enemy and combo data, music, text formatting and drawing
- Copying a whole array into a game array (such as ArrayCopy into Screen->D) works
- Global script variables past 255 are kept in the save
- A script that sets the current DMap's palette changes the colours at once

**ZQuest**

- Quests with weapon scripts, such as StellarSeas, can be saved as 3.0 builds from before prerelease 205
- Chest and large Armos rules are no longer forced on for quests from 2.55.15 on
- The screen's maze options and wipe can be set for 3.0 quests

**Fixes**

- Some NSF and VGM music files hung or froze the player
- A 3.0 script that let go of a long list of objects could crash the game
- On Windows, two copies of the game can run side by side when each is started with its own save file (`-savefile`)
- On 64-bit Linux, negative numbers in script text came out wrong

**Testing**

- The deep sweep plays 984 spots of 900 frames in the 93 newer quests: 905 match 3.0 exactly (856 in X.14), 64 differ only where the scene is random (73), and 15 still differ (55)
- The shorter sweep of 442 spots: 440 match 3.0 exactly
- New: test scripts, many of them 3.0's own, played in both this version and 3.0's own player

**Tested:** the 2.53 quests are unchanged on Windows and Linux (four re-saves byte for byte, and the recorded 1st Quest run, all 2,478 frames); the 93 newer quests open and re-save unchanged in ZQuest; their openings were compared with the version before after every change.

## What's new in X.14

**Playing 2.55 and 3.0 quests as in 3.0**

- Random numbers come from 3.0's own generator and are drawn in the same order as in 3.0, so enemies' random moves and drops play out as in 3.0 on the same input. Subscreens no longer use up a random number every frame, and angles use 3.0's own trigonometry
- Liquid: Link drowns or falls at the edge of the screen instead of scrolling over water or a pit; liquid set to change HP hurts or heals him while he stands or swims in it; the Walk-Through Walls cheat moves him up and down through deep water
- Enemies: floating enemies such as keese stop, pause and speed up by their attributes and never land over a pit; enemy boomerangs keep their animation; enemy weapons use the enemy's own weapon sprite; a wizzrobe's ring of fire never falls into a pit; dropped items are picked as in 3.0; in quests from before 3.0's rule for it, enemies skip their script on their first frame
- Combo triggers: proximity is measured from Link's exact position; generic scripts run while the game is frozen; an auto-grabbed item is taken at Link's next item check; a cave guy's or a message's Trigger Secrets acts on the screen outside
- Sideview: falling items, solid checks, and spikes with the "Less Awful Sideview Spikes" rule, as in 3.0
- The Magic Mirror and its portal work with DMap offsets and in scrolling regions, and script portals use region-wide positions
- When Link dies, sprites and the message go away as in 3.0; a pit's fall goes on while Link is frozen; the hit flicker takes its speed and colour from the quest's init data
- Subscreens draw button counters (such as the count under the A item), the opening slide shows the picture as it was last shown, and font 30 uses the built-in 8x8 font
- Scripts read and write enemy, weapon and item X, Y and Z as 3.0 does; a script turning Link leaves him walking; weapon trail sparkles are placed as in 3.0
- Dark rooms: the lantern's light circle is drawn the same with every compiler (the Windows build lit a 1-pixel rim)
- Old saves of 2.55 and 3.0 quests whose hearts aren't 16 HP get the quest's own life amount, and the save list draws each save's hearts with that save's own HP per heart

**ZQuest**

- 2.55.19 follows its final release (published 2026-12-01)
- Save As and New for 3.0 builds before prerelease 205 keep FFC and item scripts
- Saving as an older 3.0 build keeps the editor names (the `.zinfo` side file)

**Testing**

- Every check now runs on both Windows and Linux (CachyOS) machines, with the same results on both
- The deep sweep plays 984 spots of 900 frames in the 93 newer quests: 856 match 3.0 exactly (464 in X.13), 73 differ only where the scene is random (413), and 55 still differ (107)
- The shorter sweep of 442 spots: 440 match 3.0 exactly; one of the 2 left shows the time of day

**Tested:** the 2.53 quests are unchanged on Windows and Linux (four re-saves byte for byte, and the recorded 1st Quest run, all 2,478 frames); the 93 newer quests open and re-save unchanged in ZQuest; their openings were compared with 3.0, on 3.0's own random seed, after every change.

## What's new in X.13

The version is now named X.13: the "X" is the brand, and the quest format is unchanged.

**ZQuest: every ZC build, for New and Save As**

- File > New and Save As list every build: 1.90, 1.92, 2.10.0 to 2.10.3, the 2.11 betas, 2.50.0 to 2.50.3, 2.53.0 and 2.53.1, all twenty 2.55 releases (2.55.0 to 2.55.19), and every 3.0 prerelease (1 to 239) and 3.0 Nightly
- A quest saves in the build it was made in or any newer one, never an older one
- New starts from each build's own new quest: its Classic and Cambria tilesets, its rulesets, and the tileset wizard where the build had one; 1.92 and 1.90 quests are built the way their ZQuests built them
- Saving an older quest as a newer old build converts it the way that build's own ZQuest did (passwords kept)

**ZQuest: each build's own interface**

- ZQuest switches to the interface of the build a quest is for, on New and when a quest is opened: that build's menus, editor size and layout, colours, keys and dialogs (1.92's yellow on blue, 2.10's small editor, 2.55's and 3.0's dark theme and 912x684 layouts)
- Interface menu and Etc > Interface...: match the quest's build, use the newest interface, or pick any newer build's; only the interface changes, and what the quest can hold still follows its own build

**Playing as in 3.0**

- Enemies scripted with ghost.zh walk in as in 3.0: older 3.0 scripts get the array slots 3.0 gives them, and enemy scripts run on the frame an enemy spawns
- Screen scripts that run when a screen loads, respawn points after drowning, upstream's standalone quit screen, and Game->SaveAndQuit after onExit
- Sideview DMaps, the drowning checks, swimming after a warp, step triggers without gridlock, and no steps into a dungeon through a side with no door
- The Active script set up before the opening under the old Init timing, a heart-piece slot in older subscreens, sword beam shards, animated combos restarting at each game start
- Script and music files that name a Windows device (COM1 and the like) are refused

**Testing**

- A deep sweep plays 984 spots of 900 frames in the 93 newer quests: 464 match 3.0 exactly, 413 differ only where the scene is random, and 107 still differ (130 before this release's last round)
- New and Save As were checked in every build: all 89 3.0 formats (356 runs, no failures), all twenty 2.55 releases and every older build; upstream 2.55.17 and 3.0 open the saved files

**Tested:** the 2.53 quests are unchanged (four re-saves byte for byte, and the recorded 1st Quest run, all 2,478 frames); the 93 newer quests open and re-save unchanged in ZQuest; their openings were compared with 3.0 after every change and none got worse.

## What's new in 2.53.444.12

**2.55.19 and the newest 3.0**

- 2.55.19 quests: ZQuest saves them as 2.55.19, Save As now offers 2.55.19 as the newer 2.55 version, and the 2.55 ZScript compiler is at 2.55.19
- Upstream's fixes up to 3.0 of November 24 and the 2.55.19 prerelease: reflecting a weapon at the hero's weapon limit, script drawing in old quests after a bitmap draw, characters outside ASCII in scripts, checks for damaged saves, Manhandla drawn on the right pixel when moving diagonally, and more
- ARM builds compute exactly what x64 computes: dark room lights, the death screen's tint, Patra's rings, palette mixing and Distance() no longer come out a step off

**New 3.0 features**

- The Transform enemy defense, held shields, and weapons that imitate other weapons (a scripted bomb blast opens bomb doors)
- 3.0's reworked big Patra, its conveyor modes, and the big enemy animation styles 2.55 added
- 3.0's game over screen (CONTINUE / SAVE AND QUIT / QUIT WITHOUT SAVING) and save screen; a quest's own save menu can reload the last save in place
- Scripted active subscreens, 3.0's counter gauges, the minimap's visited colours, and map charting per DMap with the large map's room square
- Rotated, pivoted and flipped script blits to the screen, sprites with 32 Misc[] slots, and 3.0's object ids, internal arrays and reference counts

**Playing as in 3.0**

- The subscreen closes on the frame Start is pressed (before, the whole game ran a frame behind 3.0 after every subscreen), page slides draw both pages, buttons wait for a page slide to end, and hearts come back as soon as a screen opening ends
- Saving and continuing work as in 3.0, the Init script runs at 3.0's moment, the start room is charted at game start, and test starts report Debug->Testing
- Transparent dark rooms, torch circles, darkness over message boxes, "toggle darkness" triggers, the light wave, wavy screens with flash reduction, transparent combos and save point combos
- Screen flags in 3.0's order (sideview jump scripts), broken early 2.55 scripts turned off as 3.0 does, screen and DMap gravity, water depth, and automatic combo triggers on every screen of a scrolling region
- Old-style subscreens: the button items are chosen and kept apart, and the selector, counters and play time show as in 3.0

**Mystical Harps**

- More screens match 3.0: the mermaid area's turtle, the fish shop's wavy screen, overhead combos and fresh combo animations, and the sub-menu creature

**Testing**

- Every change is now built and tested on a group of five test machines. The whole PureZC collection, 842 quests, was toured screen by screen with no crash or hang.
- A sweep of 442 spots in the 93 newer quests matches 3.0 at 364 (42 still differ, the rest only where the scene is random), and a deeper one plays 984 spots of 900 frames each.

**Tested:** the 2.53 quests are unchanged (four re-saves byte for byte, and the recorded 1st Quest run, all 2,478 frames); the 93 newer quests open and re-save unchanged in ZQuest; their openings were compared with 3.0 after every change and none got worse; the feature suite matches 3.0 on every feature that isn't random.

## What's new in 2.53.444.11

**3.0's script engine, nearly all of it**

- The feature test suite calls 939 of 3.0's script commands one by one, and 929 of them now behave exactly as in 3.0 (354 in 2.53.444.10). None of the remaining ten is used by a quest in the collection: they come from how 3.0 numbers its sprites, and from values the machine's own settings or clock decide
- The data scripts read and write: every field of items, enemies, DMaps, combos, maps and screens, messages and weapon data, with 3.0's full item, enemy and DMap data now kept by the player
- Arrays in newer quests are reference-counted objects as in 3.0, and scripts see 3.0's numbers for their objects (weapon data, bitmaps, random generators, palettes, stacks)
- Portals and saved portals (kept in the save file), the script viewport (camera follow settings, moving the view with a script, also outside scrolling regions), subscreen widgets and pages driven by scripts, a subscreen's own script, and the screen's lists of enemies, items, weapons and portals

**Weapons and enemies**

- Weapons made by items and enemies take their weapon data: sizes, speeds, flags, timeouts that count down and end the weapon, piercing, burning sprites, death effects, bombs going off when their timer ends
- Weapons have height and gravity: they bounce, break or stop when they land, break or stop on solid combos, fall into pits and drown in water
- Enemies use 3.0's size settings (tile size, hit box, offsets), freeze, draw their own shadow sprites, and check walls at 3.0's height in 3.0 quests
- The shield jinx, and enemies falling by their own gravity (a Thwomp in Mystical Harps now drops)

**Scrolling regions and the screen**

- Tall regions with 3.0's extended view slide the playing field in and out on every kind of scroll, and the screen changes on 3.0's frame
- Link's walk-in at the start of a screen uses his place in the whole region (some Mystical Harps areas were 3 pixels off)
- Script layers 2 and 3 are drawn as background by the region's first screen and the DMap, as in 3.0 (Mystical Harps' clouds no longer cover its forest)
- 3.0's custom-speed conveyors move Link, items and weapons

**Subscreens**

- The cursor and "only when selected" counters follow all four buttons, the X and Y buttons get their items on a new game, and the subscreen's open position reads as in 3.0 (barato's card game now plays)

**Mystical Harps**

- Compared screen by screen with 3.0 on the author's newer quest file: town, shops, the intro, every dungeon start, the Outlands, VulturPeak, the temple and more now match. The game over screen, dark rooms and clouds were already right
- Fixed on the way: Link's starting direction (screen-load triggers now fire after Link is set up), the sword in the Outlands (a trigger fired while Link stood on his arrival warp), quakes started as a screen loads, global scripts held back under an opening message, empty buttons reading -1 to scripts

**Feature test suite**

- Two new scenes for the script viewport; every one of its 29 features that isn't random matches 3.0, with 7 more differing only where the scene is random

**Tested:** the 2.53 quests are unchanged (four re-saves byte for byte, and the recorded 1st Quest run, all 2,478 frames); the 93 newer quests open and re-save unchanged in ZQuest; their openings were compared with 3.0 after every change and none got worse (Saint James Place, Cambria, Dueling Dragons, Tales of Murdoch and The Colossal Tower match 3.0 frame for frame); the feature suite matches 3.0 on every feature that isn't random.

## What's new in 2.53.444.10

**Every script command the quests use**

- The 2.55 and 3.0 script engine now runs every script command and value that the 93 newer quests in the collection and Mystical Harps carry in their scripts: drawing to the screen and to bitmaps (tiles, combos, layers, mode 7, 3D shapes, colour conversions), the data objects (items, DMaps, messages, maps and screens, enemy and weapon data, bottles), live enemies, weapons and the hero, script-owned objects, combo triggers, subscreen widgets made and moved by scripts, and many smaller ones. Each group was checked against 3.0 with test scripts compiled by ZQuest
- **Save menus**: a quest's own game over and F6 menus run and draw as in 3.0, including an F6 script when the quest has one (Mystical Harps and OOT1986 use them)
- **Portals** made by scripts warp and draw (not kept in the save file yet), and `Game->IncrementQuest` starts the next quest's ending
- `Game->LoadBitmapID` gives the right render target in 3.0 quests, and `bitmap->Read` / `Write` load and save PNG and BMP files

**2.55 and 3.0 quests in the player**

- **Hearts and damage**: life uses the quest's own HP per heart, magic per block and damage multipliers, so a 3.0 quest starts with the life its author set. Saves made with an older version of a quest whose hearts aren't 16 HP keep their old life amount
- **Scrolling regions**: Leevers, Wall Masters, Wizzrobes and summoners stay on their own screen; enemy weapons follow the quest's viewport ranges and aren't frozen while their enemy is in view; FFCs pause and leave by their ranges; enemies can leave silently; boss rooms elsewhere in the region remember their boss; shops work from any screen of the region; Link stands on raised combos across a seam; and the screen change happens on the same frame as in 3.0
- **Tall regions** use 3.0's extended view: the field starts at the top of the screen and the subscreen is drawn over it
- **Swimming and diving**: top-down swimming speed, diving with the flippers' own button and length, diving under combos, and the script values for sideview swimming match 3.0. **Sideview ladders** work
- **Enemies**: 3.0's death and spawn animations; enemies falling into pits fall at once and drop nothing; weapons keep 3.0's extra frame when the quest asks for it; combos flagged "No Enemy Spawn" are honoured
- **Subscreens**: the cursor can select every kind of widget, with 3.0's selector size, animation and button rules (Mystical Harps showed no cursor at all); the X and Y buttons get their items on a new game; widgets with press scripts run them; items animate on the subscreen's clock; 2.55 text in newer fonts no longer flickers between fonts (Dueling Dragons); a "clear" widget no longer blanks the play field (Cambria)
- FFCs at half-pixel positions draw on the same pixel as 3.0, and scripts can resize FFCs
- Signs and other button-triggered combos read the button before the sword does (Mystical Harps' shop signs)
- Matched against 3.0's own player in this release: Cambria, Dueling Dragons, Tales of Murdoch and The Colossal Tower openings frame for frame; OOT1986 and NitaGaiden openings much closer

**ZQuest**

- **Map files** (`.map`) export and import for 2.55 and 3.0 quests, in 3.0's own format. Files from 3.0 load here and ours load in 3.0; older map files convert up, never down
- **Copy, paste, clear and Map Count** keep each screen's 2.55 and 3.0 data with the right screen, Paste All carries a screen's init data, and the Map Count list works from the keyboard
- **Subscreen files** (`.sub`) export and import for newer quests, and a quest's only active or passive subscreen can be deleted
- Counter widgets keep their full colours, and strings, items and enemies from 3.0 prerelease quests import

**Controls**

- The gamepad fix from 2.53.444.9.1

**Feature test suite**

- `tests/feature_suite` is a 3.0 test quest with one screen per feature ported from 2.55 and 3.0, and `tools/feature_suite.py` plays them all in the player and compares them with what 3.0 does on the same input. It also checks 939 3.0 script commands one by one: 354 behave as 3.0 now; nearly all the rest are used by no quest in the collection

**Tested:** the 2.53 quests are unchanged (four re-saves byte for byte, and the recorded 1st Quest run, all 2,478 frames); the 93 newer quests open and re-save unchanged in ZQuest; the openings of 93 newer quests were compared with 3.0 after every change; the feature suite matches 3.0 on 22 of its 34 features, with 7 more differing only where the scene is random.

## 2.53.444.9.1

**Controls no longer lock up with a gamepad**

- **"Press a key" and the "Clear" buttons** in Settings > Controls waited for the keyboard only, so with just a gamepad there was no way out. A gamepad button now cancels "Press a key", and it counts as the key in "Press any key or button to clear"
- **"Press a button"** waited until no button at all was held, so a trigger resting past half way or a stuck button kept it waiting for good. Buttons held when the prompt opens are now ignored until you let go of them, and holding any button for 2 seconds cancels
- **The Controls dialogs froze after a prompt** while a stick drifted a little or a trigger rested slightly pressed: the dialog looked normal, but the pad, the keys and the mouse did nothing. It no longer waits for the sticks and triggers, and never for more than a second
- **Gamepad Setup** can now be finished or left with the pad alone: a button you've already set skips a step, holding any button for 2 seconds cancels, and the button you set as the bottom face button or Start saves. Buttons held when a step starts no longer keep it waiting
- **Key Buttons always said "Key bindings must be unique!"** with the default keys, because B and a cheat modifier are both Left Ctrl, so keyboard changes couldn't be saved. Cheat modifier keys only act together with a cheat key and are no longer counted. Two game buttons on the same key still give the message
- The prompts no longer keep a processor core busy while they wait

**Tested:** with a virtual gamepad whose trigger was held and whose stick was drifting the whole time: clearing and binding joystick buttons, cancelling by holding a button, the dialog still responding after each prompt, the buttons saved in `zc.cfg`, and Gamepad Setup run to the end with the pad alone and its layout saved. Keyboard binding with ESC to cancel works as before. The 2.53 re-saves and the recorded 1st Quest run are unchanged (all 2,478 frames).

## What's new in 2.53.444.9

**Upstream 2.55.18 and the latest 3.0**

- Brings in ZQuest Classic 2.55.18 and the 3.0 changes up to the end of November that apply to this port. Most of them make damaged quests and save files load safely and stop bad script values from crashing the game; a 3.0 quest whose scripts point outside its code no longer crashes the player
- **Once Per Weapon** combo triggers, and a weapon now triggers a combo once per frame instead of once per corner of its hitbox
- The bundled compilers are 2.55.18's and the latest 3.0's

**Title Screen**

- Settings > Title Screen has two new choices: **ZQuest Classic**, 3.0's title with the logo, the sword and its music, and **Random**, a different title each time (never the same one twice in a row). The other three titles are unchanged

**2.55 and 3.0 quests in the player**

- **Z-heights**: Link stands on raised combos, steps up onto low ones, walks off the top and is blocked from the side, as in 3.0. Crystal switch blocks you can walk on use the same code
- **Sideview swimming**: no gravity in water, sinking slowly, the jump out at the surface, using the sword and items underwater, and drowning in sideview water, with the swimming sprites
- **Scrolling regions**: every screen of a region loads its guys, items and enemies as 3.0 does; enemies appear when the camera brings their screen into view, and a shop's text comes from the region's first screen
- **Falling into pits** takes 3.0's 70 frames, with the pit's pull and its damage and warp at the end of the fall; a carried pot is drawn at 3.0's height; drowning or falling returns Link to the last safe ground in quests that ask for it
- Tried in play against 3.0 and now matching: the lantern, ice, light beams, screen tints, bridges, mirrors and the shadows under falling items and thrown objects (beams were up to 47 pixels off, tints could leave the screen white)
- Sprites are drawn on the nearest pixel, as in 3.0
- **Push blocks** move on 3.0's frames; **enemies** no longer walk onto pits and draw no shadow over them, and keese draw a shadow only when they fly
- Carrying, a thrown pot breaking against a wall, and walking under the newer movement rules with diagonal movement (7 quests in the collection walked too fast) match 3.0
- In scrolling regions, Zoras surface on their own screen's water and every screen keeps its own shutters
- Scripts: `file->WriteString` works, directory listings and `FileExists` follow 3.0, files and stacks live as long as a script uses them, and `combodata` heights and 3.0's combo types read and write correctly
- Fixed: tall grass over Link was 2 pixels too high, and script drawings under a freezing message stayed on screen (Darkside and Link's Rise now match 3.0's opening exactly)

**ZQuest**

- **Every quest version, start to finish**: every menu entry was tried on quests from 1.90 to 3.0. An editor the quest's version can't hold now says why and offers Save As to a version that can. Fixed on the way: opening Misc Data > Subscreens stopped 1.90 to 2.10 quests saving in their own version, exporting a template changed an older quest's version, and Import Map could reject ZQuest's own export
- **Save As 2.55.18** (was 2.55.17), checked against the real 2.55.18 on 743 older quests and all 85 quests made in 2.55
- **Imports** convert up: a 2.53 quest's own enemy, item and DMap exports import into a 2.55 or 3.0 quest and come out as 3.0's own conversion would have them, and older strings and graphics-pack items work too
- **Subscreens**: add, rename, duplicate and delete whole subscreens (the DMaps follow), the Subscreen and Page Settings dialogs, and the Item Grid, Counter Block and Map Tile Grid wizards
- **Compile ZScript** moves the values a quest stores for its scripts when their variables or slots change, as 3.0 does
- **Single item and enemy files** (`.zitem`, `.znpc`) from the item and enemy lists' right-click menu
- The autocombo brush shows what it will place
- **Enter** answers Yes in an alert with no button highlighted, as in the original

**Tested:** 2.53 quests are unchanged: the 1st, 2nd and 5th quest and Dreams re-save byte for byte, and the recorded 1st Quest run plays the same (all 2,478 frames). All 93 2.55 and 3.0 Nightly quests in the PureZC collection save back unchanged, and their openings match or are closer to 3.0 than before. Each change was compared with the real 2.55.18 or 3.0 on the same input.

**Not done yet:**

- In the player: a few scrolling-region details (FFC pause ranges; Leevers, Wall Masters and summoners still place themselves by Link's screen), and an enemy knocked onto a pit stops at its edge
- In ZQuest: `.sub` subscreen files, and deleting a quest's only active or passive subscreen

## What's new in 2.53.444.8

**2.55 and 3.0 quests in the player**

- **Subscreen gauges** (life, magic and counter gauges) are drawn as in 3.0, counting the quest's own HP per heart and magic per block. Tales of Zelsteria shows its hearts in a column as it should
- **Buttons on the newer subscreens**: A, B, X and Y start on the items the quest's subscreen sets, each button stays on its own subscreen page as in 3.0, and a bomb button moves on when the bombs run out and comes back when you get more. A 3.0 quest's starting B item now matches 3.0's (the bomb in the 1st Quest Master/Hero Mode remakes)
- **Item costs** are paid as in 3.0: both of an item's costs, with the wallet, quiver, bomb bags and magic ring counted. An item you can't pay for plays the quest's error sound
- **Hero sprites** 2.55 and 3.0 added: drowning, drowning in lava, falling into pits, lifting, walking while carrying, and the bug net's backswing
- **Walking** under the newer movement rules takes 3.0's steps, from a new game's first step to slipping into a corridor when Link is slightly off. Scripts that move Link by fractions of a pixel work (Mystical Harps' floor spinners), and Link's height keeps its fraction when the quest asks for it
- **FFCs**: every screen has 3.0's 128 FFC slots, scripts that look through all of them no longer flood allegro.log, and each FFC is drawn on its own layer as in 3.0
- **New dark rooms** keep the screen's colors and draw the darkness over them, as 3.0 does

**ZQuest: 2.55 and 3.0 quests, start to finish**

- **Compile ZScript** (Quest > Scripts) for 2.55 and 3.0 quests. ZQuest now comes with those versions' own compilers, zscript255 (2.55.17) and zscript30 (3.0 Nightly), and uses the one that matches the open quest. The new dialog has the script buffer, the compile log and slot assignment for every kind of script, and the compiled scripts are saved in the quest's own version. Each compiler's headers (std.zh and the rest) come with it; the Windows, Linux and macOS downloads include them. Keep `zscript255`, its `zscript255_files` folder and the `zscript30` folder beside zqeditor
- **Scrolling regions** for 3.0 quests (Quest > Scrolling Regions), and **combo pools** and **autocombos** for 2.55.17 and 3.0 quests, with the map editor's Combo Pool and Autocombo drawing modes (mountains, dense forest, fences, dungeon carving, relational, tiling and the rest of 3.0's patterns)
- **Music**, **hero settings** and **ZInfo** (the names and help ZQuest shows for item classes, combo types, map flags, counters, weapons and enemy classes), saved in the quest's own version. A quest whose names are kept in a separate `.zinfo` file keeps that file beside it when saved, Save As included
- **File > Export and Import** for 2.55 and 3.0 quests write and read the same files that version's ZQuest does: DMaps, string tables, combos and combo aliases, tiles, items, enemies, maps, palettes and more. **Timed auto-saves** keep the quest's own version
- **Subscreen layout editor** for 2.55 and 3.0 quests: place and edit the widgets of active, passive, overlay and map subscreens page by page, with their conditions, page buttons and page-turn transitions
- **ZQuest on Linux and macOS**: zplayer and zqeditor can be started from a file manager or another folder, quest file names are found whatever their case, JPEG images can be imported, and with no display the programs say so and stop.

**Tested:** 2.53 quests are unchanged: the 1st, 2nd and 5th quest and Dreams re-save byte for byte, and the recorded 1st Quest run plays the same (all 2,478 frames). All 93 2.55 and 3.0 Nightly quests in the PureZC collection open and save back unchanged from ZQuest, and their openings, compared with ZC 3.0's, got no worse and several better (Soldier's Test now matches exactly). Every new editor was opened and saved on a test quest.

**Not done yet:**

- ZQuest, for 2.55 and 3.0 quests: the subscreen wizards and adding new subscreens, previewing a music track's loop, the autocombo preview under the cursor, remapping script variables, and single item and enemy files (`.zitem`, `.znpc`)
- In the player: swimming sprites in sideview areas, and the drawing order of FFCs on the overlay layer can differ from 3.0's

## What's new in 2.53.444.7

**3.0 quests: scrolling regions and Mystical Harps**

- **Scrolling regions** (3.0's "z3 scrolling"): in a region the camera follows Link instead of the screen changing at every edge. Every screen of the region is live: its enemies, items and FFCs move, run their scripts and block Link, nothing restarts when you cross an inner border, and the camera eases along as in 3.0. Darkness, light beams and the lens follow the camera, and screens you've been to show their opened secrets and chests
- Scripts see positions across the whole region, as in 3.0: Link, enemies, weapons, items, combos, FFCs, lights and `Screen->DrawOrigin`. In Mystical Harps the VulturPeak cart now stops Link where it should, and the rolling pins roll instead of flying off
- 2.55/3.0 quests that show the playing field's bottom 8 rows get the 232-row picture
- Script drawing as in 3.0: the script layers, draw origins and generic scripts (the temple's sky), the subscreen counters past 32, and Mystical Harps' HUD, A item and mermaid show through the opening
- An FFC script's `this` is its own FFC (it was always the screen's first): keys hidden by a script stay hidden, and Red Koopas walk
- Generic script events fire (game start, screen and DMap changes, hits, item pickups, enemy drops), and scripts run during warps and openings when the quest asks for it

**Items past 255**

- Items numbered 256 and up are real items (up to 1024; Mystical Harps has 616): you can pick them up and get them from enemies and special item rooms, and they show on the subscreen. Subscreen item slots follow 3.0's rules
- Items with their own size (wide or tall tiles, hit boxes, draw offsets) draw as in 3.0, and a 3.0 quest's items use 3.0's hit boxes (Mystical Harps no longer hands you the Quakes-Rod at the start of the cave)

**Messages and fonts**

- 2.55/3.0 messages as in 3.0: scrolling text, shadows, portraits, the more and scroll icons, translucency, and the message control codes (menus, screen states, warps, items, sounds)
- The 70 fonts 2.55 and 3.0 added are built in, so quests that use them show their own lettering (3.0's "Allegro" font shows as the default font)

**Speed and fixes**

- Tales of Murdoch, Passage Through Time and Destiny of the Oracles run at full speed again. A script error repeated every frame is written to the log at most once every 5 seconds, with a count
- Newer quests start in 3.0's order: Init, the hero's script, onLaunch and generic scripts run before the screen opens (Tranquil Expression's act cards appear)
- The DMap intro, the ending and scrolling clear the message box as 3.0 does

**ZQuest**

- **2.55 and 3.0 quests are edited with their own version's features**: combos (tabs for animation, attributes, flags, triggers, lifting and script), items, enemies, DMaps, screens, init data, quest rules (all of them, with upstream's help text), misc data, strings and subscreens
- **Save As 3.0 Nightly** for quests made in 2.55, and **Save As 2.55.17** for every quest made in an earlier 2.55 build, converted as upstream converts them: all 85 such quests in the PureZC collection come out byte for byte as upstream's own conversion (except the two whose names upstream keeps in a separate file). 3.0 Nightly prerelease quests save as 3.0
- A cleared message gets the default settings and a pasted one its source's; saving runs each part's writer once

**Switch hook** (2.55/3.0 quests): switching places with blocks, items, enemies and FFCs, in the instant, rise and flicker styles

**Tested:** 2.53 quests are unchanged: the 1st, 2nd and 5th quest and Dreams re-save byte for byte, and the recorded 1st Quest run plays the same on Windows and Linux (all 2,478 frames). All 93 2.55 and 3.0 Nightly quests in the PureZC collection load, tour without a crash and save back unchanged from ZQuest. Mystical Harps, Tranquil Expression and the others were compared screen by screen with ZC 3.0's own player. Windows 32-bit and 64-bit and Linux build.

**Not done yet:** in Mystical Harps the cloud layer sits a little off, dark rooms are brown where 3.0's are black, and the "GAME OVER" text is missing; a 3.0 quest's starting B item can differ from 3.0's (the bomb in the 1st Quest Master/Hero Mode remakes); ZQuest's Save As doesn't carry names kept in a separate `.zinfo` file.

## 2.53.444.6.1

**Gamepads just work**

- **The D-pad always moves Link**, on every pad. Many pads, and most PlayStation USB adapters, report their D-pad in a way 2.53 never read, so only the analog stick moved you, or nothing did
- **One button layout for every pad**, the one ZC's default buttons are made for: the right and bottom face buttons are A and B, Start is Start, Select opens ZC's menu, L and R are L and R, and the second shoulder buttons are Ex1 and Ex2. Before, Start was on the right-stick click of an Xbox or PlayStation pad. If you changed your joystick buttons in an earlier version, check them in Settings > Controls > Joystick Buttons
- **Any connected pad plays**: the game follows whichever pad you used last, so an adapter's empty second port or a virtual pad can no longer take its place
- **Settings > Controls > Gamepad Setup...** lists your pads and shows each button press as it reads it. A pad the game doesn't know (an old USB pad, a PlayStation adapter) can be set up there: press each button when asked, and it's remembered (in `gamecontrollerdb.txt` next to `zc.cfg`). After that it uses the standard layout in the game and in the menus. A community `gamecontrollerdb.txt` placed next to the program is read as well
- The menus can now be steered with any connected pad, not only the first

**2.55 and 3.0 Nightly quests**

- OneScreenGollab no longer runs out of script memory partway through: arrays an enemy's or weapon's script makes are freed with it, as in 2.55
- Script commands quests used that weren't there yet: `Bitmap->WriteTile` (Stellar Seas), polygons, `MaskedBlit`, the zap and wavy screen effects, `MakeAngular`/`MakeDirectional` for weapons, `NPC->NewDir`, the sprite list limits (`Game->MaxLWeapons` and the others, up to 255), and the mapdata tile-warp, side-warp and pattern values. A tour of all 93 2.55 and 3.0 Nightly quests in the PureZC collection now finds no script command or value the player doesn't handle
- `SaveSRAM()`/`LoadSRAM()` report failure to the script, as ZC 3.0 does

**Tested:** the 2.53 re-saves and the recorded 1st Quest run are unchanged (all 2,478 frames). Pads were tested with virtual devices, not a real controller: an unknown PlayStation-style adapter (D-pad, Start, set up and remembered across a restart, Grikarugun played with it) and a standard pad next to it. Windows 32-bit and 64-bit and Linux build.

**Grikarugun:** each menu ignores the buttons for about 5 seconds after it appears (that's the quest's own script), and its Z3 movement option leads back to the movement menu; choose Custom.

## What's new in 2.53.444.6

**Runs without Vulkan**

- On a PC without Vulkan, or with a Vulkan driver that doesn't work, the player and ZQuest now draw through Direct3D (Windows), Metal (macOS) or OpenGL (Linux, Android) instead. The menus, dialogs and settings all still work. Before, the game showed its picture with no menus at all
- **Video Settings > Renderer** chooses yourself: Automatic (Vulkan first), Direct3D / OpenGL, or Software, which needs no graphics driver at all. The change takes effect the next time you start the program, and the page shows what's in use
- If Vulkan stops working while you play, the game switches over instead of losing its menus

**2.55 and 3.0 Nightly quests in the player**

- **Subscreens with more than one page:** pages turn with L and R, the page buttons and the page arrows quests put on them, with their slide and pixel animations and sounds. Each page keeps its cursor, and the subscreen reopens on the page you left. 3.0 widgets show and hide by their conditions (items, counters, levels, screens), and the cursor can stop on any selectable widget
- **The Moon Pearl and bunny form**, **the magic mirror** (warping to the mirror world and back, bouncing back off walls, water and pits, mirror portals) and **the bug net**, which catches items and fairies into bottles
- **Item pickup messages** and shop messages. Items that open a screen's secrets when you pick them up, screen items that wait for the secrets, and items that come back
- **Lifting and throwing** works now. Before, the lift glove could never lift anything
- Items follow their own settings where 2.55 moved quest rules into items: sword beams off mirrors, melee hits from the wand, hammer and Cane of Byrna, fire that can't hurt you, boomerangs dragging items, the Quick Sword, diving, the lens, and more
- Each candle and book decides whether its light lasts in a dark room
- DMaps' new titles and arrival messages. The title no longer shows twice in Tales of Murdoch, and Hyrule World 2.0 shows "Ordon Province" at the start
- The fade-to-black screen wipe, and messages wrap words as 2.55 does
- Fixes: some quests lost each DMap's overlay and map subscreen settings while loading; message control codes with large values; a warp to a negative screen is cancelled as in 2.55

**ZQuest**

- **ZQuest on Linux and macOS**, new and hardly tried. Keep backups of your quests. JPEG images can't be imported there yet (PNG and BMP can)
- A 2.53 quest can't hold tile numbers past 65,519. Saving such a tile in 2.53 or an older format now stops with the reason instead of losing it, and Import Tiles stops at that limit
- Fix: on Linux and macOS, 1.90 quests read some door combos and strings wrong, and could crash on exit

**macOS**

- The player now starts. In 2.53.444.5.1 it stopped at "Failed Init", because macOS only allows windows on the program's main thread

## How far it's been tested

- **2.53 quests are unchanged:** the 1st, 2nd and 5th Quests and Dream's Realm re-save byte for byte as before, and a recorded 1st Quest run plays exactly the same on all 2,478 frames.
- All 93 2.55 and 3.0 Nightly quests in the PureZC collection load, and ZQuest re-saves each of them unchanged. ZQuest opens and saves every quest in the collection that loads (836) and reloads the same data.
- 2.55 and 3.0 Nightly features are compared with ZC 3.0's own player on the same input: a sweep of 442 spots in those quests (441 match exactly, 1 still differs) and a deeper one of 984 spots (951 match exactly, 3 still differ, the rest only where the scene is random), Mystical Harps screen by screen, 3.0's mazes, screen scrolling and dark rooms frame by frame, and the feature test suite in `tests/feature_suite` (all 31 of its features that aren't random exactly as 3.0, 7 more differing only where the scene is random; 933 of 939 3.0 script commands behaving as 3.0's).
- The whole PureZC collection (837 quests) was last toured screen by screen on 2026-12-24, with X.16: no crash and no hang.
- For X.15 these checks ran on Windows and on Linux (CachyOS) machines, and both gave the same results. Since X.15.1 they ran on Linux only, except the 2.53 checks and the start of ten newer quests, which ran on 64-bit Windows too for X.17. X.17.1 was checked on Linux only.
- Running without Vulkan was tried on Windows (32-bit and 64-bit, player and ZQuest), with Vulkan hidden from the game: both came up on Direct3D 11 with their menus. Software drawing works too. The Android app ran without Vulkan in the emulator. Linux and macOS haven't been tried without it.
- Every platform has been run on real hardware: Windows (32-bit, 64-bit and ARM64), Linux (x86_64 and ARM64), macOS (Apple Silicon and Intel) and the Nintendo Switch.
- The changes for identical results on ARM (made in 2.53.444.12) were checked by reading the generated code; they haven't been run on ARM hardware yet.
- Every test run is silent, so the enemies' own sounds that are new in X.15 haven't been listened to yet.

## Still not working

- 6 of 3.0's script values (values from the machine's own settings or clock, a stack write past the stack's end, one line 3.0's own test run prints); no quest in the collection uses them
- A save made before 2.53.444.10, for a 2.55 or 3.0 quest whose hearts aren't 16 HP, gets the quest's own life amount when it loads. If it was saved again by 2.53.444.10 to X.13 and its old amount is itself a whole number of the quest's hearts (Kirby's Castle is one), it keeps the old amount; a new save is right
- On Android, only one 3.0 quest has been tried (Cambria: Danger in the Darkworld), and the new app only in the emulator, not on a real phone

The full list is on the [compatibility page](https://github.com/DevianceLe/Zelda-Classic-Vulkan/blob/main/COMPATIBILITY.md#what-still-doesnt-work).

**Which download?** On Windows, most PCs want `Windows-x64`; use `Windows-x86` on 32-bit Windows and `Windows-arm64` on ARM PCs. On Linux, `x86_64` for most PCs and `aarch64` for ARM boards and laptops. On a Mac, there's one download for every Mac.

On Windows, unzip the download somewhere you can write to, then run `zplayer.exe` or `zqeditor.exe`. On Linux and macOS, unpack the `.tar.gz` and run `./zplayer` or `./zqeditor` from inside the folder (on a Mac you can also double-click it, after the first-time step in its README). On Switch, copy the `switch` folder from the zip to your SD card and start it from the Homebrew Menu.
