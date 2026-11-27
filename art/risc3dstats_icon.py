# !RISC3DStats's icon (was !GPUTop's): a dark screen with a green graph and a small orange bar
# chart, drawn at 8x and scaled down. Writes gputop<size>.png.
# Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE).
from PIL import Image, ImageDraw
def icon(size, ss=8):
    S=size*ss; im=Image.new('RGBA',(S,S),(0,0,0,0)); d=ImageDraw.Draw(im)
    m=S*0.06; r=S*0.14
    d.rounded_rectangle([m,m*1.6,S-m,S-m*1.6],radius=r,fill=(60,64,72,255),outline=(20,20,24,255),width=int(S*0.04))
    x0,y0,x1,y1=m*2.6,m*3.4,S-m*2.6,S-m*3.4
    d.rectangle([x0,y0,x1,y1],fill=(16,24,20,255))
    for k in range(1,4):
        y=y0+(y1-y0)*k/4; d.line([x0,y,x1,y],fill=(40,60,48,255),width=max(1,int(S*0.01)))
    # bars
    bw=(x1-x0)/9
    for i,h in enumerate([0.35,0.55,0.3]):
        bx=x0+bw*(0.6+i*1.3); d.rectangle([bx,y1-(y1-y0)*h,bx+bw,y1],fill=(240,150,40,255))
    pts=[(0.0,0.75),(0.15,0.6),(0.3,0.68),(0.45,0.35),(0.6,0.45),(0.75,0.2),(0.9,0.3),(1.0,0.15)]
    d.line([(x0+(x1-x0)*a,y0+(y1-y0)*b) for a,b in pts],fill=(90,230,110,255),width=int(S*0.06),joint='curve')
    return im.resize((size,size),Image.LANCZOS)
for s in (18,34,36,68): icon(s).save('risc3dstats%d.png'%s)
