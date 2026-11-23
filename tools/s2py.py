"""Run a snippet with `img` (s2re.Image) loaded: python -I tools/s2py.py "<code>"."""
import importlib.util
import struct
import sys

spec = importlib.util.spec_from_file_location('s2re', __file__.replace('s2py.py', 's2re.py'))
s2re = importlib.util.module_from_spec(spec)
spec.loader.exec_module(s2re)
img = s2re.Image()


def q(va):
    return struct.unpack_from('<Q', img.data, img.rva(va))[0]


def cstr(va):
    if not (img.base <= va < img.base + len(img.data)):
        return ''
    b = img.data[img.rva(va):img.rva(va) + 80].split(b'\0')[0]
    return b.decode('latin-1') if b and all(32 <= c < 127 for c in b) else ''


exec(sys.argv[1])
