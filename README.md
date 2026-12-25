# ZC Vulkan X.17.1

[![Build](https://github.com/DevianceLe/Zelda-Classic-Vulkan/actions/workflows/build.yml/badge.svg)](https://github.com/DevianceLe/Zelda-Classic-Vulkan/actions/workflows/build.yml)

> [!NOTE]
> **X.17.1 is the newest stable release**, the first update to X.17. Take it from the [Releases page](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/latest). The next updates will be X.17.2, X.17.3 and so on. New features go into X.18-PRE, the development version, which has [builds of its own](#x18-pre-the-development-version).
>
> Keep copies of your quests and saved games all the same: a quest saved in a newer build can't be opened by older versions of Zelda Classic.

**New to Zelda Classic?** The [beginner's guide](https://deviancele.github.io/Zelda-Classic-Vulkan/) goes from the download to your first game, and from an empty ZQuest to a small quest of your own, with a picture at every step.

Zelda Classic is a game engine and quest editor for making and playing custom adventures in the style of the original *The Legend of Zelda*. This repository is a community fork of Zelda Classic 2.53, rebuilt to run on SDL3 and Vulkan.

| Program | What it is | Runs on |
|---|---|---|
| `zplayer` | The game. Plays 2.53, 2.55 and 3.0 Nightly quests. | Windows 10/11 (32-bit, 64-bit, ARM64), Linux (64-bit x86_64, ARM64), macOS 11+ (Apple Silicon and Intel), Nintendo Switch (homebrew), Android 8.0+ (in progress) |
| `zqeditor` | ZQuest, the quest editor. Opens quests of every version and saves each in the build it was made in or any newer one, from 1.90 to every 2.55 release and 3.0 prerelease; starts new quests in any build, and shows each build's own interface. Compiles 2.55 and 3.0 Nightly quests' ZScript with those versions' own compilers (`zscript255`, `zscript30`). | Windows 10/11 (32-bit, 64-bit, ARM64), Linux (64-bit x86_64, ARM64), macOS 11+ (Apple Silicon and Intel) |

## Screenshots

**zplayer**

| | | |
|:-:|:-:|:-:|
| ![Mystical Harps in zplayer](docs/screenshots/player-mystical-harps.png) | ![Soldier's Test in zplayer](docs/screenshots/player-soldiers-test.png) | ![Link's Rise 2 DX in zplayer](docs/screenshots/player-links-rise-2-dx.png) |
| Mystical Harps | Soldier's Test | Link's Rise 2 DX |

**ZQuest**

| | | |
|:-:|:-:|:-:|
| ![ZQuest's screen editor](docs/screenshots/zquest-screen-editor.png) | ![ZQuest's subscreen editor](docs/screenshots/zquest-subscreen-editor.png) | ![ZQuest's scrolling regions dialog](docs/screenshots/zquest-scrolling-regions.png) |
| Screen editor | Subscreen editor (3.0 Nightly) | Scrolling regions (3.0 Nightly) |

## Video

| zplayer: Mystical Harps | zplayer: Soldier's Test |
|:-:|:-:|
| ![Mystical Harps playing in zplayer: Link walks through a scrolling region and opens the subscreen](docs/videos/zplayer-mystical-harps.gif) | ![Soldier's Test playing in zplayer: Link explores the overworld](docs/videos/zplayer-soldiers-test.gif) |
| [Full-quality MP4](docs/videos/zplayer-mystical-harps.mp4) | [Full-quality MP4](docs/videos/zplayer-soldiers-test.mp4) |

| ZQuest: browsing a quest's screens |
|:-:|
| ![ZQuest stepping through a quest's overworld screens and opening the subscreen list](docs/videos/zquest-editing.gif) |
| [Full-quality MP4](docs/videos/zquest-editing.mp4) |

## Downloads

### X.17.1, the stable release

| System | Download |
|---|---|
| Windows 10/11, 64-bit (most computers) | [ZCZQ-X.17.1-Vulkan-Windows-x64.zip](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/download/vX.17.1/ZCZQ-X.17.1-Vulkan-Windows-x64.zip) |
| Windows 10, 32-bit | [ZCZQ-X.17.1-Vulkan-Windows-x86.zip](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/download/vX.17.1/ZCZQ-X.17.1-Vulkan-Windows-x86.zip) |
| Windows on ARM | [ZCZQ-X.17.1-Vulkan-Windows-arm64.zip](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/download/vX.17.1/ZCZQ-X.17.1-Vulkan-Windows-arm64.zip) |
| Linux, x86_64 (most computers) | [ZC-X.17.1-Vulkan-Linux-x86_64.tar.gz](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/download/vX.17.1/ZC-X.17.1-Vulkan-Linux-x86_64.tar.gz) |
| Linux, ARM64 | [ZC-X.17.1-Vulkan-Linux-aarch64.tar.gz](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/download/vX.17.1/ZC-X.17.1-Vulkan-Linux-aarch64.tar.gz) |
| macOS 11+, Apple Silicon and Intel | [ZC-X.17.1-Vulkan-macOS.tar.gz](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/download/vX.17.1/ZC-X.17.1-Vulkan-macOS.tar.gz) |
| Nintendo Switch (homebrew) | [ZC-X.17.1-Vulkan-Switch.zip](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/download/vX.17.1/ZC-X.17.1-Vulkan-Switch.zip) |
| Android 8.0+ (in progress) | [ZC-X.17.1-Vulkan-Android.apk](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/download/vX.17.1/ZC-X.17.1-Vulkan-Android.apk) |

Once there is an update, such as X.17.2, it is on the [Releases page](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/latest), together with the source code. The first builds of this port are in [`downloads/`](downloads/).

### X.18-PRE, the development version

GitHub builds it for every system after each change: **[X.18-PRE builds](https://github.com/DevianceLe/Zelda-Classic-Vulkan/actions/workflows/build.yml?query=branch%3Ax18-pre)**. Sign in to GitHub first, because it gives these files only to people who are signed in. Then open the newest build in the list that has finished and take the file for your system from **Artifacts** at the bottom of its page. The files are kept for 90 days.

X.18-PRE can break. Keep copies of your quests and saved games, and use X.17.1 for a quest you care about.

Want to know if a quest works? See the **[quest compatibility list](COMPATIBILITY.md)**.

## Versions

| Version | What it is | Where it is |
|---|---|---|
| **X.17** | The first stable release | [X.17 on the Releases page](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/tag/vX.17) |
| **X.17.1** | The newest stable release: Android with your own quests, and fixes | [X.17.1 on the Releases page](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/tag/vX.17.1) |
| **X.17.2, X.17.3, ...** | The next stable updates | The `main` branch, and the Releases page once each is out |
| **X.18-PRE** | The development version, where new features go. It can break, and it isn't on the Releases page | [X.18-PRE builds](https://github.com/DevianceLe/Zelda-Classic-Vulkan/actions/workflows/build.yml?query=branch%3Ax18-pre), from the [`x18-pre`](https://github.com/DevianceLe/Zelda-Classic-Vulkan/tree/x18-pre) branch |

## New in X.17.1

**Android**

- Add your own quests: Browse > Add quests... opens Android's file picker, for `.qst` files or the `.zip` a quest was downloaded as. From another app, use Open with or Share
- About three times faster, and runs on devices without Vulkan too
- Every version until now was signed with a different key, so remove the old app before you install this one. That deletes its saved games

**Playing 2.55 and 3.0 Nightly quests**

- The newer quest rules were compared with ZC 3.0's own player, with the same test scripts in both, and what came out different is fixed: ice, the stepladder, the hookshot on moving freeform combos, lights in dark rooms, thrown pots and blocks, jumps in sideview, and how scripts read and set places

**Fixes**

- Accented letters in a quest's file name are shown right when you choose a custom quest
- Quests made in 1.90 no longer load the last three screens of a map, never visited in play, with random secret combos

## New in X.17

**Playing 2.55 and 3.0 Nightly quests**

- 3.0's script debugger (Misc > Show ZScript Debugger), in its own window: breakpoints, stepping, variables, watches, the call stack, and a console that evaluates expressions. While stopped, it marks the enemy or item you point at in the game. It needs a quest whose scripts 3.0 compiled with debug data
- `allegro.log` has what scripts print with `printf`, and says where in the source a script error happened
- Everything 3.0's prerelease 247 changed for the player
- A quest with only a few scripts no longer loads without them
- 3.0's Show cheats (effects, trigger proximity and log), with its walkability colors, and the Trigger Secrets cheats

**The player, for every quest**

- Record your games and play them back (Misc > Replay), take over in the middle of a replay, or save every frame of it as a picture
- Control schemes: several sets of keys, gamepad buttons and cheat keys, for every quest, one quest, or one kind of gamepad
- The menu and the player's windows can be used with a gamepad alone: its right face button (B on an Xbox pad) goes back
- A CRT filter, flat or curved (Settings > Video Settings)
- Settings > More Options...: a folder of your choice for the saved games, pause in the background, a frame limit, the time played, starting with a saved game, no sound, the size of snapshots, any font for menus and dialogs, a window that keeps its shape while you resize it
- Saved games can't be cut short by a full disk any more, and older ones are kept in `backup/` (the 10 newest; `save_backups` in `zc.cfg` changes that)
- 3.0's Halloween title
- NSF, GBS, SPC, VGM and GYM music with game-music-emu 0.6.6

**ZQuest, in the interfaces of 2.55 and 3.0**

- 3.0's tile editor, string editor, door window, Edit CSet window, and its combo and item wizards
- The pages of combo aliases, combo pools and autocombos
- Those versions' four main screens, a larger minimap, and blocks of combos as a brush (AutoBrush)
- 3.0's quest browser, the ten quests opened last, favorite commands, and a searchable editor help
- All six layers of a screen in one window, map defaults, and undercombos for a whole map
- Searching in every list by typing
- 3.0's command-line jobs, such as `-package`, `-smart-assign`, exports and imports

What was tried and what wasn't is on the [compatibility page](COMPATIBILITY.md#what-still-doesnt-work). Gamepads were tried with emulated ones, not yet with a real one.

## New in X.16

**Playing 2.55 and 3.0 Nightly quests**

- No quest rule or script variable that 3.0's player reads is left out any more (counted by name; not every one has been tried)
- Freeform combos can be solid, carry Link like a platform, count as water, and be grabbed by the hookshot
- Push blocks have their own speed, push limits and sounds. They push what is in their way, slide on ice, drown, and fall in sideview
- Enemies follow 3.0's defenses and their own flags. Large ones keep their whole body off walls, they can drown, and some stay dead for good
- Items ask for both of their costs, from any counter. The stepladder, hookshot, hover boots, raft, bombs and whatever Link carries over his head follow the quest's rules
- Water, ice, damage combos, armos and graves go by the settings of the quest and of the combo
- 3.0's cutscene combos walk Link and move the camera, and quests that ask for it get 3.0's newer drawing order
- Scripts start with the values set for their exported variables, and many script commands that did nothing now work

**Editing 2.55 and 3.0 Nightly quests in ZQuest**

- All 128 freeform combos of a 3.0 screen, with links between any of them
- The weapon data of combos, and a script's exported variables wherever the script is set
- 3.0's save menus, what generic, global and Hero scripts start with, the levels' switch states, and the selector of a subscreen widget
- A screen's lens layers, flags, states and other settings that 2.53's windows have no box for
- Several screens shown at once, with drawing tools that work across all of them
- Quest > Test starts the player on a screen you choose, and undo goes back step by step, with Redo
- A window that shows how a screen's combo triggers work together, and an editor that says in words what each one does
- Moving tiles or combos takes along everything in the quest that uses them, and ZQuest warns before it overwrites one that is in use
- 3.0's keys and right-click menus on the tile and combo pages
- Lists of items, weapon sprites, enemies, DMaps, sounds and MIDIs that you can search, copy from and paste into. A quest in the newest 3.0 format can have more than 256 items and sprites, 1,023 sounds (.wav or .ogg) and 512 MIDIs
- Scripts, sprites and sounds picked by name, with the labels a script gives its own settings
- Each build's own hotkeys, which you can change, favorite commands, and the settings of 3.0's options window
- Every combo flag, the nine pages of favorites, notes on screens, 3.0's Fix Tools, and older saves kept as backups
- Tile, combo, alias and door set packs, strings as a table (.tsv), single scripts as ZASM text, and tilesets loaded into a new quest
- A quest packed together with the player, ready to hand out (File > Export > Package)

**Fixed in ZQuest**

- In quests made in any version but 2.53, a MIDI you add is saved, and saving after you delete one no longer crashes ZQuest

Most of this was tried with test scripts, or by saving and reloading. Much of it hasn't been compared with 3.0's own player yet, or seen in the quests that use it. The [compatibility page](COMPATIBILITY.md#what-still-doesnt-work) says what was tried.

## Mission statement

> **Keep Zelda Classic alive on modern machines without breaking a single quest.**
>
> The quests this community has made over more than twenty-five years are the reason this engine matters, so they come first. We are rebuilding the classic 2.53 engine on modern technology, with no Allegro left in it, so it runs well on today's PCs and on Android. On that foundation we are bringing in the newer work from the ZQuestClassic project, so one engine can play every generation of quest.

What that means in practice:

1. **2.53 quests never change.** A 2.53 quest plays exactly as it always has. A 2.53 quest saved here still opens in the original Zelda Classic 2.53.
2. **Modern foundations.** SDL3 for windows, input and audio, Vulkan for graphics (Direct3D, OpenGL or Metal where there's no Vulkan), and our own compatibility layer instead of Allegro.
3. **Everywhere people play.** Windows, Linux, macOS and Nintendo Switch homebrew today, Android next.
4. **Every generation of quest.** The player runs 2.55 and 3.0 Nightly quests alongside 2.53 ones, and it never saves a newer quest as an older one.
5. **An editor for all of it.** ZQuest opens quests from every version, 1.90 to 3.0 Nightly, saves each in the version it was made in, and converts older quests up to newer formats. It never saves a quest as an older version.

## Project status

**Working**

- Vulkan rendering with window sizes, resolutions, scaling and fullscreen modes. Without Vulkan the game uses Direct3D, OpenGL or Metal instead, or software drawing as a last resort
- New Dear ImGui menus, dialogs and file browser in the player and the editor
- ZQuest on SDL3 and Vulkan, with Large and Small layouts you can switch while it runs
- ZQuest edits 2.55 and 3.0 Nightly quests with their own features: combos, items, enemies, DMaps, screens, strings, init data, quest rules, scrolling regions, combo pools, autocombos, music, hero data, ZInfo names and subscreen layouts (drag widgets on a live preview). Exports and imports (including `.map` map files and `.sub` subscreen files) and timed autosave work for them too
- ZScript in ZQuest: the 2.55.19 and 3.0 Nightly compilers ship with it, and Compile ZScript builds a quest's scripts and assigns their slots. On a test quest the compiled scripts match upstream's byte for byte
- 2.55 and 3.0 Nightly quest files, scripts of every type, music objects, and combo triggers in the player
- On 2.55 and 3.0 Nightly quests: FFCs on their own layers, the hero's falling, carrying and lava-drowning animations, item costs for bombs, and newer subscreen life and magic gauges
- On 2.55 and 3.0 Nightly quests: slopes, bottles and bottle shops, the switch hook, sprite rotation and scaling, script lighting and dark rooms, subscreen widgets and overlay subscreens, subscreens with more than one page, 3.0's map charting and minimap, 3.0's game over screen, the Transform enemy defense, held shields, weapons imitating other weapons, the Moon Pearl and bunny form, the magic mirror, the bug net, lifting and throwing, torches, item pickup messages and secret items. Each has been tried in one to four quests so far
- On 2.55 and 3.0 Nightly quests, compared with 3.0 on the same input: Z-heights, sideview swimming, scrolling regions loading every screen's guys, items and enemies, 3.0's pit falls and respawn points, Once Per Weapon combo triggers, the lantern, ice, light beams, screen tints, bridges, mirrors and the shadows under falling items and thrown objects
- On 2.55 and 3.0 Nightly quests, also compared with 3.0: every script command the collection's quests use, save menus, the quest's own hearts and damage, sideview ladders, diving, 3.0's enemy death animations, scrolling regions placing every enemy by its own screen, and 3.0's extended view in tall regions
- On 2.55 and 3.0 Nightly quests, also compared with 3.0: 3.0's random numbers drawn in 3.0's order, floating enemies, combo trigger proximity and frozen generic scripts, sideview falling items, solid checks and spikes, and the lantern's light drawn the same with every compiler
- On 2.55 and 3.0 Nightly quests, also compared with 3.0: loopy mazes and mazes to get lost in, script timing and the whistle's whirlwind while the screen scrolls, item cooldowns, 3.0's script objects with their destructors and in saved games, and quests from prereleases up to 247
- A feature test suite (`tests/feature_suite`) that checks the ported 2.55 and 3.0 features against 3.0 on the same input
- Title screen choices: Original, Zelda Classic, Zelda Classic 2.50, ZQuest Classic (3.0's title) and Random
- ZQuest's File > New and Save As offer every ZC build: 1.90, 1.92, 2.10.x, the 2.11 betas, 2.50.x, 2.53.x, all twenty 2.55 releases and every 3.0 prerelease. A quest saves in the build it was made in or any newer one, never an older one, and New starts from each build's own new quest and tilesets
- ZQuest switches to the interface of the build a quest is for, on New and when a quest is opened: that build's menus, editor size and layout, colours, keys and dialogs. The Interface menu can match the quest's build, show the newest interface, or any newer build's
- ZQuest on every quest version from 1.90 to 3.0: each editor works or says why the quest's version can't hold it and offers Save As; subscreen management and wizards, script values that follow slot changes, and `.zitem` / `.znpc` files for 2.55 and 3.0 quests
- Older quests (1.90 to 2.50.1) keep more of how their own version played, from a survey of the original source branches
- The player and ZQuest on real hardware on every platform: Windows (32-bit, 64-bit and ARM64), Linux (x86_64 and ARM64), macOS (Apple Silicon and Intel), and the player as Nintendo Switch homebrew

**Written, but not yet confirmed in play on 2.55 and 3.0 Nightly quests**

- Most of what is [new in X.16](#new-in-x16) and [new in X.17](#new-in-x17)
- The hero's timed lifting and the bug net's backswing
- Liquid that hurts or heals the hero, drowning or falling at the screen edge, and the magic mirror's portal in scrolling regions
- The Roc's Feather's extra jumps, coyote time and power setting, and the enemies' own fire, bomb and summon sounds

**Still to do**

- 6 of 3.0's script values still read differently, none of them used by a quest in the collection: values that come from the machine's own settings or clock, a stack write past the stack's end, and one line 3.0's own test run prints only because it stops in the middle of a wipe

The [compatibility page](COMPATIBILITY.md#what-still-doesnt-work) has the full list of what still doesn't work, including known bugs.

## Getting started

New here? Follow the [beginner's guide](https://deviancele.github.io/Zelda-Classic-Vulkan/): download, first game, gamepads, playing other quests, five lessons that end with a quest and a dungeon of your own, and a page for each of ZQuest's editors. The short version:

Download the latest zip from the [Releases page](https://github.com/DevianceLe/Zelda-Classic-Vulkan/releases/latest), unzip it somewhere you can write to (not Program Files), and run `zplayer.exe` or `zqeditor.exe`. Vulkan is used when your graphics driver has it; otherwise the game runs on Direct3D or OpenGL. Video Settings > Renderer lets you pick those, or software drawing, yourself.

To play a quest directly:

```bash
zplayer -windowed -standalone "My Quest.qst" -savefile "My Quest.sav"
```

Put a quest's music next to the `.qst` file. Quests made in 2.55 or 3.0 also find it in a `Music` folder beside it.

Gamepads work as they are: the D-pad and left stick move, and the face buttons, Start and the shoulder buttons follow one layout on every pad. For a pad the game doesn't know (an old USB pad or a PlayStation adapter), use Settings > Controls > Gamepad Setup once.

On Linux, unpack the `.tar.gz` and run `./zplayer` from inside the folder. It's one build for nearly every current distribution: you need glibc 2.30 or newer. With the Vulkan loader and a Vulkan driver installed it uses Vulkan, otherwise OpenGL. ZQuest is `./zqeditor`; it's new on Linux, so keep backups of your quests.

On Switch, copy the `switch` folder from the zip to the root of your SD card and start `zplayer` from the Homebrew Menu. Put your quests in `sdmc:/switch/zplayer/`.

| Key | Button |
|---|---|
| Arrows | Move |
| Z | A |
| X | B |
| Enter | Start |
| Space | Map |

## Building from source

You need Visual Studio 2022 with the x86 C++ tools, and CMake. Flex and Bison for Windows are included. Run these from PowerShell in the repository root:

```bash
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32 -DBISON_EXECUTABLE="$PWD/other/winflex/win_bison.exe" -DFLEX_EXECUTABLE="$PWD/other/winflex/win_flex.exe"
```

```bash
cmake --build build --config Release --target zplayer zqeditor
```

The programs are written to `build/Release`. They need the game data beside them (`zelda.dat`, `zquest.dat`, `sfx.dat`, `fonts.dat`, `qst.dat` and the default quests), which you can copy from `packaging/windows/`. Building `zqeditor` also builds its ZScript compilers for 2.55 and 3.0 Nightly quests into the same folder: `zscript255` with its `zscript255_files` folder, and the `zscript30` folder (they need flex and bison 3 and a C++20 compiler).

For 64-bit Windows, use `-A x64` instead of `-A Win32` (and a separate build folder). For Windows on ARM, use `-A ARM64`, which needs Visual Studio's ARM64 C++ tools.

To build the player and ZQuest on macOS, for both Apple Silicon and Intel at once, you need Xcode's command line tools, CMake and Homebrew's `bison` (the one that comes with macOS is too old for ZQuest's ZScript compilers):

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DZC_ZPLAYER_ONLY=ON -DZC_PORT_SDL=ON "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 "-DBISON_EXECUTABLE=$(brew --prefix bison)/bin/bison"
```

```bash
cmake --build build --target zplayer zqeditor
```

They need the same game data and `soundfont.sf2` beside them, plus `libMoltenVK.dylib` from the [MoltenVK releases](https://github.com/KhronosGroup/MoltenVK/releases).

The Android player is a Gradle project in [`android/`](android/). It targets `arm64-v8a` and `x86_64`. Build it with the JDK 17 and Android's SDK; `ZPLAYER_DATA_DIR` names the folder with the game data (the files of `packaging/windows` and `packaging/android`):

```bash
ANDROID_HOME=~/Android/Sdk ZPLAYER_DATA_DIR=~/zc-data android/gradlew -p android assembleRelease
```

Take `assembleRelease`, not `assembleDebug`, which compiles the game without optimization and runs about three times slower. An APK is signed with your computer's debug key unless `ZC_ANDROID_KEYSTORE` (a keystore file with a key named `zc`) and `ZC_ANDROID_KEYSTORE_PASSWORD` are set. GitHub takes both from the repository's secrets `ANDROID_KEYSTORE` (the file in base64) and `ANDROID_KEYSTORE_PASSWORD`. Published versions need the same key each time: Android doesn't install an update that is signed with another one.

To build the player and ZQuest on Linux, install the tools and libraries (these are the Debian 13 names):

```bash
sudo apt install build-essential cmake ninja-build pkg-config flex bison libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxtst-dev libxfixes-dev libxkbcommon-dev libwayland-dev wayland-protocols libdrm-dev libgbm-dev libasound2-dev libpulse-dev libpipewire-0.3-dev libdbus-1-dev libudev-dev libvulkan-dev
```

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DZC_ZPLAYER_ONLY=ON -DZC_PORT_SDL=ON
```

```bash
cmake --build build --target zplayer zqeditor
```

The programs are written to `build/`. They need the same game data beside them, plus a General MIDI `soundfont.sf2` for MIDI music. Leave out `zqeditor` if you only want to play.

The Switch build uses devkitPro's `devkitpro/devkita64` container:

```bash
cmake -S . -B build-switch -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake -DCMAKE_BUILD_TYPE=Release -DZC_ZPLAYER_ONLY=ON -DZC_BUILD_ZPLAYER=ON
```

```bash
cmake --build build-switch --target zplayer_nro
```

## Quest compatibility

**[Quest compatibility list](COMPATIBILITY.md)**: the result for every quest in the PureZC collection, more than 800 quests.

| Quest made in | Player | ZQuest |
|---|---|---|
| 2.53.1 and earlier | Plays exactly as before | Opens and saves as 2.53 |
| 2.55 and 3.0 Nightlies | Plays; never saved as an older quest | Edits and saves in its own version, or as 3.0 Nightly; compiles its ZScript |

Every change has to pass the 2.53 checks. Re-saved reference quests must match byte for byte, and [replays](tests/replay/) must produce identical frames. For 2.55 and 3.0 Nightly quests, the openings of the 93 newer quests in the collection are compared with ZC 3.0's own player after every change, and the [feature test suite](tests/feature_suite/README.txt) checks each ported feature against 3.0 on the same input: every one of its 31 features that isn't random matches 3.0 exactly (the other 7 differ only where the scene is random), and 933 of the 939 3.0 script commands it calls behave as 3.0's, with none left unhandled (none of the rest is used by a quest in the collection). A deeper comparison plays up to five spots in each of those 93 quests (442 in all) against 3.0: 441 match exactly. The one that doesn't is a clock that shows the real time. A much longer one plays 11 spots of 900 frames in each (984 in all: walks, items, the subscreen, screen edges): 943 match exactly, 38 differ only where the scene is random, and 3 still differ (that clock, and one spot each in Infinite Quest and The Colossal Tower). Both players run each spot twice with different random seeds, so a difference only counts where neither side's own randomness explains it; both comparisons run on a group of test machines.

## Repository layout

| Path | What is in it |
|---|---|
| `src/` | The game and editor code |
| `src/port/` | The SDL3 and Vulkan port, including our Allegro replacement |
| `src/port/game/` | Readers and engine code for 2.55 and 3.0 Nightly quests |
| `src/port/zqeditor/` | ZQuest's port code: the newer quests' writers and editors |
| `src/port/zscript30/`, `src/port/zscript255/` | The 3.0 Nightly and 2.55.19 ZScript compilers, ported from ZQuestClassic |
| `android/` | Android project |
| `third_party/` | Bundled libraries ([details](third_party/README.md)) |
| `tests/replay/` | Recorded play-throughs and their expected frame hashes |
| `tests/feature_suite/` | A 3.0 test quest with one screen per ported 2.55/3.0 feature, 3.0's recorded results, and script coverage tests; run with `tools/feature_suite.py` |
| `packaging/` | Game data and notes that ship with each release |
| `.github/workflows/` | Automatic builds and releases |
| `downloads/` | Earlier builds |
| `docs/` | The [beginner's guide](https://deviancele.github.io/Zelda-Classic-Vulkan/) (its pages' text is in `docs/_src/`; `tools/build_docs.py` puts them together) and notes on the port |

The original Allegro `zelda` and `zquest` targets stay in the tree only as a reference build to measure the port against.

## Releasing

Every push to `main` builds Windows, Android, Linux, macOS and Nintendo Switch. To publish a new release:

1. Change the number in `VERSION`.
2. Update `packaging/RELEASE_NOTES.md`.
3. Commit and push.

GitHub builds it and publishes a release for that version. If a release with that number already exists, nothing is published. If the macOS build fails or GitHub has no Mac free for it, the release goes out without a macOS file. A version ending in `-PRE` (for example `2.53.444.4-PRE`) is built on every push but never published, so work in progress can be pushed safely.

Stable updates (X.17.1, X.17.2, ...) are made on `main`, the only branch GitHub publishes releases from. The `x18-pre` branch is built on every push too, but never published. Fixes made on `main` are merged into it.

## Credits

Zelda Classic has been a community effort since 1999. Thank you to everyone below. Some people appear under more than one name, and if we have missed you or got something wrong, please tell us.

### This port

- **Deviance**: SDL3 and Vulkan port, Android, Linux and Nintendo Switch ports, and 2.55 and 3.0 Nightly quest support

### Creators

- **Phantom Menace** (Jeremy Craner): creator of Zelda Classic
- **War Lord**: co-creator of the original "Zelda DX"
- **Armageddon Games**: producers of Zelda Classic
- **Wild Bill**: founder of PureZC.net

### Zelda Classic development team

As listed in the game's own credits:

Dark Nation, DarkDragon, Deviance, fatcatfan, Gleeok, jman2050, Joe123, \_L\_, pkmnfrk, Saffith, Takuya

### ZQuestClassic

Current main developers: **Emily** (EmilyV99) and **Connor Clark** (connorjclark)

Contributors listed by the ZQuestClassic project:

Deathrider, Deedee, Etienne Vouga (evouga), Glenn, grayswandir, KoolAidWannaBe, Lexi Mayfield (leximayfield), Meroune Lorelie, Moosh (Moosh64), NightmareJames, P-Tux7, Peter Hull, SyrianBallaS, Tamamo No Mae, teilyr, Timelord

### GitHub contributors

To the [Zelda Classic](https://github.com/ArmageddonGames/ZeldaClassic) and [ZQuestClassic](https://github.com/ZQuestClassic/ZQuestClassic) repositories, beyond the names above:

arceusplayer11, Jambu2024, kasryan, Nekohime89, pedro-w, PlanNineFromOuterSpace, Rekiron, Renkoto, ShinjiniGuha07, thican, wilsonpe66, zeromus, ZoriaRPG

### Also credited in the changelogs and source

| Name | Credited for |
|---|---|
| koopa, pikaguy900 | Changelog entries |
| \*b\* | Intro picture |
| AmazingAmpharos, zcAmazing | Default quest and template fixes |
| BigJoe | Winning 5th Quest contest entry |
| Dan Furst | Script for the 1st Quest |
| Lut | Bug reports |
| Pokegamer1989 | Magic meter tiles and template fixes |
| Midnight | Original code behind the intro logo |

### ZC 3.0 Nightly intro

| Asset | By |
|---|---|
| ZQuest Classic logo | Eduardc |
| "ZC Forever" music | Beatscribe |

These come from the ZQuestClassic project under its own terms, which are included in `assets/zc/LICENSE.txt` with each release. They are not covered by the GPL.

### Libraries and tools

| Project | By |
|---|---|
| [SDL3](https://github.com/libsdl-org/SDL) | Sam Lantinga and the SDL contributors |
| [Vulkan-Headers](https://github.com/KhronosGroup/Vulkan-Headers) and [glslang](https://github.com/KhronosGroup/glslang) | The Khronos Group |
| [volk](https://github.com/zeux/volk) | Arseny Kapoulkine |
| [Dear ImGui](https://github.com/ocornut/imgui) | Omar Cornut and contributors |
| [libnx](https://github.com/switchbrew/libnx) and the devkitPro Switch toolchain | switchbrew and devkitPro |
| [Mesa](https://www.mesa3d.org/) (OpenGL ES on Switch) | The Mesa contributors |
| [stb_vorbis](https://github.com/nothings/stb) | Sean Barrett |
| [minimp3](https://github.com/lieff/minimp3) | lieff |
| [Game_Music_Emu](https://github.com/libgme/game-music-emu) | Shay Green (blargg) and the libgme maintainers |
| [DUMB](https://github.com/kode54/dumb) | Ben Davis and contributors |
| [TinySoundFont](https://github.com/schellingb/TinySoundFont) | Bernhard Schelling |
| GeneralUser GS SoundFont | S. Christian Collins |
| [Allegro](https://liballeg.org/) | Shawn Hargreaves and the Allegro contributors, for the library Zelda Classic was built on and the reference build still uses |
| MD5 implementation | Colin Plumb |
| Flex and Bison (WinFlexBison) | Their respective authors |
| antimicro | Travis Nickles |

## License

Zelda Classic is released under the [GNU General Public License v3](license.txt). Bundled libraries keep their own licenses, found in their folders and in the `licenses` folder of each release.

*The Legend of Zelda* and Nintendo Switch are trademarks of Nintendo. This is an unofficial fan project, not affiliated with or endorsed by Nintendo.
