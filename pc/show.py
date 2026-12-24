# show.py out.png columns picture...: pictures side by side with their names
import sys
from PIL import Image,ImageDraw
F=sys.argv[3:];C=int(sys.argv[2]);W,H=(320,240) if len(F)<=C*3 else (213,160);im=Image.new('RGB',(C*(W+3),((len(F)+C-1)//C)*(H+3)))
for i,f in enumerate(F):
    x,y=i%C*(W+3),i//C*(H+3);im.paste(Image.open(f).convert('RGB').resize((W,H)),(x,y));ImageDraw.Draw(im).text((x+2,y),'/'.join(f.split('/')[-2:]),fill=(255,255,0))
im.save(sys.argv[1])
