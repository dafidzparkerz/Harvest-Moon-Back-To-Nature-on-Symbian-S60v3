#!/usr/bin/env python3
# layout.py pc|arm [PROG ...]: where every variable goes. The game relies on neighbours here and there, and the comparison with the original needs the same places, so each variable
# gets the address it has in the byte exact MIPS build (../ref: program.map says where the sections of a file lie, the object file where the variable is in them).
# Writes build/<target>/<PROG>.lay for the linker script
import sys,os,re,struct,glob
os.chdir(os.path.dirname(os.path.realpath(__file__))+'/..');sys.path.insert(0,'tools')
R='../ref/'
class Elf:
    def __init__(s,f):
        d=s.d=open(f,'rb').read();so,=struct.unpack_from('<I',d,32);n,x=struct.unpack_from('<HH',d,48);s.sec=[]
        for i in range(n):s.sec.append(list(struct.unpack_from('<10I',d,so+40*i)))
        st=s.sec[x][4]
        for q in s.sec:q.append(s.str(st+q[0]))
        s.syms=[]
        for q in s.sec:
            if q[1]==2:
                b=s.sec[q[6]][4]
                for o in range(q[4],q[4]+q[5],16):
                    nm,v,z,inf,oth,sh=struct.unpack_from('<IIIBBH',d,o);s.syms.append((s.str(b+nm),v,z,inf,sh))
    def str(s,o):return s.d[o:s.d.index(0,o)].decode('latin1')
    def rel(s,i):                                   # relocations of section i: offset -> (type, symbol)
        r={}
        for q in s.sec:
            if q[1]==9 and q[7]==i:
                for o in range(q[4],q[4]+q[5],8):a,k=struct.unpack_from('<II',s.d,o);r[a]=(k&255,s.syms[k>>8])
        return r
_m=None
def secmap():                                       # (object file, section) -> address, size
    global _m
    if _m is None:
        _m={}
        for f,s,a,z in ((m[4],m[1],int(m[2],16),int(m[3],16)) for m in re.finditer(r'(?m)^ (\.\w+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+) (src/\S+\.o)$',open(R+'program.map').read())):_m.setdefault((f,s),(a&0xffffffff,z))
    return _m
def places(u):                                      # variables of a unit: name -> (address, room)
    o='src/'+u+'.o';e=Elf(R+o);r={};M=secmap()
    for i,q in enumerate(e.sec):
        k=(o,q[10])
        if q[10] not in('.data','.sdata','.bss','.sbss','.rodata') or k not in M:continue
        a,z=M[k];v=sorted({(x[1],x[0]) for x in e.syms if x[4]==i and x[3]&15!=3 and x[0] and not re.match(r'\$|\.|LM\d|L\d|gcc2|__gnu',x[0])});p=[x[0] for x in v]+[z]
        for x,n in v:r.setdefault(re.sub(r'\.\d+$','',n),[]).append((a+x,min([y for y in p if y>x]+[z])-x,n))
    return r
DATA=[];IMG={}
def image(p):                                       # the program as the console has it in memory: address, bytes
    import build
    if not IMG:
        e=Elf(R+'program.elf')
        for q in e.sec:
            if q[3]>=0x80000000 and q[1]==1:IMG[q[10]]=(q[3],e.d[q[4]:q[4]+q[5]])
    return IMG['.main' if p=='ENGINE' else '.'+build.OVL[p]]
def check():                                        # the first values: the same bytes as in the original, addresses aside
    n=bad=0;C={}
    for p,a,o,s in DATA:
        f=C.get(o) or C.setdefault(o,Elf(o));i=[x[10] for x in f.sec].index(s);q=f.sec[i]
        if q[1]!=1:continue
        b,d=image(p);w=d[a-b:a-b+q[5]];x=bytearray(f.d[q[4]:q[4]+q[5]]);w=bytearray(w.ljust(q[5],b'\0') if w else w)          # what lies past the end of the file is zero
        if not w:
            if any(x):print('has values here, none in the original:',o,s);bad+=1
            continue
        for k in f.rel(i):x[k:k+4]=w[k:k+4]=b'....'
        n+=1
        if x!=w:bad+=1;print('not the same: %s %s at %08x, from byte %d of %d (%d in the original)'%(o,s,a,next((k for k in range(len(w)) if x[k]!=w[k]),-1),len(x),len(w)))
    print('first values: %d variables compared, %d not the same'%(n,bad))
def run(tgt,p):
    import build
    pl=[];log=[];loose=0
    for u in build.units(p):
        o='build/%s/%s/%s.o'%(tgt,p,u.replace('/','_'));P=places(u);used={}
        eo=Elf(o)
        for i,q in enumerate(eo.sec):
            m=re.match(r'\.(data|bss|rodata)\.(.+)$',q[10])
            if q[10] in('.data','.bss') and q[5]:log.append('%s %s %d bytes without a name'%(o,q[10],q[5]))
            if not m or m[2].startswith(('str','cst')) or not q[5]:continue
            if re.match(r'\.L|\.compound|switch',m[2]):loose+=q[5];continue
            n=re.sub(r'\.\d+$','',m[2]).split('.')[-1];c=P.get(n)
            if not c:log.append('%s %s %d: not in the original'%(o,q[10],q[5]));continue
            if len(c)>1:                                # variables inside functions that share a name: told apart by size and contents
                x=eo.d[q[4]:q[4]+q[5]];B,D=image(p);w=[y for y in c if y not in used.setdefault(n,[]) and abs(y[1]-q[5])<4 and (q[1]==8 or eo.rel(i) or D[y[0]-B:y[0]-B+q[5]]==x)]
                if len(w)<1:log.append('%s %s: which of the %d?'%(o,q[10],len(c)));continue
                c=w[:1];used[n]+=c
            a,room,_=c[0]
            if q[5]>room+3:log.append('%s %s is %d long, the original has room for %d'%(o,q[10],q[5],room))
            B,D=image(p);g=D[a-B+q[5]:a-B+room]
            if any(g) and q[10].startswith('.data'):log.append('%s %s is %d long, the original has %d and values behind it'%(o,q[10],q[5],room))
            pl.append((a,q[5],o,q[10]));DATA.append((p,a,o,q[10]))
    pl.sort();out=[];end=0;lo=min([x[0] for x in pl],default=0x800b7e20)
    off=0x80000000 if p=='ENGINE' else lo&~15           # the engine has the console's whole memory; of the others the gap where the code was (more than 4 KB) is left out
    for a,z,o,n in pl:
        if a<end:log.append('%s %s at %08x reaches into the one before it by %d'%(o,n,a,end-a));continue
        if p!='ENGINE' and end and a-end>4096:off+=(a-end)&~15
        out.append('. = 0x%x; %s(%s)'%(a-off,o,n));end=a+z
    t='\n'.join(out)+'\n'
    if p=='ENGINE':t+='. = 0x200000;\n'
    q='build/%s/%s.lay'%(tgt,p)
    if not os.path.exists(q) or open(q).read()!=t:open(q,'w').write(t)
    return p,len(out),log,loose
if __name__=='__main__':
    import build
    for p in sys.argv[2:] or build.PROGS:
        p,n,log,loose=run(sys.argv[1],p);print('%s: %d placed, %d remarks, %d bytes of the compiler\'s own'%(p,n,len(log),loose))
        if os.environ.get('V'):print(''.join('   '+x+'\n' for x in log)[:6000],end='')
    if not sys.argv[2:]:check()
