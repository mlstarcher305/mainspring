# SPDX-License-Identifier: AGPL-3.0-or-later
"""Build the bold 64 px app icon that JUCE uses for 16, 32 and 64 px sizes.

Usage: python3 tools/make_app_icon_small.py app/Resources/AppIcon.png app/Resources/AppIcon-small.png 25

Thickens the ink of the full icon (third argument = stroke growth in px at
1024) so the waveform reads as a solid shape in menus, Finder lists and the
title bar, then scales it down to 64 px.
"""
import sys
from PIL import Image, ImageFilter, ImageDraw
big=Image.open(sys.argv[1]).convert("RGBA")   # 1024 icon
k=int(sys.argv[3]); out_path=sys.argv[2]
alpha=big.getchannel("A")
rgb=big.convert("RGB")
L=rgb.convert("L")
tile=alpha.point(lambda v:255 if v>250 else 0).filter(ImageFilter.MinFilter(9))
ink=Image.composite(L.point(lambda v:255 if v<110 else 0),Image.new("L",L.size,0),tile)  # dark strokes inside the tile only
ink=ink.filter(ImageFilter.MaxFilter(k))            # thicken
ink=ink.filter(ImageFilter.GaussianBlur(1.5))
cream=rgb.copy()
# flatten paper to its colour so only the thick ink shows
paper=rgb.crop((140,500,170,520)).resize((1,1),Image.BOX).getpixel((0,0))
base=Image.new("RGB",rgb.size,paper)
base.paste((20,20,20),(0,0),ink)
out=base.convert("RGBA"); out.putalpha(alpha)
# keep original shadow pixels outside the tile
shadow=big.copy(); shadow.paste(out,(0,0),Image.eval(alpha,lambda v:255 if v>250 else 0))
res=shadow.resize((64,64),Image.LANCZOS)
res.save(out_path)
