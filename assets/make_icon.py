#!/usr/bin/env python3
"""make_icon.py: draws assets/icon.png (our own drawing, nothing from the game). Needs Pillow."""
import os
from PIL import Image, ImageDraw, ImageFilter

S = 2048        # drawn large, saved at 512
im = Image.new("RGBA", (S, S))
px = Image.new("RGB", (1, S))
for y in range(S):                      # dusk sky
    t = min(1.0, y / (S * 0.52))
    px.putpixel((0, y), tuple(int(a + (b - a) * t) for a, b in zip((38, 24, 66), (255, 132, 48))))
sky = px.resize((S, S))
d = ImageDraw.Draw(sky)
d.ellipse((S * .33, S * .24, S * .67, S * .58), fill=(255, 214, 110))                # sun
for x, w, h in ((0, .10, .24), (.09, .08, .33), (.18, .07, .20), (.26, .06, .28), (.68, .07, .27),
                (.76, .06, .19), (.81, .10, .35), (.92, .08, .23)):                  # city
    d.rectangle((S * x, S * (.52 - h), S * (x + w), S * .53), fill=(30, 20, 48))
d.rectangle((0, S * .52, S, S), fill=(44, 38, 58))                                   # ground
d.polygon([(S * .45, S * .52), (S * .55, S * .52), (S * 1.12, S), (S * -.12, S)], fill=(24, 24, 32))
for a, b in ((.55, .59), (.63, .70)):                                                # lane marks
    wa, wb = (a - .50) * .05, (b - .50) * .05
    d.polygon([(S * (.5 - wa), S * a), (S * (.5 + wa), S * a), (S * (.5 + wb), S * b), (S * (.5 - wb), S * b)],
              fill=(240, 236, 220))
glow = Image.new("RGBA", (S, S))
g = ImageDraw.Draw(glow)
for x in (.29, .71):
    g.ellipse((S * (x - .12), S * .67, S * (x + .12), S * .85), fill=(255, 40, 30, 190))
body = (206, 28, 36)
c = ImageDraw.Draw(sky)
c.ellipse((S * .13, S * .85, S * .87, S * .95), fill=(12, 12, 18))                   # shadow
for x in (.20, .68):
    c.rounded_rectangle((S * x, S * .80, S * (x + .12), S * .92), S * .02, fill=(10, 10, 14))
c.polygon([(S * .32, S * .54), (S * .68, S * .54), (S * .77, S * .70), (S * .23, S * .70)], fill=body)
c.polygon([(S * .35, S * .565), (S * .65, S * .565), (S * .71, S * .675), (S * .29, S * .675)], fill=(26, 32, 48))
c.rounded_rectangle((S * .16, S * .68, S * .84, S * .87), S * .045, fill=body)
c.rounded_rectangle((S * .14, S * .655, S * .86, S * .69), S * .015, fill=(150, 16, 26))
c.rounded_rectangle((S * .18, S * .82, S * .82, S * .885), S * .02, fill=(60, 60, 70))
sky = Image.alpha_composite(sky.convert("RGBA"), glow.filter(ImageFilter.GaussianBlur(S * .03)))
c = ImageDraw.Draw(sky)
for x in (.20, .64):
    c.rounded_rectangle((S * x, S * .725, S * (x + .16), S * .785), S * .02, fill=(255, 96, 70))
    c.rounded_rectangle((S * (x + .02), S * .74, S * (x + .14), S * .77), S * .012, fill=(255, 214, 190))
c.rounded_rectangle((S * .42, S * .73, S * .58, S * .795), S * .01, fill=(236, 232, 220))
mask = Image.new("L", (S, S))
ImageDraw.Draw(mask).rounded_rectangle((0, 0, S - 1, S - 1), S * .18, fill=255)
im.paste(sky, (0, 0), mask)
im.resize((512, 512), Image.LANCZOS).save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "icon.png"), optimize=True)
