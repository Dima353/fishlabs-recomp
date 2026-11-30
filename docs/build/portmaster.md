# Fishlabs Recomp for PortMaster (ARM64 handhelds)

### Build environment
1. Ubuntu 22.04 or later (native or WSL2) with Docker and qemu:
```bash
sudo apt-get update
sudo apt-get install -y git docker.io python3 wget binfmt-support qemu-user-static cmake ffmpeg
```
2. Clone the repository:
```bash
git clone https://github.com/Dima353/fishlabs-recomp.git
cd fishlabs-recomp
```
3. Make the arm64 Ubuntu 20.04 sysroot with SDL2 2.32.0 (about 10 minutes under qemu):
```bash
sudo sh tools/make_portmaster_sysroot.sh $HOME/arm64-sysroot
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
FL_SYSROOT=$HOME/arm64-sysroot ONLY=portmaster bash tools/build_all.sh out
```
`cmake -P cpp/cmake/full_build.cmake` downloads GeneralUser GS once and makes the music SoundFont subset (`cpp/assets/soundfont/`), which the build embeds.
The cross build runs in an `ubuntu:22.04` container. The packages will be located at `out/deep-portmaster.zip`, `gof1-portmaster.zip`, `gof2-portmaster.zip` and `rally-portmaster.zip`.

### Install
1. Unzip the package into the `ports/` folder of the SD card.
2. The JAR is built in. Saves go to `ports/deep/`, `ports/gof1/`, `ports/gof2/` or `ports/rally/` (a JAR of the same build there replaces the built-in one); saves and `settings.cfg` go there too.

### Notes
- Music: the container has no ffmpeg, so make the SoundFont subset once on the host first (below). Without it, MIDI needs a `.sf2` next to the game.
