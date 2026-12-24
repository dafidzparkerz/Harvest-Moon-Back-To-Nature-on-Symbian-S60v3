# days.py NAME SEASON FIRST LAST SEED: for each day of the month: the date, sleep (the night's work), then a few places at random hours with walking and buttons
import json,sys,os,random
n=sys.argv[1];s,d0,d1,seed=map(int,sys.argv[2:6]);random.seed(seed);R=json.load(open("build/areas.json"))
L=["200 STATE","220 DOWN","240 RIGHT","260 RIGHT","290 X"];t=380
def busy(t,n):
    for i in range(n):
        k=random.choice(("X","X","X","X","CIR","SQR","TRI","R1","L1","START","SELECT"));L.append("%d %s"%(t+i*24,k))
        if i%3==0:L.append("%d %s 18"%(t+i*24+5,random.choice(("UP","DOWN","LEFT","RIGHT","UP+LEFT","DOWN+RIGHT","CIR+UP","CIR+RIGHT"))))
    L.extend("%d %s"%(t+n*24+i*20,k) for i,k in enumerate(("CIR","X","CIR","X","CIR","CIR")));return t+n*24+130
for d in range(d0,d1):
    L+=["%d give:2:%d:%d"%(t,s,d),"%d give:4:50000"%(t+4),"%d state:12"%(t+8)];t=busy(t+260,14);L.append("%d shot"%t)
    for k in range(3):
        a=random.choice([x for x in range(255) if R[str(x)][3][0]=='f' and(x>=240 or x&3==s)]);x,y,z,_=R[str(a)]
        L+=["%d give:1:%d"%(t,random.choice((7,9,11,13,15,17,19,21))),"%d go:%d:%d:%d:%d"%(t+8,a,x&65535,y&65535,z&65535)];t=busy(t+190,random.choice((8,14,24)));L.append("%d shot"%t)
L+=["%d end"%(t+40)];L.sort(key=lambda l:int(l.split()[0]));os.makedirs("build/run/"+n,exist_ok=True);open("build/run/%s/s.txt"%n,"w").write("\n".join(L)+"\n");print(t)
