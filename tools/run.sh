#!/usr/bin/env bash
# tools/run.sh NAME SECONDS [BIN] -- one headless bring-up run (wreckless-recomp's
# tools/run.sh); log and frame dumps in work/runs/NAME. Runtime settings are main.c's
# defaults; extra RECOMP_* settings come from the caller's environment. EVERY=N dumps
# every Nth flip (default 60; 0: no dumps). SAVE=DIR: the save folder (default work/save).
# WINDOW=1: in a window instead of headless.
set -u
cd "$(dirname "$0")/.."
name=$1; secs=${2:-60}; bin=${3:-bin/maximumchase}
out=work/runs/$name; rm -rf "$out"; mkdir -p "$out"
export RECOMP_WATCHDOG_SECS=${RECOMP_WATCHDOG_SECS:-$((secs + 60))}
export RECOMP_STUB_LOG=1 RECOMP_KERNEL_LOG_BUDGET=${RECOMP_KERNEL_LOG_BUDGET:-60}
[[ ${EVERY:-60} == 0 ]] || export RECOMP_FB_DUMP=$out/f RECOMP_FB_DUMP_FLIPS=${EVERY:-60}
timeout -s TERM "$secs" "$bin" $([ -n "${WINDOW:-}" ] || echo --headless) --save-dir "${SAVE:-work/save}" > "$out/run.log" 2>&1
echo "exit=$? lines=$(wc -l < "$out/run.log") dumps=$(ls "$out" | grep -c bmp)"
