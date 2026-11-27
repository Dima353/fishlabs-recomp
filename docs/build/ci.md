# Continuous integration

`.github/workflows/build.yml` builds every platform on GitHub Actions (Windows, Linux, Switch, Vita, PSP, 3DS, PortMaster) after a shared job that makes the SoundFont subset ([soundfont.md](soundfont.md)).

### Pushes and pull requests
The games are translated from their JARs at build time, and the repository holds no JAR. A plain run therefore builds the engine preview only (`deep` without game code): it checks that the engine, the front end and the packaging build on every platform.

### The games
1. Make a zip with your own JARs (any names: `tools/find_jars.py` sorts them by their manifest).
2. Keep it somewhere private that a URL reaches, for example as an asset of a release in a private repository.
3. Add the repository secrets:
   - `FL_JARS_URL`: the download URL. For a private GitHub release asset use its API URL `https://api.github.com/repos/<owner>/<repo>/releases/assets/<id>`.
   - `FL_JARS_TOKEN` (optional): sent as `Authorization: Bearer`, for example a fine-grained token with read access to that repository.
4. Run the workflow by hand: Actions → Build → Run workflow, with "games" checked.

`tools/ci_fetch_jars.py` downloads the zip and points the build at the JARs; the URL, the token and the files never reach the log.

### Artifacts
Builds made from JARs contain translated game code. They are uploaded as artifacts (kept 1 day) only when the repository is private; in a public repository such a run only checks that the games build. Engine preview builds are kept for 30 days.
