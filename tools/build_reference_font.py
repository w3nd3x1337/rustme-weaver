import json
import math
import struct
from pathlib import Path
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[1]
source = root / 'assets/fonts/sf_pro_26_3'
metadata = json.loads((source / 'sf_regular.json').read_text())
image = np.asarray(Image.open(source / 'sf_regular.png').convert('RGB'), dtype=np.float32) / 255
height, width = image.shape[:2]

def sample(x, y):
    x = np.clip(x, 0, width - 1)
    y = np.clip(y, 0, height - 1)
    ix, iy = x.astype(int), y.astype(int)
    jx, jy = np.minimum(ix + 1, width - 1), np.minimum(iy + 1, height - 1)
    fx, fy = (x - ix)[..., None], (y - iy)[..., None]
    return (image[iy, ix] * (1 - fx) + image[iy, jx] * fx) * (1 - fy) + (image[jy, ix] * (1 - fx) + image[jy, jx] * fx) * fy

variants = []
for px in range(10, 41):
    rows, pixels = [], bytearray()
    ascent = metadata['metrics']['ascender'] * px
    for glyph in metadata['glyphs']:
        cp = glyph['unicode']
        if cp > 65535:
            continue
        advance = glyph['advance'] * px
        plane, atlas = glyph.get('planeBounds'), glyph.get('atlasBounds')
        if not plane or not atlas:
            rows.append(struct.pack('<IhhhhfI', cp, 0, 0, 0, 0, advance, len(pixels)))
            continue
        x0, x1 = math.floor(plane['left'] * px), math.ceil(plane['right'] * px)
        y0, y1 = math.floor(ascent - plane['top'] * px), math.ceil(ascent - plane['bottom'] * px)
        yy, xx = np.mgrid[y0:y1, x0:x1]
        coverage = np.zeros(xx.shape, dtype=np.float32)
        for sy in (.25, .75):
            for sx in (.25, .75):
                tx = (xx + sx - plane['left'] * px) / ((plane['right'] - plane['left']) * px)
                ty = (yy + sy - (ascent - plane['top'] * px)) / ((plane['top'] - plane['bottom']) * px)
                rgb = sample(atlas['left'] + tx * (atlas['right'] - atlas['left']) - .5,
                             height - atlas['top'] + ty * (atlas['top'] - atlas['bottom']) - .5)
                distance = np.median(rgb, axis=2) - .5
                coverage += np.clip(distance * metadata['atlas']['distanceRange'] * px / metadata['atlas']['size'] + .5, 0, 1) * .25
        alpha = np.rint(coverage * 255).astype(np.uint8)
        rows.append(struct.pack('<IhhhhfI', cp, x0, y0, x1 - x0, y1 - y0, advance, len(pixels)))
        pixels.extend(alpha.tobytes())
    variants.append(struct.pack('<IIIff', px, len(rows), len(pixels), ascent, metadata['metrics']['descender'] * px) + b''.join(rows) + pixels)
output = source / 'sf_regular.raster'
output.write_bytes(b'SF26FONT' + struct.pack('<I', len(variants)) + b''.join(variants))
print(f'{output}: {len(variants)} sizes, {len(metadata["glyphs"])} source glyphs, {output.stat().st_size} bytes')
