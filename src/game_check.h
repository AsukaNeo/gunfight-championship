/*
 * The game check: the program runs only on the player's own copy of the
 * supported game release (North America, version 1285).
 * The recompiled code is tied to that exact program, and the download holds
 * no game files, so a release build checks default.xbe before it starts.
 */
#ifndef UC1_GAME_CHECK_H
#define UC1_GAME_CHECK_H

#include <stddef.h>

/* The project's name: windows, messages, the saves folder. The ini and the
 * window title come from RECOMP_APP_NAME in CMakeLists.txt. */
#define UC1_APP "Gunfight Championship"

/* SHA-1 of the supported default.xbe. build.bat checks the same value. */
#define UC1_XBE_SHA1 "033ca51236732b6357919e0b7814ff6496689b8a"

/* 1 if `xbe` (the whole default.xbe, `size` bytes) is the supported release.
 * `found` receives its SHA-1 as 40 lower-case hex digits (empty if it could
 * not be computed); it must hold 41 characters. */
int uc1_game_check(const void *xbe, size_t size, char found[41]);

#endif /* UC1_GAME_CHECK_H */
