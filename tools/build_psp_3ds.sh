#!/bin/bash
# PSP and 3DS builds in WSL Ubuntu 24.04: 3DS with devkitPro in /opt/devkitpro, PSP in the pspdev
# Docker image (cpp/cmake/Dockerfile.psp). Usage: tools/build_psp_3ds.sh [output-dir]
# ONLY="psp" / ONLY="3ds" picks one; FL_JAR_DEEP / FL_JAR_GOF1 / FL_JAR_GOF2 / FL_JAR_RALLY=<jar> translate those games
# (FL_JAR_RALLY_EN: rally's English text, from its Connected release).
set -u
root=${FL_SRC:-$(cd "$(dirname "$(realpath "$0")")/.." && pwd)}
out=$(realpath -m "${1:-$root/build/out-psp-3ds}")
only=${ONLY:-"psp 3ds"}
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro} DEVKITARM=${DEVKITARM:-/opt/devkitpro/devkitARM}
jobs=$(nproc)
mkdir -p "$out/logs"
results=""
step() {
    name=$1; shift
    case " $only " in *" $name "*) ;; *) return;; esac
    echo "== $name"
    if "$@" > "$out/logs/$name.log" 2>&1; then results="$results\n  $name: OK"
    else results="$results\n  $name: FAILED (logs/$name.log)"; tail -n 20 "$out/logs/$name.log"; fi
}
# The games whose JAR is given (FL_JAR_DEEP / FL_JAR_GOF1 / FL_JAR_GOF2); DEEP alone builds as the
# engine preview without one.
games=""
for g in deep gof1 gof2 rally; do
    v="FL_JAR_$(echo $g | tr a-z A-Z)"
    if [ -n "${!v:-}" ]; then games="$games $g"; fi
done
[ -n "$games" ] || games="deep"
psp() {
    jar_mount=() jar_args=""
    for g in $games; do
        v="FL_JAR_$(echo $g | tr a-z A-Z)"
        if [ -n "${!v:-}" ]; then
            jar_mount+=(-v "$(realpath "${!v}"):/jars/$g.jar:ro"); jar_args="$jar_args -D$v=/jars/$g.jar"
        fi
    done
    if [ -n "${FL_JAR_RALLY_EN:-}" ]; then
        jar_mount+=(-v "$(realpath "$FL_JAR_RALLY_EN"):/jars/rally_en.jar:ro"); jar_args="$jar_args -DFL_JAR_RALLY_EN=/jars/rally_en.jar"
    fi
    if [ -n "${FL_JAR_RALLY_HD:-}" ]; then
        jar_mount+=(-v "$(realpath "$FL_JAR_RALLY_HD"):/jars/rally_hd.jar:ro"); jar_args="$jar_args -DFL_JAR_RALLY_HD=/jars/rally_hd.jar"
    fi
    docker build -q -t fishlabs-psp -f "$root/cpp/cmake/Dockerfile.psp" "$root/cpp/cmake" &&
    docker run --rm -v "$root:/src" "${jar_mount[@]}" -w /src/cpp fishlabs-psp sh -c \
        "cmake --preset psp $jar_args && cmake --build --preset psp -j$jobs" || return 1
    for g in $games; do
        G=$(echo $g | tr a-z A-Z)
        mkdir -p "$out/psp/PSP/GAME/$G" && cp "$root/build/psp/eboot/$G/EBOOT.PBP" "$out/psp/PSP/GAME/$G/" || return 1
    done
}
n3ds() {
    jar_args=""
    for g in $games; do
        v="FL_JAR_$(echo $g | tr a-z A-Z)"
        if [ -n "${!v:-}" ]; then jar_args="$jar_args -D$v=$(realpath "${!v}")"; fi
    done
    if [ -n "${FL_JAR_RALLY_EN:-}" ]; then jar_args="$jar_args -DFL_JAR_RALLY_EN=$(realpath "$FL_JAR_RALLY_EN")"; fi
    if [ -n "${FL_JAR_RALLY_HD:-}" ]; then jar_args="$jar_args -DFL_JAR_RALLY_HD=$(realpath "$FL_JAR_RALLY_HD")"; fi
    (cd "$root/cpp" && cmake --preset 3ds $jar_args && cmake --build --preset 3ds -j"$jobs") || return 1
    for g in $games; do
        mkdir -p "$out/3ds/3ds/$g" && cp "$root/build/3ds/$g.3dsx" "$out/3ds/3ds/$g/" || return 1
        [ ! -f "$root/build/3ds/$g.cia" ] || cp "$root/build/3ds/$g.cia" "$out/3ds/" || return 1
    done
}
step psp psp
step 3ds n3ds
echo -e "Results ($out):$results"
find "$out" -name "EBOOT.PBP" -o -name "*.3dsx" -o -name "*.cia" | xargs -r ls -la
case "$results" in *FAILED*) exit 1;; esac
