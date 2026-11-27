"""Build the Russian language pack of Galaxy on Fire 1 (cpp/lang/gof1/data/gb.lang).

Source: the Russian fan translation (ru.lang) of a later Symbian build (2005-2010: Survival, Quick game,
touch and accelerometer controls, lite version). Both files use the format GoF1 reads in
`ab.<init>` (docs/gof1/LANGUAGE.md): DataInputStream.readUTF strings back to back, read by index.
The Symbian file has 675 strings, the J2ME 1.1.2 data/gb.lang 539; strings were inserted and
removed, so the order shifts. The table below maps each gb.lang index to its Russian index; it was
made by aligning the two files and checked by hand. Strings with no Russian counterpart stay English.

Like the fan translations of DEEP and GoF2 (cpp/lang/deep, cpp/lang/gof2), the result is kept in
the source tree; the build embeds cpp/lang/gof1/data/gb.lang when it exists.

The fan text also names the same things differently from GoF2's Russian (Keith is "Кит" here,
"Кейт" there; cargo "Фрахт" / "Груз"; the currency "кредитки" / "кредиты"). FIXES and WORD_FIXES
bring the terms in line with GoF2 (docs/gof1/LANGUAGE.md); they are applied after the mapping.

Usage: python -I tools/make_gof1_ru.py <galaxy_on_fire JAR> <Symbian ru.lang> [out]
       python -I tools/make_gof1_ru.py --fix [gb.lang]   (apply the fixes to a built pack in place)
"""
import re
import struct
import sys
import zipfile
from pathlib import Path

GB_COUNT = 539
# (first gb index, first ru index, count): runs where the order matches.
RUNS = [
    (0, 0, 5),        # Start new game .. Help
    (5, 6, 1),        # Exit (ru 5 is "Info", a menu entry 1.1.2 lacks)
    (6, 564, 1),      # Music (ru 7 is "Sound"; ru 564 "Music" from the later sound options)
    (8, 8, 15),       # Language .. Credits
    (25, 24, 61),     # copyright .. Flight costs
    (86, 73, 1),      # OK
    (87, 85, 118),    # Planet .. the tutorial up to "Use the 1 button..."
    (205, 204, 6),    # tutorial: allies .. inverted steering
    (211, 203, 1),    # tutorial: auto fire
    (212, 211, 309),  # tutorial end, the story, missions, the client lines
    (521, 578, 1),    # "The RED button is for shooting!" (ru: "the big button")
    (522, 520, 17),   # client complaints, the help pages
]
# English kept: no Russian counterpart in the Symbian file.
KEEP_ENGLISH = {
    7: "Vibration (the Symbian build has no vibration option)",
    24: "key list of Help -> Controls (phone keys; the port draws its own button hints)",
}

# Whole strings replaced (gb.lang index: Russian), the terms GoF2's Russian uses.
FIXES = {
    3: "Настройки",           # Options (was "Параметры")
    22: "Авторы",             # Credits, the authors' list (was "Кредитки", the currency)
    28: "Игра сохранена.",    # Game saved. (was "Результат игры сохранён.")
    32: "Игра загружена.",    # Game loaded.
    58: "Щит",                # Shield (was "С. поле")
    89: "Повреждение",        # Damage (was "Поломка")
    94: "Броня",              # Armor (was "Бронирование")
    154: "Электроника",       # Electronics (was "Эл-роника")
}
# Words replaced in every string (whole words, case kept by listing both).
WORD_FIXES = [
    ("Кит", "Кейт"),          # Keith, as in GoF2
    ("Фрахт", "Груз"), ("фрахт", "груз"), ("фрахта", "груза"), ("фрахтом", "грузом"),
    ("Кредитки", "Кредиты"), ("кредитки", "кредиты"), ("кредиток", "кредитов"),
    ("ФРАХТ", "ГРУЗ"),        # the hangar tab named in the tip (194)
    ("Предметы, который", "Предметы, которые"), ("в наличие", "в наличии"),  # typos (194, 537)
]


def apply_fixes(strings: list) -> int:
    """Applies FIXES and WORD_FIXES to the pack's strings (bytes); returns how many changed."""
    changed = 0
    for i, s in enumerate(strings):
        text = s.decode("utf-8")
        new = FIXES.get(i, text)
        for old, rep in WORD_FIXES:
            new = re.sub(rf"(?<![\w-]){old}(?![\w-])", rep, new)
        if new != text:
            strings[i] = new.encode("utf-8")
            changed += 1
    return changed


def read_lang(data: bytes) -> list:
    out, i = [], 0
    while i + 2 <= len(data):
        n = struct.unpack(">H", data[i:i + 2])[0]
        out.append(data[i + 2:i + 2 + n])  # modified UTF-8 bytes, kept as they are
        i += 2 + n
    return out


def main() -> None:
    if len(sys.argv) >= 2 and sys.argv[1] == "--fix":
        path = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parent.parent / "cpp" / "lang" / "gof1" / "data" / "gb.lang"
        strings = read_lang(path.read_bytes())
        if len(strings) != GB_COUNT:
            sys.exit(f"{path}: {len(strings)} strings, expected {GB_COUNT}")
        n = apply_fixes(strings)
        path.write_bytes(b"".join(struct.pack(">H", len(s)) + s for s in strings))
        print(f"{n} strings changed -> {path}")
        return
    jar, ru_path = sys.argv[1], sys.argv[2]
    out = Path(sys.argv[3]) if len(sys.argv) > 3 else Path(__file__).resolve().parent.parent / "cpp" / "lang" / "gof1" / "data" / "gb.lang"
    gb = read_lang(zipfile.ZipFile(jar).read("data/gb.lang"))
    ru = read_lang(Path(ru_path).read_bytes())
    if len(gb) != GB_COUNT:
        sys.exit(f"data/gb.lang has {len(gb)} strings, the table is for {GB_COUNT} (Galaxy on Fire 1.1.2)")
    if len(ru) < 675:
        sys.exit(f"{ru_path}: {len(ru)} strings, expected the 675 of the Symbian ru.lang")
    result = list(gb)
    mapped = set()
    for g0, r0, n in RUNS:
        for k in range(n):
            result[g0 + k] = ru[r0 + k]
            mapped.add(g0 + k)
    # Help -> Controls labels: the Symbian file keeps them English; the same words exist as its
    # control names (ru 558 fire, 560 change weapon, 561 boost, 19 pause, 562 change camera).
    result[23] = b"\n".join([ru[558], ru[560], ru[561], ru[19], ru[562]])
    mapped.add(23)
    missing = sorted(set(range(GB_COUNT)) - mapped)
    if missing != sorted(KEEP_ENGLISH):
        sys.exit(f"unmapped strings {missing} differ from the documented list")
    apply_fixes(result)
    blob = b"".join(struct.pack(">H", len(s)) + s for s in result)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(blob)
    print(f"{GB_COUNT} strings ({GB_COUNT - len(KEEP_ENGLISH)} Russian) -> {out}")


if __name__ == "__main__":
    main()
