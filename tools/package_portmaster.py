"""Builds <game>.zip for PortMaster from cpp/dist/portmaster and the aarch64 binary.

Usage: python3 tools/package_portmaster.py <game id> <launcher.sh> <aarch64 binary> <output.zip>
The launcher is named after the game ("Galaxy on Fire 2.sh"). The screenshot (port.json "image") is
the one tools/make_art.py made from the JAR in the build folder (<binary dir>/art/<game>/screenshot.png);
without a JAR at build time the package has none.
"""
import pathlib
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
DIST = ROOT / "cpp" / "dist" / "portmaster"


def add(archive, source, name, executable=False):
    info = zipfile.ZipInfo(name)
    info.compress_type = zipfile.ZIP_DEFLATED
    info.external_attr = (0o100755 if executable else 0o100644) << 16  # keep scripts executable
    data = source.read_bytes()
    if source.suffix in (".sh", ".md", ".json"):
        data = data.replace(b"\r\n", b"\n")  # the device's bash rejects CRLF scripts
    archive.writestr(info, data)


def main():
    game, launcher, binary, output = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3]), pathlib.Path(sys.argv[4])
    screenshot = binary.parent / "art" / game / "screenshot.png"
    with zipfile.ZipFile(output, "w") as archive:
        add(archive, DIST / launcher, launcher, executable=True)
        for item in sorted((DIST / game).iterdir()):
            add(archive, item, f"{game}/{item.name}")
        add(archive, binary, f"{game}/{game}.aarch64", executable=True)
        if screenshot.exists():
            add(archive, screenshot, f"{game}/screenshot.png")
    print(output, output.stat().st_size)


if __name__ == "__main__":
    main()
