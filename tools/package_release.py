"""Packs the built games into one zip per game and platform: <out>/<platform>/<game>.zip.

  switch/gof2.zip      switch/gof2/gof2.nro         (unpack to the SD card root)
  vita/gof2.zip        gof2.vpk                     (the game makes ux0:data/GoF2_j2me/ itself)
  windows/gof2.zip     gof2.exe
  linux/gof2.zip       gof2-<version>-x86_64.AppImage
  portmaster/gof2.zip  the PortMaster package as built (tools/package_portmaster.py)
  psp/gof2.zip         PSP/GAME/GOF2/EBOOT.PBP      (when built)
  3ds/gof2.zip         3ds/gof2/gof2.3dsx, gof2.cia (when built)
  rally-hd-textures.zip  textures/*.png: RallyMaster Pro's DiRT 3 HD texture pack, for every
                       platform (unpack into the game's data folder); from a build made with
                       FL_JAR_RALLY_HD (<build>/rally_hd/port/textures, tools/make_rally_hd.py)

Reads what tools/build_all.sh, tools/package_appimage.sh, tools/build_psp_3ds.sh and the Windows
build left in <out>; a game missing on a platform is skipped. Usage: package_release.py <out>
"""
import sys
import zipfile
from pathlib import Path

GAMES = ("deep", "gof1", "gof2", "rally")


def pack(dest: Path, files):
    """files: (path on disk, name in the zip); nothing is written when one is missing."""
    files = [(src, arc) for src, arc in files]
    if not files or not all(src.is_file() for src, _ in files):
        return False
    dest.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(dest, "w", zipfile.ZIP_DEFLATED) as z:
        for src, arc in files:
            z.write(src, arc)
    print(f"{dest.relative_to(dest.parent.parent)}: {', '.join(arc for _, arc in files)}")
    return True


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "build/out")
    for g in GAMES:
        pack(out / "switch" / f"{g}.zip", [(out / f"{g}.nro", f"switch/{g}/{g}.nro")])
        pack(out / "vita" / f"{g}.zip", [(out / f"{g}.vpk", f"{g}.vpk")])
        pack(out / "windows" / f"{g}.zip", [(out / "windows" / f"{g}.exe", f"{g}.exe")])
        appimages = sorted(out.glob(f"{g}-*-x86_64.AppImage"))
        if appimages:
            pack(out / "linux" / f"{g}.zip", [(appimages[-1], appimages[-1].name)])
        pm = out / f"{g}-portmaster.zip"
        if pm.is_file():
            (out / "portmaster").mkdir(exist_ok=True)
            pm.replace(out / "portmaster" / f"{g}.zip")
            print(f"portmaster/{g}.zip: as built")
        pbp = out / "psp" / "PSP" / "GAME" / g.upper() / "EBOOT.PBP"
        if pbp.is_file():
            with zipfile.ZipFile(out / "psp" / f"{g}.zip", "w", zipfile.ZIP_DEFLATED) as z:
                for f in sorted(pbp.parent.rglob("*")):
                    if f.is_file():
                        z.write(f, f.relative_to(out / "psp").as_posix())
            print(f"psp/{g}.zip: PSP/GAME/{g.upper()}/")
        n3ds = [(out / "3ds" / "3ds" / g / f"{g}.3dsx", f"3ds/{g}/{g}.3dsx")]
        if (out / "3ds" / f"{g}.cia").is_file():
            n3ds.append((out / "3ds" / f"{g}.cia", f"{g}.cia"))
        pack(out / "3ds" / f"{g}.zip", n3ds)
    # The HD texture pack: the same pictures on every platform, from whichever build made them.
    for build in ("windows", "linux", "vita", "switch"):
        tex = sorted((out.parent / build / "rally_hd" / "port" / "textures").glob("*.png"))
        if tex:
            pack(out / "rally-hd-textures.zip", [(f, f"textures/{f.name}") for f in tex])
            break


if __name__ == "__main__":
    main()
