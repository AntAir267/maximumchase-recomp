# Maximum Chase: Static Recompilation

A static recompilation of the original Xbox game **Maximum Chase** (Genki / Majesco,
2003) into a native Linux program. The game's x86 code is translated to C and compiled
for x86-64. The Xbox kernel is replaced by native code. The graphics chip, sound chip
and USB pads that the game's own libraries talk to are still simulated in software, the
graphics through Vulkan.

The runtime and the translator are [AntBox](https://github.com/AntAir267/antbox), a
shared Xbox toolkit built on [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) and
its [`takedawn` branch](https://github.com/xenophobentx/xboxrecomp/tree/takedawn). This
repository holds only this game's own part: the build, the entry point, a handful of
hand-checked function starts and native replacements, and test scripts.

> You must provide your own copy of the game. No game code or data is included here,
> and none is in the download: it builds the game from your copy, on your computer.

## Download (Linux, alpha)

**This is an early alpha: nobody we know of has played it from start to finish.** The
download is on the [releases page](https://github.com/AntAir267/maximumchase-recomp/releases).
It needs 64-bit Linux from 2024 or later (glibc 2.38), a graphics card with a Vulkan
driver, about 4.5 GB of free space, and your own copy of the US disc. Setup asks for
that copy and builds the game once, which takes 10 minutes or more on a slower PC.
[What works, what is not tested and the known problems](tools/release/NOTES.md).

## Status

- The logos, title, films, menus, music and film sound work. All ten stages start and
  run; the first one has been tested the most.
- Added to the original: 16:9 and 16:10 chases, a DISPLAY SETTING page in the game's
  own options, and QUIT on the main menu.
- Not tested: winning a chase and going on to the next stage, the ending, saving and
  carrying on, a second controller.
- Tested mostly by scripts, on AMD (RADV) and NVIDIA cards and the Steam Deck, on
  Linux only. The software renderer (`RECOMP_PB_BACKEND=cpu`) is a testing aid, not
  for playing.

## The game

`default.xbe` from the US disc, *Maximum Chase (USA)*:

| Property | Value |
|----------|-------|
| Title | MAXIMUM CHASE, 0x4D53002E, North America |
| Built | 2003-10-16, XDK 1.0.5558 |
| Base / entry | 0x00010000 / 0x00106591 |
| Kernel imports | 158 |
| SHA-1 | `d8b7c4decc472bdcf6c5fe093140b528f0b09459` |

Extract the whole disc (3.2 GB) into `game/`, so that `game/default.xbe` is there.

## Building (Linux)

Needs Python 3.10+, CMake, Ninja, Clang (20 preferred, with lld), and the development
files for SDL2, libepoxy, OpenSSL, ffmpeg, Vulkan, glslang and SPIRV-Tools.

```bash
python3 -m venv .venv && .venv/bin/pip install capstone==5.0.9
tools/build.sh            # fetches AntBox at ANTBOX_PIN, translates default.xbe, builds bin/maximumchase
bin/maximumchase --game-dir game
```

`tools/antbox.sh` (run by `tools/build.sh`) clones AntBox beside this folder as
`../antbox-pinned-<first 8 of the pin>`, at the commit in `ANTBOX_PIN`. The first build
translates the game into `src/game/recomp/gen/` (generated, never committed) and takes a
while; later builds reuse it until the toolkit, the config or the XBE changes.

Options: `--game-dir DIR` (default `game`), `--save-dir DIR` (default
`~/.local/share/maximumchase-native/save`), `--headless`.

## Test scripts

- `tools/run.sh NAME SECS`: a headless run; log and frame dumps in `work/runs/NAME`.
- `tools/release/smoke.sh PROGRAM GAME_DIR OUT_DIR [SECS]`: runs a built game headless and
  passes if it is still running and drawing at the end, with no crash or hang logged.
- `tools/menu-check.sh`: changes, keeps and resets every row of the DISPLAY SETTING page.
- `tools/stage1.sh NAME BACKEND SECS`: a headless run that presses Start until stage 1
  loads, then drives (`MC_STAGE=2..10`: that stage instead).
- `tools/ptrscan.py`, `tools/d3dscan.py`: analysis helpers used to find function
  starts and the D3D device.

## License

MIT, for this repository's own code only, not the game. Parts started from the
Double-S.T.E.A.L 2 and [Wreckless](https://github.com/AntAir267/wreckless-recomp)
recompilations and AntBox's new-game template, all MIT.
