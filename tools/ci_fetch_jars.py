#!/usr/bin/env python3
"""CI: fetches the player's JARs from private storage and points the build at them.

Usage: python3 tools/ci_fetch_jars.py <folder>
Environment: FL_JARS_URL (a .zip with the JARs, any names, or one .jar), FL_JARS_TOKEN (optional,
sent as "Authorization: Bearer"; for a private GitHub release asset use its API URL
https://api.github.com/repos/<owner>/<repo>/releases/assets/<id> with a fine-grained token).
The JARs found by tools/find_jars.py are copied to <folder> under the names the port looks for
(deep_submarine_odyssey.jar, galaxy_on_fire_3d.jar, galaxy_on_fire_2.jar, rally_master_pro.jar, rally_master_pro_connected.jar, rally_dirt3_hd.jar) and
FL_JAR_DEEP / FL_JAR_GOF1 / FL_JAR_GOF2 / FL_JAR_RALLY / FL_JAR_RALLY_EN / FL_JAR_RALLY_HD are added to $GITHUB_ENV. The URL, the token and the files
never reach the log or the artifacts.
"""
import io
import os
import shutil
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path

JAR_NAMES = {"deep": "deep_submarine_odyssey.jar", "gof1": "galaxy_on_fire_3d.jar", "gof2": "galaxy_on_fire_2.jar", "rally": "rally_master_pro.jar", "rally_en": "rally_master_pro_connected.jar", "rally_hd": "rally_dirt3_hd.jar"}


def main():
    out = Path(sys.argv[1]).resolve()
    url = os.environ.get("FL_JARS_URL", "")
    if not url:
        print("FL_JARS_URL is not set: add it as a repository secret (docs/build/ci.md)", file=sys.stderr)
        return 1
    req = urllib.request.Request(url, headers={"Accept": "application/octet-stream", "User-Agent": "fishlabs-recomp-ci"})
    if os.environ.get("FL_JARS_TOKEN"):
        req.add_header("Authorization", "Bearer " + os.environ["FL_JARS_TOKEN"])
    try:
        data = urllib.request.urlopen(req, timeout=120).read()
    except Exception as e:  # noqa: BLE001 - only the kind of error, never the URL
        print(f"download failed: {type(e).__name__}", file=sys.stderr)
        return 1
    raw = out / "raw"
    shutil.rmtree(out, ignore_errors=True)
    raw.mkdir(parents=True)
    z = zipfile.ZipFile(io.BytesIO(data))
    if "META-INF/MANIFEST.MF" in z.namelist():  # a single JAR
        (raw / "game.jar").write_bytes(data)
    else:
        for n in z.namelist():
            if n.lower().endswith(".jar") and not n.startswith("/") and ".." not in n:
                (raw / Path(n).name).write_bytes(z.read(n))
    found = subprocess.run([sys.executable, "-I", "-X", "utf8", str(Path(__file__).with_name("find_jars.py")), str(raw)],
                           check=True, capture_output=True, text=True, encoding="utf-8").stdout.splitlines()
    env = os.environ.get("GITHUB_ENV")
    games = []
    for line in found:  # KEY=path, one per line: the path may hold spaces (audit F20)
        if "=" not in line:
            continue
        key, path = line.split("=", 1)
        game = key[len("FL_JAR_"):].lower()
        target = out / JAR_NAMES[game]
        shutil.copyfile(path, target)
        games.append(game)
        if env:
            with open(env, "a", encoding="utf-8") as f:
                f.write(f"{key}={target.as_posix()}\n")
    print("games:", " ".join(games) or "none")
    return 0 if games else 1


if __name__ == "__main__":
    sys.exit(main())
