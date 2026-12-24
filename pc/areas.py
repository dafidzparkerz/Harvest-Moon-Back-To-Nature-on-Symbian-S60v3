# areas.py: build/areas.json {area: [x,y,z, name]} - where the exits of the other areas put the player (A_FILE sections, FarmModeScript)
import re,struct,json
t=open("../decomp/src/overlay/common/farm_section_table.h").read();T=[int(x,0) for x in re.findall(r'0x[0-9a-fA-F]+',t[t.index('{'):])]
A=open("../ref/A_FILE.BIN","rb");Z={};place={}
for a in range(255):
    A.seek(T[a*4]);d=A.read(16+44*50);place[a]=struct.unpack_from("<HH",d);
    for i in range(50):
        f,id=struct.unpack_from("<HH",d,16+44*i);e=struct.unpack_from("<3h",d,16+44*i+0x26)
        if id<0xfff0 and id<255:Z.setdefault(id,[]).append((a,e))
R={}
for a in range(255):
    for b in(a,a&~3,a&~3 if a>=16 else 0):
        if b in Z:R[a]=list(Z[b][0][1])+["from %d"%Z[b][0][0]];break
    else:R[a]=[0,0,0,"no exit leads here"]
json.dump(R,open("build/areas.json","w"));print(sum(1 for a in R if R[a][3][0]=='f'),"with an entry; places",sorted(set(place.values()))[:12])
print("ids",sorted(Z))
