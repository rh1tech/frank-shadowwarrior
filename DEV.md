# Developing frank-shadowwarrior

This is frank-blood's design applied to Shadow Warrior: the same board code,
the same engine (frank-blood's jfbuild, jfaudiolib, jfmact), the game from
BSzili's jfsw. The bench is frank-amiga's (its `DEV.md`: the probes,
consoles, captures and debugging); bench facts are in `tools/bench.conf`.
This file covers what is specific to the game.

## Status

- **Mac reference build:** plays the shareware game (menus, E1L1). A recorded
  demo plays back with the same frame CRCs on every run.
- **Firmware:** on frank-sdk, run on the FRANK M2 (HDMI, composite): the
  welcome, the menu, the game, sound and music, the settings window. Before
  frank-sdk it ran on FRANK Next's master: 77-103 fps in the benchmark
  demos (fixed ticks, sound and music on; see Benchmark), 90-400 fps in
  real-time play; board runs are deterministic (the same frame CRCs every
  time).

## frank-sdk

Since 2026-12-01 the board code is frank-sdk's (the `frank-sdk` submodule),
as frank-duke3d's and frank-blood's: its constructor sets the clocks, the
flash timing and PSRAM up, copies `.psram_data` and zeroes `.psram_bss`
before `main` (the old `frank_preinit`); its console protocol (`~BOOT~`,
`~RST~`, `~C cmd~`), recovery and watchdog (fed by `frank_service` and every
file read); its video (`display.c`: the row callback returns the SRAM frame
buffers' rows), sound (`driver_frank.c`: one output at a time, switched on
core 0), microSD and input (`frlayer.c`: keys, the mouse, the pad as SDL's
game controller for jfmact). Every software restart is frank-sdk's
`frank_reboot_clean`: core 1 off, the PSRAM out of QPI mode, the clocks and
the core voltage back (the old `frank_reboot_to` and
`frank_clocks_for_reboot`, now in frank-sdk), and a hang reboots the same way
just before the watchdog would. frank-blood's `DEV.md` has the details of
each.

The game has a `settings.h` of its own (jfsw's `GAME_SET`): the board's is
included as `../settings.h` from `src/game`.

## Boards

frank-idtech1's set (`CMakeLists.txt`, `tools/release_matrix.sh`), as
frank-blood: `M1`, `M2` (the default), `NA`, `NB`, `FZ`, `FN`, `Z0`, `PC`,
`TW`, `AF`, `OL`; HDMI on each, VGA on M1, M2 and PC, composite on M2;
overclocked (`SW_OVERCLOCK`, 504 MHz) or not. The bench's M2 has its probe
(UART0 and SWD) in `bench.conf`'s `MASTER_PROBE`; the bench build is
`./build.sh M2 -DFRANK_CONSOLE=uart` (`build/m2-uart`, `tools/flash.sh`'s
default). Run on hardware: M2 with HDMI and composite.

## Builds and flashing

- `./build.sh [BOARD] [options]`: one variant into
  `build/<board>[-<options>]`; `tools/build_matrix.sh` builds all of them.
- `tools/flash.sh [build dir]`: `~BOOT~` on the probe's UART and the board's
  CDC ports (frank-sdk's console protocol), then `picotool load` and a
  reboot.
- `tools/flash_swd.sh`: SWD flashing, for a wedged board only.
- `tools/swd_bootsel.sh`: a board with another firmware (no `~BOOT~`) into
  BOOTSEL over SWD: a stub in RAM, nothing written to flash.
- An exit with a non-zero status shows the console's last lines on the
  stop screen (main.c keeps the last 1 KB of output, in PSRAM).
- `tools/board_demo.py LOG "cfg|lines"`: frank.cfg set over the console
  (`cfg set`), the board restarted, the output kept until the demo's result.
- `tools/play.py LEVEL DIR [script]`: a level in real time with keys from
  the console (walk, turn, fire, `type=swgod`), the fps every 2 s and the
  frames into DIR.
- Drain the port (`flush()`) before closing it: a board busy loading takes
  the bytes late, and macOS drops what is left when the port closes.

## The welcome screen

`src/shell.c`, in the game's look but drawn by the board (the game's art is
on the card and not read yet): a crimson field with a black brush band,
SHADOW WARRIOR in its own big letters between two yin-yangs, petals
drifting (a vsync hook), the boot log in a box, the board and the clocks
below. The error screens (no card, missing data, a fatal error) take its
place. It stays up through the game's start-up, at least 2 s, until the
game's first frame.

## The settings window (F12)

`src/game/frmenu.c` (the window, in the game library: the game's art and
settings) and `src/settings.c` (the board's settings, `frank.cfg`, the
keys), as frank-duke3d's `frmenu.c`, drawn with Shadow Warrior's option
menu pieces: the title bar (tile 2427) with the big font (3706..), the rows
in the menu font (`STARTALPHANUM`, palette 16, the highlight palette 2),
the yin-yang (`pic_yinyang`, half size) beside the selected row, the slider
(`pic_slidelend` .. `pic_sliderknob`), the radio buttons (2816/2817), the
help in the small font (2930..), the star and the sword's swoosh. The
yin-yang is an animated tile, which the engine steps by `totalclocklock`:
the window drives that clock itself while it is open (the game's stands
still) and puts it back. The game tints the palette itself (a hit, a pickup,
under water: `SetFadeAmt`, `DoPaletteFlash`) and the intro animation has
its own: the window shows the plain one (`COVERsetbrightness`, as a flash
ends) and the one before comes back on closing. The game's settings are set
as its menus set them (`MNU_DoButton`, `MNU_DoSlider`: auto run and auto aim
through `MenuButtonAutoRun`/`AutoAim`, mouse look as toggled mouse aiming
with `PF_MOUSE_AIMING_ON`) and saved with `CONFIG_WriteSetup` to `sw.cfg`.

## Memory map

| Where | What |
|---|---|
| SRAM (512 KB) | two 320x200 frame buffers (`display.c`); the renderer (`engine.c` but its cold functions, `a-c.c`), the game's drawing and lights (draw, jsector, rooms, interp, light, `SpriteControl`); core 1's audio code (MultiVoc, MIDI, AL_MIDI, emu8950); libc `mem*`; `.sram_hot`: the engine's tables read all the time (below); frank-sdk's sound ring and video lines; core 0's 20 KB stack at 0x2007B000 (12 KB used at most, from a stack dump over SWD), core 1's 3 KB. About 34 KB stays free on the M2 (HDMI). |
| PSRAM (8 MB, 0x11000000) | the game's initialised data (`.psram_data`, 168 KB: the actors' state tables, copied from flash by frank-sdk's constructor), its zero-initialised data (`.psram_bss`, 1.9 MB), then frank-sdk's heap: the engine cache (tiles and sounds) 4 MB (`FRANK_CACHE_BYTES`, `sw.cmake`), about 1.8 MB for the rest. |

All of this is set in `memmap_sw.ld` (frank-sdk's symbols).

The engine is built into `libsw.a` with the game, so its `.bss` went to
PSRAM with the game's (in frank-blood the engine is a library of its own,
and its `.bss` stays in SRAM). The renderer's tables then missed the cache
on every access. `.sram_hot` takes the ones that matter back: `sector`, the
sprite lists, `reciptable` (krecip, per pixel on slopes and sprites),
`ylookup`, `palookup`, `sintable`, `gotpic`, `gotsector`, the per-column
limits (`umost`, `dmost`, `uwall`, `dwall`, `lwall`, `swall`, `uplc`,
`dplc`, `startumost`, `startdmost`), and the normal shade table
(`frank_palookup0`, engine.c's `loadpalette`). The room was made by leaving
the engine's cold functions in flash (loading, saving, the 2D map,
screenshots), a 20 KB stack, and 8 FatFS files instead of 16.

## Cores

- **Core 0:** the game, the input, the I2S interrupt.
- **Core 1:** the scanout's interrupts (frank-sdk's). In `frank_video_run`'s
  idle loop it mixes the effects (MultiVoc) and renders the music (emu8950)
  at 49,716 Hz into frank-sdk's ring (I2S as it is, HDMI stepped to
  44.1 kHz), in short steps (`driver_frank.c`): VGA over HSTX (DispHSTX)
  refills its ring of 8 rows from the same loop, about 0.5 ms of slack, and
  a whole division at once came out as stale rows. MultiVoc mixes 32-sample
  divisions (`_multivc.h`, 128 of them), the music 32 samples a step; `snd`
  prints each step's longest time.

## The game's data

`/sw/SW.GRP` on the card (shareware or registered 1.2; `SW.RTS` optional).
The music is MIDI from the GRP on the emulated OPL2, with the game's own
timbre bank (`SWTIMBR.TMB`).

## Mac reference build

```sh
tools/host_ref.sh build
tools/host_ref.sh demo bench1.dmo          # in gamedata/shareware
tools/host_ref.sh record bench2.dmo "60:c8:1,400:c8:0,..."
```

It runs headless with fixed ticks: every run renders the same frames, and
`build/host_<demo>.log` has their CRCs (`FRANK_CRC`) to compare with the
board's (`crc=1` in `frank.cfg`). `FRANK_DUMP=<dir>` writes PPM frames. Keys
for a recording are `frame:scancode:1|0` (Build scancodes, hex: c8 up, cb
left, cd right, 1d fire, 39 open).

Shadow Warrior has no attract demos: the benchmark demos are recorded on
E1L1, skill 2 (`-level1 -s2 -dr<file>`), and played with `-dp<file>`.

The game changes into `~/Library/Application Support/JFShadowWarrior` unless
`NB_SMALL` is set (the reference build sets it): with it, the data and
`sw.cfg` are read from the working directory.

## Profile (host, first look)

On the Mac, playing `bench1.dmo`, the time is in the renderer: the wall and
floor spans (`vlineasm1`, `hlineasm4`), the masked sprites
(`mspritevline`: mostly the big weapon and hands on screen), sprites and
walls (`drawsprite`, `drawalls`, `wallscan`), and voxels (`drawvox`). The
game's own code hardly shows. The renderer is already in SRAM; the board's
own profile (`tools/profile.py`) decides the rest.

## Benchmark (board)

`frank.cfg` in `/sw`:

```
ticks=4
args=-level1 -s2 -dpbench1.dmo
```

The board prints `demo bench1.dmo: N frames in T s = F fps (microSD M ms)`
when the demo ends. `tools/board_demo.py` runs one:
`tools/board_demo.py build/bench/spin3.log "ticks=4|args=-level3 -s2 -dpspin3.dmo"`.

Demos (in `gamedata/shareware`, copied to `/sw` with `tools/sd_upload.py`):
`bench1.dmo` walks E1L1; `spin1.dmo` to `spin4.dmo` turn round on levels 1
to 4 (about 2000 frames each, keys from a script).

FRANK Next, 504 MHz, sound and music on, fixed ticks (`ticks=4`):

| step | bench1 | spin1 | spin2 | spin3 | spin4 |
|---|---|---|---|---|---|
| first run on the board | 55.0 | | | | |
| `drawscreen` walks the status lists, more game code in SRAM | 61.1 | 61.0 | 75.9 | 47.3 | 66.3 |
| `sector` and the sprite lists in SRAM | 61.5 | 60.0 | 77.3 | 50.9 | 70.5 |
| `updatesectorz`: the last full scan's result tried first | 61.5 | 60.0 | 77.2 | 56.6 | 72.9 |
| the renderer's random-access tables in SRAM, cold engine code in flash | 65.2 | 65.2 | 82.8 | 60.5 | 77.1 |
| the per-column tables in SRAM | 69.4 | 70.1 | 85.7 | 62.4 | 79.6 |
| 20 KB stack, more per-column tables | 72.2 | 75.0 | 89.3 | 64.2 | 82.2 |
| `light.c`, `SpriteControl` in SRAM | 73.0 | 75.6 | 90.2 | 65.4 | 83.3 |
| PSRAM at 168 MHz, read delay 6 (frank-react's values on the Next) | 84.0 | 86.9 | 103.3 | 76.9 | 95.8 |

The 168 MHz PSRAM gives the same frame CRCs on every run (all 1900 frames
of bench1, twice). In real-time play (`tools/play.py`) the game runs at
90-400 fps; HDMI shows 60.

`updatesectorz`: Shadow Warrior's room-over-room code (`FAFgetzrange`) asks
for the sector above or below the player and the actors. That sector is
never a neighbour, so every call scanned all the sectors: about 1200 sector
tests a frame on level 3. The sector found from the same start sector last
time is now tried first, and taken if it holds the point. The Mac reference
renders the same frames with it on all five demos.

Profiling: `tools/profile_pcs.py ELF N 0 [func...]` samples core 0's PC
without halting it, with a line breakdown for the named functions. To find a
hot function's callers, count `__builtin_return_address(0)` on the Mac
reference build. LR samples (`tools/profile_lr.py`) only work for leaf
functions. Start sampling about 10 s into a demo: before that it is the
level load.
