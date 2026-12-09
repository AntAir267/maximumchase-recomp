#!/usr/bin/env bash
# tools/smoke.sh [SECS]: the short headless smoke route. Builds, runs the game headless for SECS (default 60) with no input (logos, then the
# title film), and passes when it is still running at the end, wrote frames, and logged no crash.
set -u
cd "$(dirname "$0")/.."
secs=${1:-60}; mkdir -p work
tools/build.sh > work/smoke-build.log 2>&1 || { tail -20 work/smoke-build.log; echo "smoke: build failed"; exit 1; }
EVERY=60 tools/run.sh smoke "$secs" | tee work/smoke-run.txt
log=work/runs/smoke/run.log
rc=$(sed -n 's/^exit=\([0-9]*\).*/\1/p' work/smoke-run.txt)
dumps=$(ls work/runs/smoke | grep -c bmp)
[[ $rc == 124 ]] || { tail -20 "$log"; echo "smoke: the game ended early (exit $rc)"; exit 1; }
grep -q '\[CRASH\]' "$log" && { grep -m3 '\[CRASH\]' "$log"; echo "smoke: crash logged"; exit 1; }
(( dumps >= 10 )) || { echo "smoke: only $dumps frames in ${secs}s"; exit 1; }
echo "smoke: PASS ($dumps frames in ${secs}s)"
