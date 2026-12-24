#!/bin/bash
# builds the test program build/hmpc (static 32 bit Linux, NDK compiler)
cd "$(dirname "$(readlink -f "$0")")/.."; set -e; N=~/Android/Sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/linux-x86_64/bin; W="-w -O1 -g -fno-pic -fno-omit-frame-pointer -fno-strict-aliasing -fwrapv -Wno-int-conversion -Wno-incompatible-function-pointer-types -Isrc -Ibuild/pc"
A="ENGINE DEBUG PDA FARM SAVELOAD MG1 MG2 MG3 MG4 MG5 TITLE STAFF SWIND MCARD"
python3 tools/build.py pc | tail -${TAIL:-40}; [ ${PIPESTATUS[0]} = 0 ]; python3 tools/objc.py; bash tools/lib.sh pc; python3 tools/layout.py pc > build/pc/layout.log
python3 tools/ovl.py pc gte; bash tools/link.sh pc $A; python3 tools/ovl.py pc; mkdir -p build/pc/hle
p=; for f in hle gte gpu spu state popup; do $N/i686-linux-android21-clang $W -fsigned-char -std=gnu99 -ffreestanding -fno-builtin -nostdinc -Isrc/shim $XH -c src/$f.c -o build/pc/hle/$f.o & p="$p $!"; done; for i in $p; do wait $i; done
$N/i686-linux-android21-clang $W -c pc/main.c -o build/pc/main.o; rm -f build/pc/hle/main.o build/pc/hle/id.o
echo "const unsigned g_buildId = 0x$(cat build/pc/hle/*.o build/pc/*.o build/pc/lib/*.o | md5sum | head -c 8);" > build/pc/id.c; $N/i686-linux-android21-clang -c build/pc/id.c -o build/pc/hle/id.o; ld -m elf_i386 -r -T src/state.ld -o build/pc/core.o build/pc/lib/*.o build/pc/hle/*.o; rm -f build/pc/id.o
$N/i686-linux-android21-clang -static -Wl,-Tdata=0x0c000000 $(for x in $A; do echo build/pc/$x.o; done) build/pc/core.o build/pc/main.o -o build/hmpc 2>&1 | grep -E 'error|>>>' | head -${LN:-60}; ls -la build/hmpc
