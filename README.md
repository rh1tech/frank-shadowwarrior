<a href="https://github.com/rh1tech/frank-build"><img src=".github/replaced-by-frank-build.svg" alt="This repository is archived. frank-shadowwarrior has been replaced by frank-build." width="100%"></a>

> [!IMPORTANT]
> **Shadow Warrior now lives in [frank-build](https://github.com/rh1tech/frank-build).** One firmware runs Duke Nukem 3D, NAM, Shadow Warrior, Blood and Redneck Rampage, and all new work happens there.
>
> **[Download frank-build](https://github.com/rh1tech/frank-build/releases/latest)**
>
> An SD card made for this firmware works in frank-build as it is. For the Waveshare RP2350-PiZero, frank-build has no ready image yet: the last release here still works on it, or build frank-build with `./build.sh Z0`.

# frank-shadowwarrior

Shadow Warrior, 3D Realms' 1997 shooter, running on a single RP2350 with
8 MB of PSRAM, on every [frank-sdk](https://github.com/rh1tech/frank-sdk)
board with a picture (the boards of
[frank-idtech1](https://github.com/rh1tech/frank-idtech1),
[frank-duke3d](https://github.com/rh1tech/frank-duke3d) and
[frank-blood](https://github.com/rh1tech/frank-blood)): HDMI, VGA or
composite video, sound effects and FM music, and the game data on a microSD
card. It runs on the FRANK M2 (HDMI and composite); it ran on FRANK Next's
master before frank-sdk; the other boards and outputs are built, not tried
yet.

![Welcome screen](screenshots/welcome.png)
![Settings](screenshots/settings.png)

The game code is [JFShadowWarrior](https://github.com/jonof/jfsw) in BSzili's
[Amiga flavour](https://github.com/BSzili/jfsw/tree/amiga), plain C on Jonathon
Fowler's [JFBuild](https://github.com/jonof/jfbuild) and its classic software
renderer. The engine, the sound library and the board code are
frank-blood's, which runs Blood on the same engine.

- 320x200 8-bit software rendering, shown doubled on 640x480 at 60 Hz
- the whole game on one chip: core 0 runs the game and the renderer, core 1
  the video output, the sound mixer and the music
- sound effects at 49.7 kHz on HDMI, the board's DAC (I2S), its codec's
  headphone jack or speaker, PWM or a DAC HAT, whichever the board has,
  switched in the settings while the game runs
- music the DOS way: the MIDI tracks on an emulated OPL2 (Apogee's FM driver),
  with the game's own timbre bank
- USB keyboard, mouse and gamepad on the board's USB host port (the gamepad
  in the game's classic or modern layout); PS/2 and NES pads where the board
  has the ports
- the settings (F12) in the look of the game's own option menus
- a welcome screen at power-on, and clear error screens for a missing card,
  missing game data or a fatal game error
- the shareware episode and the registered 1.2 data (`SW.GRP`); single player

## Speed

Measured on FRANK Next's master with sound and music on: 77-103 fps in the
benchmark demos (a fixed 1/30 s of game time a frame, so each run draws the
same frames), 90-400 fps in play. The picture stays at 60 Hz either way.

## Boards

| Board | `FRANK_BOARD` | Video |
|---|---|---|
| Murmulator 2.0 / FRANK M2 | `M2` | HDMI, VGA (HSTX or PIO), composite |
| Murmulator 1.x + Pico 2 | `M1` | HDMI, VGA (PIO) |
| FRANK Next rev A, rev B (the master chip) | `NA`, `NB` | HDMI |
| FRANK Z0 | `FZ` | HDMI |
| FRANK Nano | `FN` | HDMI |
| Waveshare RP2350-PiZero | `Z0` | HDMI |
| Olimex PICO-PC + Pico 2 with PSRAM | `PC` | HDMI, VGA (HSTX or PIO) |
| UKTailwind Pico Computer 3 | `TW` | HDMI |
| Adafruit Fruit Jam | `AF` | HDMI |
| Olimex RP2350pc | `OL` | HDMI |

The pins, clocks and PSRAM timing are frank-sdk's (`frank-sdk/boards`).

## Installing

1. Take the firmware for your board and output from the release:
   `<board>_frank-shadowwarrior_<output>_<MHz>_A_BB.uf2` (`hdmi`, `dvi`, `vga`,
   `vgapio` or `composite`; 504 MHz overclocked, the UKTailwind 378; 378
   or 252 not). Hold
   BOOTSEL, plug the board in and copy the file to the RP2350 drive, or use
   `picotool load -f FILE.uf2`.
2. Put the game into `/sw` on a FAT32 or exFAT card:

   ```
   /sw/SW.GRP     the shareware or the registered 1.2 game
   /sw/SW.RTS     optional: the remote ridicule sounds
   ```

   The shareware `SW.GRP` 1.2 is in `swsw12.zip`
   (https://www.jonof.id.au/files/jfsw/swsw12.zip, or 3D Realms' `3DSW12.ZIP`).
3. Power the board on.

No game data comes with this project. When something is wrong, the welcome
screen turns into an error screen:

| Screen | When | What happens |
|---|---|---|
| NO SD CARD | no card in the slot | waits for one |
| NO GAME DATA | `SW.GRP` missing from `/sw` | says so, waits for a card that has it |
| GAME ERROR | the game stopped with a fatal error | shows its message; any key restarts |

Quitting from the game's menu restarts the board.

### Options

An optional `/sw/frank.cfg` takes one `key=value` per line:

| Key | Meaning |
|---|---|
| `args=...` | more command-line words for the game, e.g. a benchmark demo: `args=-level1 -s2 -dpbench1.dmo` |
| `ticks=4` | fixed game time per drawn frame (for benchmarks) |
| `vsync=0` | frames shown as soon as they are drawn (the default, 1, waits for the next 60 Hz frame) |
| `mix=3` | sound: bit 0 effects, bit 1 music |
| `crc=1` | print a CRC of every drawn frame on the console |
| `memlog=1` | log the heap, sound arena and engine cache every 10 s |

The game's own settings (`sw.cfg`) and saves go to `/sw` as well.

## Settings (F12)

F12 (or a gamepad's Select+Start) opens the settings over the paused game,
drawn in the look of the game's own option menus (the title on its bar in
the big font, the menu font, the spinning yin-yang, the game's slider and
radio buttons, its menu sounds):

- **Sound**: the output (the board's DAC by default: the picture is plain
  DVI, which every monitor shows, until the sound goes to HDMI; Del held at
  power-on brings DVI back and the sound off HDMI; what the board has: HDMI, the I2S DAC, the codec's
  headphones, speaker or both, PWM, a DAC HAT), it switches at once; the
  board's volume; stereo, swapped or mono; the effects and the music, on or
  off and their volumes; Lo Wang's talking, the ambience, the game's flip
  stereo
- **Mouse**: mouse look, inverted look, the game's speed, the board's
  scale, the Y axis inverted
- **Gamepad**: on or off, the game's classic or modern button layout, the
  sticks' dead zone
- **Game**: auto-aiming, auto run, the crosshair, the messages, the level
  stats, shadows
- **Display**: brightness, the screen size, the weapons' panel scale, vsync
  (60 fps, no tearing), an fps counter; on composite the TV system (PAL or
  NTSC)
- **Restart**

On closing, what changed is saved: the game's settings to `/sw/sw.cfg`,
the board's to `/sw/frank.cfg`.

## Building

You need the Pico SDK 2.2, the Arm GNU toolchain, CMake and Ninja, and
frank-sdk (`git submodule update --init`).

```sh
./build.sh [BOARD] [options]      # a board of the table (M2 by default):
                                  # build/<board>[-<options>]/<board>_frank-shadowwarrior_<output>_<MHz>.uf2
./build.sh M2 -DFRANK_VIDEO_OUT=vga [-DFRANK_VGA_BACKEND=pio]   # VGA (M1: pio only)
./build.sh M2 -DFRANK_HDMI_BACKEND=murm   # plain DVI for older DVI monitors (no HDMI sound)
./build.sh M2 -DFRANK_VIDEO_OUT=composite                       # composite (M2, 504 MHz)
./build.sh M2 -DSW_OVERCLOCK=OFF  # 378 MHz instead of 504 (252 for PIO HDMI)
./build.sh Z0 -DFRANK_HDMI_BACKEND=murm -DSW_MHZ=378   # another clock: 252, 378 or 504
./build.sh M2 -DFRANK_CONSOLE=uart  # bench: the console on the probe's UART (build/m2-uart)
tools/flash.sh [build dir]  # "~BOOT~" on the console, then picotool (no button)
tools/build_matrix.sh       # every release variant (tools/release_matrix.sh)
./release.sh [A.BB] [--publish]   # all of them into release/ (+ a GitHub release)
tools/host_ref.sh build     # the Mac reference build (DEV.md)
```

`version.txt` holds the version; `release.sh` asks for the next one and
updates it. After cloning, run `tools/install-hooks.sh` once: the hooks
(`.githooks`) refuse commits whose message or identity credits an AI tool,
and AI-tool files and the game's data; CI runs the same check
(`tools/check-attribution.sh`) on every push.

The native USB port is the keyboard/mouse/gamepad host where it is the only
one (M1, M2, PC: no console, the UART's pins are the PS/2 mouse's; NA, NB,
TW, OL: the console on the UART); on Z0, FN, FZ and AF the console is the
native port and the host PIO-USB. The console (115200 on a UART) takes
commands while the game runs: `help` lists them (frame rate, memory, sound,
the output, microSD checks, key presses and more), and frank-sdk's
`~C cmd~` too. DEV.md covers the memory map, the Mac reference build and the
benchmark; MODIFICATIONS.md lists the changes to the vendored code.

## Credits

Shadow Warrior
- **[3D Realms](https://3drealms.com)**: Shadow Warrior (1997), its source
  released under the GPL in 2005
- **Ken Silverman**: the [Build engine](http://advsys.net/ken/build.htm)

The game code
- **Jonathon Fowler**: [JFShadowWarrior](https://github.com/jonof/jfsw),
  [JFBuild](https://github.com/jonof/jfbuild),
  [JFAudioLib](https://github.com/jonof/jfaudiolib),
  [JFMACT](https://github.com/jonof/jfmact)
- **Szilárd "BSzili" Biró**: the [Amiga ports](https://github.com/BSzili/jfsw/tree/amiga)
  of jfsw and JFBuild
- **James R. Dose / Apogee Software**: the Apogee Sound System and the AL_MIDI
  FM driver with its General MIDI timbre bank, here by way of
  [Chocolate Blood](https://github.com/NBlood/chocolate-blood)

Libraries and drivers
- **Mitsutaka Okazaki**: [emu8950](https://github.com/digital-sound-antiques/emu8950),
  the OPL emulator; **Graham Sanderson**: its RP2040 version, from
  [rp2040-doom](https://github.com/kilograham/rp2040-doom)
- **Raspberry Pi Ltd**: the [Pico SDK](https://github.com/raspberrypi/pico-sdk)
- [frank-sdk](https://github.com/rh1tech/frank-sdk): the board code (clocks,
  PSRAM, the console, recovery, HDMI/VGA/composite and HDMI's sound, I2S,
  PWM, the microSD, USB and PS/2 input); its own credits are in its README
  and `docs/provenance.md`

RP2350 port
- **Mikhail Matveev** ([rh1.tech](https://rh1.tech), xtreme@rh1.tech): the
  port to RP2350 and the board code (from
  [frank-blood](https://github.com/rh1tech/frank-blood)). Sister ports:
  [frank-blood](https://github.com/rh1tech/frank-blood),
  [frank-duke3d](https://github.com/rh1tech/frank-duke3d).

## License

frank-shadowwarrior is released under the GNU General Public License,
version 2 (see `LICENSE`), as the Shadow Warrior source is.

- The project's own code (`src/`, `tools/`, the build files) is
  Copyright (c) 2026 Mikhail Matveev ([rh1.tech](https://rh1.tech)),
  GPL-2.0-or-later.
- The Build engine is covered by Ken Silverman's licence
  (`third_party/jfsw/jfbuild/buildlic.txt`), which allows non-commercial use
  only.
- frank-sdk is MIT (its third-party code keeps its own licences, listed in
  its LICENSE).
- The other parts keep the licences in their headers: GPL-2.0-or-later
  (JFAudioLib, JFMACT, AL_MIDI), MIT (emu8950).

Shadow Warrior and its data belong to their owners. Nothing from the game is
included; you need your own copy.
