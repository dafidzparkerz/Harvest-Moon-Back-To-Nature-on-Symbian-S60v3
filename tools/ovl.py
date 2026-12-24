#!/usr/bin/env python3
# ovl.py pc|arm: build/<target>/ovl.h (the overlays with their numbers in A_FILE) and src/gteops.h (the geometry commands in use)
import sys,os,re,glob
os.chdir(os.path.dirname(os.path.realpath(__file__))+'/..');sys.path.insert(0,'tools')
from layout import Elf;import build
T=sys.argv[1]
def put(f,t):
    if not os.path.exists(f) or open(f).read()!=t:open(f,'w').write(t)
if sys.argv[2:]==['gte']:
    ops=set()
    for f in glob.glob('build/lib/*.c'):ops|={int(x,16) for x in re.findall(r'GTE_CMD\(0x([0-9a-f]+)\)',open(f).read())}
    for f in glob.glob('build/%s/*/*.o'%T):
        for n,*_ in Elf(f).syms:
            if re.fullmatch(r'gte_0x[0-9a-f]{7}',n):ops.add(int(n[4:],16))
    put('src/gteops.h',' '.join('GF(0x%07x)'%o for o in sorted(ops|{0x0a00428,0x190003d}))+'\n');sys.exit()
mx=[0,0];r=[]
for p,d in build.OVL.items():
    s={n:v for n,v,z,i,sh in Elf('build/%s/%s.o'%(T,p)).syms};k=p in('SAVELOAD','SWIND');mx[k]=max(mx[k],s[p+'_data1']-s[p+'_data0']);r.append('X(%s, %d, %d)'%(p,int(d[:2]),k))
h='/* made by tools/ovl.py */\n#define OVL_N %d\n#define OVL_MAX0 %d\n#define OVL_MAX1 %d\n#define OVLS \\\n%s\n'%(len(r),mx[0]+64,mx[1]+64,' \\\n'.join(r))
h+='#define X(p, f, s) extern char p##_data0[], p##_data1[], p##_bss0[], p##_bss1[];\nOVLS\n#undef X\n#define X(p, f, s) { #p, f, s, p##_data0, p##_data1, p##_bss0, p##_bss1 },\nstatic const struct { const char *name; int file, slot; char *d0, *d1, *b0, *b1; } s_ovl[] = { OVLS };\n#undef X\n'
put('build/%s/ovl.h'%T,h);print('variables of the overlays: low up to %d, high up to %d bytes'%tuple(mx))
