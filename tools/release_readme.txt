GUNFIGHT CHAMPIONSHIP {version}
A recompilation of Unreal Championship for the original Xbox, running
natively on Windows.
https://github.com/AsukaNeo/gunfight-championship

The ladders, Survival and every mode play against bots in full 3D at 60 fps
(see KNOWN PROBLEMS for what is left). If something goes wrong, report it at
https://github.com/AsukaNeo/gunfight-championship/issues with xbox_kernel.log
from this folder. Never attach game files.

WHAT YOU NEED
  - Your own copy of Unreal Championship for the original Xbox: its disc
    image (.iso) or its files (default.xbe and the rest of the disc). Only
    one release works: the USA release, title ID 49470024 version 1285,
    default.xbe SHA-1 033ca51236732b6357919e0b7814ff6496689b8a. Nothing from
    the game is included in this download.
  - Windows 10 or 11, 64-bit, and a graphics card with Vulkan (Direct3D 11
    is a fallback).
  - An Xbox-style controller is recommended.

FIRST START
  1. Unzip this folder anywhere you like (not Program Files).
  2. Double-click gunfightchampionship.exe and choose your copy when it
     asks (or drop the disc image or game folder onto the exe). It checks
     that this is the supported release. A disc image is unpacked into the
     "game" folder here (about 750 MB); a folder of game files is used where
     it is.
  3. Choose Play on the title card.

CONTROLS
  - Modern controls are the default: right trigger fires, left trigger is
    the alternate fire, the bumpers change weapons. Settings > Controls
    switches to the game's Original layout and shows a card of either.
  - Xbox pads, DualShock 4 and DualSense work; so do keyboard and mouse
    (mouse aim is switched on in Settings > Controls).

KNOWN PROBLEMS
  - A shadow can look wrong in places.
  - Not every map has been played through end to end.
  - Split-screen hasn't been tried; online play (Xbox Live) is not available.
  - Only tested on an NVIDIA GeForce RTX 5080 so far.

SETTINGS AND SAVES
  - F10 or Back+Start: settings (render resolution, renderer, controls),
    with Exit to Windows. F11 or Alt+Enter: windowed / full screen.
    F12: screenshot.
  - gunfightchampionship.ini, written next to the exe when you save
    settings, holds them. Deleting it goes back to the defaults.
  - Saves are kept in the "saves" folder here; copy it to keep them when you
    update. The title card offers a newer release when one is out.

LEGAL
  Gunfight Championship is MIT-licensed open source (see the licenses
  folder). It is an independent fan project, not affiliated with Epic Games,
  Digital Extremes, Infogrames/Atari or Microsoft; the game and Xbox belong
  to their owners. It contains no game data and works only with your own
  copy. Parts of the xboxrecomp toolkit compiled into it are LGPL-2.1 (from
  xemu); their source is available at https://github.com/sp00nznet/xboxrecomp
  and this project's patch at https://github.com/AsukaNeo/gunfight-championship.
  msvcp140.dll, vcruntime140.dll and vcruntime140_1.dll are Microsoft's Visual
  C++ runtime, included unmodified.
