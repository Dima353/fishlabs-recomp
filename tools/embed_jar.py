#!/usr/bin/env python3
"""The game's JAR for the executable (cpp/CMakeLists.txt fl_embed_jar): a 4-byte little-endian
size, then the JAR as one zlib stream (deep::Jar::open_compressed). The output is rewritten only
when its bytes change, so a configure does not relink the games.

usage: embed_jar.py <game.jar> <out.jar.zlib>
"""
import os
import struct
import sys
import zlib


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as f:
        data = f.read()
    out = struct.pack("<I", len(data)) + zlib.compress(data, 9)
    path = sys.argv[2]
    if os.path.exists(path):
        with open(path, "rb") as f:
            if f.read() == out:
                return
    with open(path, "wb") as f:
        f.write(out)


if __name__ == "__main__":
    main()
