# Harvest Moon: Back to Nature: native port for Symbian S60v3 and Nokia E6

Harvest Moon: Back to Nature (PlayStation, USA, SLUS-01115) running **natively on Symbian S60 3rd Edition phones**. This is not an emulator: the game's code, from the [hmbtn-decomp](https://github.com/coalslav/hmbtn-decomp) decompilation, is compiled for the phone's ARM11 processor, and the PlayStation's graphics, geometry, sound, disc and memory card parts are replaced by code written for the phone.

| Build | Phone | Screen |
|---|---|---|
| `HarvestMoonBTN_S60v3.sisx` | Nokia E72 and other S60 3rd Edition phones | 320x240 |
| `HarvestMoonBTN_E6_640x480.sisx` | Nokia E6 (Symbian^3) | 320x240 picture, enlarged to the full 640x480 screen by the graphics chip; touch launcher |

**No game data is included**, and no ready-made .sisx. You need your own disc image, a `.bin` file of 2352 byte sectors.

## Features
- English or **Indonesian**, depending on the disc image: the USA disc, or the Indonesian translation by Beruanglaut (v1.21), whose text the port reads. That version's extra features (shortcut menu, saving without sleeping) are not in the port
- Software renderer in whole-number code: no graphics chip or float unit needed on the E72
- 3D resolution can be lowered or set to AUTO, which follows the load; only the 3D part gets smaller
- Frame Skip: when the phone is late, pictures are left out and the game keeps its speed
- The game's own saves (the diary), in a memory card file as PS1 emulators use it (`card1.mcr`), and save states in 3 slots
- Cheats: never tired, always at least 900000G, the clock stands still
- Launcher: 3D resolution, frame skip, dithering, volume, FPS display, cheats, key settings

## State
Version 1.0. Version 0.3 ran at a steady 30 fps at 320x240 on a phone. What came after it (thin lines beside people and things at low 3D resolution, launcher art) has been tested on a PC build and in an ARM11 emulator only. The E6 build has not been tried on a phone.

On the PC, all 255 areas, random days in all four seasons, the five minigames, saving and loading were run without a crash. The game has not been played through from start to end. The PocketStation is not supported.

## Install
1. Make the folder `Data\hmbtn` on the memory card (`E:\Data\hmbtn`) and copy **one** `.bin` file into it. Any file name will do; the `.cue` file is not needed
2. Install the .sisx that fits the phone
3. Open "Harvest Moon" and choose PLAY GAME

A save state only fits the program version and the disc language that made it; diary saves stay valid. If something goes wrong, `log.txt` and `crash.txt` in `Data\hmbtn` tell where.

## Keys (all can be changed in the launcher)
| Key | Action |
|---|---|
| D-pad | walk, menus |
| S or OK | action, talk, accept (X) |
| A or 0 | run, cancel (Circle) |
| D | use tool (Square) |
| E | rucksack (Triangle) |
| R (hold) + left/right | change tool (R1) |
| T (hold) + left/right | change item (R2) |
| W / Q | call the dog / the horse (L1 / L2) |
| Left soft key, P or Enter | status (Start) |
| Right soft key or C | map (Select) |
| Space or # | save states |
| Call or H | FPS display |
| Volume keys | volume |
| Backspace | leave the game |

On the E6, C or space is the map, and F or # opens the save states.

## Build
The folders lie side by side:

```
hmbtn/  decomp/  sdk/include/  ref/  port/ (this repository)  disc.bin
```

1. `git clone https://github.com/coalslav/hmbtn-decomp decomp` (made with commit a2dd23e). It stays untouched: `tools/patches.py` holds every change, the changed copy goes to `build/gsrc`
2. `ref/` is the CMake build folder of the decompilation, made from your disc as its README tells (`-DORIGINAL_DISC=...`). `sdk/include/` holds the PSY-Q 4.7 headers with lower-case names; `decomp/tools/install_host_sdk.sh` takes them out of its Docker image
3. In `port`: `mkdir -p build && ln -s ../../disc.bin build/disc.bin`, then `bash pc/mk.sh` builds the PC test program `build/hmpc`
4. `python3 tools/art.py` takes the icon and the launcher pictures from the title screen of your disc (they are the game's art: do not publish them)
5. Put `SIGNKEY=<path of your .cer/.key without extension>` in `local.env`
6. `./build_symbian.sh` makes `dist/HarvestMoonBTN_S60v3.sisx`, `./build_symbian.sh e6` makes `dist/HarvestMoonBTN_E6_640x480.sisx`

Tools: Linux, GnuPoc with GCCE and the S60 3.2 SDK (`~/symbian/env.sh` sets the paths), clang of the Android NDK 28.2 in `~/Android/Sdk/ndk`, Python 3 with Pillow, and the Unicorn library for the emulator in `pc/run.c` (its path is in `pc/arm.sh`).

## How it fits together
| Path | Contents |
|---|---|
| `tools/build.py`, `tools/patches.py` | compiles the game's source files, and every change to them |
| `tools/asmc.py`, `tools/objc.py` | turn MIPS assembler in the source and the calculating parts of the libraries into C |
| `tools/layout.py`, `tools/link.sh`, `tools/ovl.py` | put the main program and its 13 overlays into one program |
| `src/hle.c` | clock, pads, disc, memory card, frame skip, Indonesian text |
| `src/gpu.c` | graphics: display lists, triangles, low-resolution 3D |
| `src/gte.c` | geometry unit |
| `src/spu.c` | sound |
| `src/state.c`, `src/popup.c` | save states and their window |
| `src/show.c` | picture to the screen |
| `symbian/src/main.cpp` | launcher, screen, sound output, keys, log |
| `symbian/src/e6gl.h` | Nokia E6: the graphics chip enlarges the picture |
| `pc/` | test program for Linux and an ARM11 emulator with a time estimate |

Tests: `pc/mkst.sh` makes the save states the tests start from (again after each build), `python3 pc/areas.py` the list of areas; `pc/q.sh STEP` visits all areas, `pc/days.sh SEED FIRST LAST` plays random days, `pc/run.sh NAME` plays the key script `build/run/NAME/s.txt`, and `pc/arn.sh NAME` does it with the phone's code in the emulator.

## License
GPL-3.0 for the code written for this port, see `LICENSE`; other people's parts are listed in `THIRD_PARTY_NOTICES.md`. Harvest Moon belongs to its owners. This is an unofficial fan project without any game files, not connected with them.
