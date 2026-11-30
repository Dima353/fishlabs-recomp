# Fishlabs Recomp for Windows

### Build environment
1. Install [Visual Studio 2022](https://visualstudio.microsoft.com/) with the "Desktop development with C++" workload (it includes CMake and Ninja).
2. Install [Python 3](https://www.python.org/downloads/) and make sure `python` is on `PATH`: the bytecode translator and the art scripts run at configure time. For the music install ffmpeg too: `winget install Gyan.FFmpeg` (open a new prompt afterwards).
3. Install [Git](https://git-scm.com/) and clone the repository:
```powershell
git clone https://github.com/Dima353/fishlabs-recomp.git
cd fishlabs-recomp
```

### Game files
Build from the English JARs (built into the programs, so the games run without them; the README lists the checked files and their names). Put them in one folder, for example `D:\jars`, named `deep_submarine_odyssey.jar`, `galaxy_on_fire_3d.jar`, `galaxy_on_fire_2.jar` and `rally_master_pro.jar` (RallyMaster Pro's English text: also `rally_master_pro_connected.jar`; its Russian co-driver and HD texture pack: `rally_dirt3_hd.jar`, the pack then in `build/windows/rally_hd/port/textures/`, see the README); `python -I tools/find_jars.py <folder> --copy D:\jars` finds and renames them. A game whose JAR is missing is not built; without any JAR the build makes the engine preview (`deep`).

### Build
Open "x64 Native Tools Command Prompt for VS 2022" in the repository and run:
```powershell
cd cpp
cmake --preset windows -DFL_JARS_DIR=D:/jars -DFL_FULL_BUILD=ON
cmake --build --preset windows
```
SDL2 and zlib are downloaded and linked statically. The programs will be located at `build/windows/deep.exe`, `gof1.exe`, `gof2.exe` and `rally.exe`.

### Install
The JAR is built in: run the program from any folder. Saves and `settings.cfg` are written to the working folder. A JAR of the same build in that folder, or a folder or `.jar` given as the argument, replaces the built-in one.

### Notes
- Music: `-DFL_FULL_BUILD=ON` downloads GeneralUser GS once and builds the SoundFont subset into the games (needs ffmpeg; [soundfont.md](soundfont.md)). Without it, MIDI needs a `.sf2` next to the game.
- `fl_inspect.exe` is a development tool, not needed to play.
