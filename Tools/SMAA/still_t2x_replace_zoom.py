"""Small-ROI nearest-neighbour sheets (x6) for direct pixel inspection; rows reference/T2X-R/final/now2/swap
(or a comma-separated list as the 12th argument); rows whose folder is missing are left out.
usage: still_t2x_replace_zoom.py <scene> <run dir> <out dir> <name> <x0> <y0> <first frame> [count=6] [w=64] [h=44] [z=6]
"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw
from analyze_still_t2x_replace_phase import C37, REF  # superset of the replacement modes (adds phase, warm)

scene, run, out, name, x0, y0, f0 = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3]), sys.argv[4], int(sys.argv[5]), int(sys.argv[6]), int(sys.argv[7])
n = int(sys.argv[8]) if len(sys.argv) > 8 else 6
w = int(sys.argv[9]) if len(sys.argv) > 9 else 64
h = int(sys.argv[10]) if len(sys.argv) > 10 else 44
z = int(sys.argv[11]) if len(sys.argv) > 11 else 6
rows = sys.argv[12].split(',') if len(sys.argv) > 12 else ['reference', 'T2X-R', 'final', 'now2', 'swap']
rows = [r for r in rows if r == 'reference' or (run / C37[r]).is_dir()]
S = Image.new('RGB', (70 + n * (w * z + 4), 16 + len(rows) * (h * z + 4)), 'white')
D = ImageDraw.Draw(S)
for j in range(n):
    D.text((70 + j * (w * z + 4) + 2, 2), f'f{f0 + j}', fill='black')
for i, r in enumerate(rows):
    D.text((2, 16 + i * (h * z + 4) + h * z // 2), r, fill='black')
    for j in range(n):
        f = f0 + j
        p = REF[scene] / f'frame_{f:05d}.png' if r == 'reference' else run / C37[r] / f'frame_{f:05d}.png'
        with Image.open(p) as im:
            S.paste(im.convert('RGB').crop((x0, y0, x0 + w, y0 + h)).resize((w * z, h * z), Image.NEAREST), (70 + j * (w * z + 4), 16 + i * (h * z + 4)))
out.mkdir(parents=True, exist_ok=True)
p = out / f'{scene}_{name}_({x0},{y0})_{w}x{h}_f{f0}-{f0 + n - 1}_x{z}.png'
S.save(p)
print(p)
