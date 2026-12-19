"""Build an untracked test sheet with metrics like the 3DS system font."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import struct
W,H,CW,CH,BASE,LF=256,512,24,30,24,30
path=sys.argv[1] if len(sys.argv)>1 else next((p for p in [
    "C:/Windows/Fonts/segoeui.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/System/Library/Fonts/Supplemental/Arial.ttf",
] if Path(p).exists()),"DejaVuSans.ttf")
f=ImageFont.truetype(path,23)
img=Image.new('L',(W,H),0); d=ImageDraw.Draw(img)
rows=W//(CW+1); widths=[]
for i,cp in enumerate(range(32,127)):
    ch=chr(cp); x0=(i%rows)*(CW+1)+1; y0=(i//rows)*(CH+1)+1
    adv=round(f.getlength(ch)); bb=f.getbbox(ch)
    left=max(bb[0],0) if ch!=' ' else 0; gw=min(bb[2]-left,CW) if ch!=' ' else 0
    d.text((x0-left,y0+BASE),ch,font=f,fill=255,anchor='ls')
    # clear outside the glyph cell width
    for y in range(y0,y0+CH):
        for x in range(x0+gw,x0+CW):
            img.putpixel((x,y),0)
    widths.append((left,gw,adv))
data=bytearray(W*H//2)
px=img.load()
for y in range(H):
    r=H-1-y
    for x in range(W):
        m=(x&1)|(r&1)<<1|(x&2)<<1|(r&2)<<2|(x&4)<<2|(r&4)<<3
        i=((r>>3)*(W>>3)+(x>>3))*64+m
        v=px[x,y]>>4
        data[i>>1]|=v<<((i&1)*4)
out=struct.pack('<8H',W,H,CW,CH,BASE,LF,rows,H//(CH+1))
out+=b''.join(struct.pack('<bBB',*w) for w in widths)+bytes(data)
Path(__file__).with_name('out').mkdir(exist_ok=True)
Path(__file__).with_name('out').joinpath('font.bin').write_bytes(out)
