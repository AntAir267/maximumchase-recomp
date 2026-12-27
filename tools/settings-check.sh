#!/bin/bash
# tools/settings-check.sh: are the settings kept between runs, and are the defaults unchanged?
# Three short runs with their own empty save folder, in a window,
# the overlay driven through RECOMP_OVERLAY_TEST:
#   1 fresh    no settings.toml: the game starts at the stock settings, and leaves no file.
#   2 change   Frame pacing (takes effect at once) and Resolution (after a restart) are each
#              moved one step right in the overlay: both must be in <save dir>/settings.toml.
#   3 restart  the overlay shows both values again, and the game starts at the new resolution.
# Results in work/settings-check/ (logs, page dumps, shots). Exit 0 = pass.
set -u
cd "$(dirname "$0")/.."
O=$PWD/work/settings-check; rm -rf "$O"; mkdir -p "$O/save"; S=$O/save/settings.toml
tools/build.sh > "$O/build.log" 2>&1 || { tail -20 "$O/build.log"; echo "settings: build failed"; exit 1; }
fail() { echo "settings: FAIL: $*"; exit 1; }

run() {     # run NAME SECS [overlay test line]...: the lines go in from 20 s, one every 0.7 s
    local n=$1 secs=$2; shift 2
    : > "$O/$n.keys"
    ( sleep 20; for l in "$@"; do echo "$l" >> "$O/$n.keys"; sleep 0.7; done ) & local p=$!
    RECOMP_OVERLAY_TEST=$O/$n.keys RECOMP_WATCHDOG_SECS=$((secs + 60)) \
        timeout -s TERM "$secs" bin/maximumchase --save-dir "$O/save" > "$O/$n.log" 2>&1
    local rc=$?
    kill $p 2>/dev/null; wait $p 2>/dev/null
    [ $rc = 124 ] || { tail -5 "$O/$n.log"; fail "run $n ended early (exit $rc)"; }
    ! grep -qE '\[CRASH\]|\[HANG\]' "$O/$n.log" || fail "run $n crashed or hung"
}
has() { grep -qF -- "$2" "$O/$1" || { cat "$O/$1" | tail -25; fail "$1 has no \"$2\""; }; }

# 1. No settings file: stock.
run fresh 40 "key f1" "state $O/fresh-display.txt" "key e" "state $O/fresh-graphics.txt" "key f1"
[ -s "$O/fresh-display.txt" ] || fail "the overlay didn't open"
has fresh.log "render.scale=1 present.filter=nearest present.fullscreen=0 present.pacing=sleep"
grep -q "present.spin_lead=" "$O/fresh.log" && fail "a spin before the vblank is on: the default changed"
has fresh-display.txt "Frame pacing = Automatic"
has fresh-graphics.txt "Resolution = 640x480"
! [ -e "$S" ] || ! grep -q '=' "$S" || { cat "$S"; fail "a run that changed nothing wrote settings"; }

# 2. Change two. How far down Frame pacing is depends on the display (an HDR one adds rows), so it is
#    counted from run 1's page; headers are skipped. Resolution is the first row on Graphics.
down=()
while read -r _ name; do
    [ "$name" = "Frame pacing = Automatic" ] && break
    down+=("key down")
done < <(sed 's/^> /  /' "$O/fresh-display.txt" | grep -E '^ +(setting|action|advanced): ' | sed 's/: - /: /')
run change 45 "key f1" "${down[@]}" "key right" "state $O/change-display.txt" \
    "key e" "key right" "state $O/change-graphics.txt" "key f1"
has change-display.txt "Frame pacing = Low latency"
has change-graphics.txt "Resolution = 960x720"
[ -s "$S" ] || fail "nothing was saved"
cat "$S"
has save/settings.toml 'frame_pacing = "low_latency"'
grep -qE '^render_scale = "720p"$' "$S" || fail "the resolution wasn't saved"

# 3. Restart: both are back, and the resolution is in force.
run restart 40 "key f1" "state $O/restart-display.txt" "key e" "state $O/restart-graphics.txt" "shot $O/restart.bmp" "key f1"
has restart-display.txt "Frame pacing = Low latency"
has restart-graphics.txt "Resolution = 960x720"
has restart.log "the picture is drawn at 960x720"
echo "settings: PASS (stock without a file; frame pacing and resolution kept over a restart)"
