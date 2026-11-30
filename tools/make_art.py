#!/usr/bin/env python3
"""Shortcut art for the platform packages, made from the player's own JAR at build time.

Nothing from the games is stored in the repository: the logo and the icon come from the JAR given to
CMake (FL_JAR_<GAME>), the rest (gradient, stars, layout) is drawn here. Pure Python, no Pillow.

Usage: python3 tools/make_art.py <game id> <jar> <output dir>
Writes into <output dir>:
  switch_icon.jpg      256x256 JPEG (NRO icon)
  vita_icon0.png       128x128, vita_bg.png 840x500, vita_startup.png 280x158 (8-bit indexed, LiveArea)
  psp_icon0.png        144x80, psp_pic1.png 480x272 (XMB icon and background)
  3ds_icon.png         48x48 (SMDH), 3ds_banner.png 256x128 (HOME Menu banner)
  screenshot.png       640x480 (PortMaster)
Missing pictures in the JAR leave the gradient alone; the script never fails the build for art.
"""
import math
import struct
import sys
import zipfile
import zlib
from pathlib import Path

# Per game: background gradient (top, bottom), accent colour, the logo and the small icon in the JAR,
# and an optional picture behind the logo (GoF2: a planet).
GAMES = {
    "deep": {
        "top": (8, 60, 96), "bottom": (2, 10, 24), "stars": False, "bubbles": True,
        "logo": ["data/interface/logo.png"], "icon": ["data/interface/icon.png"], "back": [],
    },
    "gof1": {
        "top": (30, 20, 60), "bottom": (2, 2, 10), "stars": True, "bubbles": False,
        "logo": ["data/interface/title.png"], "icon": ["data/interface/icon.png"], "back": [],
    },
    "gof2": {
        "top": (40, 14, 10), "bottom": (2, 2, 8), "stars": True, "bubbles": False,
        "logo": ["data/interface/logo.png"], "icon": ["data/interface/icon.png"],
        "back": ["data/interface/planet_0.png", "data/interface/sun_1.png"],
    },
    # Rally: the logo without "Connected" (the game itself shows logo_con.png), the larger icon.
    "rally": {
        "top": (70, 110, 150), "bottom": (40, 30, 20), "stars": False, "bubbles": False,
        "logo": ["data/interface/interface240/logo.png"], "icon": ["data/icon_46x46.png", "data/icon_26x26.png"], "back": [],
    },
}


# ---------------------------------------------------------------- JAR and PNG
def unwrap(data):
    """The Fishlabs resource envelope (docs/FORMATS.md): bytes i and n-1-i swapped for i < k."""
    if data[:8] == b"\x89PNG\r\n\x1a\n":
        return data
    n = len(data)
    k = 10 + n % 10 if n < 100 else 50 + n % 20 if n < 200 else 80 + n % 20 if n < 300 else 100 + n % 50
    b = bytearray(data)
    for i in range(min(k, n // 2)):
        b[i], b[n - 1 - i] = b[n - 1 - i], b[i]
    return bytes(b)


class Image:
    def __init__(self, w, h, px=None):
        self.w, self.h = w, h
        self.px = px if px is not None else [(0, 0, 0, 0)] * (w * h)  # RGBA tuples

    def get(self, x, y):
        return self.px[y * self.w + x]


def decode_png(data):
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    pos, idat, plte, trns = 8, b"", None, None
    while pos < len(data):
        n, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if kind == b"IHDR":
            w, h, depth, ct, _, _, interlace = struct.unpack(">IIBBBBB", body)
        elif kind == b"PLTE":
            plte = [tuple(body[i:i + 3]) for i in range(0, len(body), 3)]
        elif kind == b"tRNS":
            trns = body
        elif kind == b"IDAT":
            idat += body
        elif kind == b"IEND":
            break
    if interlace:
        raise ValueError("interlaced PNG")
    raw = zlib.decompress(idat)
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ct]
    bpp = max(1, channels * depth // 8)
    stride = (w * channels * depth + 7) // 8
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
                line[i] = (line[i] + ((a + b) >> 1)) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(line)
        prev = line
    px = []
    for line in rows:
        if depth < 8:
            per = 8 // depth
            vals = [(line[x // per] >> (8 - depth * (x % per + 1))) & ((1 << depth) - 1) for x in range(w)]
        elif depth == 16:
            vals = list(line[0::2])
        else:
            vals = list(line)
        for x in range(w):
            if ct == 3:
                i = vals[x]
                r, g, b = plte[i] if plte and i < len(plte) else (0, 0, 0)
                a = trns[i] if trns and i < len(trns) else 255
            elif ct == 6:
                r, g, b, a = vals[4 * x:4 * x + 4]
            elif ct == 2:
                r, g, b = vals[3 * x:3 * x + 3]
                a = 255
            elif ct == 4:
                r = g = b = vals[2 * x]
                a = vals[2 * x + 1]
            else:
                v = vals[x] * (255 // ((1 << depth) - 1)) if depth < 8 else vals[x]
                r = g = b = v
                a = 255
            px.append((r, g, b, a))
    return Image(w, h, px)


def png_chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)


def encode_png(img, alpha=False):
    raw = bytearray()
    for y in range(img.h):
        raw.append(0)
        for x in range(img.w):
            p = img.get(x, y)
            raw.extend(p if alpha else p[:3])
    ihdr = struct.pack(">IIBBBBB", img.w, img.h, 8, 6 if alpha else 2, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr) + png_chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + png_chunk(b"IEND", b"")


def encode_png_indexed(img):
    """8-bit palette PNG (the Vita's LiveArea wants indexed pictures): median cut, then nearest colour."""
    colours = {}
    for p in img.px:
        colours[p[:3]] = colours.get(p[:3], 0) + 1
    if len(colours) <= 256:
        palette = list(colours)
    else:
        boxes = [list(colours.items())]
        while len(boxes) < 256:
            boxes.sort(key=lambda bx: -max(max(c[0][k] for c in bx) - min(c[0][k] for c in bx) for k in range(3)) if len(bx) > 1 else 0)
            bx = boxes.pop(0)
            if len(bx) < 2:
                boxes.append(bx)
                break
            k = max(range(3), key=lambda k: max(c[0][k] for c in bx) - min(c[0][k] for c in bx))
            bx.sort(key=lambda c: c[0][k])
            total, half, acc = sum(c[1] for c in bx), 0, 0
            for i, c in enumerate(bx):
                acc += c[1]
                if acc * 2 >= total:
                    half = max(1, min(len(bx) - 1, i + 1))
                    break
            boxes += [bx[:half], bx[half:]]
        palette = []
        for bx in boxes:
            n = sum(c[1] for c in bx)
            palette.append(tuple(round(sum(c[0][k] * c[1] for c in bx) / n) for k in range(3)))
    index, cache = {}, {}
    for i, c in enumerate(palette):
        index.setdefault(c, i)
    raw = bytearray()
    for y in range(img.h):
        raw.append(0)
        for x in range(img.w):
            c = img.get(x, y)[:3]
            i = index.get(c)
            if i is None:
                i = cache.get(c)
                if i is None:
                    i = min(range(len(palette)), key=lambda j: sum((palette[j][k] - c[k]) ** 2 for k in range(3)))
                    cache[c] = i
            raw.append(i)
    ihdr = struct.pack(">IIBBBBB", img.w, img.h, 8, 3, 0, 0, 0)
    plte = b"".join(bytes(c) for c in palette)
    return (b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr) + png_chunk(b"PLTE", plte)
            + png_chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + png_chunk(b"IEND", b""))


# ---------------------------------------------------------------- baseline JPEG (Switch icon)
ZIGZAG = [0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14,
          21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60,
          61, 54, 47, 55, 62, 63]
Q_LUMA = [16, 11, 10, 16, 24, 40, 51, 61, 12, 12, 14, 19, 26, 58, 60, 55, 14, 13, 16, 24, 40, 57, 69, 56, 14, 17, 22, 29,
          51, 87, 80, 62, 18, 22, 37, 56, 68, 109, 103, 77, 24, 35, 55, 64, 81, 104, 113, 92, 49, 64, 78, 87, 103, 121,
          120, 101, 72, 92, 95, 98, 112, 100, 103, 99]
Q_CHROMA = [17, 18, 24, 47, 99, 99, 99, 99, 18, 21, 26, 66, 99, 99, 99, 99, 24, 26, 56, 99, 99, 99, 99, 99, 47, 66, 99, 99,
            99, 99, 99, 99] + [99] * 32
# Standard Huffman tables (ITU T.81 K.3): bit counts and values.
DC_L = ([0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0], list(range(12)))
DC_C = ([0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0], list(range(12)))
AC_L = ([0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7d], bytes.fromhex(
    "01020300041105122131410613516107227114328191a1082342b1c11552d1f02433627282090a161718191a25262728292a3435363738393a"
    "434445464748494a535455565758595a636465666768696a737475767778797a838485868788898a92939495969798999aa2a3a4a5a6a7a8a9"
    "aab2b3b4b5b6b7b8b9bac2c3c4c5c6c7c8c9cad2d3d4d5d6d7d8d9dae1e2e3e4e5e6e7e8e9eaf1f2f3f4f5f6f7f8f9fa"))
AC_C = ([0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77], bytes.fromhex(
    "000102031104052131061241510761711322328108144291a1b1c109233352f0156272d10a162434e125f11718191a262728292a35363738"
    "393a434445464748494a535455565758595a636465666768696a737475767778797a82838485868788898a92939495969798999aa2a3a4a5a6"
    "a7a8a9aab2b3b4b5b6b7b8b9bac2c3c4c5c6c7c8c9cad2d3d4d5d6d7d8d9dae2e3e4e5e6e7e8e9eaf2f3f4f5f6f7f8f9fa"))


def huff_codes(table):
    counts, values = table
    codes, code, k = {}, 0, 0
    for bits in range(1, 17):
        for _ in range(counts[bits - 1]):
            codes[values[k]] = (code, bits)
            code += 1
            k += 1
        code <<= 1
    return codes


def encode_jpeg(img, quality=92):
    scale = 5000 // quality if quality < 50 else 200 - 2 * quality
    ql = [min(255, max(1, (q * scale + 50) // 100)) for q in Q_LUMA]
    qc = [min(255, max(1, (q * scale + 50) // 100)) for q in Q_CHROMA]
    cos = [[math.cos((2 * x + 1) * u * math.pi / 16) for x in range(8)] for u in range(8)]
    tables = [(huff_codes(DC_L), huff_codes(AC_L), ql), (huff_codes(DC_C), huff_codes(AC_C), qc)]
    out = bytearray()
    acc, nbits = 0, 0

    def put(code, bits):
        nonlocal acc, nbits
        acc = (acc << bits) | code
        nbits += bits
        while nbits >= 8:
            byte = (acc >> (nbits - 8)) & 255
            out.append(byte)
            if byte == 255:
                out.append(0)
            nbits -= 8
        acc &= (1 << nbits) - 1

    def magnitude(v):
        n = abs(v).bit_length()
        return n, (v if v >= 0 else v + (1 << n) - 1)

    prev = [0, 0, 0]
    for by in range(0, img.h, 8):
        for bx in range(0, img.w, 8):
            blocks = [[0.0] * 64 for _ in range(3)]
            for y in range(8):
                for x in range(8):
                    r, g, b, _ = img.get(min(bx + x, img.w - 1), min(by + y, img.h - 1))
                    blocks[0][y * 8 + x] = 0.299 * r + 0.587 * g + 0.114 * b - 128
                    blocks[1][y * 8 + x] = -0.168736 * r - 0.331264 * g + 0.5 * b
                    blocks[2][y * 8 + x] = 0.5 * r - 0.418688 * g - 0.081312 * b
            for c in range(3):
                dc_codes, ac_codes, q = tables[0 if c == 0 else 1]
                s = blocks[c]
                coef = [0] * 64
                for v in range(8):
                    for u in range(8):
                        t = 0.0
                        for y in range(8):
                            cy = cos[v][y]
                            row = y * 8
                            for x in range(8):
                                t += s[row + x] * cos[u][x] * cy
                        cu = 1 / math.sqrt(2) if u == 0 else 1
                        cv = 1 / math.sqrt(2) if v == 0 else 1
                        coef[v * 8 + u] = 0.25 * cu * cv * t
                zz = [int(round(coef[ZIGZAG[i]] / q[ZIGZAG[i]])) for i in range(64)]
                diff = zz[0] - prev[c]
                prev[c] = zz[0]
                n, bits = magnitude(diff)
                put(*dc_codes[n])
                if n:
                    put(bits, n)
                run = 0
                for i in range(1, 64):
                    if zz[i] == 0:
                        run += 1
                        continue
                    while run > 15:
                        put(*ac_codes[0xF0])
                        run -= 16
                    n, bits = magnitude(zz[i])
                    put(*ac_codes[(run << 4) | n])
                    put(bits, n)
                    run = 0
                if run:
                    put(*ac_codes[0])
    if nbits:
        put((1 << (8 - nbits)) - 1, 8 - nbits)

    def segment(marker, body):
        return bytes([0xFF, marker]) + struct.pack(">H", len(body) + 2) + body

    head = b"\xff\xd8" + segment(0xE0, b"JFIF\x00\x01\x01\x00\x00\x01\x00\x01\x00\x00")
    head += segment(0xDB, b"\x00" + bytes(ql[ZIGZAG[i]] for i in range(64)) + b"\x01" + bytes(qc[ZIGZAG[i]] for i in range(64)))
    head += segment(0xC0, struct.pack(">BHHB", 8, img.h, img.w, 3) + b"\x01\x11\x00\x02\x11\x01\x03\x11\x01")
    for cls_id, table in ((0x00, DC_L), (0x10, AC_L), (0x01, DC_C), (0x11, AC_C)):
        head += segment(0xC4, bytes([cls_id]) + bytes(table[0]) + bytes(table[1]))
    head += segment(0xDA, b"\x03\x01\x00\x02\x11\x03\x11\x00\x3f\x00")
    return head + bytes(out) + b"\xff\xd9"


# ---------------------------------------------------------------- drawing
def lerp(a, b, t):
    return tuple(int(round(a[k] + (b[k] - a[k]) * t)) for k in range(len(a)))


def background(w, h, cfg, seed):
    img = Image(w, h, [None] * (w * h))
    for y in range(h):
        c = lerp(cfg["top"], cfg["bottom"], y / max(1, h - 1)) + (255,)
        img.px[y * w:(y + 1) * w] = [c] * w
    rnd = seed * 2654435761 & 0xFFFFFFFF

    def rand():
        nonlocal rnd
        rnd = (rnd * 1103515245 + 12345) & 0x7FFFFFFF
        return rnd / 0x7FFFFFFF

    if cfg["stars"]:
        for _ in range(w * h // 180):
            x, y, v = int(rand() * w), int(rand() * h), 120 + int(rand() * 135)
            r, g, b, _ = img.get(x, y)
            img.px[y * w + x] = (max(r, v), max(g, v), max(b, v), 255)
    if cfg["bubbles"]:
        for _ in range(max(3, w * h // 4000)):
            cx, cy, rad = rand() * w, rand() * h, 1 + rand() * max(2, min(w, h) / 40)
            for y in range(max(0, int(cy - rad - 1)), min(h, int(cy + rad + 2))):
                for x in range(max(0, int(cx - rad - 1)), min(w, int(cx + rad + 2))):
                    d = math.hypot(x - cx, y - cy)
                    if abs(d - rad) < 0.8:
                        blend(img, x, y, (150, 210, 240, 110))
    return img


def blend(img, x, y, p):
    if not (0 <= x < img.w and 0 <= y < img.h) or p[3] == 0:
        return
    i = y * img.w + x
    r, g, b, a = img.px[i]
    t = p[3] / 255
    img.px[i] = (int(r + (p[0] - r) * t), int(g + (p[1] - g) * t), int(b + (p[2] - b) * t), max(a, p[3]))


def scaled(src, w, h):
    """src resized to w x h: nearest for whole-number enlargements (pixel art stays sharp), else an
    area average over a nearest enlargement (smooth when shrinking or for odd factors)."""
    if w % src.w == 0 and h % src.h == 0 and w // src.w == h // src.h:
        f = w // src.w
        return Image(w, h, [src.get(x // f, y // f) for y in range(h) for x in range(w)])
    up = max(1, math.ceil(max(w / src.w, h / src.h)) * 2)
    big = Image(src.w * up, src.h * up, [src.get(x // up, y // up) for y in range(src.h * up) for x in range(src.w * up)])
    out = []
    for y in range(h):
        y0, y1 = y * big.h // h, max(y * big.h // h + 1, (y + 1) * big.h // h)
        for x in range(w):
            x0, x1 = x * big.w // w, max(x * big.w // w + 1, (x + 1) * big.w // w)
            sr = sg = sb = sa = n = 0
            for yy in range(y0, y1):
                row = yy * big.w
                for xx in range(x0, x1):
                    r, g, b, a = big.px[row + xx]
                    sr += r * a
                    sg += g * a
                    sb += b * a
                    sa += a
                    n += 1
            out.append((sr // sa, sg // sa, sb // sa, sa // n) if sa else (0, 0, 0, 0))
    return Image(w, h, out)


def paste(dst, src, x0, y0, opacity=1.0):
    for y in range(src.h):
        for x in range(src.w):
            r, g, b, a = src.get(x, y)
            blend(dst, x0 + x, y0 + y, (r, g, b, int(a * opacity)))


def fit(src, max_w, max_h, integer=True):
    """The largest copy of src inside max_w x max_h: a whole factor when one >= 1 fits."""
    f = min(max_w / src.w, max_h / src.h)
    if integer and f >= 1:
        f = int(f)
    w, h = max(1, int(src.w * f)), max(1, int(src.h * f))
    return scaled(src, w, h)


def compose(w, h, cfg, art, logo_share=0.8, seed=1):
    img = background(w, h, cfg, seed)
    back = art.get("back")
    if back:
        b = fit(back, int(w * 0.9), int(h * 0.9), integer=False)
        paste(img, b, w - b.w + b.w // 6, h - b.h + b.h // 6, 0.85)
    logo = art.get("logo") or art.get("icon")
    if logo:
        lg = fit(logo, int(w * logo_share), int(h * logo_share))
        paste(img, lg, (w - lg.w) // 2, (h - lg.h) // 2)
    return img


def icon(size, cfg, art, seed=1):
    """Square icon: the logo where there is room for it, the game's phone icon on small ones."""
    if size >= 96 and art.get("logo"):
        return compose(size, size, cfg, art, 0.9, seed)
    img = background(size, size, cfg, seed)
    ic, logo = art.get("icon"), art.get("logo")
    if ic or logo:
        i = fit(ic or logo, int(size * 0.85), int(size * 0.85))
        paste(img, i, (size - i.w) // 2, (size - i.h) // 2)
    return img


def load_art(jar, cfg):
    art = {}
    try:
        z = zipfile.ZipFile(jar)
    except (OSError, zipfile.BadZipFile) as e:
        print(f"make_art: {jar}: {e}", file=sys.stderr)
        return art
    names = set(z.namelist())
    for key in ("logo", "icon", "back"):
        for n in cfg[key]:
            if n in names:
                try:
                    art[key] = decode_png(unwrap(z.read(n)))
                    break
                except (ValueError, KeyError, zlib.error, struct.error) as e:
                    print(f"make_art: {n}: {e}", file=sys.stderr)
    return art


def main():
    if len(sys.argv) != 4 or sys.argv[1] not in GAMES:
        print(__doc__)
        return 2
    game, jar, out = sys.argv[1], sys.argv[2], Path(sys.argv[3])
    cfg = GAMES[game]
    art = load_art(jar, cfg)
    out.mkdir(parents=True, exist_ok=True)
    (out / "switch_icon.jpg").write_bytes(encode_jpeg(icon(256, cfg, art)))
    (out / "vita_icon0.png").write_bytes(encode_png_indexed(icon(128, cfg, art)))
    (out / "vita_bg.png").write_bytes(encode_png_indexed(compose(840, 500, cfg, art, 0.6, seed=2)))
    (out / "vita_startup.png").write_bytes(encode_png_indexed(compose(280, 158, cfg, art, 0.85, seed=3)))
    (out / "psp_icon0.png").write_bytes(encode_png(compose(144, 80, cfg, art, 0.9, seed=4)))
    (out / "psp_pic1.png").write_bytes(encode_png(compose(480, 272, cfg, art, 0.6, seed=5)))
    (out / "3ds_icon.png").write_bytes(encode_png(icon(48, cfg, art)))
    (out / "3ds_banner.png").write_bytes(encode_png(compose(256, 128, cfg, art, 0.85, seed=6), alpha=True))
    (out / "screenshot.png").write_bytes(encode_png(compose(640, 480, cfg, art, 0.7, seed=7)))
    print(f"make_art: {game}: {', '.join(k for k in ('logo', 'icon', 'back') if k in art) or 'no pictures'} -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
