ZC Vulkan X.17.2-PRE
macOS, Apple Silicon and Intel (one universal program)

The macOS build has been tried less than the Windows and Linux ones: keep
backups of your quests and saved games.

New here? The beginner's guide shows every step with pictures:
  https://deviancele.github.io/Zelda-Classic-Vulkan/

The Zelda Classic player and the ZQuest quest editor, ported to SDL3 and
Vulkan, with no Allegro. The player plays 2.53 quests and quests made in 2.55
and the 3.0 Nightly builds. ZQuest opens quests of every version, saves each in
the version it was made in, and can save older quests as 2.55.19 or 3.0
Nightly.

  zplayer              the game
  zqeditor             ZQuest, the quest editor
  zscript255           2.55.19 ZScript compiler (headers in zscript255_files)
  zscript30/           3.0 Nightly ZScript compiler and its headers
  libMoltenVK.dylib    Vulkan for macOS (MoltenVK, runs on Apple's Metal)

What you need
  macOS 11 Big Sur or newer, on an Apple Silicon or an Intel Mac.

The first time
  This program isn't signed by Apple, so macOS stops it from opening. After you
  unpack the folder, open Terminal and run this once, with the folder's path:

    xattr -dr com.apple.quarantine ~/Downloads/ZC-X.17.2-PRE-Vulkan-macOS

  (Or Control-click zplayer, choose Open, then Open again.)

Running it
  Keep this folder somewhere you can write to, such as your Documents folder,
  not Applications. Double-click zplayer (or zqeditor to edit quests), or run
  it from Terminal inside the folder:

    ./zplayer -windowed -standalone "My Quest.qst" -savefile "My Quest.sav"

  Put a quest's music next to the .qst file. Quests made in 2.55 or 3.0 also
  find it in a Music folder beside the .qst.

  ZQuest compiles 2.55 and 3.0 Nightly quests' scripts with zscript255 and
  zscript30: keep them, zscript255_files and the zscript30 folder beside
  zqeditor.

Keys
  Arrows          Move
  Z               A
  X               B
  Return          Start
  Space           Map
  Esc             System menu
  Option+Return   Toggle fullscreen

Player settings are stored in zc.cfg and saved games in zc.sav, in this folder.

Credits and licenses
Zelda Classic is by Armageddon Games and its contributors, and is licensed under
GPLv3 (licenses/ZeldaClassic-GPL3.txt). This port is by Deviance. The complete
source code is in the matching ZC-X.17.2-PRE-Vulkan-Source.zip.

MoltenVK is by The Brenwill Workshop and the Khronos Group, under the Apache
License 2.0 (licenses/MoltenVK.txt).

The ZC 3.0 Nightly intro uses the ZQuest Classic logo by Eduardc and the music
"ZC Forever" by Beatscribe. Their terms are in assets/zc/LICENSE.txt and are
separate from the GPL.
