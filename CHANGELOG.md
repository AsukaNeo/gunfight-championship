# Changelog

## 1.1.0 (2026-12-30)

- **New menus.** The title card is a list on a slanted panel with the logo on
  the right: Play, Update (when there is one), Settings, More Ports and Exit
  to Windows. The settings tabs run across the top, so LB and RB move left and
  right along them. The text fits itself to the window, and the settings are
  regrouped.
- **F10 opens on the controls card**, as a quick reference. A or Enter goes on
  to the settings; B, Esc or F10 closes it.
- Changes made in game are saved when you close the menu.
- Fixed the title card being skipped when Enter or A was still held from
  starting the game, and keys pressed quickly in the menus getting lost.
- The About tab shows every row again; the last ones had been cut off.
- **F10 and Back+Start open the settings from the title card** too, not only in
  play.
- **Starts on a clean Windows.** The Microsoft runtime files the game needs are
  now in the zip.
- Fixed a rare black screen or freeze at start-up, and sound that could clip
  when many voices played at once.
- A damaged disc image is now refused with a message, instead of leaving files
  out.
- Can be set up and updated by RecompLauncher. Started from there, the game
  leaves updates to it.
- On Intel graphics, a workaround for small light squares flickering on some
  surfaces. Not tested on an Intel card yet.
- Fixed a comparison in the game's translated code that always went one way.
- **Fixed short freezes on Vulkan.** The shader cache is now saved in the
  background.

## 1.0.0 (2026-12-25)

The first release. *Unreal Championship* (Xbox) recompiled to run natively on
Windows; you need your own copy of the game (USA release).

- The ladders, Survival and every mode (deathmatch, capture the flag, bombing
  run, double domination) play against bots in full 3D at 60 fps, on Vulkan
  with a Direct3D 11 fallback.
- **Ragdoll deaths.** Players go limp and fall when they die, as on the Xbox.
- **Everything open from the start.** Every ladder and Survival can be played
  without unlocking them first (`unlock_all=0` under `[game]` in the ini turns
  this off).
- **Modern controls** by default: primary fire on the right trigger, the
  alternate fire on the left, weapons on the bumpers, and the right stick
  without the game's large dead zone. The game's Original layout is one
  setting away, and Settings > Controls shows a card of either.
- Keyboard and mouse, with optional mouse aim; Xbox and PlayStation pads.
- Higher render resolutions, windowed or fullscreen, and one window that stays
  open from match to match.
- Fewer hitches: no flicker of half-drawn meshes, and Vulkan pipelines are
  remembered on your PC and built in the background at the next start.
- The title card shows when a newer release is out and can install it for you.
- Saves in a `saves` folder next to the exe.

Known problems: a shadow can look wrong in places, not every map has been
played through end to end, split-screen hasn't been tried, and it has only
been tested on an NVIDIA GeForce RTX 5080.
