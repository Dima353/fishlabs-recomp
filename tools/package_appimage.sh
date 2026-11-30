#!/bin/bash
# Linux AppImages of the games, built in an ubuntu:22.04 container (glibc 2.35: runs on current
# distributions and the Steam Deck); linuxdeploy bundles SDL2 and the other shared libraries.
# Needs Docker. The JARs as for every build: FL_JAR_DEEP, FL_JAR_GOF1, FL_JAR_GOF2, FL_JAR_RALLY
# (one is enough; FL_JAR_RALLY_EN / FL_JAR_RALLY_HD add rally's English text and the HD mod).
# Usage: tools/package_appimage.sh [output-dir]
# The packages hold the game code translated from your JAR: keep them to yourself (README, Legal).
set -eu
root=$(cd "$(dirname "$(realpath "$0")")/.." && pwd)
out=$(realpath -m "${1:-$root/build/out}")
version=$(sed -n 's/^project(fishlabs-recomp VERSION \([0-9.]*\).*/\1/p' "$root/cpp/CMakeLists.txt")
mkdir -p "$out" "$HOME/.cache/fishlabs-appimage"
mounts=() args=() games=""
for g in DEEP GOF1 GOF2 RALLY RALLY_EN RALLY_HD; do
    var=FL_JAR_$g
    jar=${!var:-}
    [ -n "$jar" ] || continue
    jar=$(realpath "$jar")
    id=$(echo "$g" | tr 'A-Z' 'a-z')
    mounts+=(-v "$jar:/jars/$id.jar:ro")
    args+=("-DFL_JAR_$g=/jars/$id.jar")
    case $g in RALLY_*) ;; *) games="$games $id";; esac  # rally's English text and HD mod: no game of their own
done
[ -n "$games" ] || { echo "set FL_JAR_DEEP / FL_JAR_GOF1 / FL_JAR_GOF2" >&2; exit 1; }
docker run --rm -v "$root:/src" -v "$out:/out" "${mounts[@]}" -v "$HOME/.cache/fishlabs-appimage:/cache" \
    -e GAMES="$games" -e VERSION="$version" -e ARGS="${args[*]}" ubuntu:22.04 bash -euc '
export DEBIAN_FRONTEND=noninteractive
apt-get update -q >/dev/null
apt-get install -y -q cmake ninja-build g++ python3 libsdl2-dev libgl-dev wget file >/dev/null
tool=/cache/linuxdeploy-x86_64.AppImage
[ -x "$tool" ] || { wget -q -O "$tool" https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage; chmod +x "$tool"; }
b=/cache/build
cmake -S /src/cpp -B "$b" -G Ninja -DCMAKE_BUILD_TYPE=Release -DFL_FETCH_DEPS=ON -DFL_FETCH_SDL=OFF $ARGS
cmake --build "$b"
declare -A NAME=([deep]="Deep 3D Submarine Odyssey" [gof1]="Galaxy on Fire" [gof2]="Galaxy on Fire 2" [rally]="Rally Master Pro")
for g in $GAMES; do
    app=/tmp/AppDir-$g
    rm -rf "$app"
    mkdir -p "$app/usr/share/doc/$g"
    cp /src/cpp/dist/SOUNDFONT-LICENSE.txt "$app/usr/share/doc/$g/"
    printf "[Desktop Entry]\nType=Application\nName=%s\nExec=%s\nIcon=%s\nCategories=Game;\nTerminal=false\n" "${NAME[$g]}" "$g" "$g" > /tmp/$g.desktop
    icon=/tmp/$g.png
    python3 -I /src/tools/make_art.py $g /jars/$g.jar /tmp/art-$g >/dev/null
    cp /tmp/art-$g/vita_icon0.png "$icon"
    (cd /tmp && APPIMAGE_EXTRACT_AND_RUN=1 LINUXDEPLOY_OUTPUT_VERSION="$VERSION" "$tool" --appdir "$app" \
        --executable "$b/$g" --desktop-file /tmp/$g.desktop --icon-file "$icon" --output appimage >/dev/null)
    mv -f /tmp/*-"$VERSION"-x86_64.AppImage "/out/$g-$VERSION-x86_64.AppImage"
done
chmod a+rw /out/*.AppImage
'
ls -l "$out"/*.AppImage
