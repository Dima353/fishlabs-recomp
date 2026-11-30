#!/bin/bash
# Builds Linux, Switch, Vita and PortMaster in one WSL Ubuntu 24.04 environment
# (devkitPro in /opt/devkitpro, VitaSDK in /usr/local/vitasdk, Docker, arm64 sysroot).
# Windows: cmake --preset windows from a VS 2022 developer prompt.
# Usage: tools/build_all.sh [output-dir]   ONLY="switch vita" picks platforms.
# Environment: FL_SYSROOT (PortMaster sysroot, default ~/arm64-sysroot),
#   FL_JAR_DEEP (DEEP JAR to translate into the build; empty: engine preview),
#   FL_JAR_GOF2 (Galaxy on Fire 2 JAR; empty: no gof2 build).
#   FL_JAR_GOF1 (Galaxy on Fire 1 JAR; empty: no gof1 build).
#   FL_JAR_RALLY (RallyMaster Pro full 240x320 JAR; empty: no rally build),
#   FL_JAR_RALLY_EN (its Connected release: the English text; empty: Russian only),
#   FL_JAR_RALLY_HD (the DiRT 3 HD mod: sounds and textures; empty: none).
set -u
root=${FL_SRC:-$(cd "$(dirname "$(realpath "$0")")/.." && pwd)}
version=$(sed -n 's/^project(fishlabs-recomp VERSION \([0-9.]*\).*/\1/p' "$root/cpp/CMakeLists.txt")
out=$(realpath -m "${1:-$HOME/fishlabs-recomp-out/$version}")
sysroot=${FL_SYSROOT:-$HOME/arm64-sysroot}
only=${ONLY:-"linux switch vita portmaster"}
export DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
export VITASDK=${VITASDK:-/usr/local/vitasdk}
export PATH="$VITASDK/bin:$PATH"
jobs=$(nproc)
gen_args=""
if [ -n "${FL_JAR_DEEP:-}" ]; then gen_args="-DFL_JAR_DEEP=$(realpath "$FL_JAR_DEEP")"; fi
if [ -n "${FL_JAR_GOF2:-}" ]; then gen_args="$gen_args -DFL_JAR_GOF2=$(realpath "$FL_JAR_GOF2")"; fi
if [ -n "${FL_JAR_GOF1:-}" ]; then gen_args="$gen_args -DFL_JAR_GOF1=$(realpath "$FL_JAR_GOF1")"; fi
if [ -n "${FL_JAR_RALLY:-}" ]; then gen_args="$gen_args -DFL_JAR_RALLY=$(realpath "$FL_JAR_RALLY")"; fi
if [ -n "${FL_JAR_RALLY_EN:-}" ]; then gen_args="$gen_args -DFL_JAR_RALLY_EN=$(realpath "$FL_JAR_RALLY_EN")"; fi
if [ -n "${FL_JAR_RALLY_HD:-}" ]; then gen_args="$gen_args -DFL_JAR_RALLY_HD=$(realpath "$FL_JAR_RALLY_HD")"; fi
games="deep"
if [ -n "${FL_JAR_GOF2:-}" ]; then games="$games gof2"; fi
if [ -n "${FL_JAR_GOF1:-}" ]; then games="$games gof1"; fi
if [ -n "${FL_JAR_RALLY:-}" ]; then games="$games rally"; fi
mkdir -p "$out/logs"
results=""

step() { # step <name> <command...>: run when selected, log to logs/<name>.log, keep going on failure
    name=$1; shift
    case " $only " in *" $name "*) ;; *) return;; esac
    echo "== $name"
    if (cd "$root/cpp" && "$@") > "$out/logs/$name.log" 2>&1; then results="$results\n  $name: OK"
    else results="$results\n  $name: FAILED (logs/$name.log)"; tail -n 15 "$out/logs/$name.log"; fi
}

linux() { cmake --preset linux $gen_args && cmake --build --preset linux -j"$jobs" && for g in $games; do cp ../build/linux/$g "$out/$g-linux-x86_64" || return 1; done; }
switch() { cmake --preset switch $gen_args && cmake --build --preset switch -j"$jobs" && for g in $games; do cp ../build/switch/$g.nro "$out/" || return 1; done; }
vita() { cmake --preset vita $gen_args && cmake --build --preset vita -j"$jobs" && for g in $games; do cp ../build/vita/$g.vpk "$out/" || return 1; done; }
portmaster() {
    # ubuntu:22.04 container: the 24.04 cross gcc needs a newer glibc than the 20.04 sysroot.
    mkdir -p "$HOME/.cache/fishlabs-portmaster"
    # The JARs are mounted into the container as /jars/<game>.jar.
    pm_mount=() pm_args=""
    for g in DEEP GOF1 GOF2 RALLY RALLY_EN RALLY_HD; do
        v="FL_JAR_$g"
        if [ -n "${!v:-}" ]; then
            pm_mount+=(-v "$(realpath "${!v}"):/jars/$g.jar:ro"); pm_args="$pm_args -D$v=/jars/$g.jar"
        fi
    done
    # set -e: any failed stage (packages, configure, build, each packaging) fails the step, and only
    # the games of this run ($games) are packaged, never a binary left in the cache (audit F19).
    docker run --rm -v "$root:/src" -v "$sysroot:/sysroot:ro" -v "$out:/out" "${pm_mount[@]}" \
        -v "$HOME/.cache/fishlabs-portmaster:/tmp/h" -e HOME=/tmp/h -e FL_SYSROOT=/sysroot -e PM_GAMES="$games" -w /src/cpp \
        ubuntu:22.04 bash -c 'set -e
            apt-get update -q
            DEBIAN_FRONTEND=noninteractive apt-get install -y -q cmake make python3 gcc-aarch64-linux-gnu g++-aarch64-linux-gnu >/dev/null
            cmake --preset portmaster '"$pm_args"'
            cmake --build --preset portmaster -j'"$jobs"'
            for g in $PM_GAMES; do
                case $g in deep) sh="Deep 3D Submarine Odyssey.sh";; gof1) sh="Galaxy on Fire.sh";; gof2) sh="Galaxy on Fire 2.sh";; rally) sh="Rally Master Pro.sh";; esac
                python3 ../tools/package_portmaster.py $g "$sh" /tmp/h/fishlabs-portmaster/$g /out/$g-portmaster.zip
            done'
}

step linux linux
step switch switch
step vita vita
step portmaster portmaster
echo -e "Results ($out):$results"
ls -la "$out"
case "$results" in *FAILED*) exit 1;; esac
