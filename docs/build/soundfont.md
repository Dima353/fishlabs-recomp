# Music SoundFont

The games play MIDI music through TinySoundFont. Every build embeds a compressed subset of [GeneralUser GS](https://schristiancollins.com/generaluser.php) when `cpp/assets/soundfont/fishlabs.sf2.zlib` exists. The subset holds only the presets and notes the three games use, listed in the committed `cpp/dist/soundfont/used-notes.json`, so no game file is needed to make it. It is made once and kept for every later build.

### Build environment
Python 3 and ffmpeg on `PATH`:
- Linux or WSL2: `sudo apt-get install -y python3 ffmpeg`
- Windows: [Python 3](https://www.python.org/downloads/) and `winget install Gyan.FFmpeg` (open a new prompt afterwards)

### Build
Add `-DFL_FULL_BUILD=ON` to the configure command of any platform:
```bash
cmake --preset linux -DFL_JARS_DIR=$HOME/jars -DFL_FULL_BUILD=ON
```
When the subset is missing, CMake downloads GeneralUser GS 2.0.3 (32 MB, checked by its SHA-256) into `cpp/assets/soundfont/`, runs `tools/build_soundfont.py` and embeds the result. Platforms built by a container script (PortMaster, PSP) make it beforehand on the host, from the repository:
```bash
cmake -P cpp/cmake/full_build.cmake
```
The file will be located at `cpp/assets/soundfont/fishlabs.sf2.zlib`.

RallyMaster Pro has its own subset, `cpp/assets/soundfont/rally.sf2.zlib`, from `cpp/dist/soundfont/used-notes-rally.json`: its music uses 30 instruments the other games do not, which would make the shared subset four times larger. The same steps make both files.

### Notes
- Without the subset the configure step prints "Embedded SoundFont: none" and MIDI needs an external SoundFont.
- On Windows, Linux, Switch, Vita and PortMaster a full `GeneralUser-GS.sf2` or any `soundfont.sf2` next to the game replaces the built-in subset.
- By hand: `python3 tools/build_soundfont.py --used cpp/dist/soundfont/used-notes.json --source GeneralUser-GS.sf2 --ffmpeg "$(command -v ffmpeg)" --output cpp/assets/soundfont/fishlabs.sf2`.
- `--jar <game.jar> --save-used cpp/dist/soundfont/used-notes.json` makes the note list again from the games' MIDI files.
- The GeneralUser GS license: `cpp/dist/SOUNDFONT-LICENSE.txt`.
