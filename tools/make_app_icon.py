# SPDX-License-Identifier: AGPL-3.0-or-later
"""Build the Signalbox app icon from the source artwork.

Usage: python3 tools/make_app_icon.py app/Resources/AppIcon-source.png app/Resources/AppIcon.png
Then make the 256 px copy the Linux window uses:
  python3 -c "from PIL import Image; Image.open('app/Resources/AppIcon.png').resize((256,256), Image.LANCZOS).save('app/Resources/AppIcon-256.png', optimize=True)"

Finds the boxed waveform in the artwork, centres it on the paper colour, and
masks it to the macOS rounded-square grid (824 px tile on a 1024 px canvas,
with a soft shadow). The "SIGNAL BOX" caption is left out because it can't
be read at Dock and Finder sizes. JUCE turns the result into .icns and .ico.
"""
import sys
from PIL import Image, ImageDraw, ImageFilter
src = Image.open(sys.argv[1]).convert("RGB")
# box bounds in source pixels (found by scanning for dark lines)
g = src.convert("L")
W,H = g.size
px = g.load()
rows=[y for y in range(H) if sum(1 for x in range(0,W,2) if px[x,y]<90) > W*0.18]
cols=[x for x in range(W) if sum(1 for y in range(0,int(H*0.8),2) if px[x,y]<90) > H*0.18]
top,bot,left,right=min(rows),max(rows),min(cols),max(cols)
print("box",left,top,right,bot)
cx,cy=(left+right)/2,(top+bot)/2
side=max(right-left,bot-top)
m=6
box=src.crop((left-m,top-m,right+m,bot+m))
# cream paper fill: median colour of a clean patch of the source
patch=src.crop((left-120,int(cy)-150,left-30,int(cy)+150)).resize((1,1),Image.BOX).getpixel((0,0))
canvas_side=int(max(box.size)/0.80)
crop=Image.new("RGB",(canvas_side,canvas_side),patch)
crop.paste(box,((canvas_side-box.size[0])//2,(canvas_side-box.size[1])//2))
S=1024; inner=824; off=(S-inner)//2; r=185
art=crop.resize((inner,inner),Image.LANCZOS).convert("RGBA")
mask=Image.new("L",(inner*4,inner*4),0)
ImageDraw.Draw(mask).rounded_rectangle((0,0,inner*4-1,inner*4-1),radius=r*4,fill=255)
mask=mask.resize((inner,inner),Image.LANCZOS)
out=Image.new("RGBA",(S,S),(0,0,0,0))
# soft drop shadow like macOS icons
sh=Image.new("RGBA",(S,S),(0,0,0,0))
shm=Image.new("L",(S,S),0); shm.paste(mask,(off,off+10))
sh.putalpha(shm.point(lambda v:int(v*0.35))); sh=sh.filter(ImageFilter.GaussianBlur(14))
out=Image.alpha_composite(out,sh)
layer=Image.new("RGBA",(S,S),(0,0,0,0)); layer.paste(art,(off,off),mask)
out=Image.alpha_composite(out,layer)
out.save(sys.argv[2])
