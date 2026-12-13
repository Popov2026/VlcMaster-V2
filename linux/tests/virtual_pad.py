#!/usr/bin/env python3
"""Manette Xbox virtuelle (uinput) pour l'essai de l'appli ; à lancer en root.
virtual_pad.py <secondes d'attente> <bouton> [<bouton>…]   boutons : up down left right a b x y start back rb lb rt"""
import fcntl, glob, os, struct, sys, time
UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_ABSBIT, UI_DEV_CREATE, UI_DEV_DESTROY = 0x40045564, 0x40045565, 0x40045567, 0x5501, 0x5502
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
KEYS = {"a": 0x130, "b": 0x131, "x": 0x133, "y": 0x134, "lb": 0x136, "rb": 0x137, "back": 0x13a, "start": 0x13b, "l3": 0x13d, "r3": 0x13e}
HAT = {"left": (0x10, -1), "right": (0x10, 1), "up": (0x11, -1), "down": (0x11, 1), "lt": (2, 255), "rt": (5, 255)}
AXES = {0: (-32768, 32767), 1: (-32768, 32767), 2: (0, 255), 3: (-32768, 32767), 4: (-32768, 32767), 5: (0, 255), 0x10: (-1, 1), 0x11: (-1, 1)}
avant = set(glob.glob("/dev/input/event*"))
fd = os.open("/dev/uinput", os.O_WRONLY)
for e in (EV_KEY, EV_ABS): fcntl.ioctl(fd, UI_SET_EVBIT, e)
for k in KEYS.values(): fcntl.ioctl(fd, UI_SET_KEYBIT, k)
amax, amin = [0] * 64, [0] * 64
for a, (lo, hi) in AXES.items():
    fcntl.ioctl(fd, UI_SET_ABSBIT, a); amin[a], amax[a] = lo, hi
os.write(fd, struct.pack("80sHHHHi", b"Manette virtuelle", 3, 0x045e, 0x028e, 1, 0)
         + struct.pack("64i64i64i64i", *amax, *amin, *([0] * 128)))
fcntl.ioctl(fd, UI_DEV_CREATE)
time.sleep(1)
for n in set(glob.glob("/dev/input/event*")) - avant:
    os.chmod(n, 0o644); print("manette virtuelle :", n, flush=True)
def ev(t, c, v): os.write(fd, struct.pack("llHHi", 0, 0, t, c, v) + struct.pack("llHHi", 0, 0, EV_SYN, 0, 0))
time.sleep(float(sys.argv[1]))
for b in sys.argv[2:]:
    if b.isdigit(): time.sleep(int(b)); continue          # nombre : pause en secondes
    t, c, v = (EV_KEY, KEYS[b], 1) if b in KEYS else (EV_ABS, *HAT[b])
    ev(t, c, v); time.sleep(0.1); ev(t, c, 0); time.sleep(0.9)
time.sleep(1)
fcntl.ioctl(fd, UI_DEV_DESTROY)
