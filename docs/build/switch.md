# Fishlabs Recomp for Nintendo Switch

### Build environment
1. Ubuntu 22.04 or later (native or WSL2):
```bash
sudo apt-get update
sudo apt-get install -y git cmake ninja-build python3 ffmpeg
```
2. Install [devkitPro pacman](https://devkitpro.org/wiki/devkitPro_pacman) and the Switch packages:
```bash
sudo dkp-pacman -S --needed switch-dev switch-cmake switch-sdl2 switch-zlib switch-mesa
export DEVKITPRO=/opt/devkitpro
```
3. Clone the repository:
```bash
git clone https://github.com/Dima353/fishlabs-recomp.git
cd fishlabs-recomp
```

### Game files
Build from the English JARs (built into the programs, so the games run without them; the README lists the checked files and their names). Put them in one folder, for example `~/jars`, named `deep_submarine_odyssey.jar`, `galaxy_on_fire_3d.jar`, `galaxy_on_fire_2.jar` and `rally_master_pro.jar` (RallyMaster Pro's English text: also `rally_master_pro_connected.jar`; its HD textures and Russian co-driver: `rally_dirt3_hd.jar`); `python3 -I tools/find_jars.py <folder> --copy ~/jars` finds and renames them. A game whose JAR is missing is not built; without any JAR the build makes the engine preview (`deep`).

### Build
```bash
cd cpp
cmake --preset switch -DFL_JARS_DIR=$HOME/jars -DFL_FULL_BUILD=ON
cmake --build --preset switch
```
The programs will be located at `build/switch/deep.nro`, `gof1.nro`, `gof2.nro` and `rally.nro`. The NRO icon is drawn from the JAR's own icon (`tools/make_art.py`).

### Install
1. Copy the `.nro` anywhere under `sdmc:/switch/`.
2. The JAR is built in. Saves go to `sdmc:/switch/deep/`, `sdmc:/switch/gof1/`, `sdmc:/switch/gof2/` or `sdmc:/switch/rally/` (a JAR of the same build there replaces the built-in one); saves, `settings.cfg` and `log.txt` go there too.
3. Start it from the Homebrew Menu, preferably through a game (title override) for the full memory.

### Notes
- Music: `-DFL_FULL_BUILD=ON` downloads GeneralUser GS once and builds the SoundFont subset into the games (needs ffmpeg; [soundfont.md](soundfont.md)). Without it, MIDI needs a `.sf2` next to the game.
