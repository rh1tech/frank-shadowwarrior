# frank-shadowwarrior — the game as a static library: jfbuild (classic
# renderer), Shadow Warrior (BSzili's jfsw, amiga branch), jfmact and
# jfaudiolib, built for the RP2350. Its .bss goes to PSRAM (memmap_sw.ld
# matches libsw.a).
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later

set(REPO_ROOT ${CMAKE_CURRENT_LIST_DIR})
set(SW ${REPO_ROOT}/third_party/jfsw)

set(SW_ENGINE_SRC a-c.c asmprot.c baselayer.c cache1d.c compat.c crc32.c
    defs.c engine.c kplib.c mmulti_null.c osd.c pragmas.c scriptfile.c
    textfont.c smalltextfont.c talltextfont.c)
list(TRANSFORM SW_ENGINE_SRC PREPEND ${SW}/jfbuild/src/)

# The game: jfsw's Makefile GAMEOBJS (single player: net.c stays, its
# multiplayer paths are not reached without -net).
set(SW_GAME_SRC actor ai anim border break bunny cache cheats colormap config
    console coolg coolie copysect demo draw eel game girlninj goro grpscan
    hornet interp interpsh inv jplayer jsector jweapon lava light mclip menus
    miscactr morph net ninja panel player predict quake ripper ripper2 rooms
    rotator rts save scrip2 sector serp setup skel skull slidor sounds spike
    sprite sumo swconfig sync text track vator vis wallmove warp weapon zilla
    zombie saveable frank_sw)
list(TRANSFORM SW_GAME_SRC PREPEND ${SW}/src/)
list(TRANSFORM SW_GAME_SRC APPEND .c)

set(SW_MACT_SRC util_lib.c file_lib.c control.c keyboard.c mouse.c mathutil.c
    scriplib.c animlib.c)
list(TRANSFORM SW_MACT_SRC PREPEND ${SW}/jfmact/)

set(SW_AUDIO_SRC drivers.c fx_man.c cd.c multivoc.c mix.c mixst.c pitch.c
    music.c midi.c driver_nosound.c asssys.c)
list(TRANSFORM SW_AUDIO_SRC PREPEND ${SW}/jfaudiolib/src/)

add_library(sw STATIC
    ${SW_ENGINE_SRC} ${SW_GAME_SRC} ${SW_MACT_SRC} ${SW_AUDIO_SRC}
    ${REPO_ROOT}/src/game/frlayer.c
    ${REPO_ROOT}/src/game/frmenu.c
    ${REPO_ROOT}/src/game/driver_frank.c
    ${REPO_ROOT}/src/game/version.c)
target_include_directories(sw PUBLIC
    ${SW}/jfbuild/include ${SW}/jfmact ${SW}/jfaudiolib/include
    PRIVATE ${REPO_ROOT}/src/game/sysinc ${SW}/src ${SW}/jfbuild/src ${SW}/jfaudiolib/src ${REPO_ROOT}/src ${REPO_ROOT}/src/game)
target_compile_definitions(sw PRIVATE
    NB_SMALL NETCODE_DISABLE NO_GCC_BUILTINS
    USE_POLYMOST=0 USE_OPENGL=0 USE_ASM=0 FRANK_BOARD=1 HAVE_FRANK=1
    FRANK_CACHE_BYTES=4194304    # the engine cache: tiles and sounds
    ${FRANK_DEFINITIONS})
# The game passes int32_t* where it wants int* (int32_t is long on
# arm-none-eabi, int on the hosts it was written on): same size, so make it int.
target_compile_options(sw PRIVATE -O2 -fno-strict-aliasing -funsigned-char
    -U__INT32_TYPE__ "-D__INT32_TYPE__=int" -U__UINT32_TYPE__ "-D__UINT32_TYPE__=unsigned int"
    -U__INT_LEAST32_TYPE__ "-D__INT_LEAST32_TYPE__=int" -U__UINT_LEAST32_TYPE__ "-D__UINT_LEAST32_TYPE__=unsigned int"
    -Wno-char-subscripts -Wno-unused -Wno-sign-compare -Wno-implicit-fallthrough
    -Wno-pointer-sign -Wno-parentheses -Wno-missing-braces)
target_link_libraries(sw PUBLIC pico_stdlib)
# frank-sdk's headers (frlayer.c: frank/input.h, driver_frank.c: frank/audio.h):
# its libraries are INTERFACE ones, linked into the firmware only (their
# sources would be built into this library too)
foreach(_l frank_platform frank_audio frank_video frank_input)
    target_include_directories(sw PRIVATE $<TARGET_PROPERTY:${_l},INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_definitions(sw PRIVATE $<TARGET_PROPERTY:${_l},INTERFACE_COMPILE_DEFINITIONS>)
endforeach()

# Music: Apogee's AL_MIDI + GM timbre bank (GPL-2.0-or-later, from Chocolate
# Blood) on emu8950 (MIT, from murmduke32), driven by opl_frank.c. Its own
# library: the Apogee headers (sndcards.h, ...) clash with jfaudiolib's.
add_library(opl STATIC
    ${REPO_ROOT}/third_party/apogee_opl/al_midi.c
    ${REPO_ROOT}/third_party/apogee_opl/ll_man.c
    ${REPO_ROOT}/third_party/apogee_opl/gmtimbre.c
    ${REPO_ROOT}/third_party/emu8950/emu8950.c
    ${REPO_ROOT}/src/game/opl_frank.c)
target_include_directories(opl PRIVATE
    ${REPO_ROOT}/third_party/apogee_opl ${REPO_ROOT}/third_party/emu8950
    ${SW}/jfaudiolib/src ${REPO_ROOT}/src/game)
target_compile_definitions(opl PRIVATE
    USE_EMU8950_OPL=1 EMU8950_STATIC_INSTANCE=1 EMU8950_NO_TIMER=1 EMU8950_NO_RATECONV=1 EMU8950_SLOT_RENDER=0)
target_compile_options(opl PRIVATE -O2 -Wno-unused -Wno-sign-compare)
target_link_libraries(opl PUBLIC pico_stdlib)
target_link_libraries(sw PUBLIC opl)
