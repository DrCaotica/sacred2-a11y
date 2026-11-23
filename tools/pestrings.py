"""Print ASCII and UTF-16LE strings from a binary file matching an optional regex."""
import re, sys
path = sys.argv[1]
pat = re.compile(sys.argv[2], re.I) if len(sys.argv) > 2 else None
minlen = int(sys.argv[3]) if len(sys.argv) > 3 else 5
data = open(path, 'rb').read()
seen = set()
for m in re.finditer(rb'[\x20-\x7e]{%d,}' % minlen, data):
    s = m.group().decode('ascii')
    if (pat is None or pat.search(s)) and s not in seen:
        seen.add(s); print(hex(m.start()), s)
for m in re.finditer(rb'(?:[\x20-\x7e]\x00){%d,}' % minlen, data):
    s = m.group().decode('utf-16le')
    if (pat is None or pat.search(s)) and s not in seen:
        seen.add(s); print(hex(m.start()), 'W', s)
