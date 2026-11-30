# Fishlabs Recomp for Linux and Steam Deck

### Build environment
1. Ubuntu 22.04 or later (native or WSL2):
```bash
sudo apt-get update
sudo apt-get install -y git cmake ninja-build g++ python3 libsdl2-dev libgl-dev ffmpeg
```
2. Clone the repository:
```bash
git clone https://github.com/Dima353/fishlabs-recomp.git
cd fishlabs-recomp
```

### Game files
Build from the English JARs (built into the programs, so the games run without them; the README lists the checked files and their names). Put them in one folder, for example `~/jars`, named `deep_submarine_odyssey.jar`, `galaxy_on_fire_3d.jar`, `galaxy_on_fire_2.jar` and `rally_master_pro.jar` (RallyMaster Pro's English text: also `rally_master_pro_connected.jar`; its HD textures and Russian co-driver: `rally_dirt3_hd.jar`); `python3 -I tools/find_jars.py <folder> --copy ~/jars` finds and renames them. A game whose JAR is missing is not built; without any JAR the build makes the engine preview (`deep`).

### Build
```bash
cd cpp
cmake --preset linux -DFL_JARS_DIR=$HOME/jars -DFL_FULL_BUILD=ON
cmake --build --preset linux
```
The programs will be located at `build/linux/deep`, `gof1`, `gof2` and `rally`. `ONLY=linux bash tools/build_all.sh out` does the same and copies them as `out/<game>-linux-x86_64`.

### AppImage
A single file per game that runs on any current distribution and the Steam Deck (built in an `ubuntu:22.04` container with Docker; SDL2 is bundled):
```bash
export FL_JAR_DEEP=$HOME/jars/deep_submarine_odyssey.jar FL_JAR_GOF1=$HOME/jars/galaxy_on_fire_3d.jar FL_JAR_GOF2=$HOME/jars/galaxy_on_fire_2.jar
cmake -P cpp/cmake/full_build.cmake
bash tools/package_appimage.sh out
```
The packages will be located at `out/deep-<version>-x86_64.AppImage`, `gof1-…` and `gof2-…`.

### Install
The JAR is built in: run the program from any folder (saves and `settings.cfg` go to the working folder). A JAR of the same build in that folder, or a folder or `.jar` given as the argument, replaces the built-in one. On the Steam Deck copy the program into any folder (for example `~/Games/fishlabs/`) and add the program to Steam as a non-Steam game.

### Notes
- Music: `-DFL_FULL_BUILD=ON` downloads GeneralUser GS once and builds the SoundFont subset into the games (needs ffmpeg; [soundfont.md](soundfont.md)). Without it, MIDI needs a `.sf2` next to the game.
- The program uses the system SDL2.
