#!/bin/bash
# mkst.sh: the save states of the tests anew (build/st: 1 farm at the start of the opening, 2 later there, 3 the first morning in the house); needed after each build that changed code
cd "$(dirname "$(readlink -f "$0")")/.."; [ build/st/states/slot3 -nt build/hmpc ] || { rm -rf build/st/states; mkdir -p build/st; CARD=build/st FAST=1 bash pc/run.sh mk 4 | grep saved; }
