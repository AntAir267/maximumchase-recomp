# What the packager needs to know about this game

| | |
|---|---|
| Build | `tools/build.sh` (translates default.xbe, then CMake + Ninja with Clang) |
| CMake target, program | `maximumchase`, built as `bin/maximumchase` |
| Translated C | `src/game/recomp/gen` |
| Toolkit | AntBox at the commit in `ANTBOX_PIN` |
| Translation lists | `config/*.json`; the options are in `regen.sh`. The wrapped functions come from `src/game/recomp/recomp_hooks.c` (`--exclude-manual`), so the translation needs that file too |
| Start | `maximumchase --game-dir DIR --save-dir DIR`; `--headless` for no window |
| User folder | `$XDG_DATA_HOME/maximumchase-native`, or `~/.local/share/maximumchase-native`; saves in its `save/` |
| Settings | `save/settings.toml`, written by the game itself. Keep it, and all of `save/`, on every update |
| Game files | `tools/release/game.manifest.sha256`: 1,833 files, 3.2 GB, none optional; the game never writes to them |
| Smoke | `tools/release/smoke.sh PROGRAM GAME_DIR OUT_DIR [SECS]` (60 s, no input; fails on a hang) |
| Icon | `assets/icon.png`, drawn by `assets/make_icon.py` |
| Notes, version | `tools/release/NOTES.md`, `tools/release/VERSION` |
