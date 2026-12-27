#!/usr/bin/env bash
# tools/release/smoke.sh PROGRAM GAME_DIR OUT_DIR [SECS]: does a built game start and keep drawing? For the
# download's clean-machine test, so it builds nothing and needs only bash and coreutils. Headless, no input,
# an empty save folder in OUT_DIR: the logo films, then the title film.
# Fails when the game ends before SECS (default 60), logs a crash or a hang, writes fewer than 10 pictures
# (MIN_DUMPS), stops writing them (the newest over 15 s old at the end), or keeps writing the same one (the
# last 5 alike). Prove it: RECOMP_DEBUG=crash_test=hang:40 must FAIL.
set -u
bin=${1:?program} game=${2:?game folder} out=${3:?output folder} secs=${4:-60}
[[ -x $bin && -f $game/default.xbe ]] || { echo "smoke: no $bin or no $game/default.xbe"; exit 1; }
[[ ! -e $out/smoke ]] || { echo "smoke: $out/smoke is already there"; exit 1; }
mkdir -p "$out/smoke/save" || exit 1
log=$out/smoke/run.log
RECOMP_FB_DUMP=$out/smoke/f RECOMP_FB_DUMP_FLIPS=60 timeout -s TERM -k 10 "$secs" \
    "$bin" --headless --game-dir "$game" --save-dir "$out/smoke/save" > "$log" 2>&1
rc=$? now=$(date +%s)
fail() { tail -15 "$log"; echo "smoke: FAIL: $1"; exit 1; }
grep -aqE '\[HANG\]|\[CRASH\] report:|ABI VIOLATION' "$log" && fail "a crash or a hang in the log"
[[ $rc == 124 ]] || fail "the game ended early or would not stop (exit $rc)"
mapfile -t f < <(ls -tr "$out"/smoke/f*.bmp 2>/dev/null)
n=${#f[@]}
(( n >= ${MIN_DUMPS:-10} )) || fail "only $n pictures in $secs s"
age=$(( now - $(stat -c %Y "${f[n-1]}") ))
(( age <= 15 )) || fail "the last picture is $age s old: the game stopped drawing"
[[ $(md5sum "${f[@]: -5}" | cut -d' ' -f1 | sort -u | wc -l) -gt 1 ]] || fail "the last 5 pictures are the same"
echo "smoke: PASS ($n pictures in $secs s)"
