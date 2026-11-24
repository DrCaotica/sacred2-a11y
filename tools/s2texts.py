"""Decodes the game's text table (locale/<language>/global.res) into "key<TAB>text" lines (research helper).

Usage: python -I tools/s2texts.py [de_DE|en_UK|...] > texts.txt

Format (checked 2026-11-24, CL22247): "L10C", uint32 version (0x102), uint32 n, uint32 m; uint32[n] (a sorted
table not needed here); m entries {uint32 key, uint32 bit offset, uint32 length in characters}; uint32 node count,
nodes {uint16 child0, uint16 child1, uint32 code point} (root = node 0, a leaf has no children); then the Huffman
bit stream, read from the lowest bit of each byte up, bit 0 = child0. The key is the number the UI shows as ten
digits ("0798219183" = "Quests").
"""
import struct
import sys

lang = sys.argv[1] if len(sys.argv) > 1 else 'de_DE'
d = open(rf'A:\SteamLibrary\steamapps\common\Sacred 2 Remaster\locale\{lang}\global.res', 'rb').read()
n, m = struct.unpack_from('<2I', d, 8)
table = 16 + 4 * n
tree = table + 12 * m
count = struct.unpack_from('<I', d, tree)[0]
nodes = [struct.unpack_from('<HHI', d, tree + 4 + 8 * i) for i in range(count)]
base = (tree + 4 + 8 * count) * 8


def decode(offset, length):
    out = []
    b = base + offset
    for _ in range(length):
        i = 0
        while nodes[i][0] or nodes[i][1]:
            i = nodes[i][(d[b >> 3] >> (b & 7)) & 1]
            b += 1
        out.append(chr(nodes[i][2]))
    return ''.join(out)


sys.stdout.reconfigure(encoding='utf-8')
for i in range(m):
    key, offset, length = struct.unpack_from('<3I', d, table + 12 * i)
    try:
        text = decode(offset, length)
    except IndexError:
        text = '<?>'
    print(f'{key:010}\t{text.replace(chr(10), " ")}')
