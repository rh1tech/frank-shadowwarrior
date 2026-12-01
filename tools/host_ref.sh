#!/usr/bin/env bash
# frank-shadowwarrior — the Mac reference build: the same game and engine
# code as the firmware (NB_SMALL, classic renderer), headless, deterministic.
#
#   tools/host_ref.sh build              build third_party/jfsw/sw
#   tools/host_ref.sh demo DEMO [LOG]    play DEMO (in the data dir) with fixed
#                                        ticks; frame CRCs and the frame count to LOG
#   tools/host_ref.sh record DEMO KEYS   record DEMO on level $LEVEL (default 1), skill 2, from
#                                        scripted keys (FRANK_KEYS syntax)
#
# DATA: the game data directory (default gamedata/shareware), with a sw.cfg
# that sets 320x200 and the sound off (written if missing).
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT=$PWD
DATA=${DATA:-$ROOT/gamedata/shareware}
SW=$ROOT/third_party/jfsw/sw

build() {
    make -C third_party/jfsw PLATFORM=DARWIN NB_SMALL=1 NETCODE=0 WITHOUT_GTK=1 \
        USE_POLYMOST=0 USE_OPENGL=0 USE_ASM=0 -j8 sw 2>&1 | grep -E " error|Error " || true
    test -x "$SW"
}

config() {
    [ -f "$DATA/sw.cfg" ] || printf '[Screen Setup]\nScreenMode = 0\nScreenWidth = 320\nScreenHeight = 200\nScreenBPP = 8\n\n[Sound Setup]\nFXDevice = -1\nMusicDevice = -1\n' > "$DATA/sw.cfg"
}

case "${1:-}" in
build)
    build
    ;;
demo)
    demo=$2; log=${3:-$ROOT/build/host_${demo%.dmo}.log}
    mkdir -p "$(dirname "$log")"; config
    (cd "$DATA" && FRANK_HEADLESS=1 FRANK_TICKS=4 FRANK_CRC=1 FRANK_QUIT_AT=100000 \
        "$SW" -nosetup -nodemo -level${LEVEL:-1} -s2 "-dp$demo" > "$log" 2>&1) || true
    grep "^demo" "$log" || { echo "no demo result, see $log"; exit 1; }
    ;;
record)
    demo=$2; keys=$3; config
    last=$(echo "$keys" | tr ',' '\n' | cut -d: -f1 | sort -n | tail -1)
    (cd "$DATA" && FRANK_HEADLESS=1 FRANK_TICKS=4 FRANK_QUIT_AT=$((last + 100)) FRANK_KEYS="$keys" \
        "$SW" -nosetup -nodemo -level${LEVEL:-1} -s2 "-dr$demo" > /dev/null 2>&1) || true
    ls -l "$DATA/$demo"
    ;;
*)
    sed -n 2,15p "$0"; exit 1
    ;;
esac
