#!/usr/bin/env python3
"""RallyMaster Pro: a texture pack from the DiRT 3 HD mod (docs/rally/README.md).

Usage: python3 -I tools/make_rally_hd.py <full rally_master_pro.jar> <DiRT3_HD .jar> <out folder>
Writes <out>/textures/textur01.png, textur02.png, skybox.png (512x512 RGBA). Copy the textures
folder into the game's data folder (the saves' folder); the Graphics option Texture packs shows them.

The mod (evrih) is made on the Nokia JSR-184 build, whose track and sky atlases have the Mascot
build's layout at 128x128; the mod paints them at 512x512, in several sets per atlas (one per
kind of map): textur01 summer, texturos autumn, texturzi winter, textur02 night; skybon, skybo1
day skies, skybox night. A 32x32 cell of the Mascot atlas takes, of the candidate sets (textur01
<- textur01, textur02 (winter) <- texturzi, skybox <- skybon / skybo1), the cell whose mean
colour is nearest the Mascot cell's, where it agrees with the Mascot cell on what is see-through
(Mascot: palette index 0, the mod: alpha < 128) for at least 90 % of the cell and its mean colour
is within MAX_DIST of the Mascot cell's. The mod moved, removed or repainted some cells (trees,
the car's shadow, a night sky where the Mascot sky is overcast): those keep the Mascot art,
doubled. The sky is a sky dome (the top: day clouds on the left, overcast on the right, 128x64
each) and 32-pixel horizon strips across the whole width: these parts are taken whole, each from
one set, so a strip never mixes two panoramas. Nothing of the games is stored in the repository;
this runs on the player's files.
"""
import struct
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pngio  # noqa: E402

PAIRS = [("textur01", ["textur01"], 75), ("textur02", ["texturzi"], 75), ("skybox", ["skybon", "skybo1"], 150)]
CELL = 32           # in the 256x256 Mascot atlas
AGREE = 0.90        # share of a cell whose see-through pixels must match
# PAIRS' last value: the largest difference of the mean colours (R + G + B, 0..765) a part may have.


def bmp(data):
    """8-bit palette BMP -> (w, h, rows of (argb, keyed))."""
    off = struct.unpack_from("<I", data, 10)[0]
    w, h = struct.unpack_from("<ii", data, 18)
    bpp = struct.unpack_from("<H", data, 28)[0]
    if bpp != 8:
        raise ValueError("expected an 8-bit BMP")
    pal = [0xFF000000 | data[54 + i * 4 + 2] << 16 | data[54 + i * 4 + 1] << 8 | data[54 + i * 4] for i in range(256)]
    stride = (w + 3) & ~3
    rows = []
    for y in range(abs(h)):
        sy = abs(h) - 1 - y if h > 0 else y
        line = data[off + sy * stride:off + sy * stride + w]
        rows.append([(pal[i], i == 0) for i in line])
    return w, abs(h), rows


def scaled(png, S=512):
    w, h, px = pngio.read(png)
    return [[px[y * h // S][x * w // S] for x in range(S)] for y in range(S)]


def parts(name, w, h):
    """The rectangles (x, y, w, h) taken whole, in the Mascot atlas."""
    if name == "skybox":
        return [(0, 0, 128, 64), (128, 0, 128, 64)] + [(0, y, w, 32) for y in range(64, h, 32)]
    return [(x, y, CELL, CELL) for y in range(0, h, CELL) for x in range(0, w, CELL)]


def make(name, mascot, mods, max_dist):
    mw, mh, m = bmp(mascot)
    S = 512
    sets = [scaled(d) for d in mods]
    f = S // mw  # 2
    out = [[0] * S for _ in range(S)]
    took = kept = 0
    for cx, cy, pw, ph in parts(name, mw, mh):
        if True:
            best, best_d = None, None
            mm = [0, 0, 0]
            n = 0
            for y in range(cy, cy + ph):
                for x in range(cx, cx + pw):
                    argb, clear = m[y][x]
                    if not clear:
                        mm[0] += argb >> 16 & 255; mm[1] += argb >> 8 & 255; mm[2] += argb & 255; n += 1
            for k, hd in enumerate(sets):
                agree = 0
                hm = [0, 0, 0]
                hn = 0
                for y in range(cy, cy + ph):
                    for x in range(cx, cx + pw):
                        c = hd[y * f][x * f]
                        clear_h = (c >> 24) < 128
                        agree += m[y][x][1] == clear_h
                        if not clear_h:
                            hm[0] += c >> 16 & 255; hm[1] += c >> 8 & 255; hm[2] += c & 255; hn += 1
                if agree < AGREE * pw * ph:
                    continue
                d = sum(abs(mm[i] / max(n, 1) - hm[i] / max(hn, 1)) for i in range(3))
                if d <= max_dist and (best_d is None or d < best_d):
                    best, best_d = k, d
            took += best is not None
            kept += best is None
            for y in range(cy * f, (cy + ph) * f):
                for x in range(cx * f, (cx + pw) * f):
                    if best is not None:
                        out[y][x] = sets[best][y][x]
                    else:
                        argb, clear = m[y // f][x // f]
                        out[y][x] = 0 if clear else argb
    return pngio.write(S, S, out), took, kept


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        return 2
    full, mod = zipfile.ZipFile(sys.argv[1]), zipfile.ZipFile(sys.argv[2])
    out = Path(sys.argv[3]) / "textures"
    out.mkdir(parents=True, exist_ok=True)
    for mascot_name, mod_names, max_dist in PAIRS:
        png, took, kept = make(mascot_name, pngio.swap_ends(full.read("data/v3/textures/%s.bmp" % mascot_name)),
                               [pngio.swap_ends(mod.read("data/jsr/textures/%s.png" % n)) for n in mod_names], max_dist)
        (out / (mascot_name + ".png")).write_bytes(png)
        print("%s.png <- %s: %d parts from the mod, %d kept" % (mascot_name, " / ".join(mod_names), took, kept))
    return 0


if __name__ == "__main__":
    sys.exit(main())
