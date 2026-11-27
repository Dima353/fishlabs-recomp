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
Build from the same English JARs the games will run from (the README lists the checked files and their names). Put them in one folder, for example `~/jars`, named `deep_submarine_odyssey.jar`, `galaxy_on_fire_3d.jar` and `galaxy_on_fire_2.jar`; `python3 -I tools/find_jars.py <folder> --copy ~/jars` finds and renames them. A game whose JAR is missing is not built; without any JAR the build makes the engine preview (`deep`).

### Build
```bash
cd cpp
cmake --preset linux -DFL_JARS_DIR=$HOME/jars -DFL_FULL_BUILD=ON
cmake --build --preset linux
```
The programs will be located at `build/linux/deep`, `gof1` and `gof2`. `ONLY=linux bash tools/build_all.sh out` does the same and copies them as `out/<game>-linux-x86_64`.

### Install
Put the program next to its JAR, or pass the folder or the `.jar` as the argument. On the Steam Deck copy both into any folder (for example `~/Games/fishlabs/`) and add the program to Steam as a non-Steam game.

### Notes
- Music: `-DFL_FULL_BUILD=ON` downloads GeneralUser GS once and builds the SoundFont subset into the games (needs ffmpeg; [soundfont.md](soundfont.md)). Without it, MIDI needs a `.sf2` next to the game.
- The program uses the system SDL2.
