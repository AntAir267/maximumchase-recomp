#!/usr/bin/env bash
# Regenerate the recompiled C from default.xbe with antbox, the shared Xbox toolkit.
#
# The shape of wreckless-recomp's regen.sh (itself from doublesteal2-recomp's).
# Order matters: disasm rewrites functions.json from scratch, so any naming pass
# runs after it, and recomp last.
#
#   xbe_parser    section layout -> build/xr/analysis.json
#   disasm        every code section, never --text-only: without the XDK and CRI
#                 sections (D3D, DSOUND, XPP, PSGSFD*...) there are no function
#                 boundaries there and each function is glued to the next.
#   xdk names     the toolkit's XDK name list, by signature
#   func_id       library-function identification (CRT, XDK)
#   abi_analysis  calling convention / params / return type
#   recomp        emits the C into src/game/recomp/gen (gitignored)
#
# Usage: ./regen.sh [--disasm] [--analyze]
#   --disasm   run the disassembly again even if build/xr/disasm exists
#   --analyze  stop before recomp
#
# The toolkit is ../antbox-pinned-<pin>: antbox (AntAir267/antbox), detached at
# the commit in ANTBOX_PIN (XBOXRECOMP_DIR names another). Generated code only
# builds against the toolkit that generated it.

set -uo pipefail

MC="$(cd "$(dirname "$0")" && pwd)"
RECOMP="${XBOXRECOMP_DIR:-$MC/../antbox-pinned-$(head -c8 "$MC/ANTBOX_PIN")}"
PY="$MC/.venv/bin/python3"
XBE="$MC/game/default.xbe"
OUT="$MC/build/xr"
GEN="$MC/src/game/recomp/gen"

DISASM=0; ANALYZE=0
for a in "$@"; do
    case "$a" in
        --disasm) DISASM=1 ;;
        --analyze) ANALYZE=1 ;;
        *) echo "unknown option $a"; exit 2 ;;
    esac
done

[[ -f "$XBE" ]] || { echo "missing $XBE -- extract it from your own disc image"; exit 1; }
[[ -x "$PY" ]] || { echo "missing $PY -- tools/build.sh makes it"; exit 1; }
mkdir -p "$OUT"

# Seeds: entry points nothing in the code calls, so the detector cannot find them.
# Add them one at a time and verify each: an address that is not a function start
# truncates the function containing it. Each entry says how it was found.
SEEDS=()
[[ -f "$MC/config/seed_functions.json" ]] && SEEDS+=(--seed-functions "$MC/config/seed_functions.json")

if [[ $DISASM == 1 || ! -f "$OUT/disasm/functions.json" ]]; then
    echo "==> xbe_parser"
    (cd "$RECOMP" && "$PY" -m tools.xbe_parser "$XBE" \
        --json "$OUT/analysis.json" --quiet) || exit 1

    echo "==> disasm"
    (cd "$RECOMP" && "$PY" -m tools.disasm "$XBE" \
        --analysis-json "$OUT/analysis.json" "${SEEDS[@]}" \
        -o "$OUT/disasm" -v) > "$OUT/disasm.log" 2>&1 || { tail -20 "$OUT/disasm.log"; exit 1; }
    tr '\r' '\n' < "$OUT/disasm.log" | grep -E "Total functions|Reachable|Seeded" || true

    echo "==> xdk names"
    (cd "$RECOMP" && "$PY" tools/ghidra_naming/merge_names.py --apply \
        --names-json     tools/ghidra_naming/xdk_names.json \
        --functions-json "$OUT/disasm/functions.json") | tail -1
fi

echo "==> func_id"
(cd "$RECOMP" && "$PY" -m tools.func_id "$XBE" \
    --functions "$OUT/disasm/functions.json" \
    --strings   "$OUT/disasm/strings.json" \
    --xrefs     "$OUT/disasm/xrefs.json" \
    -o "$OUT/func_id") > "$OUT/func_id.log" 2>&1 || { tail -20 "$OUT/func_id.log"; exit 1; }
tail -1 "$OUT/func_id.log"

# ABI recovery. Without it every function is lifted as cdecl / 0 params /
# int-or-void, a guess the generated signatures then carry.
echo "==> abi_analysis"
(cd "$RECOMP" && "$PY" -m tools.abi_analysis "$XBE" \
    --functions  "$OUT/disasm/functions.json" \
    --identified "$OUT/func_id/identified_functions.json" \
    --output-dir "$OUT/abi") > "$OUT/abi.log" 2>&1 || { tail -20 "$OUT/abi.log"; exit 1; }
tail -1 "$OUT/abi.log"

[[ $ANALYZE == 1 ]] && { echo "==> analysis done (--analyze: no recomp)"; exit 0; }

# --split 250: 1000 functions per file does not build in 15 GB (Wreckless).
# Native replacements (config/manual_functions.json) are not emitted; the hooks
# file's sub_X are emitted as sub_X_gen.
MANUAL=()
[[ -f "$MC/config/manual_functions.json" ]] && MANUAL+=(--manual-functions "$MC/config/manual_functions.json")
SPIN=()
[[ -f "$MC/config/spin_waits.json" ]] && SPIN=(--spin-waits "$MC/config/spin_waits.json")
EXCL=()
[[ -f "$MC/src/game/recomp/recomp_hooks.c" ]] && EXCL=(--exclude-manual "$MC/src/game/recomp/recomp_hooks.c")
echo "==> recomp"
(cd "$RECOMP" && "$PY" -m tools.recomp "$XBE" --all --split 250 \
    --disasm-dir  "$OUT/disasm" \
    --func-id-dir "$OUT/func_id" \
    --abi-dir     "$OUT/abi" \
    --gen-dir     "$GEN" \
    "${MANUAL[@]}" \
    "${SPIN[@]}" \
    "${EXCL[@]}" \
    -o "$OUT/recomp") > "$OUT/recomp.log" 2>&1 || { tail -30 "$OUT/recomp.log"; exit 1; }
grep -E "unresolved|Complete|functions|failed" "$OUT/recomp.log" | tail -12

echo "==> done"
