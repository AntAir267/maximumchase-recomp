#!/bin/bash
# tools/stage1.sh NAME BACKEND SECS: a headless run that reaches stage 1's start line by itself.
# It presses Start every 5 s from the title until the first story film (Movie/st1.sfd) opens,
# (MC_STAGE=2..10: that stage instead of the first)
# waits for the stage to load (DATSTAGE1), then holds RT to drive (DRIVE=0: stay parked).
# SKIPFILMS=1: keep pressing Start through the story films too (shorter runs and captures).
# BACKEND is RECOMP_PB_BACKEND (vulkan | native | cpu). EXTRA="K=V ..." adds runtime settings,
# e.g. EXTRA='RECOMP_TRACE=vk_draws=4300' or EXTRA='RECOMP_DEBUG=pb_ff_prog=0'.
# work/runs/NAME/stage1.secs: about when stage 1 started loading (s from the start).
# Dumps every 10 flips (EVERY=0: none) (they land ~220 flips apart on vulkan); log and frames in work/runs/NAME.
# Works with or without a save slot (SAVE=DIR, see run.sh): while there is none (nothing 3 deep
# under UDATA), it presses Up 2.5 s after each Start, so the title's save prompt is answered
# Yes rather than No (AntBox's fix, 2026-12-14; fixed timelines don't work). The start line is around flips
# 4200-4450 on vulkan (f224); cpu is slower (f240 or so). Parked, the chase fails
# at ~20 s and the RETRY / FILM / END CHASE menu shows: that's not a hang.
cd "$(dirname "$0")/.."
name=$1; be=$2; secs=$3; L=work/runs/$name/run.log
mkdir -p work; : > work/live-$name.txt
SV=${SAVE:-work/save}
# A save exists once something sits 3 deep under UDATA (the game makes an empty UDATA itself).
hassave() { [ -n "$(find "$SV/UDATA" -mindepth 3 -print -quit 2>/dev/null)" ]; }
( until [ -s $L ] && grep -q "press.tga" $L; do sleep 3; done; sleep 10
  for i in $(seq 1 600); do grep -q "Movie/st[0-9]*\.sfd" $L && break
    echo start:400 >> work/live-$name.txt; sleep 2.5
    hassave || echo up:200 >> work/live-$name.txt; sleep 2.5; done
  until grep -q "DATSTAGE1" $L; do [ "${SKIPFILMS:-0}" = 1 ] && { echo a:300 >> work/live-$name.txt; sleep 1; echo start:400 >> work/live-$name.txt; }; sleep 3; done
  echo $SECONDS > work/runs/$name/stage1.secs; sleep 60
  [ "${DRIVE:-1}" = 1 ] && while true; do echo rt:6000 >> work/live-$name.txt; sleep 7; done; sleep 100000 ) &
P=$!
EXTRA=${EXTRA:-}
env RECOMP_PB_BACKEND=$be RECOMP_PAD_LIVE=work/live-$name.txt EVERY=${EVERY:-10} $EXTRA tools/run.sh $name $secs
kill $P 2>/dev/null; pkill -P $P 2>/dev/null; true
