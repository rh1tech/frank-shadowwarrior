# frank-shadowwarrior — Shadow Warrior on one RP2350, on frank-sdk.
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
#
# ./build.sh [BOARD] [cmake options]
#
# The boards and outputs are frank-idtech1's: every frank-sdk board with a
# picture and 8 MB of PSRAM (M1 M2 NA NB FZ FN Z0 PC TW AF OL), HDMI on each,
# VGA on M1, M2 and PC (-DFRANK_VIDEO_OUT=vga; -DFRANK_VGA_BACKEND=hstx|pio),
# composite on M2 (-DFRANK_VIDEO_OUT=composite); overclocked (504 MHz) or
# not (-DSW_OVERCLOCK=OFF: 378, or 252 where the output wants it).
cmake_minimum_required(VERSION 3.19)

set(SW_BOARDS M1 M2 NA NB FZ FN Z0 PC TW AF OL)
set(FRANK_BOARD "M2" CACHE STRING "Board: ${SW_BOARDS}")
string(TOUPPER "${FRANK_BOARD}" FRANK_BOARD)
if(FRANK_BOARD STREQUAL "NX")   # FRANK Next rev A, before rev B came
    set(FRANK_BOARD NA CACHE STRING "Board: ${SW_BOARDS}" FORCE)
endif()
if(NOT FRANK_BOARD IN_LIST SW_BOARDS)
    message(FATAL_ERROR "frank-shadowwarrior: FRANK_BOARD must be one of ${SW_BOARDS}")
endif()

# The USB ports (frank-idtech1's). Where the native port is the only USB host
# (M1, M2, PC, NA, NB, TW, OL) it stays the keyboard/mouse/gamepad host: no
# console on M1/M2/PC (their UART0 pins are the PS/2 mouse's), the UART on
# NA/NB (GPIO46, transmit only), TW (UART1, its CH340C) and OL. A bench build
# takes -DFRANK_CONSOLE=uart (the probe: no PS/2 mouse then) or usb (no USB
# input). Z0, FN, FZ, AF keep frank-sdk's choice: the console on the native
# port, the host on PIO-USB.
if(NOT DEFINED FRANK_CONSOLE)
    if(FRANK_BOARD MATCHES "^(M1|M2|PC)$")
        set(FRANK_CONSOLE none CACHE STRING "Console: usb, uart or none")
    elseif(FRANK_BOARD MATCHES "^(NA|NB|TW|OL)$")
        set(FRANK_CONSOLE uart CACHE STRING "Console: usb, uart or none")
    endif()
endif()
if(NOT DEFINED FRANK_USB_HOST AND FRANK_BOARD MATCHES "^(M1|M2|PC|NA|NB|TW|OL)$")
    if(FRANK_CONSOLE STREQUAL "usb")
        set(FRANK_USB_HOST none CACHE STRING "USB host: native, pio or none")
    else()
        set(FRANK_USB_HOST native CACHE STRING "USB host: native, pio or none")
    endif()
endif()
if(NOT FRANK_SDK)
    set(FRANK_SDK ${CMAKE_CURRENT_LIST_DIR}/frank-sdk)
endif()
include(${FRANK_SDK}/cmake/board.cmake)

# The video output (frank-sdk FRANK_VIDEO_OUT): HDMI everywhere, VGA on M1, M2
# and PC, composite on M2.
set(FRANK_VIDEO_OUT "hdmi" CACHE STRING "Video output: hdmi, vga or composite")
if(FRANK_VIDEO_OUT STREQUAL "vga" AND NOT FRANK_BOARD MATCHES "^(M1|M2|PC)$")
    message(FATAL_ERROR "frank-shadowwarrior: VGA is on M1, M2 and PC")
endif()
if(FRANK_VIDEO_OUT STREQUAL "composite" AND NOT FRANK_BOARD STREQUAL "M2")
    message(FATAL_ERROR "frank-shadowwarrior: composite is on M2")
endif()

# Clocks (frank-idtech1's). Overclocked: 504 MHz, or the board's highest (TW:
# 378). Not: 378, or 252 where that is all the output takes (PIO HDMI divides
# clk_sys by a whole number of 252 MHz: M1, Z0; TW's 378 is already its top).
# Every 640x480 output needs clk_sys a multiple of 126 MHz. The PSRAM and flash
# take the board file's tuned values at its own clock, 133 and 66 MHz at any
# other.
option(SW_OVERCLOCK "Overclocked (504 MHz) instead of 378 MHz" ON)
set(_pio_hdmi OFF)
if(FRANK_VIDEO_OUT STREQUAL "hdmi" AND (FRANK_BOARD_VIDEO_BACKEND STREQUAL "pio" OR FRANK_HDMI_BACKEND STREQUAL "pio" OR FRANK_HDMI_BACKEND STREQUAL "murm"))
    set(_pio_hdmi ON)
endif()
if(FRANK_VIDEO_OUT STREQUAL "composite" AND NOT SW_OVERCLOCK)
    message(STATUS "frank-shadowwarrior: composite runs at 504 MHz only: overclocked")   # frank-sdk gotchas/composite-504-only
    set(SW_OVERCLOCK ON)
endif()
if(SW_OVERCLOCK)
    if(FRANK_BOARD STREQUAL "TW")
        set(SW_CPU_MHZ 378)
    else()
        set(SW_CPU_MHZ 504)
    endif()
elseif(FRANK_BOARD STREQUAL "TW" OR _pio_hdmi)
    set(SW_CPU_MHZ 252)
else()
    set(SW_CPU_MHZ 378)
endif()
# SW_MHZ: this clock (252, 378 or 504) instead of the choice above (a
# release's extra variants: Z0's and TW's DVI at 378 and 252 too)
set(SW_MHZ "" CACHE STRING "clk_sys in MHz (252, 378, 504) instead of SW_OVERCLOCK's")
if(SW_MHZ)
    set(SW_CPU_MHZ ${SW_MHZ})
endif()
if(SW_CPU_MHZ GREATER_EQUAL 504)
    set(SW_VREG VREG_VOLTAGE_1_65)
elseif(SW_CPU_MHZ GREATER_EQUAL 378)
    set(SW_VREG VREG_VOLTAGE_1_50)
else()
    set(SW_VREG VREG_VOLTAGE_1_10)
endif()
# the image's name: <board>_frank-shadowwarrior_<output>_<MHz>.uf2 (vgapio: VGA on PIO)
set(SW_OUT_NAME ${FRANK_VIDEO_OUT})
if(FRANK_VIDEO_OUT STREQUAL "vga" AND FRANK_VGA_BACKEND STREQUAL "pio")
    set(SW_OUT_NAME vgapio)
endif()
# dvi: frank-sdk's murm back-end, plain DVI over PIO for the older DVI
# monitors that lose HDMI's picture (no sound on it: the board's DAC)
if(FRANK_VIDEO_OUT STREQUAL "hdmi" AND FRANK_HDMI_BACKEND STREQUAL "murm")
    set(SW_OUT_NAME dvi)
endif()
set(SW_IMAGE frank-shadowwarrior_${SW_OUT_NAME}_${SW_CPU_MHZ})
message(STATUS "frank-shadowwarrior: ${FRANK_BOARD}, ${FRANK_VIDEO_OUT}, ${SW_CPU_MHZ} MHz, console ${FRANK_CONSOLE}")
include(${FRANK_SDK_DIR}/pico_sdk_import.cmake)

project(frank-shadowwarrior C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_subdirectory(${FRANK_SDK_DIR} frank-sdk)

# version.txt holds "MAJOR MINOR" (release.sh writes it): "1 1" is 1.01. A
# change to it configures every build directory again: without that, a
# release built in directories configured before kept the old version
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/version.txt)
file(READ ${CMAKE_CURRENT_LIST_DIR}/version.txt FRANK_VERSION_RAW)
string(STRIP "${FRANK_VERSION_RAW}" FRANK_VERSION_RAW)
string(REGEX REPLACE "[ \t]+" ";" FRANK_VERSION_PARTS "${FRANK_VERSION_RAW}")
list(GET FRANK_VERSION_PARTS 0 FRANK_VERSION_MAJOR)
list(GET FRANK_VERSION_PARTS 1 FRANK_VERSION_MINOR)
math(EXPR FRANK_VERSION_MINOR "${FRANK_VERSION_MINOR}")
if(FRANK_VERSION_MINOR LESS 10)
    set(FRANK_VERSION "${FRANK_VERSION_MAJOR}.0${FRANK_VERSION_MINOR}")
else()
    set(FRANK_VERSION "${FRANK_VERSION_MAJOR}.${FRANK_VERSION_MINOR}")
endif()
message(STATUS "frank-shadowwarrior ${FRANK_VERSION} for ${FRANK_BOARD} (${FRANK_BOARD_NAME})")

# what the game and the board code share
set(FRANK_DEFINITIONS
    PICO_MALLOC_PANIC=0    # the game's resource cache purges when malloc fails
    FRANK_SRAM_SMALL=0     # every allocation in PSRAM: the SRAM is the renderer's
    FRANK_CPU_MHZ=${SW_CPU_MHZ} FRANK_VREG=${SW_VREG})
include(${CMAKE_CURRENT_LIST_DIR}/sw.cmake)
# the game's side knows the version and the board too
target_compile_definitions(sw PRIVATE FRANK_SW_VERSION="${FRANK_VERSION}" FRANK_BOARD_ID="${FRANK_BOARD}")

# The sound ring (frank-sdk, frames, a power of two): 82 ms at 49.7 kHz. The
# SDIO (the Next, the Fruit Jam), PIO-USB, VGA and composite take SRAM of
# their own: half there, 41 ms (core 1 mixes all the time, so it stays full).
if(FRANK_BOARD MATCHES "^(NA|NB|AF)$" OR NOT FRANK_VIDEO_OUT STREQUAL "hdmi" OR FRANK_USB_HOST STREQUAL "pio")
    set(SW_AUDIO_RING 2048)
else()
    set(SW_AUDIO_RING 4096)
endif()

add_executable(frank-shadowwarrior
    src/main.c
    src/console.c
    src/display.c
    src/shell.c
    src/settings.c
    src/font6x8.c
    src/game/sys_fatfs.c
    src/game/sound_arena.c)
target_include_directories(frank-shadowwarrior PRIVATE src src/game)
target_compile_definitions(frank-shadowwarrior PRIVATE ${FRANK_DEFINITIONS}
    FRANK_SW_VERSION="${FRANK_VERSION}" FRANK_BOARD_NAME="${FRANK_BOARD_NAME}" FRANK_BOARD_ID="${FRANK_BOARD}"
    PICO_HEAP_SIZE=0       # frank-duke: no 2 KB .heap reserved in SRAM (the heap is PSRAM's)
    # the microSD over SPI: clk_peri 126 MHz / 4 = 31.5 MHz, as the game's own
    # driver ran it (frank-sdk's default, 30, gives 21 MHz)
    SDCARD_CLK_FAST_MHZ=40
    # sound: MultiVoc mixes on core 1 a division at a time into one ring
    # (I2S or HDMI, the same memory)
    FRANK_AUDIO_RING=${SW_AUDIO_RING}
    FRANK_HDMI_AUDIO_RING=${SW_AUDIO_RING}
    # core 1: the video interrupt, the mixer (MultiVoc, the MIDI sequencer,
    # AL_MIDI, emu8950): 748 bytes used at most (frank-sdk's "~C core1~",
    # the M2 playing the demos with music)
    FRANK_CORE1_STACK=3072
    # frank-sdk's console line ("~C ...~"), twice: 1 KB each by default
    FRANK_CONSOLE_LINE=256)
target_compile_options(frank-shadowwarrior PRIVATE -O2 -Wall -Wno-unused-parameter -Wno-unused-function)
target_link_libraries(frank-shadowwarrior sw
    pico_stdlib pico_multicore hardware_dma hardware_pio hardware_sync
    frank_video frank_audio frank_storage frank_input)
frank_firmware(frank-shadowwarrior NAME ${SW_IMAGE})
# the game's memory map (memmap_sw.ld: frank-sdk's with the renderer's hot
# code and tables in SRAM, the game's zero-initialised data in PSRAM)
pico_set_linker_script(frank-shadowwarrior ${CMAKE_CURRENT_LIST_DIR}/memmap_sw.ld)
set_property(TARGET frank-shadowwarrior APPEND PROPERTY LINK_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/memmap_sw.ld)
