"""Nearest-neighbour sequence sheets for the still-phase replacement (no colour correction).

Rows: reference, T2X-R (case 4), final (A + selected + Cross5), now2 (still-phase T2x stage, immediate
decision after 2 still frames), swap (now2 jitter with the replacement). Columns: consecutive
frames. Each crop is the original PNG pixels enlarged x4 with nearest sampling. Rows whose folder is missing in
the run are left out.

usage: still_t2x_replace_sheets.py --bistro <c38 run dir> --minecraft <c38 run dir> --out <dir>
"""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

from analyze_still_t2x_replace_phase import C37, REF  # superset of the replacement modes (adds phase, warm)

ROIS = {
    'bistro': [('window', (946, 466, 1074, 554)), ('chair', (1230, 582, 1358, 670)), ('window2', (700, 300, 828, 388))],
    'minecraft': [('seam', (956, 524, 1084, 612)), ('leaves', (7, 718, 135, 806)), ('blocks', (300, 600, 428, 688))],
}
WINDOWS = {'stage-start': range(1, 7), 'motion-start': range(58, 64), 'moving': range(120, 126), 'stop': range(179, 185),
           'stop4': range(183, 189), 'settled': range(230, 236)}
ROWS = ['reference', 'T2X-R', 'final', 'now2', 'swap', 'phase', 'warm', 'guard']
Z = 4


def img(scene, run, row, f):
    name = f'frame_{f:05d}.png'
    p = REF[scene] / name if row == 'reference' else Path(run) / C37[row] / name
    with Image.open(p) as im:
        return np.asarray(im.convert('RGB'))


def sheet(scene, run, roi, frames, out):
    rows = [r for r in ROWS if r == 'reference' or (Path(run) / C37[r]).is_dir()]
    name, (x0, y0, x1, y1) = roi
    w, h = (x1 - x0) * Z, (y1 - y0) * Z
    label = 16
    S = Image.new('RGB', (80 + len(frames) * (w + 6), label + len(rows) * (h + 6)), 'white')
    d = ImageDraw.Draw(S)
    for j, f in enumerate(frames):
        d.text((80 + j * (w + 6) + 4, 2), f'f{f}', fill='black')
    for i, row in enumerate(rows):
        d.text((4, label + i * (h + 6) + h // 2), row, fill='black')
        for j, f in enumerate(frames):
            crop = Image.fromarray(img(scene, run, row, f)[y0:y1, x0:x1]).resize((w, h), Image.NEAREST)
            S.paste(crop, (80 + j * (w + 6), label + i * (h + 6)))
    p = out / f'{scene}_{name}_f{frames[0]}-{frames[-1]}_x{Z}.png'
    S.save(p)
    return p


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--bistro', required=True)
    ap.add_argument('--minecraft', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    out = Path(a.out); out.mkdir(parents=True, exist_ok=True)
    for scene, run in (('bistro', a.bistro), ('minecraft', a.minecraft)):
        for roi in ROIS[scene]:
            for frames in WINDOWS.values():
                print(sheet(scene, run, roi, list(frames), out))


if __name__ == '__main__':
    main()
