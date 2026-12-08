#!/usr/bin/env python3
"""Append LC_LOAD_DYLIB <dylib path> to a thin arm64 Mach-O, using header padding."""
import struct, sys
path, dylib = sys.argv[1], sys.argv[2].encode()
d = bytearray(open(path, 'rb').read())
assert struct.unpack_from('<I', d, 0)[0] == 0xfeedfacf, 'not a thin 64-bit Mach-O'
ncmds, sizeofcmds = struct.unpack_from('<II', d, 16)
p, first = 32, len(d)
for _ in range(ncmds):
    cmd, size = struct.unpack_from('<II', d, p)
    if cmd in (0xc, 0x80000018) and d[p + 24:p + size].split(b'\0')[0] == dylib:
        sys.exit('already injected')
    if cmd == 0x19:  # LC_SEGMENT_64: find lowest file offset of section data
        nsects = struct.unpack_from('<I', d, p + 64)[0]
        for s in range(nsects):
            off = struct.unpack_from('<I', d, p + 72 + s * 80 + 48)[0]
            if off: first = min(first, off)
    p += size
end = 32 + sizeofcmds
name = dylib + b'\0'
size = (24 + len(name) + 7) & ~7
assert end + size <= first, f'not enough header padding ({first - end} bytes)'
assert all(b == 0 for b in d[end:end + size]), 'padding not empty'
lc = struct.pack('<IIIIII', 0xc, size, 24, 2, 0x10000, 0x10000) + name
d[end:end + size] = lc.ljust(size, b'\0')
struct.pack_into('<II', d, 16, ncmds + 1, sizeofcmds + size)
open(path, 'wb').write(d)
print(f'injected {dylib.decode()} ({first - end - size} bytes padding left)')
