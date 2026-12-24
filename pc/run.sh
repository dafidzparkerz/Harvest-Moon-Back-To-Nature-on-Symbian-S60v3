#!/bin/bash
# run.sh NAME [columns]: runs build/run/NAME/s.txt with the PC test program and makes build/run/NAME.png of its pictures
cd "$(dirname "$(readlink -f "$0")")/.."; D=build/run/$1; rm -f $D/*.ppm; timeout ${TMO:-55} pc/hm ${DISC:-build/disc.bin} $D/s.txt $D > $D/stdout 2>&1; echo "$1: exit $?"; grep -vE '^(low|light|fog):|^libc|^STACK' $D/stdout | tail -${T:-12} | cut -c1-300
P=$(ls $D/s*.ppm 2>/dev/null); [ -n "$P" ] && python3 -I pc/show.py build/run/$1.png ${2:-4} $P
if grep -q ^BT $D/stdout; then ~/Android/Sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-addr2line -f -s -e build/hmpc $(grep ^BT $D/stdout | head -1 | cut -c4-) | paste - - | head -14; fi
