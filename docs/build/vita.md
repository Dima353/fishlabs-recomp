# Fishlabs Recomp for PlayStation Vita

### Build environment
1. Ubuntu 22.04 or later (native or WSL2):
```bash
sudo apt-get update
sudo apt-get install -y git cmake ninja-build python3 curl ffmpeg
```
2. Install [VitaSDK](https://vitasdk.org/); its default packages include vitaGL:
```bash
export VITASDK=/usr/local/vitasdk
export PATH=$VITASDK/bin:$PATH
```
   The `vitasdk/vitasdk` Docker image works too (CI uses it).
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
cmake --preset vita -DFL_JARS_DIR=$HOME/jars -DFL_FULL_BUILD=ON
cmake --build --preset vita
```
The packages will be located at `build/vita/deep.vpk`, `gof1.vpk`, `gof2.vpk` and `rally.vpk`. The LiveArea art is drawn from the JAR (`tools/make_art.py`).

### Install
1. Install the `.vpk` with VitaShell.
2. The JAR is built in. The data folder is `ux0:data/Deep_j2me/`, `ux0:data/GoF1_j2me/`, `ux0:data/GoF2_j2me/` or `ux0:data/Rally_j2me/` (own names: other Vita ports of these games use `ux0:data/gof2/`); a JAR of the same build there replaces the built-in one. Saves, `settings.cfg` and `log.txt` go there too.
3. vitaGL needs `ur0:data/libshacccg.suprx` (extract it with [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D)).

### Notes
- Music: `-DFL_FULL_BUILD=ON` downloads GeneralUser GS once and builds the SoundFont subset into the games (needs ffmpeg; [soundfont.md](soundfont.md)). Without it, MIDI needs a `.sf2` next to the game.
