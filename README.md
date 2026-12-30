<p align="center">
  <img src="assets/Gunfight2.png" alt="Gunfight Championship" width="720">
</p>

<p align="center">
  <b><i>Unreal Championship</i> for the original Xbox, recompiled to run natively on Windows.</b><br>
  You bring your own copy of the game.
</p>

<p align="center">
  <a href="https://github.com/AsukaNeo/gunfight-championship/releases"><img alt="Latest release" src="https://img.shields.io/github/v/release/AsukaNeo/gunfight-championship?include_prereleases&label=download&color=3cc8e6"></a>
  <img alt="Platform: Windows" src="https://img.shields.io/badge/platform-Windows-blue">
  <img alt="Original: Xbox" src="https://img.shields.io/badge/original-Xbox-107C10">
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-lightgrey"></a>
</p>

<p align="center">
  <a href="https://decompbuddy.com/games/unreal-championship-gunfight-championship-xbox"><img alt="Listed on Decomp Buddy" src="https://decompbuddy.com/badge.svg"></a>
  <a href="https://decompbuddy.com/games/unreal-championship-gunfight-championship-xbox?install"><img alt="Install With Decomp Buddy" src="https://decompbuddy.com/install-button.svg"></a>
</p>

<p align="center">
  <a href="#getting-started">Getting started</a>
  &nbsp;·&nbsp; <a href="#controls-and-settings">Settings</a>
  &nbsp;·&nbsp; <a href="#if-something-goes-wrong">Troubleshooting</a>
  &nbsp;·&nbsp; <a href="CHANGELOG.md">Changelog</a>
  &nbsp;·&nbsp; <a href="https://github.com/AsukaNeo/gunfight-championship/issues">Report a bug</a>
  &nbsp;·&nbsp; <a href="#more-from-me">More from me</a>
  &nbsp;·&nbsp; <a href="https://ko-fi.com/asukaneo">Support on Ko-fi</a>
</p>

## About

*Unreal Championship* (2002) brought Unreal Tournament's arena shooting to the
Xbox: deathmatch, capture the flag, bombing run and domination against bots.
**Gunfight Championship** turns the game's own Xbox code into C and compiles it
for a modern PC, so it runs natively, with no emulator, at higher resolutions.
Nothing from the game is included here: it runs only with your own copy, which
it checks at start-up (see [Getting started](#getting-started)).

## What you get

The ladders, Survival and every mode (deathmatch, capture the flag, bombing
run and double domination) play against bots in full 3D at 60 fps, with
weapons, effects, ragdoll deaths, music and sound.

### Enhancements

- **Modern controls** by default: fire on the triggers, weapons on the bumpers.
  The game's Original layout is one setting away
- Every ladder and Survival open from the start (`unlock_all=0` under
  `[game]` in the ini turns it off)
- Mouse aim for keyboard players (Settings > Controls)
- Higher render resolutions, windowed or fullscreen
- Xbox and PlayStation pads, or keyboard and mouse
- Saves in a `saves` folder next to the exe

### Known issues

- A shadow can look wrong in places
- Not every map has been played through end to end
- Split-screen hasn't been tried, and online play (Xbox Live) is not available
- Vulkan is the renderer; the Direct3D 11 fallback has had little testing
- It has only been tested on an NVIDIA GeForce RTX 5080. Reports from other graphics cards are very welcome.

## Getting started

**What you need:**

- *Unreal Championship* for the original Xbox, as a disc image (`.iso`) or its
  files (`default.xbe` and the rest of the disc). Only one release works,
  because Gunfight Championship is built from its exact program; check yours
  against the table below
- 64-bit Windows 10 or 11 and a graphics card that does Vulkan
- About 1 GB of free disk space if you start from a disc image, which is
  unpacked next to the exe

| | |
|---|---|
| Region | USA |
| Title ID | 49470024, version 1285 |
| `default.xbe` SHA-1 | `033ca51236732b6357919e0b7814ff6496689b8a` |

**Then:**

1. Grab the latest `gunfightchampionship-…-windows-x64.zip` from
   [Releases](https://github.com/AsukaNeo/gunfight-championship/releases) and
   unzip it wherever you like (not Program Files).
2. Run `gunfightchampionship.exe` and point it at your disc image or
   `default.xbe`, or drop either onto the exe. It checks that it's the right
   release first. A disc image is unpacked into a `game` folder next to the
   exe; a folder of game files is used where it is.
3. You'll land on the title card: choose Play.

To update, use the Update button on the title card when a new release is out,
or unzip the new version over the old one. Your saves and settings stay put.

## Controls and settings

Any Xbox-style controller works, and so do the DualShock 4 and DualSense. The keyboard and mouse work too.

Press **F10** (or **Back+Start** on a pad) at any time. It opens on a card of the controls; A or Enter goes on to the settings. Everything is there, including a card of the controls for your pad or keyboard, and it's saved in `gunfightchampionship.ini` next to the game. **F11** switches between windowed and fullscreen, and **F12** takes a screenshot.

## If something goes wrong

**It froze, closed or slowed right down.** Please open an
[issue](https://github.com/AsukaNeo/gunfight-championship/issues) saying where
it happened (which menu or map, how long you'd been playing) and attach
`xbox_kernel.log`, next to the exe. The logs of the last 20 plays are kept in
the `logs` folder. Please don't attach game files.

**Windows or my antivirus warns about the exe.** The exe isn't code signed, so
SmartScreen may say it's from an unknown publisher (More info → Run anyway).
Windows 11's Smart App Control blocks unsigned programs outright, so you'd have
to turn it off. You can always [build it yourself](#building-it-yourself).

**"Not the supported version".** Only the release in the table above works.

**I want to go back to the default settings.** Delete `gunfightchampionship.ini`.

**Where are my saves?** In the `saves` folder next to the exe. Copy it along
when you move or update.

## Building it yourself

You need [Build Tools for Visual Studio 2022](https://visualstudio.microsoft.com/downloads/#build-tools-for-visual-studio-2022)
with **Desktop development with C++**, [CMake](https://cmake.org/download/),
[Python 3.8+](https://www.python.org/downloads/) with `capstone`
(`py -3 -m pip install capstone`) and [Git for Windows](https://git-scm.com/download/win).

1. Clone this repository, and next to it the toolkit at its supported version,
   with this project's patch (the toolkit folder must be called `xboxrecomp`):
   ```bash
   git clone --branch v0.19.0 https://github.com/sp00nznet/xboxrecomp.git
   cd xboxrecomp && git apply ../gunfight-championship/patches/xboxrecomp-local.patch
   ```
2. Put your game in `gunfight-championship/game` (`default.xbe` and the rest
   of the disc's files).
3. In Git Bash, in the repository: `./lift.sh` turns the game's code into C in
   `src/recomp/gen/` (a few minutes). It is made from your copy and never
   committed.
4. `cmake -S . -B build -A x64`, then
   `cmake --build build --config Release --target gunfightchampionship`.
5. Run `build/Release/gunfightchampionship.exe`.

For testing, `./run.sh <name>` runs the build with its log in
`logs/<name>.log`. Release zips come from `tools/make_release.py`, which builds
with `UC1_RELEASE=ON` and checks that no piece of the game's program is inside
the exe. `tools/uc1dump` turns a memory snapshot of a running map (F8) into
its textures, meshes, level geometry and placements, for the Unreal
Championship map import in
[Swords to a Gunfight 2](https://github.com/AsukaNeo/swordstoagunfight2).

## More from me

All of my other ports are listed on my [GitHub page](https://github.com/AsukaNeo).
If you'd like to support them, you can buy me a coffee on
[Ko-fi](https://ko-fi.com/asukaneo).

## Credits

- **[xboxrecomp](https://github.com/sp00nznet/xboxrecomp)** by sp00nz and
  contributors, the base this project is built on
- **[xemu](https://github.com/xemu-project/xemu)**, the reference for Xbox
  hardware behaviour
- **[ClydeyEXE](https://github.com/ClydeyEXE)**, whose port of Unreal
  Championship 2 contributed the reverb, audio timing and other fixes
- aknavj's [xboxrecomp fork](https://github.com/aknavj/xboxrecomp), for the
  Direct3D 11 back end, and apexJCL's, for the square stick and lifter fixes
- AMD's FidelityFX CAS

Licences and details for all of these are in [NOTICE](NOTICE).

## AI assistance

AI (**Claude Opus 5.5**) was used as a development assistant for the intensely time-consuming recompilation work, to make this project a reality sooner. Human-made decompilation projects are the gold standard. View the use of AI in this project in whatever way feels most appropriate to you.

## Legal

Gunfight Championship is an unofficial, free fan project. It isn't affiliated
with, endorsed by or sponsored by Epic Games, Digital Extremes, Infogrames/Atari
or Microsoft. *Unreal Championship* and Xbox belong to their owners and are
named only to say what this works with. No logo, box art or other artwork from
the game is used; the Gunfight Championship logo was made for this project.

**This repo** holds no game code, data or assets: only original source, scripts
and a patch against xboxrecomp.

**The download** holds the program, which contains code translated from the
game's executable, and no textures, models, sound, music, movies, levels or disc
files. It does nothing without your own copy of the game, which it checks at
every start. Please don't ask for game files or disc images, and don't share them.

The MIT licence ([LICENSE](LICENSE), [NOTICE](NOTICE)) covers this project's own
code. The software comes as is, without warranty of any kind.

<p align="center">
  <img src="assets/asukaneo-mark.png" alt="AsukaNeo" width="96">
</p>
