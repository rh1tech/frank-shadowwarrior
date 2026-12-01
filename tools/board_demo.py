#!/usr/bin/env python3
# frank-shadowwarrior — run a demo on the board from a fresh start and keep
# its console output: frank.cfg is set over the CDC console, the board
# restarted, and the output kept until "demo <name>: N frames ...".
#   tools/board_demo.py LOG "cfg lines separated by |"
# SPDX-License-Identifier: GPL-2.0-or-later
import glob, re, serial, sys, time

def port():
    for _ in range(80):
        for p in glob.glob('/dev/cu.usbmodem2131*'):
            try:
                return serial.Serial(p, 115200, timeout=0.3)
            except Exception:
                pass
        time.sleep(0.5)
    sys.exit('no console')

log, cfg = sys.argv[1], sys.argv[2]
# the board may be restarting after an earlier run: retry on a lost port
for attempt in range(10):
    try:
        s = port()
        s.write(b'\r\ncfg set ' + cfg.encode() + b'\r\n')
        time.sleep(1)
        s.write(b'reboot\r\n')
        s.flush()   # drained before the close, or macOS drops what the busy board has not taken
        time.sleep(0.5)
        s.close()
        # the restart takes the console away; a board still starting the
        # game may not have taken the command yet: send it again
        t0 = time.time()
        while glob.glob('/dev/cu.usbmodem2131*') and time.time() - t0 < 10:
            time.sleep(0.2)
        if glob.glob('/dev/cu.usbmodem2131*'):
            continue
        break
    except Exception:
        time.sleep(2)
time.sleep(3)
s = port()
out = b''
t = time.time()
while time.time() - t < 300:
    try:
        out += s.read(65536)
    except Exception:
        s = port()
    # this boot's run: after its frank.cfg line
    i = out.find(b'frank.cfg:')
    if i >= 0 and re.search(rb'demo \S+: \d+ frames', out[i:]):
        break
open(log, 'wb').write(out)
m = re.findall(rb'demo \S+: \d+ frames[^\r\n]*', out)
print(m[-1].decode() if m else 'no demo result')
