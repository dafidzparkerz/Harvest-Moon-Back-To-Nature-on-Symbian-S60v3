#!/bin/bash
# r.sh NAME SLOT "KEYS" [step]: go1.py + run.sh from the states in build/st
cd "$(dirname "$(readlink -f "$0")")/.."; python3 pc/go1.py "$1" "$2" "$3" "${4:-60}"; CARD=${ST:-build/st} FAST=1 T=${T:-6} bash pc/run.sh $1 ${COL:-6} | grep -vE 'TITLE|loaded|result|exit 0|\] end'
