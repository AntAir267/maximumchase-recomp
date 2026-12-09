#!/bin/bash
# tools/stage1.sh NAME BACKEND SECS: a headless run that reaches stage 1's start line by itself.
# It presses Start every 5 s from the title until the first story film (Movie/st1.sfd) opens,
# waits for the stage to load (DATSTAGE1), then holds RT to drive (DRIVE=0: stay parked).
# BACKEND is RECOMP_PB_BACKEND (vulkan | native | cpu). EXTRA="K=V ..." adds runtime settings,
# e.g. EXTRA='RECOMP_TRACE=vk_draws=4300' or EXTRA='RECOMP_DEBUG=pb_ff_prog=0'.
# Dumps every 10 flips (they land ~220 flips apart on vulkan); log and frames in work/runs/NAME.
# Works with a save slot present (fixed timelines don't). The start line is around flips
# 4200-4450 on vulkan (f224); cpu is slower (f240 or so). Parked, the chase fails
# at ~20 s and the RETRY / FILM / END CHASE menu shows: that's not a hang.
cd "$(dirname "$0")/.."
name=$1; be=$2; secs=$3; L=work/runs/$name/run.log
mkdir -p work; : > work/live-$name.txt
( until [ -s $L ] && grep -q "press.tga" $L; do sleep 3; done; sleep 10
  for i in $(seq 1 600); do grep -q "Movie/st1.sfd" $L && break; echo start:400 >> work/live-$name.txt; sleep 5; done
  until grep -q "DATSTAGE1" $L; do sleep 3; done; sleep 60
  [ "${DRIVE:-1}" = 1 ] && while true; do echo rt:6000 >> work/live-$name.txt; sleep 7; done; sleep 100000 ) &
P=$!
EXTRA=${EXTRA:-}
env RECOMP_PB_BACKEND=$be RECOMP_PAD_LIVE=work/live-$name.txt EVERY=10 $EXTRA tools/run.sh $name $secs
kill $P 2>/dev/null; pkill -P $P 2>/dev/null; true
