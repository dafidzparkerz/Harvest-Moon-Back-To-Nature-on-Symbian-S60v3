# go1.py NAME SLOT "KEY n,KEY n,..." [step]: build/run/NAME/s.txt that loads the state of a slot and then holds the keys one after another (KEY . = nothing), a picture every step blanks; more keys after a picture count like "SAVE k" (state into slot k)
import sys,os
n,slot,keys=sys.argv[1:4];st=int(sys.argv[4]) if len(sys.argv)>4 else 60
L=["200 STATE","220 DOWN"]+["%d RIGHT"%(240+20*i) for i in range(int(slot)-1)]+["290 X"];t=360
for k in keys.split(','):
    k,d=(k.split()+['4'])[:2];d=int(d)
    if k=='SAVE':
        L+=["%d STATE"%(t+10)]+["%d RIGHT"%(t+30+20*i) for i in range((d-int(slot))%3)]+["%d UP"%(t+75),"%d X"%(t+95),"%d X"%(t+115)];t+=200;slot=d;continue
    if k!='.':L.append("%d %s %d"%(t,k,d))
    t+=d+(16 if k!='.' and d<8 else 0)
L+=["%d shot"%s for s in range(360,t,st)]+["%d end"%(t+10)];L.sort(key=lambda l:int(l.split()[0]));os.makedirs("build/run/"+n,exist_ok=True);open("build/run/%s/s.txt"%n,"w").write("\n".join(L)+"\n")
