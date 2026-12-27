#!/usr/bin/env bash
# tools/build.sh [--regen] [--clean]: make the venv if missing, regenerate the C
# (--regen, or when src/game/recomp/gen is missing), configure build/linux and
# build bin/maximumchase. Output goes to work/. The venv needs capstone 5.0.9
# (README); game/ must hold the extracted disc.
set -u
cd "$(dirname "$0")/.."
mkdir -p work
JOBS="${JOBS:-$(nproc)}"

# RELEASE_BUILD_DIR: a folder with a built binary to use instead of building.
if [[ -n ${RELEASE_BUILD_DIR:-} ]]; then
    [[ -x $RELEASE_BUILD_DIR/maximumchase ]] || { echo "build: no maximumchase in $RELEASE_BUILD_DIR"; exit 1; }
    [[ -e game ]] || ln -s "$HOME/.local/share/maximumchase-native/game" game
    mkdir -p bin && cp -f "$RELEASE_BUILD_DIR/maximumchase" bin/maximumchase || exit 1
    echo "build: the build given ($RELEASE_BUILD_DIR/maximumchase), not building"
    exit 0
fi

[[ -x .venv/bin/python3 ]] || python3 -m venv .venv || exit 1
if ! .venv/bin/python3 -c "import capstone" 2>/dev/null; then   # also fills a bare venv a failed run left
    # A local wheelhouse, if there is one: capstone 5.0.9 for the translator.
    WH=${CAPSTONE_WHEELS:-.wheels}
    whl=$(ls "$WH"/capstone-5.0.9-*.whl 2>/dev/null | head -1)
    sp=$(echo .venv/lib/python3*/site-packages)
    # A wheel is a zip: unpack it into the venv (no pip needed, which some images lack).
    if [[ -n $whl ]] && python3 -m zipfile -e "$whl" "$sp" >/dev/null 2>&1; then
        :
    else
        echo "no capstone: run .venv/bin/pip install capstone==5.0.9"; exit 1
    fi
fi
.venv/bin/python3 -c "import capstone" || exit 1
[[ -e game ]] || ln -s "$HOME/.local/share/maximumchase-native/game" game
[[ -f game/default.xbe ]] || { echo "no game/default.xbe"; exit 1; }

regen=0; clean=0
for a in "$@"; do
    case "$a" in --regen) regen=1 ;; --clean) clean=1 ;; *) echo "unknown $a"; exit 2 ;; esac
done
[[ -d src/game/recomp/gen ]] || regen=1
# The generated C is gitignored, so each PC keeps its own: regenerate when what it was made
# from changed (the toolkit's generator code, the seeds and the other config, regen.sh, the
# XBE). The toolkit is hashed by content: a copy may have no .git.
# A candidate toolkit at third_party/antbox (gitignored, with .xcheck-ref) is used instead.
[[ -z ${XBOXRECOMP_DIR:-} && -f third_party/antbox/.xcheck-ref ]] && XBOXRECOMP_DIR=third_party/antbox
[[ -n ${XBOXRECOMP_DIR:-} ]] || tools/antbox.sh
TK=${XBOXRECOMP_DIR:-../antbox-pinned-$(head -c8 ANTBOX_PIN)}
export XBOXRECOMP_DIR=$(cd "$TK" && pwd)
stamp=$( { find $TK/tools/{recomp,disasm,func_id,abi_analysis,xbe_parser,ghidra_naming} \
             $TK/templates/runtime -type f \( -name '*.py' -o -name '*.json' -o -name '*.h' \) \
             2>/dev/null | sort | xargs cat 2>/dev/null; cat config/*.json regen.sh src/game/recomp/recomp_hooks.c;
           md5sum < game/default.xbe; } | md5sum | cut -c1-16 )
[[ "$(cat src/game/recomp/gen/.stamp 2>/dev/null)" == "$stamp" ]] || regen=1
if [[ $regen == 1 ]]; then
    rm -rf src/game/recomp/gen
    ./regen.sh --disasm > work/regen.log 2>&1 || { echo "regen failed (work/regen.log)"; tail -20 work/regen.log; exit 1; }
    tail -15 work/regen.log
    echo "$stamp" > src/game/recomp/gen/.stamp
fi

[[ $clean == 1 ]] && rm -rf build/linux
# A pin move changes the toolkit folder, but cmake keeps the one it was configured with:
# configure again when the cached XBOXRECOMP_DIR is not this one.
cached=$(sed -n 's/^XBOXRECOMP_DIR:PATH=//p' build/linux/CMakeCache.txt 2>/dev/null)
[[ -n $cached && $cached != "$XBOXRECOMP_DIR" ]] && { echo "toolkit moved ($cached -> $XBOXRECOMP_DIR): reconfiguring"; rm -rf build/linux; }
# The settings overlay and the enhancements layer: on, or both off with OVERLAY=0 (for comparing).
# A build folder made the other way (or before they were on) is configured again.
ov=ON; [[ ${OVERLAY:-1} == 0 ]] && ov=OFF
if [[ -f build/linux/build.ninja ]] && ! grep -q "^XBOXRECOMP_OVERLAY:BOOL=$ov\$" build/linux/CMakeCache.txt; then
    echo "overlay now $ov: reconfiguring"; rm -rf build/linux
fi
if [[ ! -f build/linux/build.ninja ]]; then
    CC=clang; CXX=clang++; LD=()
    if command -v clang-20 >/dev/null; then
        CC=clang-20; CXX=clang++-20
        LD=(-DCMAKE_EXE_LINKER_FLAGS=--ld-path=/usr/lib/llvm-20/bin/ld.lld)
    fi
    cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
          -DXBOXRECOMP_OVERLAY=$ov -DXBOXRECOMP_ENHANCE=$ov \
          -DXBOXRECOMP_DIR=$(cd "$TK" && pwd) -DCMAKE_C_COMPILER=$CC -DCMAKE_CXX_COMPILER=$CXX "${LD[@]}" \
          > work/configure.log 2>&1 || { echo "configure failed (work/configure.log)"; tail -30 work/configure.log; exit 1; }
fi
ninja -C build/linux -j"$JOBS" > work/build.log 2>&1 \
    || { echo "build failed (work/build.log)"; grep -E "error|undefined" work/build.log | head -30; tail -5 work/build.log; exit 1; }
ls -la bin/maximumchase
echo "build OK"
