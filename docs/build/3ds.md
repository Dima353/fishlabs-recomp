# Fishlabs Recomp for Nintendo 3DS

### Build environment
1. Ubuntu 22.04 or later (native or WSL2):
```bash
sudo apt-get update
sudo apt-get install -y git cmake make python3 ffmpeg
```
2. Install [devkitPro pacman](https://devkitpro.org/wiki/devkitPro_pacman) and the 3DS packages:
```bash
sudo dkp-pacman -S --needed 3ds-dev citro3d 3ds-cmake 3ds-pkg-config 3ds-zlib
export DEVKITPRO=/opt/devkitpro
export DEVKITARM=$DEVKITPRO/devkitARM
```
3. For the `.cia`, put `makerom` and `bannertool` on `PATH` (optional: without them only the `.3dsx` is made).
4. Clone the repository:
```bash
git clone https://github.com/Dima353/fishlabs-recomp.git
cd fishlabs-recomp
```

### Game files
Build from the English JARs (built into the programs, so the games run without them; the README lists the checked files and their names). Put them in one folder, for example `~/jars`, named `deep_submarine_odyssey.jar`, `galaxy_on_fire_3d.jar`, `galaxy_on_fire_2.jar` and `rally_master_pro.jar` (RallyMaster Pro's English text: also `rally_master_pro_connected.jar`; its HD textures and Russian co-driver: `rally_dirt3_hd.jar`); `python3 -I tools/find_jars.py <folder> --copy ~/jars` finds and renames them. A game whose JAR is missing is not built; without any JAR the build makes the engine preview (`deep`).

### Build
```bash
cd cpp
cmake --preset 3ds -DFL_JARS_DIR=$HOME/jars -DFL_FULL_BUILD=ON
cmake --build --preset 3ds
```
The programs will be located at `build/3ds/deep.3dsx`, `gof1.3dsx`, `gof2.3dsx` and `rally.3dsx` (and the `.cia` files). `ONLY=3ds bash tools/build_psp_3ds.sh out` builds them and lays them out in SD card folders.

### Install
1. Copy the `.3dsx` to `sdmc:/3ds/<game>/`, or install the `.cia`.
2. The JAR is built in. The data folder is `sdmc:/3ds/deep/`, `sdmc:/3ds/gof1/`, `sdmc:/3ds/gof2/` or `sdmc:/3ds/rally/` (both packages use the same folder; a JAR of the same build there replaces the built-in one). Saves, `settings.cfg` and `log.txt` go there too.

### Notes
- Rendering uses citro3d; a New 3DS is recommended.
- Music uses the built-in SoundFont subset only, made by `-DFL_FULL_BUILD=ON` (needs ffmpeg): [soundfont.md](soundfont.md).
