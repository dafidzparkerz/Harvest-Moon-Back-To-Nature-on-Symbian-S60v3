#!/bin/bash
# q.sh STEP: all areas in four runs at a time -> build/run/q0..q3.log and one picture build/q.png
cd "$(dirname "$(readlink -f "$0")")/.."; S=${1:-1}; rm -rf build/run/q[0-3]
r(){ python3 pc/tourall.py $1 3 $2 $3 $S >/dev/null || return; CARD=${ST:-build/st} FAST=1 TMO=55 T=30 bash pc/run.sh $1 8 > build/run/$1.log 2>&1; }
r q0 ${2:-0} 64 & r q1 $((64+${2:-0})) 128 & r q2 $((128+${2:-0})) 192 & r q3 $((192+${2:-0})) 255 & wait
for i in 0 1 2 3; do echo "== q$i"; grep -v 'TITLE\|loaded\|exit 0' build/run/q$i.log | cut -c1-150 | head -${T:-12}; done
