#!/usr/bin/env python3
"""Draws the Russian versions of the images with English words in them (HUD labels) from the
player's English JAR, at configure time (cpp/CMakeLists.txt, fl_ru_art): they are built in with the
language pack and never stored in the repository.

Usage: python -I tools/make_ru_art.py <deep|gof1|gof2> <the game's JAR> <out folder>
       (writes <out>/data/interface/<image>.png)

| Game | Image | English | Russian |
|--|--|--|--|
| DEEP | hull.png | HULL | КОРПУС (drawn whole) |
| DEEP | display_pressure.png, display_warning_pressure.png | PRESSURE, WARNING | ДАВЛЕНИЕ, ВНИМАНИЕ (the gauge kept) |
| DEEP | display_radiation.png, display_warning_radiation.png | RADIATION, WARNING | РАДИАЦИЯ, ВНИМАНИЕ (the sign kept) |
| DEEP | font_deep_white.png | the font | Cyrillic glyphs of the fan translation laid over it |
| GoF1 | rating.png, rating_small.png | VOSSK, TERRA | ВОССК, ТЕРРА (the bar kept) |
| GoF2 | hud_hull_alarm.png | HULL | КОРПУС (drawn whole) |

The labels are drawn in the letters' own style (stroke widths, outline, colours read off the
originals); the games draw them centred (HCENTER anchors), so a wider word keeps its place. The
three games read their PNGs with the first and last k bytes swapped (pngio.swap_ends), so the files
are written that way. Weapon names (GoF1) and logos stay as they are.

DEEP's font: cpp/lang/deep/font_deep_white.overlay.png holds only the pixels the fan-made Russian
build (Deep_3D.jar) changed in the English font (its Cyrillic cells, rows 96..171); 0x00000000
keeps the English pixel. Made once by --make-overlay <English JAR> <Russian JAR>.
"""
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pngio  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
FONT = "data/interface/font_deep_white.png"
OVERLAY = ROOT / "cpp" / "lang" / "deep" / "font_deep_white.overlay.png"
KEEP = 0x00000000  # overlay: the English pixel stays

# Big HUD letters (DEEP's and GoF2's HULL): 4-pixel vertical and 2-pixel horizontal strokes, 10 tall.
BIG = {
    "К": ["####....####", "####...####.", "####..####..", "####.####...", "#########...",
          "#########...", "####.####...", "####..####..", "####...####.", "####....####"],
    "О": [".##########.", "############", "####....####", "####....####", "####....####",
          "####....####", "####....####", "####....####", "############", ".##########."],
    "Р": ["###########.", "############", "####....####", "####....####", "############",
          "###########.", "####........", "####........", "####........", "####........"],
    "П": ["############", "############", "####....####", "####....####", "####....####",
          "####....####", "####....####", "####....####", "####....####", "####....####"],
    "У": ["####....####", "####....####", "####....####", "####....####", "############",
          ".###########", "........####", "........####", "###########.", "##########.."],
    "С": [".###########", "############", "####........", "####........", "####........",
          "####........", "####........", "####........", "############", ".###########"],
}

# DEEP's gauge labels: 5 tall, 2-pixel vertical strokes (a sixth row for descenders).
SMALL = {
    "А": ["######", "##..##", "######", "##..##", "##..##"],
    "В": ["#####.", "##..##", "#####.", "##..##", "######"],
    "Д": ["..####", ".##.##", ".##.##", ".##.##", "######", "##..##"],
    "Е": ["######", "##....", "#####.", "##....", "######"],
    "И": ["##..##", "##.###", "######", "###.##", "##..##"],
    "Л": ["..####", ".##.##", ".##.##", "##..##", "##..##"],
    "М": ["##...##", "###.###", "#######", "##.#.##", "##...##"],
    "Н": ["##..##", "##..##", "######", "##..##", "##..##"],
    "Р": ["######", "##..##", "######", "##....", "##...."],
    "Ц": ["##..##", "##..##", "##..##", "######", "######", "....##"],
    "Я": ["######", "##..##", "######", ".##.##", "##..##"],
}

# GoF1's rating labels: 3x5.
TINY = {
    "В": ["##.", "#.#", "##.", "#.#", "##."],
    "О": [".#.", "#.#", "#.#", "#.#", ".#."],
    "С": [".##", "#..", "#..", "#..", ".##"],
    "К": ["#.#", "#.#", "##.", "#.#", "#.#"],
    "Т": ["###", ".#.", ".#.", ".#.", ".#."],
    "Е": ["###", "#..", "##.", "#..", "###"],
    "Р": ["##.", "#.#", "##.", "#..", "#.."],
    "А": [".#.", "#.#", "###", "#.#", "#.#"],
}


def text_mask(font, word, gap):
    """Rows of booleans for `word`, letters `gap` apart; height = the tallest glyph."""
    h = max(len(font[c]) for c in word)
    w = sum(len(font[c][0]) for c in word) + gap * (len(word) - 1)
    m = [[False] * w for _ in range(h)]
    x = 0
    for c in word:
        g = font[c]
        for r, line in enumerate(g):
            for i, ch in enumerate(line):
                if ch == "#":
                    m[r][x + i] = True
        x += len(g[0]) + gap
    return w, h, m


def big_label(word, colours, frame, gap=3):
    """A label of BIG letters: body colours (edge, core, light corner), outline (side, corner) and
    an optional frame ring; transparent beyond. Letters `gap` apart, 2 pixels of margin."""
    tw, th, m = text_mask(BIG, word, gap)
    w, h = tw + 4, th + 4
    body = [[False] * w for _ in range(h)]
    for y in range(th):
        for x in range(tw):
            body[y + 2][x + 2] = m[y][x]

    def at(yy, xx):
        return 0 <= yy < h and 0 <= xx < w and body[yy][xx]
    edge, core, light, side, corner = colours
    px = [[0x00FFFFFF] * w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            if body[y][x]:
                is_edge = not (at(y - 1, x) and at(y + 1, x) and at(y, x - 1) and at(y, x + 1))
                is_light = not at(y - 1, x) and not at(y, x - 1)
                px[y][x] = light if is_light else edge if is_edge else core
            elif any(at(y + dy, x + dx) for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1))):
                px[y][x] = side
            elif any(at(y + dy, x + dx) for dy in (-1, 1) for dx in (-1, 1)):
                px[y][x] = corner
            elif frame is not None and any(at(y + dy, x + dx) for dy in range(-2, 3) for dx in range(-2, 3)):
                px[y][x] = frame
    if frame is None:  # DEEP: the outline ring only, the margin trimmed to it
        px = [row[1:-1] for row in px[1:-1]]
        w, h = w - 2, h - 2
    return w, h, px


def relabel(px, box, word, font, gap, ink, paper, top):
    """Clears box (x0, y0, x1, y1, inclusive) to paper and writes word centred in it, its top at
    row `top`."""
    x0, y0, x1, y1 = box
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            px[y][x] = paper
    tw, th, m = text_mask(font, word, gap)
    left = x0 + (x1 - x0 + 1 - tw) // 2
    for y in range(th):
        for x in range(tw):
            if m[y][x]:
                px[top + y][left + x] = ink


def original(jar, name):
    b = zipfile.ZipFile(jar).read(name)
    if not b.startswith(b"\x89PNG"):
        b = pngio.swap_ends(b)
    return pngio.read(b)


def save(out_dir, name, w, h, px):
    out = Path(out_dir) / name
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(pngio.swap_ends(pngio.write(w, h, px)))


def make_overlay(en_jar, ru_jar):
    """The fan font's pixels that differ from the English font (else KEEP), into OVERLAY."""
    w, h, en = original(en_jar, FONT)
    rw, rh, ru = original(ru_jar, FONT)
    if (w, h) != (rw, rh):
        raise SystemExit(f"font sizes differ: {w}x{h} / {rw}x{rh}")
    px = [[ru[y][x] if ru[y][x] != en[y][x] else KEEP for x in range(w)] for y in range(h)]
    if any(ru[y][x] == KEEP and en[y][x] != KEEP for y in range(h) for x in range(w)):
        raise SystemExit("the Russian font uses 0x00000000: pick another KEEP value")
    OVERLAY.write_bytes(pngio.write(w, h, px))
    print(f"{OVERLAY}: {sum(c != KEEP for r in px for c in r)} pixels")


def main():
    if len(sys.argv) == 4 and sys.argv[1] == "--make-overlay":
        make_overlay(sys.argv[2], sys.argv[3])
        return 0
    if len(sys.argv) != 4 or sys.argv[1] not in ("deep", "gof1", "gof2"):
        print(__doc__)
        return 2
    game, jar, out = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])

    if game == "gof2":
        # Orange letters, dark outline, blue frame (hud_hull_alarm.png).
        save(out, "data/interface/hud_hull_alarm.png",
             *big_label("КОРПУС", (0xFFF77402, 0xFFF46302, 0xFFF98102, 0xFF0E1E29, 0xFF102C41), 0xFF144164))

    if game == "deep":
        # Red letters with a white outline (hull.png), no shading.
        save(out, "data/interface/hull.png",
             *big_label("КОРПУС", (0xFFFF0000, 0xFFFF0000, 0xFFFF0000, 0xFFFFFFFF, 0xFFFFFFFF), None, 2))
        # Gauge plates: 78x21, the label box inside the outline from x 19 to 76, rows 6 to 14; the
        # letters' top at row 8 (as the original's).
        for name, word in (("display_pressure", "ДАВЛЕНИЕ"), ("display_radiation", "РАДИАЦИЯ"),
                           ("display_warning_pressure", "ВНИМАНИЕ"), ("display_warning_radiation", "ВНИМАНИЕ")):
            path = f"data/interface/{name}.png"
            w, h, px = original(jar, path)
            paper = px[7][40]
            ink = next(c for c in px[8][19:77] if c != paper)
            relabel(px, (19, 6, 76, 14), word, SMALL, 1, ink, paper, 8)
            save(out, path, w, h, px)
        # The font with the fan translation's Cyrillic cells.
        w, h, px = original(jar, FONT)
        ow, oh, over = pngio.read(OVERLAY.read_bytes())
        if (w, h) != (ow, oh):
            raise SystemExit(f"{FONT}: {w}x{h}, the overlay {ow}x{oh}")
        save(out, FONT, w, h, [[o if o != KEEP else e for e, o in zip(er, orow)] for er, orow in zip(px, over)])

    if game == "gof1":
        # Rating bars: the faction names in the 21-pixel boxes at both ends, letters from row 4.
        for name in ("rating", "rating_small"):
            path = f"data/interface/{name}.png"
            w, h, px = original(jar, path)
            paper, ink = px[2][3], 0xFFFDFBFB
            relabel(px, (2, 4, 20, 8), "ВОССК", TINY, 1, ink, paper, 4)
            relabel(px, (w - 21, 4, w - 3, 8), "ТЕРРА", TINY, 1, ink, paper, 4)
            save(out, path, w, h, px)
    return 0


if __name__ == "__main__":
    sys.exit(main())
