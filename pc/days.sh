#!/bin/bash
# days.sh SEED FIRST LAST: pc/days.py in the four seasons at once -> build/run/d0..d3.log, build/days.png (every STEP-th picture)
cd "$(dirname "$(readlink -f "$0")")/.."
d(){ python3 pc/days.py $1 $2 $3 $4 $5 > /dev/null; CARD=${ST:-build/st} FAST=1 T=30 bash pc/run.sh $1 12 > build/run/$1.log 2>&1; }
for i in 0 1 2 3; do d d$i $i $2 $3 $(($1+i)) & done; wait
for i in 0 1 2 3; do echo "== d$i"; grep -v 'TITLE\|loaded\|exit 0\|\] end\|program FARM' build/run/d$i.log | cut -c1-140; done
python3 -I pc/show.py build/days.png 14 $(ls build/run/d[0-3]/s*.ppm | awk "NR%${STEP:-1}==0")
