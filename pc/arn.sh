#!/bin/bash
# arn.sh NAME [first blank] [pictures]: build/run/NAME/s.txt with the phone's code in the emulator -> build/arn/NAME.png; with a blank: the time each function takes from there on
cd "$(dirname "$(readlink -f "$0")")/.."; O=build/arn/$1; C0=${CARD:-$O/card}; mkdir -p $O $C0; rm -f $O/*.ppm; ln -sf "$(readlink -f ${DISC:-build/disc.bin})" $C0/disc.bin
python3 - build/run/$1/s.txt > $O/script <<'P'
import sys
K={n:1<<i for i,n in enumerate('SELECT L3 R3 START UP RIGHT DOWN LEFT L2 R2 L1 R1 TRI CIR X SQR STATE'.split())};E=[];D=[]
for l in open(sys.argv[1]):
    w=l.split()
    if len(w)<2:continue
    t=int(w[0])
    if w[1]=='shot':D.append((t,'shot s%05d'%t))
    elif w[1]=='end':D.append((t,'end'))
    else:b=sum(K[k] for k in w[1].split('+'));E.append((t,t+(int(w[2]) if len(w)>2 else 4),b))
for t in sorted({x for e in E for x in e[:2]}):
    b=0
    for s,e,k in E:
        if s<=t<e:b|=k
    D.append((t,'%x'%b))
end=[t for t,x in D if x=='end'][0]
for t,x in sorted(D,key=lambda q:q[0]):
    if t<=end:print(t,x)
P
[ -n "$2" ] && export FROMVB=$2 NPIC=${3:-60}
timeout ${LIM:-100} ${ARUN:-build/arun} build/arm/${AT:-port}.elf $C0 $O/script $O > $O/stdout 2>&1; echo "$1: status $?"; tail -${T:-12} $O/stdout | cut -c1-200; P=$(ls $O/s*.ppm 2>/dev/null); [ -n "$P" ] && python3 -I pc/show.py build/arn/$1.png ${C:-6} $P
