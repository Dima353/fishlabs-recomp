#!/usr/bin/env python3
"""Finds the JARs of the games in a folder by their manifest, whatever their file names.

Usage: python3 tools/find_jars.py <folder> [--env FILE] [--copy DIR]
Prints FL_JAR_DEEP=..., FL_JAR_GOF1=..., FL_JAR_GOF2=..., FL_JAR_RALLY=..., FL_JAR_RALLY_EN=..., FL_JAR_RALLY_HD=... for each game found (the MIDlet class of
MIDlet-1, and Mascot Capsule .mbac files rather than JSR-184 .m3g ones). With --env the lines are
appended to FILE (GitHub Actions: "$GITHUB_ENV"). With --copy the JARs are copied into DIR under the
names the port builds from and looks for: deep_submarine_odyssey.jar, galaxy_on_fire_3d.jar,
galaxy_on_fire_2.jar, rally_master_pro.jar (RallyMaster Pro: Main.MainMIDlet, the full 240x320 release
with data/interface/interface240/ and the track layouts t1..t18) and rally_master_pro_connected.jar
(the "Connected" 240x320 release: only its English text is used) and rally_dirt3_hd.jar (the
DiRT 3 HD mod of the Nokia build: its sounds and textures are used). Several JARs of one game: the English one is taken, else the first by name
(the Russian texts are built into the port).
"""
import shutil
import sys
import zipfile
from pathlib import Path

MIDLETS = {"DeepMIDlet": "DEEP", "GOFMIDlet": "GOF1", "GOF2MIDlet": "GOF2", "MainMIDlet": "RALLY"}
JAR_NAMES = {"DEEP": "deep_submarine_odyssey.jar", "GOF1": "galaxy_on_fire_3d.jar", "GOF2": "galaxy_on_fire_2.jar", "RALLY": "rally_master_pro.jar", "RALLY_EN": "rally_master_pro_connected.jar",
             "RALLY_HD": "rally_dirt3_hd.jar"}


def midlet_class(manifest):
    text = manifest.replace("\r", "").replace("\n ", "")
    for line in text.split("\n"):
        if line.startswith("MIDlet-1:"):
            cls = line.split(",")[-1].strip()
            return cls.replace("/", ".").split(".")[-1]
    return ""


def english(z):
    """True when the game's text looks Latin (the port's language detection, roughly)."""
    cyr = lat = 0
    for n in z.namelist():
        if n.startswith("data/") and n.endswith(".lang"):
            b = z.read(n)
            cyr += b.count(b"\xd0") + b.count(b"\xd1")
            lat += sum(1 for c in b if 65 <= c <= 90 or 97 <= c <= 122)
    return cyr * 4 <= lat


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    found = {}
    for jar in sorted(Path(sys.argv[1]).rglob("*")):
        if jar.suffix.lower() != ".jar":
            continue
        try:
            with zipfile.ZipFile(jar) as z:
                game = MIDLETS.get(midlet_class(z.read("META-INF/MANIFEST.MF").decode("latin-1")))
                names = z.namelist()
                if not game or not any(n.endswith(".mbac") or n.endswith(".aem") for n in names):
                    continue
                if any(n.endswith(".aem") for n in names) and "data/jsr/textures/texturzi.png" not in names:
                    continue  # the Nokia builds' own engine: not the port's
                # "MainMIDlet" is a common name: RallyMaster Pro's 240x320 build has its interface240 art.
                # The DiRT 3 HD mod (on the Nokia JSR-184 build): its sounds and textures only.
                if game == "RALLY" and "data/jsr/textures/texturzi.png" in names:
                    game = "RALLY_HD"
                elif game == "RALLY" and not any(n.startswith("data/interface/interface240/") for n in names):
                    continue
                # The Connected release has 2 track layouts and an online module: its English text only.
                if game == "RALLY" and "data/v3/tracks/t3.w3t" not in names:
                    if "Connected/data/gb.lang" not in names or "data/gb.lang" not in names:
                        continue
                    game = "RALLY_EN"
                # English first, then a JAR already under the port's name.
                score = (2 if english(z) else 0) + (1 if jar.name == JAR_NAMES[game] else 0)
        except (OSError, KeyError, zipfile.BadZipFile):
            continue
        if game not in found or score > found[game][1]:
            found[game] = (jar.resolve(), score)
    lines = [f"FL_JAR_{g}={found[g][0].as_posix()}" for g in sorted(found)]
    print("\n".join(lines))
    if "--copy" in sys.argv:
        dest = Path(sys.argv[sys.argv.index("--copy") + 1])
        dest.mkdir(parents=True, exist_ok=True)
        for g in sorted(found):
            target = dest / JAR_NAMES[g]
            if target.resolve() != found[g][0]:
                shutil.copyfile(found[g][0], target)
            print(f"{found[g][0].name} -> {target.as_posix()}" + ("" if found[g][1] >= 2 else " (not English)"))
    if "--env" in sys.argv:
        with open(sys.argv[sys.argv.index("--env") + 1], "a", encoding="utf-8") as f:
            f.write("".join(l + "\n" for l in lines))
    return 0


if __name__ == "__main__":
    sys.exit(main())
