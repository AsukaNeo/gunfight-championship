<p align="center">
  <img src="assets/Gunfight2.png" alt="Gunfight Championship" width="720">
</p>

**Gunfight Championship** is a work-in-progress static recompilation of
*Unreal Championship* (original Xbox, 2002) for Windows, built on the
[xboxrecomp](https://github.com/sp00nznet/xboxrecomp) toolkit. It runs only
with your own copy of the game (North America, version 1285); no game files
are included.

Status: bring-up. The first goal is loading a map and dumping its assets
with their real names, for the UC1 map importer in
[Swords to a Gunfight 2](https://github.com/AsukaNeo/swordstoagunfight2).

## Building

1. Put the game's files (default.xbe, System, ...) in `game/`.
2. The toolkit sits beside this folder as `../xboxrecomp`, branch `uc1-v019`.
3. `./lift.sh`, then `cmake -S . -B build` and
   `cmake --build build --config Release --parallel`.

## Legal

Unreal Championship is a trademark of Epic Games, Inc. This project is not
affiliated with or endorsed by Epic Games, Digital Extremes or Infogrames/Atari.
It contains no code or data from the game. MIT licensed (see LICENSE).
