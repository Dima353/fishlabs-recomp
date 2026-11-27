"""Minimal PNG reader and writer (no dependencies) for the art tools: 8-bit RGB / RGBA / grey and
palette images of 1-8 bits, non-interlaced; pixels as 0xAARRGGBB rows."""
import struct
import zlib


def read(data):
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    pos, idat, pal, trns = 8, b"", [], b""
    w = h = depth = ctype = 0
    while pos < len(data):
        n = struct.unpack(">I", data[pos:pos + 4])[0]
        t = data[pos + 4:pos + 8]
        d = data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if t == b"IHDR":
            w, h, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", d)
            if interlace:
                raise ValueError("interlaced PNG")
        elif t == b"PLTE":
            pal = [tuple(d[i:i + 3]) for i in range(0, len(d), 3)]
        elif t == b"tRNS":
            trns = d
        elif t == b"IDAT":
            idat += d
        elif t == b"IEND":
            break
    chans = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
    bpp = max(1, chans * depth // 8)
    stride = (w * chans * depth + 7) // 8
    raw = zlib.decompress(idat)
    rows, prev, at = [], bytearray(stride), 0
    for _ in range(h):
        f = raw[at]
        line = bytearray(raw[at + 1:at + 1 + stride])
        at += 1 + stride
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1:
                line[i] = (line[i] + a) & 255
            elif f == 2:
                line[i] = (line[i] + b) & 255
            elif f == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(bytes(line))
        prev = line
    out = []
    for line in rows:
        px = []
        for x in range(w):
            if depth < 8:
                bit = x * depth
                v = (line[bit // 8] >> (8 - depth - bit % 8)) & ((1 << depth) - 1)
                vals = [v]
            else:
                vals = list(line[x * chans:(x + 1) * chans])
            if ctype == 3:
                r, g, b = pal[vals[0]]
                a = trns[vals[0]] if vals[0] < len(trns) else 255
            elif ctype == 0:
                r = g = b = vals[0] * 255 // ((1 << depth) - 1)
                a = 255
            elif ctype == 4:
                r = g = b = vals[0]
                a = vals[1]
            elif ctype == 2:
                r, g, b = vals
                a = 255
            else:
                r, g, b, a = vals
            px.append(a << 24 | r << 16 | g << 8 | b)
        out.append(px)
    return w, h, out


def write(w, h, px):
    raw = b"".join(b"\0" + b"".join(struct.pack(">I", ((c << 8) | (c >> 24)) & 0xFFFFFFFF) for c in row) for row in px)

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def swap_ends(b):
    """Fishlabs' resource scramble (GoF2 at.a, GoF1 cc.a, DEEP): the first and last k bytes trade
    places, k from the file size. Its own inverse."""
    b = bytearray(b)
    n = len(b)
    k = 10 + n % 10 if n < 100 else 50 + n % 20 if n < 200 else 80 + n % 20 if n < 300 else 100 + n % 50
    for i in range(min(k, n // 2)):
        b[i], b[n - i - 1] = b[n - i - 1], b[i]
    return bytes(b)
