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
> and there is no download: you build it from your own disc.

## Status: early development, not playable yet

**Development stage: bring-up.** It boots and reaches gameplay, but the 3D world is
drawn wrong with the AntBox version this repository builds with. Nobody has played it
in a window yet: everything below comes from scripted, headless test runs.

What works (scripted runs, AntBox 2026-11-24 release, public commit `6c71b2d8`):
- Boot: the Majesco and Genki logo films, the title screen, and the live-action
  intro, all through the game's own video decoder. No crash in 150-second runs.
- The controller: it is found and polled; Start passes the title and the save-data
  screen; the menus take the pad; rumble reaches the host.
- NEW GAME, the first story film, then stage 1: the car drives, steers and crashes,
  and the HUD works.

What doesn't, yet:
- **Stage 1's world draws wrong**: the city shows only as fragments at the top of the
  screen, with sky and a black wedge where it should be. The fixes are in AntBox and
  have been tested with this game (the whole city, the textured road, driving and
  crashes draw right), but they aren't in a public AntBox release yet. This repository
  moves to that release when it's out.
- The software renderer (`RECOMP_PB_BACKEND=cpu`, a testing aid) draws stage 1's
  road flat grey.

Not tested at all:
- Playing it by hand in a window, with a controller or the keyboard.
- Sound (the test runs have no audio capture).
- Anything past the start of stage 1; a second controller; the game's options.
- The Steam Deck: one headless build and boot to the save-data screen, never played.

Run so far on a Radeon 880M/890M (RADV) and an NVIDIA RTX 4070, Linux only.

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
- `tools/smoke.sh [SECS]`: builds, runs headless, and passes if the game is still
  running at the end, wrote frames and logged no crash.
- `tools/stage1.sh NAME BACKEND SECS`: a headless run that presses Start until stage 1
  loads, then drives.
- `tools/ptrscan.py`, `tools/d3dscan.py`: analysis helpers used to find function
  starts and the D3D device.

## License

MIT, for this repository's own code only, not the game. Parts started from the
Double-S.T.E.A.L 2 and [Wreckless](https://github.com/AntAir267/wreckless-recomp)
recompilations and AntBox's new-game template, all MIT.
