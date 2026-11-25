"""Reads scripts/shared/itemtype.txt: per type id its family, subfamily, classification and model.
Usage: python -I tools/s2types.py [filter-substring]   (prints id, family, subfamily, classification, model)"""
import re, sys
GAME = r'A:\SteamLibrary\steamapps\common\Sacred 2 Remaster'

def load():
    text = open(GAME + r'\scripts\shared\itemtype.txt', encoding='latin-1').read()
    out = {}
    for block, tid in re.findall(r'newItemType = \{(.*?)\nmgr\.typeCreate\((\d+), newItemType\)', text, re.S):
        def f(key):
            m = re.search(r'\b' + key + r'\s*=\s*"([^"]*)"', block)
            return m.group(1) if m else ''
        out[int(tid)] = (f('family'), f('subfamily'), f('classification'), f('name'), f('flags'))
    return out

if __name__ == '__main__':
    flt = sys.argv[1] if len(sys.argv) > 1 else ''
    for tid, t in sorted(load().items()):
        line = f'{tid}\t' + '\t'.join(t)
        if flt in line:
            print(line)
