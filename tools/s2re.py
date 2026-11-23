"""Static analysis helpers for sacred2.exe (x64): strings, cross references, RTTI, disassembly.

Usage examples (python -I tools/s2re.py <command> ...):
  str <regex>                 strings with their VA
  xref <hexva>                code that loads the address (RIP-relative) and data that points to it
  ptr <hexva>                 8-byte pointers to the address in data sections
  dis <hexva> [count]         disassemble at an address
  rtti <ClassName>            vtable address(es) of a class from its RTTI
  func <hexva>                the function (from .pdata) holding an address
"""
import re
import struct
import sys

import capstone
import pefile

EXE = r'A:\SteamLibrary\steamapps\common\Sacred 2 Remaster\sacred2.exe'


class Image:
    def __init__(self, path=EXE):
        self.pe = pefile.PE(path, fast_load=True)
        self.pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXCEPTION']])
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.data = self.pe.get_memory_mapped_image()
        self.sections = {s.Name.rstrip(b'\0').decode(): s for s in self.pe.sections}
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
        self.md.detail = False

    def section(self, name):
        s = self.sections[name]
        return s.VirtualAddress, self.data[s.VirtualAddress:s.VirtualAddress + s.Misc_VirtualSize]

    def va(self, rva):
        return self.base + rva

    def rva(self, va):
        return va - self.base

    def strings(self, pattern):
        rx = re.compile(pattern)
        out = []
        for name in ('.rdata', '.data'):
            start, blob = self.section(name)
            for m in re.finditer(rb'[\x20-\x7e]{4,}', blob):
                s = m.group().decode()
                if rx.search(s):
                    out.append((self.va(start + m.start()), s))
        return out

    def code_xrefs(self, target_va):
        """RIP-relative operands (lea/mov/cmp...) in .text that resolve to target."""
        start, blob = self.section('.text')
        target = self.rva(target_va)
        out = []
        # disp32 at position p (relative to the end of the instruction): try common lengths.
        # Fast path: find every 4-byte little-endian value v such that p + 4 + extra + v == target for extra 0..5.
        for extra in range(0, 6):
            # For each position p, needed disp = target - (start + p + 4 + extra)
            # Scan by computing for all p is slow in Python; instead search for the needed disp bytes per window.
            pass
        # Practical approach: for each p where the 4 bytes equal target - (start+p+4+extra), we check by scanning
        # candidate instruction prefixes (opcodes with modrm rip-relative).
        for m in re.finditer(rb'(?s)[\x40-\x4f]?[\x8b\x8d\x89\x3b\x39\x80\x81\x83\xc7\xc6\x0f\xff\x63](?:[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]|[\x10\x11\x28\x29\x2e\x2f\xb6\xb7\xbe\xbf][\x05\x0d\x15\x1d\x25\x2d\x35\x3d])', blob):
            p = m.end()
            if p + 4 > len(blob):
                continue
            disp = struct.unpack_from('<i', blob, p)[0]
            for extra in (0, 1, 4):
                if start + p + 4 + extra + disp == target:
                    out.append(self.va(start + m.start()))
                    break
        # call/jmp rel32
        for m in re.finditer(rb'(?s)[\xe8\xe9]', blob):
            p = m.end()
            if p + 4 > len(blob):
                continue
            disp = struct.unpack_from('<i', blob, p)[0]
            if start + p + 4 + disp == target:
                out.append(self.va(start + m.start()))
        return sorted(set(out))

    def data_ptrs(self, target_va):
        out = []
        needle = struct.pack('<Q', target_va)
        for name in ('.rdata', '.data'):
            start, blob = self.section(name)
            i = blob.find(needle)
            while i >= 0:
                out.append(self.va(start + i))
                i = blob.find(needle, i + 1)
        return out

    def dis(self, va, count=40):
        rva = self.rva(va)
        code = self.data[rva:rva + count * 15]
        lines = []
        for ins in self.md.disasm(code, va):
            lines.append(f'{ins.address:x}: {ins.mnemonic} {ins.op_str}')
            if len(lines) >= count:
                break
        return lines

    def function_of(self, va):
        rva = self.rva(va)
        for e in self.pe.DIRECTORY_ENTRY_EXCEPTION:
            s = e.struct
            if s.BeginAddress <= rva < s.EndAddress:
                return self.va(s.BeginAddress), self.va(s.EndAddress)
        return None

    def rtti_vtables(self, cls):
        """vtables whose complete object locator names `cls` (.?AV<cls>@@)."""
        name = b'.?AV' + cls.encode() + b'@@'
        out = []
        for sec in ('.data', '.rdata'):
            start, blob = self.section(sec)
            i = blob.find(name)
            while i >= 0:
                td_rva = start + i - 16   # TypeDescriptor: vftable ptr, spare, name
                # COL: signature(1), offset, cdOffset, pTypeDescriptor (rva), pClassHierarchy, pSelf
                rstart, rblob = self.section('.rdata')
                needle = struct.pack('<I', td_rva)
                j = rblob.find(needle)
                while j >= 0:
                    col_rva = rstart + j - 12
                    sig, off, cd, td, ch, self_rva = struct.unpack_from('<IIIIII', self.data, col_rva)
                    if sig == 1 and td == td_rva and self_rva == col_rva:
                        for vt in self.data_ptrs(self.va(col_rva)):
                            out.append((vt + 8, off))
                    j = rblob.find(needle, j + 1)
                i = blob.find(name, i + 1)
        return out


def main():
    img = Image()
    cmd = sys.argv[1]
    if cmd == 'str':
        for va, s in img.strings(sys.argv[2]):
            print(hex(va), s)
    elif cmd == 'xref':
        t = int(sys.argv[2], 16)
        for va in img.code_xrefs(t):
            f = img.function_of(va)
            print('code', hex(va), 'in', hex(f[0]) if f else '?')
        for va in img.data_ptrs(t):
            print('data', hex(va))
    elif cmd == 'ptr':
        for va in img.data_ptrs(int(sys.argv[2], 16)):
            print(hex(va))
    elif cmd == 'dis':
        n = int(sys.argv[3]) if len(sys.argv) > 3 else 40
        for line in img.dis(int(sys.argv[2], 16), n):
            print(line)
    elif cmd == 'func':
        f = img.function_of(int(sys.argv[2], 16))
        print(hex(f[0]), hex(f[1]))
    elif cmd == 'rtti':
        for vt, off in img.rtti_vtables(sys.argv[2]):
            print('vtable', hex(vt), 'offset', off)


if __name__ == '__main__':
    main()
