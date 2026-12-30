# Turn the PGM screens from render_screens into one picture (OLED look, 4x size).
import glob, sys
from PIL import Image, ImageDraw, ImageFont
src = sys.argv[1] if len(sys.argv) > 1 else '.'
out_path = sys.argv[2] if len(sys.argv) > 2 else 'screens.png'
files = sorted(glob.glob(src + '/s*.pgm'))
titles = ["DRUMS kit: lane 1 (trigger)", "ACID kit: lane 1 (3PO gate)", "ACID: lane 2 (pitch extras)",
          "Drift 20%, bank A>B, SD moved by CV", "CV page: input 2", "Global page (stopped)"]
S, pad, W, H = 4, 18, 128 * 4, 64 * 4
out = Image.new('RGB', (2 * W + 3 * pad, 3 * (H + pad + 22) + pad), (24, 24, 28))
d = ImageDraw.Draw(out)
try: font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18)
except Exception: font = ImageFont.load_default()
for k, f in enumerate(files):
    im = Image.open(f).convert('L'); px = im.load()
    big = Image.new('RGB', (W, H), (0, 0, 0)); bd = ImageDraw.Draw(big)
    for y in range(64):
        for x in range(128):
            if px[x, y]: bd.rectangle([x * S, y * S, x * S + S - 2, y * S + S - 2], fill=(120, 215, 255))
    X = pad + (k % 2) * (W + pad); Y = pad + (k // 2) * (H + pad + 22)
    d.text((X, Y), titles[k] if k < len(titles) else f, fill=(230, 230, 230), font=font)
    out.paste(big, (X, Y + 22))
out.save(out_path)
