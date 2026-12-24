#!/bin/bash
# link.sh pc|arm PROG...: build/<tgt>/<PROG>/*.o -> build/<tgt>/<PROG>.o, one object; of the overlays only the names that another program asks for stay visible (build/<tgt>/keep, made here)
cd "$(dirname "$(readlink -f "$0")")/.."; T=$1; shift; N=~/Android/Sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/linux-x86_64/bin
if [ $T = arm ]; then . ~/symbian/env.sh; LD=arm-none-symbianelf-ld; else LD="ld -m elf_i386"; fi
python3 - $T "$@" > build/$T/keep.new <<'P'
import sys,glob;sys.path.insert(0,'tools')
from layout import Elf
D={};U={}
for p in sys.argv[2:]:
    d=D[p]=set();u=set()
    for o in glob.glob('build/%s/%s/*.o'%(sys.argv[1],p)):
        for n,v,z,inf,sh in Elf(o).syms:
            if n and inf>>4:(d if sh else u).add(n)
    U[p]=u-d
for p in D:
    for n in sorted(D[p]):
        if any(n in U[q] for q in U if q!=p):print(p,n)
P
cmp -s build/$T/keep.new build/$T/keep || mv build/$T/keep.new build/$T/keep
one() { local P=$1 O=build/$T/$1.o L=src/prog.ld; [ $P = ENGINE ] && L=src/engine.ld
 if [ -f $O ] && [ $O -nt $L ] && [ $O -nt tools/link.sh ] && [ $O -nt build/$T/$P.lay ] && [ $O -nt build/$T/keep ] && [ -z "$(find build/$T/$P -name '*.o' -newer $O | head -1)" ]; then return 0; fi
 sed -e "/@LAYOUT@/{r build/$T/$P.lay
d}" $L | sed "s/@P@/$P/g" > build/$T/$P.ld; $LD -r -T build/$T/$P.ld -o $O.t $(ls build/$T/$P/*.o) || return 1
 local R="--redefine-sym main=game_main" s; for s in abs close open read write lseek erase format firstfile strcat strcmp strcpy strlen strncmp strncpy toupper sprintf printf rename; do R="$R --redefine-sym $s=hle_$s"; done
 [ $T = pc ] || R="$R --remove-section=.ARM.exidx* --remove-section=.rel.ARM.exidx* --remove-section=.ARM.attributes"
 if [ $P = ENGINE ]; then $N/llvm-objcopy --wildcard $R $O.t $O; else local K=; for s in ${P}_data0 ${P}_data1 ${P}_bss0 ${P}_bss1 $(sed -n "s/^$P //p" build/$T/keep); do K="$K --keep-global-symbol=$s"; done; $N/llvm-objcopy $R $O.t $O.u && $N/llvm-objcopy $K $O.u $O; fi
 rm -f $O.t $O.u; [ $T = pc ] || python3 -I tools/secalign.py $O; }
export -f one; export T LD N PATH; printf '%s\n' "$@" | xargs -P4 -I{} bash -c 'one {} || echo "failed: {}"' | tee build/$T/link.log; ! grep -q ^failed build/$T/link.log
