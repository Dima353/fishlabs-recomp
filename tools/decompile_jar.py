#!/usr/bin/env python3
"""Dump every class of a J2ME JAR with javap and turn the dumps into readable pseudo-code.

Usage: py -I decompile_jar.py <game.jar> <reference-dir> [--javap PATH]

Writes <reference-dir>/javap/<class>.txt (raw `javap -c -p -constants`, the authoritative text),
<reference-dir>/pseudo/<class>.txt (javap_pseudo.py output, easier to read but it can miss
methods with throws / static initialisers), <reference-dir>/statics/<class>.txt (constant
arrays from `static {}`), and <reference-dir>/inventory.txt (classes and resources with sizes).
Needs a JDK (javap). Nothing is written next to the JAR.
"""
import argparse
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent


def find_javap(explicit):
    if explicit:
        return explicit
    found = shutil.which("javap")
    if found:
        return found
    for base in (Path("C:/Program Files/Eclipse Adoptium"), Path("C:/Program Files/Java"), Path("/usr/lib/jvm")):
        if base.is_dir():
            for candidate in sorted(base.glob("*/bin/javap*"), reverse=True):
                return str(candidate)
    sys.exit("javap not found: install a JDK or pass --javap")


def run_py(script, *args):
    return subprocess.run([sys.executable, "-I", str(HERE / script), *map(str, args)],
                          capture_output=True, text=True, encoding="utf-8").stdout


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("jar")
    ap.add_argument("out")
    ap.add_argument("--javap")
    args = ap.parse_args()
    jar, out = Path(args.jar).resolve(), Path(args.out).resolve()
    javap = find_javap(args.javap)
    with zipfile.ZipFile(jar) as z:
        infos = z.infolist()
    classes = sorted(i.filename[:-6].replace("/", ".") for i in infos if i.filename.endswith(".class"))
    for sub in ("javap", "pseudo", "statics"):
        (out / sub).mkdir(parents=True, exist_ok=True)
    for name in classes:
        dump = subprocess.run([javap, "-c", "-p", "-constants", "-classpath", str(jar), name],
                              capture_output=True, text=True, encoding="utf-8")
        if dump.returncode:
            print(f"javap failed for {name}: {dump.stderr.strip()}", file=sys.stderr)
            continue
        stem = name.replace(".", "_")
        raw = out / "javap" / f"{stem}.txt"
        raw.write_text(dump.stdout, encoding="utf-8")
        (out / "pseudo" / f"{stem}.txt").write_text(run_py("javap_pseudo.py", raw), encoding="utf-8")
        statics = run_py("javap_statics.py", raw)
        if statics.strip():
            (out / "statics" / f"{stem}.txt").write_text(statics, encoding="utf-8")
    lines = [f"JAR {jar.name}: {len(classes)} classes, {len(infos)} entries", ""]
    for i in sorted(infos, key=lambda i: i.filename):
        lines.append(f"{i.file_size:9d} {i.compress_size:9d}  {i.filename}")
    (out / "inventory.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"{len(classes)} classes -> {out}")


if __name__ == "__main__":
    main()
