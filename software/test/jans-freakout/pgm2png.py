# PGM screens from render_docs (new files) -> the manual's PNGs: 5x pixels (4x4 lit), blue on black, 20 px frame.
import sys
from PIL import Image, ImageDraw
for f in sys.argv[1:]:
    im = Image.open(f).convert('L'); px = im.load()
    out = Image.new('RGB', (680, 360), (20, 20, 24)); d = ImageDraw.Draw(out)
    d.rectangle([20, 20, 659, 339], fill=(0, 0, 0))
    for y in range(64):
        for x in range(128):
            if px[x, y]: d.rectangle([20 + x * 5, 20 + y * 5, 23 + x * 5, 23 + y * 5], fill=(120, 215, 255))
    out.save(f[:-4] + '.png')
