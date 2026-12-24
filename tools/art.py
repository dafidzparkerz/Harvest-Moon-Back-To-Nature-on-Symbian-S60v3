#!/usr/bin/env python3
"""art.py: icon and launcher pictures, put together from the game's own title screen: taken with the PC test program from the user's disc, nothing is drawn here.
The results in symbian/data (icon*.bmp, ui*.bin) are the game's art: only for the user's own package, never to be published with the code."""
import os, struct, subprocess, tempfile
from PIL import Image, ImageDraw
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'); D=R+'/symbian/data/'
def save565(im,name):
    w,h=im.size; p=[[float(v) for v in c] for c in im.getdata()]; out=bytearray()
    for y in range(h):
        for x in range(w):
            c=p[y*w+x]; q=[]
            for k,n in enumerate((31,63,31)):
                v=max(0,min(255,c[k])); i=int(v*n/255+.5); q.append(i); e=v-i*255/n
                for dx,dy,f in ((1,0,7/16),(-1,1,3/16),(0,1,5/16),(1,1,1/16)):
                    if 0<=x+dx<w and y+dy<h: p[(y+dy)*w+x+dx][k]+=e*f
            out+=struct.pack('<H',q[0]<<11|q[1]<<5|q[2])
    open(D+name,'wb').write(out)
def title(logo):                                            # the title screen at the same moment, with and without its logo
    n='art%d'%logo; o=R+'/build/run/'+n; os.makedirs(o,exist_ok=True); open(o+'/s.txt','w').write('640 shot\n700 end\n'); e=dict(os.environ,PLAIN='1',CARD=o)
    if not logo: e['NOLOGO']='1'
    subprocess.run(['bash',R+'/pc/run.sh',n,'1'],env=e,stdout=subprocess.DEVNULL,check=True); return Image.open(o+'/s00640.ppm').convert('RGB')
def cut(a,b):                                               # what the logo changed, without the lines of the copyright below it
    m=Image.new('L',a.size); A,B,M=a.load(),b.load(),m.load()
    for y in range(200):
        for x in range(a.width): M[x,y]=255*(A[x,y]!=B[x,y])
    q=a.convert('RGBA'); q.putalpha(m); return q.crop(m.getbbox())
def small(q,w):                                             # premultiplied, so that no border of another colour appears
    return q.convert('RGBa').resize((w,round(q.height*w/q.width)),Image.LANCZOS).convert('RGBA')
def shade(im,f):
    im=im.copy(); p=im.load(); w,h=im.size
    for y in range(h):
        for x in range(w): k=f(x/w,y/h); p[x,y]=tuple(int(v*k) for v in p[x,y])
    return im
if __name__=='__main__':
    bg=title(0); logo=cut(title(1),bg)
    a=shade(bg,lambda x,y:1 if x<.42 else max(.30,1-(x-.42)*7)); q=small(logo,148); a.paste(q,(2,8),q); b=shade(bg,lambda x,y:.30)
    save565(a,'ui0.bin'); save565(b,'ui1.bin'); a.save(R+'/build/ui0.png'); b.save(R+'/build/ui1.png')
    n=68; S=4; ic=bg.crop((6,112,96,202)).resize((n,n),Image.LANCZOS); q=small(logo,64); ic.paste(q,(2,3),q)
    m=Image.new('L',(n*S,n*S)); ImageDraw.Draw(m).rounded_rectangle((S,S,(n-1)*S-1,(n-1)*S-1),11*S,fill=255); m=m.resize((n,n),Image.LANCZOS)
    ic.save(D+'icon.bmp'); m.save(D+'icon_mask.bmp'); ic.resize((272,272),Image.NEAREST).save(R+'/build/icon.png')
