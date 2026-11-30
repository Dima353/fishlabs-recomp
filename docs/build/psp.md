# Fishlabs Recomp for PlayStation Portable

### Build environment
1. Ubuntu 22.04 or later (native or WSL2) with Docker:
```bash
sudo apt-get update
sudo apt-get install -y git docker.io python3 cmake ffmpeg
```
   The pspdev toolchain runs in Docker (`cpp/cmake/Dockerfile.psp`); nothing else is installed on the host.
2. Clone the repository:
```bash
git clone https://github.com/Dima353/fishlabs-recomp.git
cd fishlabs-recomp
```

### Game files
Build from the English JARs (built into the programs, so the games run without them; the README lists the checked files and their names). Put them in one folder, for example `~/jars`, named `deep_submarine_odyssey.jar`, `galaxy_on_fire_3d.jar`, `galaxy_on_fire_2.jar` and `rally_master_pro.jar` (RallyMaster Pro's English text: also `rally_master_pro_connected.jar`; its HD textures and Russian co-driver: `rally_dirt3_hd.jar`); `python3 -I tools/find_jars.py <folder> --copy ~/jars` finds and renames them. A game whose JAR is missing is not built; without any JAR the build makes the engine preview (`deep`).

### Build
```bash
export FL_JAR_DEEP=$HOME/jars/deep_submarine_odyssey.jar
export FL_JAR_GOF1=$HOME/jars/galaxy_on_fire_3d.jar
export FL_JAR_GOF2=$HOME/jars/galaxy_on_fire_2.jar
export FL_JAR_RALLY=$HOME/jars/rally_master_pro.jar
export FL_JAR_RALLY_EN=$HOME/jars/rally_master_pro_connected.jar
export FL_JAR_RALLY_HD=$HOME/jars/rally_dirt3_hd.jar
```
```bash
cmake -P cpp/cmake/full_build.cmake
ONLY=psp bash tools/build_psp_3ds.sh out
```
`cmake -P cpp/cmake/full_build.cmake` makes the music SoundFont subset once.
The programs will be located at `out/psp/PSP/GAME/DEEP/EBOOT.PBP`, `GOF1/`, `GOF2/` and `RALLY/`.

### Install
1. Copy `PSP/GAME/<GAME>/` to the memory stick (custom firmware required).
2. The JAR is built in (a JAR of the same build next to `EBOOT.PBP` replaces it). Saves, `settings.cfg` and `log.txt` go there too.

### Notes
- Rendering uses sceGu at 480x272.
- Music uses the built-in SoundFont subset only: [soundfont.md](soundfont.md).
