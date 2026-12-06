#!/usr/bin/env python3
"""Each bird's photo (work/img/NN.*) as a 112 x 112 picture of 16 colours for the FM-1's screen: app/photos.c (4 bits
a pixel, two to a byte, and a palette of RGB565 per bird), plus site/img/NN.jpg for the guide page and a contact sheet
work/photos.png to check the crops. tools/crop.json: per rank [x, y, size] of the square to keep (fractions of the
photo), else the middle."""
import glob, json, os
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..')
S = 112
CROP = json.load(open(os.path.join(HERE, 'crop.json'))) if os.path.exists(os.path.join(HERE, 'crop.json')) else {}
os.makedirs(os.path.join(ROOT, 'site', 'img'), exist_ok=True)
out = ['/* SPDX-License-Identifier: CC-BY-SA-4.0 (pictures from the photographs credited in README.md)',
       ' * BIG SCREEN BIRDS OF THE WORLD: each bird, 112 x 112, 16 colours (tools/build_photos.py). */',
       '#include "photos.h"', '']
rows, sheet = [], Image.new('RGB', (9 * (S + 4), 3 * (S + 4)), 'black')
for r in range(1, 28):
    src = glob.glob(os.path.join(ROOT, 'work', 'img', f'{r:02d}.*'))
    if not src:
        rows.append('    {0, {0}},'); continue
    im = Image.open(src[0]).convert('RGB')
    w, h = im.size
    if str(r) in CROP:
        x, y, s = CROP[str(r)]; s = int(s * min(w, h)); x = int(x * w); y = int(y * h)
    else:
        s = min(w, h); x = (w - s) // 2; y = max(0, (h - s) // 2 - int(0.05 * h))
    sq = im.crop((x, y, x + s, y + s))
    sq.resize((480, 480), Image.LANCZOS).save(os.path.join(ROOT, 'site', 'img', f'{r:02d}.jpg'), quality=86)
    small = sq.resize((S, S), Image.LANCZOS)
    q = small.quantize(colors=16, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
    pal = q.getpalette()[:48]
    px = list(q.getdata())
    data = bytes((px[i] << 4) | px[i + 1] for i in range(0, len(px), 2))
    rgb565 = [((pal[3 * i] >> 3) << 11) | ((pal[3 * i + 1] >> 2) << 5) | (pal[3 * i + 2] >> 3) for i in range(16)]
    out.append(f'static const uint8_t PX_{r}[{len(data)}] = {{{",".join(map(str, data))}}};')
    rows.append(f'    {{PX_{r}, {{{",".join(f"0x{c:04X}" for c in rgb565)}}}}},')
    sheet.paste(q.convert('RGB'), (((r - 1) % 9) * (S + 4), ((r - 1) // 9) * (S + 4)))
    ImageDraw.Draw(sheet).text((((r - 1) % 9) * (S + 4) + 3, ((r - 1) // 9) * (S + 4) + 2), str(r), fill='yellow')
out += ['', 'const photo_t PHOTOS[27] = {'] + rows + ['};', '']
open(os.path.join(ROOT, 'app', 'photos.c'), 'w').write('\n'.join(out))
sheet.save(os.path.join(ROOT, 'work', 'photos.png'))
print('photos.c written')
