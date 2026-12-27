#!/bin/bash
# tools/release/build.sh TARGET STAGE: Maximum Chase's hook for the AntTools packager (AntTools release/hooks/antbox.sh)
set -euo pipefail
PROGRAM=maximumchase
GEN=src/game/recomp/gen
OBJ=src/game
CMAKE_ARGS=(-DMC_BIN_DIR=/build/game/build/rel/bin)
. "$ANT_REL_HOOKS/antbox.sh"
