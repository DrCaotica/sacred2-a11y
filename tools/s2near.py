"""Nearby creatures of the running game, relative to the camera (research helper, read-only).

Usage: python -I tools/s2near.py <hero-address-hex> [radius]
Finds the object manager's entity vector through the hero pointer, the camera controller through its RTTI vtable.
"""
import math
import re
import struct
import sys

sys.path.insert(0, __file__.rsplit("\\", 1)[0].rsplit("/", 1)[0])
from s2mem import Mem

SECTOR = 3200.0
m = Mem()
hero = int(sys.argv[1], 16)
radius = float(sys.argv[2]) if len(sys.argv) > 2 else 2500

# creatures.txt: id -> internal name
names = {}
txt = open(r'A:\SteamLibrary\steamapps\common\Sacred 2 Remaster\scripts\server\creatures.txt', encoding='latin-1').read()
for mm in re.finditer(r'createCreature \{\s*id = (\d+),\s*itemtype_id = (\d+),\s*name = "([^"]*)"', txt):
    names[int(mm.group(1))] = mm.group(3)


def pos(o):
    b = m.read(o + 0x18, 24)
    sx, sy = struct.unpack_from('<ii', b, 0)
    px, py, pz = struct.unpack_from('<fff', b, 12)
    return sx * SECTOR + px, sy * SECTOR + py, pz


ref = m.u32(hero + 0xa0)
begin = None
for s in m.scan_q(hero, 40):
    b = s - ref * 8
    o = m.q(b + 8 * (ref + 1))
    if m.q(b + ref * 8) == hero and (o is None or o == 0 or m.cls(o).startswith('c')):
        begin = b
        break
hx, hy, hz = pos(hero)
# camera controller: first heap object with cCameraController's vtable is slow to find; use a cached address if given
cam = None
try:
    cam = int(open('cam.txt').read(), 16)
except OSError:
    pass
yaw_c = yaw_s = None
if cam:
    yaw_c, yaw_s = m.f32(cam + 8), m.f32(cam + 12)
print(f'hero ({hx:.0f}, {hy:.0f}, {hz:.0f}) camera cos/sin {yaw_c} {yaw_s}')
rows = []
i = 0
while True:
    o = m.q(begin + i * 8)
    if o is None or i > 20000:
        break
    if o:
        c = m.cls(o)
        if c == 'cEntityCreature' and o != hero:
            x, y, z = pos(o)
            d = math.hypot(x - hx, y - hy)
            if d < radius:
                cid = m.u32(o + 0x140)
                rows.append((d, i, cid, names.get(cid, '?'), x - hx, y - hy, z - hz, m.f32(o + 0x1b0)))
    i += 1
for d, r, cid, n, dx, dy, dz, hp in sorted(rows):
    rel = ''
    if yaw_c is not None:
        fwd = dx * -yaw_s + dy * yaw_c
        right = dx * yaw_c + dy * yaw_s
        rel = f'angle {math.degrees(math.atan2(right, fwd)):6.0f}'
    print(f'{d:7.0f} ref {r:5} id {cid:5} {n:<45} {rel} dz {dz:6.0f} hp {hp}')
