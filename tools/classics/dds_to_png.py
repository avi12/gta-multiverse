# Converts Remix's frame dump (uncompressed DDS: RGBA8, BGRA8, RGBA16F) to PNG.
# Usage: python -I dds_to_png.py <in.dds> <out.png>
import struct, sys, zlib
d = open(sys.argv[1], 'rb').read()
h, w = struct.unpack_from('<II', d, 12)
four = d[84:88]
fmt = struct.unpack_from('<I', d, 128)[0] if four == b'DX10' else None
start = 148 if four == b'DX10' else 128
print(w, h, four, fmt, len(d))
def tone(v): return max(0, min(255, int((max(v, 0) / (1 + max(v, 0))) ** (1/2.2) * 255)))
rows = bytearray()
for y in range(h):
    rows.append(0)
    for x in range(w):
        i = y * w + x
        if fmt in (28, 29): rows += d[start+4*i:start+4*i+3]
        elif fmt in (87, 91): b,g,r = d[start+4*i:start+4*i+3]; rows += bytes((r,g,b))
        elif fmt == 10 or four == b"q\0\0\0": rows += bytes(tone(v) for v in struct.unpack_from('<3e', d, start+8*i))
        elif fmt is None: b,g,r = d[start+4*i:start+4*i+3]; rows += bytes((r,g,b))
        else: sys.exit('unsupported %d' % fmt)
def chunk(t, b): return struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b))
open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(bytes(rows), 6)) + chunk(b'IEND', b''))
