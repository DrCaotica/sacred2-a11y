"""Read-only access to the running sacred2.exe (for research; the mod itself runs inside the game).

Usage (python -I tools/s2mem.py <command> ...):
  hex <addr> [len]            hex dump with floats/ints beside each 16 bytes
  q <addr>                    8-byte value
  vt <ClassName-vtable-va>    heap objects whose vtable is the given static VA (image base 0x140000000)
  py "<code>"                 run code with m (Mem) in scope: m.read(a, n), m.u32(a), m.f32(a), m.q(a), m.cls(a)
"""
import ctypes
import ctypes.wintypes as wt
import struct
import sys

k32 = ctypes.WinDLL('kernel32', use_last_error=True)
psapi = ctypes.WinDLL('psapi')
k32.OpenProcess.restype = wt.HANDLE
k32.ReadProcessMemory.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]


def find_pid(name='sacred2.exe'):
    arr = (wt.DWORD * 4096)()
    needed = wt.DWORD()
    psapi.EnumProcesses(arr, ctypes.sizeof(arr), ctypes.byref(needed))
    for pid in arr[:needed.value // 4]:
        h = k32.OpenProcess(0x0410, False, pid)
        if not h:
            continue
        buf = ctypes.create_unicode_buffer(260)
        if psapi.GetModuleBaseNameW(h, None, buf, 260) and buf.value.lower() == name:
            return pid, h
        k32.CloseHandle(h)
    raise SystemExit('sacred2.exe not running')


class Mem:
    def __init__(self):
        self.pid, self.h = find_pid()
        mods = (wt.HMODULE * 1024)()
        needed = wt.DWORD()
        psapi.EnumProcessModulesEx(self.h, mods, ctypes.sizeof(mods), ctypes.byref(needed), 3)
        self.base = mods[0]

    def read(self, addr, n):
        buf = ctypes.create_string_buffer(n)
        got = ctypes.c_size_t()
        if not k32.ReadProcessMemory(self.h, ctypes.c_void_p(addr), buf, n, ctypes.byref(got)):
            return None
        return buf.raw[:got.value]

    def q(self, a):
        b = self.read(a, 8)
        return struct.unpack('<Q', b)[0] if b else None

    def u32(self, a):
        b = self.read(a, 4)
        return struct.unpack('<I', b)[0] if b else None

    def i32(self, a):
        b = self.read(a, 4)
        return struct.unpack('<i', b)[0] if b else None

    def f32(self, a):
        b = self.read(a, 4)
        return struct.unpack('<f', b)[0] if b else None

    def cls(self, obj):
        """RTTI class name of a polymorphic object."""
        vt = self.q(obj)
        if not vt:
            return ''
        col = self.q(vt - 8)
        if not col:
            return ''
        td = self.u32(col + 12)
        if td is None:
            return ''
        name = self.read(self.base + td + 16, 120)
        if not name or not name.startswith(b'.?A'):
            return ''
        return name[4:].split(b'@@')[0].decode('latin-1')

    def regions(self):
        """Committed, writable private/mapped regions (where heap objects live)."""
        class MBI(ctypes.Structure):
            _fields_ = [('BaseAddress', ctypes.c_void_p), ('AllocationBase', ctypes.c_void_p), ('AllocationProtect', wt.DWORD),
                        ('PartitionId', wt.WORD), ('RegionSize', ctypes.c_size_t), ('State', wt.DWORD), ('Protect', wt.DWORD), ('Type', wt.DWORD)]
        k32.VirtualQueryEx.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.POINTER(MBI), ctypes.c_size_t]
        a = 0
        mbi = MBI()
        while k32.VirtualQueryEx(self.h, ctypes.c_void_p(a), ctypes.byref(mbi), ctypes.sizeof(mbi)):
            base = mbi.BaseAddress or 0
            if mbi.State == 0x1000 and mbi.Protect in (0x04, 0x40) and mbi.Type in (0x20000, 0x40000, 0x1000000):
                yield base, mbi.RegionSize
            a = base + mbi.RegionSize
            if a >= 1 << 47:
                break

    def scan_q(self, value, limit=50):
        """Addresses (8-aligned) holding the 8-byte value."""
        out = []
        pat = struct.pack('<Q', value)
        for base, size in self.regions():
            if size > 512 << 20:
                continue
            data = self.read(base, size)
            if not data:
                continue
            i = data.find(pat)
            while i >= 0:
                if i % 8 == 0:
                    out.append(base + i)
                    if len(out) >= limit:
                        return out
                i = data.find(pat, i + 1)
        return out

    def cstr(self, a, n=120):
        b = self.read(a, n)
        return b.split(b'\0')[0].decode('latin-1') if b else ''


def hexdump(m, addr, n):
    data = m.read(addr, n) or b''
    for off in range(0, len(data), 16):
        row = data[off:off + 16]
        hx = ' '.join(f'{c:02x}' for c in row)
        fl = ' '.join(f'{struct.unpack_from("<f", row, i)[0]:.6g}' for i in range(0, len(row) - 3, 4))
        it = ' '.join(str(struct.unpack_from('<i', row, i)[0]) for i in range(0, len(row) - 3, 4))
        print(f'+{off:04x} {hx:<48} | {fl} | {it}')


def main():
    m = Mem()
    cmd = sys.argv[1]
    if cmd == 'hex':
        hexdump(m, int(sys.argv[2], 16), int(sys.argv[3], 0) if len(sys.argv) > 3 else 256)
    elif cmd == 'q':
        print(hex(m.q(int(sys.argv[2], 16))))
    elif cmd == 'vt':
        va = int(sys.argv[2], 16) - 0x140000000 + m.base
        for a in m.scan_q(va):
            print(hex(a))
    elif cmd == 'py':
        exec(sys.argv[2], {'m': m, 'struct': struct, 'hexdump': hexdump})


if __name__ == '__main__':
    main()
