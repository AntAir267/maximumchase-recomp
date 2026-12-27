#!/bin/bash
# tools/menu-check.sh [BIN]: the DISPLAY SETTING page of the game's OPTIONS menu, three headless runs
# on a save folder of its own:
#   change   every row is changed; the last one is changed again and undone with B
#   restart  the page must open with what the first run set; then its DEFAULT
#   stock    the page must open with the defaults; TV SIZE is set to TYPE B first
# Compares the page's own log lines ([DISPLAY SETTING] open / set / undone / default). A run that
# never gets to the page, or never leaves it, fails. Frames: work/runs/menu-*/ (every 30 flips).
# The presses are timed (RECOMP_PAD_SCRIPT), with seconds to spare; a much slower PC may miss them.
# WINDOW=1: in a window, where FRAME PACING is offered too; shots of the window itself,
# work/runs/menu-*/window.bmp, once the first run has changed every row.
set -u
cd "$(dirname "$0")/.."
BIN=${1:-}
export SAVE=work/save-menu EVERY=${EVERY:-30}
rm -rf "$SAVE"
fail=0
rows=5
if [ -n "${WINDOW:-}" ]; then
    rows=6
    # Only the script's presses, not a controller of this PC.
    export WINDOW RECOMP_DEBUG=pad_script_only=1 RECOMP_OVERLAY_TEST=$PWD/work/menu-ovl
fi
say() { echo "menu-check: $*"; }
bad() { say "FAIL: $*"; fail=1; }

# Past the two questions about a save, to OPTIONS; then the buttons given, 1.5 s apart ("." waits).
go() { # name, buttons
    local s=15000:start:200,17500:up:200,20000:start:200,28000:a:200,31000:up:200,33000:a:200,42000:down:200,44000:a:200
    local t=53000 b
    for b in $2; do
        [ "$b" = . ] || s+=,$t:$b:150
        t=$((t + 1500))
    done
    if [ -n "${WINDOW:-}" ]; then       # a shot 9 s before the end: the page, still open
        : > work/menu-ovl
        ( sleep $((t / 1000 - ${3:-9})); echo "shot $PWD/work/runs/$1/window.bmp" >> work/menu-ovl ) &
    fi
    RECOMP_PAD_SCRIPT=$s tools/run.sh "$1" $((t / 1000 + 6)) $BIN > /dev/null
    wait
    [ "$(wc -l < "work/runs/$1/run.log")" -gt 100 ] || bad "$1: the game stopped before its first picture (no display?)"
    grep -aqE 'CRASH|ABI VIOLATION' "work/runs/$1/run.log" && bad "$1: crash or register damage, see its run.log"
    [ "$(lines "$1" closed | wc -l)" = 1 ] || bad "$1: the page was not opened and left"
}
lines() { grep -a "^\[DISPLAY SETTING\] $2" "work/runs/$1/run.log" | sed "s/^\[DISPLAY SETTING\] $2 *//; s/ (after a restart)$//"; }
same() { # what, expected, got
    if [ -n "$2" ] && [ "$2" = "$3" ]; then say "ok: $1"; else bad "$1"; diff <(echo "$2") <(echo "$3"); fi
}

page="up up a . . . ."
row="a right a down"
more=$(printf "$row %.0s" $(seq $((rows - 4))))
go menu-change "$page $more $row $row $row a right a a right b . . . . . . down a . . ."
downs=$(printf 'down %.0s' $(seq $rows))
go menu-restart "$page $downs left a . . b . . ."
go menu-stock "down down a right a down down down down down down down a . . . . b . . ."

n=$(lines menu-change open | wc -l)
[ "$n" = $rows ] || bad "$n rows on the page, not $rows"
set4=$(lines menu-change set | head -$rows)
[ "$n" = 0 ] || same "every row opened with one value and was set to another" "$n" \
    "$(paste -d'|' <(lines menu-change open) <(echo "$set4") | awk -F'|' '$1 != $2' | wc -l)"
same "B put the old value back" "$(echo "$set4" | tail -1)" "$(lines menu-change undone)"
# RESOLUTION keeps its height; its width is the next start's shape, and WIDESCREEN was changed after it.
tall() { sed 's/^\(RESOLUTION = \)[0-9]*x/\1x/'; }
same "the values are there after a restart" "$(echo "$set4" | tall)" "$(lines menu-restart open | tall)"
same "DEFAULT gives the first values" "$(lines menu-change open)" "$(lines menu-restart default)"
same "and they are there after a restart" "$(lines menu-change open)" "$(lines menu-stock open)"
[ $fail = 0 ] && say PASS || say FAIL
exit $fail
