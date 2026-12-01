# Changes to the vendored code

`third_party/jfsw` is BSzili's jfsw (branch amiga) with frank-blood's jfbuild,
jfaudiolib and jfmact in place of its submodules (`third_party/VENDOR.md`).
Changes are marked `frank-sw:` in the code, or sit under `FRANK_BOARD` /
`HAVE_FRANK` (the board only) or `NB_SMALL` (the board and its Mac reference
build).

## New files

| File | What it is |
|---|---|
| `jfsw/src/frank_sw.c` | The game's side of the FRANK hooks: closing a demo being recorded at a scripted exit, the engine cache totals for the console's `memlog` |
| `jfsw/src/startstub.c` | Startup-window stubs for the Mac reference build (the board's are in `src/game/frlayer.c`) |

## Changed files

| File | Why |
|---|---|
| `jfsw/src/*.c`, `*.h` | `__AMIGA__` becomes `NB_SMALL` where it is a small-machine path: 320x200 and light sound defaults, buffers made static or allocated instead of on the stack, BSzili's precache fixes, voxels as wall sprites when drawing to tiles, the Amiga gamepad defaults, the fast sqrt for sound distances (69 places). Kept as `__AMIGA__` (12): signals, the crash handler, joystick names, CD tracks as files, the data directory, the editor, and `loadtmb()`, so that the game's OPL timbre bank is loaded |
| `jfsw/src/game.c` | `inittimer()` takes a tick callback in the newer engine; on the board the engine cache (tiles and sounds) is `FRANK_CACHE_BYTES` (4 MB), not 32 MB |
| `jfsw/src/sprite.c` | On the board `SpriteControl` (every actor, every tick) is in `.time_critical`, so in SRAM; the rest of the file stays in flash |
| `jfsw/src/sounds.c` | The sound callback takes an `intptr_t` (newer jfaudiolib) |
| `jfsw/src/demo.c` | With `NB_SMALL` the demo buffer is a pointer: clear, write and read the buffer, not the pointer (recording crashed); the demo benchmark marks (`frank_demo_mark`) |
| `jfsw/Makefile` | The Mac reference build: macOS audio frameworks, the stubs, no `-Map` (macOS ld) |
| `jfsw/jfbuild/src/engine.c` | `updatesectorz` (NB_SMALL): the sector the last full scan found from the same start sector is tried first, and taken if it holds the point (room-over-room lookups scanned every sector, ~1200 sector tests a frame on level 3; the Mac reference renders the same frames). On the board the normal shade table is a static array (`frank_palookup0`), which `memmap_sw.ld` puts in SRAM |
| `jfsw/jfbuild/include/compat.h` | The older engine's `UNUSED()` |
| `jfsw/jfbuild/src/framehook.c` | The host crash report prints the faulting PC and LR (a leaf without a frame does not show in the backtrace) |
| `jfsw/jfaudiolib/src/multivoc.c` | `MV_SetVolume` before `MV_Init` (the sound off): Shadow Warrior sets the volume at every level load |
| `jfsw/jfaudiolib/src/_multivc.h` | MultiVoc's divisions are 32 samples, 128 of them (256 and 16 before: the same 4096 samples): the board's mixer runs on core 1 between VGA's row refills, about 0.5 ms of slack, a division at a time |
| `jfsw/jfaudiolib/src/music.c` | `MUSIC_RegisterTimbreBank` goes to the board's OPL (`opl_frank.c`): the game's own `swtimbr.tmb`, as on an Adlib in DOS |

`emu8950/emu8950.c` is frank-duke3d's: with `EMU8950_STATIC_INSTANCE` the
OPL's state is one static chip in SRAM, not a heap block in PSRAM (core 1
reads and writes it for each of its ~50,000 samples a second).

The board code in `src/` comes from frank-blood (see its history), on
frank-sdk, renamed for this game: `/sw` on the card, the required files,
`memmap_sw.ld` (the game's 170 KB of initialised tables go to PSRAM, loaded
from flash, besides its `.bss`), `sw.cmake` (the jfsw sources), `frank.cfg`'s
`args=` (game command-line words, for the demo benchmark), and
`opl_frank.c`'s `FrankDrv_MIDI_RegisterTimbreBank`. The welcome screen
(`src/shell.c`) and the settings window (`src/game/frmenu.c`) are the game's
own.
