# tourall.py NAME SLOT FIRST LAST STEP: a script that visits areas FIRST..LAST and walks about in each (pc/areas.py first); env PER = blanks for each area
import json,sys,os
n,(slot,a0,a1,st)=sys.argv[1],map(int,sys.argv[2:6]);R=json.load(open("build/areas.json"));P=int(os.environ.get("PER","440"))
L=["200 STATE","220 DOWN"]+["%d RIGHT"%(240+20*i) for i in range(slot-1)]+["290 X"];t=380
for a in range(a0,a1,st):
    x,y,z,_=R[str(a)];s=a&3 if a<240 else 0
    L+=["%d give:2:%d:5"%(t,s),"%d give:1:%d"%(t+4,(9,12,15,19)[a//4&3]),"%d go:%d:%d:%d:%d"%(t+8,a,x&65535,y&65535,z&65535)]
    L+=["%d X"%(t+220)]+["%d %s 28"%(t+230+30*i,k) for i,k in enumerate(("DOWN","LEFT","UP","RIGHT","DOWN+RIGHT"))]
    L+=["%d shot"%(t+215),"%d shot"%(t+390)]+["%d X"%(t+k) for k in(395,410)]
    t+=P
L+=["%d end"%t];L.sort(key=lambda l:int(l.split()[0]));os.makedirs("build/run/"+n,exist_ok=True);open("build/run/%s/s.txt"%n,"w").write("\n".join(L)+"\n");print(t)
