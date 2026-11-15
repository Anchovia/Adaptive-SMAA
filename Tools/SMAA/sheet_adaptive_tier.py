"""Nearest-neighbour comparison sheets for direct inspection of the tier sweep.

usage: sheet_adaptive_tier.py <capture dir of one scene run (holds mode folders)> <reference dir
       (SS-Reference)> <out.png> --modes A,B,... --frames f1,f2,... [--roi x0,y0,x1,y1 | --auto A,B]
       [--worse A,B (window where A is farther from the reference than B)] [--scale 3] [--diff-base O-1X --amp 8]
Rows are frames, columns are modes plus the reference. With --diff-base, extra columns show
|mode - base| x amp (amplified difference, not an original image; labelled as such). --auto picks the 160x110 window where
modes A and B differ most, summed over the listed frames. Labels give mode, frame and ROI.
"""
import argparse
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont


def rgb(p):
    with Image.open(p) as im:
        return np.asarray(im.convert('RGB')).copy()


ap = argparse.ArgumentParser()
ap.add_argument('cap'); ap.add_argument('ref'); ap.add_argument('out')
ap.add_argument('--modes', required=True); ap.add_argument('--frames', required=True)
ap.add_argument('--roi'); ap.add_argument('--auto'); ap.add_argument('--worse'); ap.add_argument('--scale', type=int, default=3)
ap.add_argument('--size', default='160,110')
ap.add_argument('--diff-base'); ap.add_argument('--amp', type=int, default=8)
x = ap.parse_args()
cap, ref = Path(x.cap), Path(x.ref)
modes = x.modes.split(','); frames = [int(f) for f in x.frames.split(',')]
w, h = (int(v) for v in x.size.split(','))
if x.roi:
    x0, y0, x1, y1 = (int(v) for v in x.roi.split(','))
elif x.worse:
    # Window where mode A is farther from the reference than mode B (sum of positive excess error).
    a, b = x.worse.split(',')
    acc = None
    for f in frames:
        r = rgb(ref / f'frame_{f:05d}.png').astype(np.int16)
        ea = np.abs(rgb(cap / a / f'frame_{f:05d}.png').astype(np.int16) - r).mean(axis=2)
        eb = np.abs(rgb(cap / b / f'frame_{f:05d}.png').astype(np.int16) - r).mean(axis=2)
        d = np.maximum(ea - eb, 0).astype(np.float32)
        acc = d if acc is None else acc + d
    ii = np.pad(acc, ((1, 0), (1, 0))).cumsum(0).cumsum(1)
    win = ii[h:, w:] - ii[:-h, w:] - ii[h:, :-w] + ii[:-h, :-w]
    y0, x0 = np.unravel_index(np.argmax(win), win.shape)
    x1, y1 = x0 + w, y0 + h
else:
    a, b = x.auto.split(',')
    acc = None
    for f in frames:
        d = (np.abs(rgb(cap / a / f'frame_{f:05d}.png').astype(np.int16) - rgb(cap / b / f'frame_{f:05d}.png').astype(np.int16)).max(axis=2) > 0).astype(np.float32)
        acc = d if acc is None else acc + d
    ii = np.pad(acc, ((1, 0), (1, 0))).cumsum(0).cumsum(1)
    win = ii[h:, w:] - ii[:-h, w:] - ii[h:, :-w] + ii[:-h, :-w]
    y0, x0 = np.unravel_index(np.argmax(win), win.shape)
    x1, y1 = x0 + w, y0 + h
font = ImageFont.truetype('C:/Windows/Fonts/malgun.ttf', 14)
cols = modes + ['SS-Reference']
diffs = [m for m in modes if x.diff_base and m != x.diff_base]
cols += [f'diff:{m}' for m in diffs]
cw, ch = (x1 - x0) * x.scale, (y1 - y0) * x.scale
sheet = Image.new('RGB', (len(cols) * (cw + 4) + 4, len(frames) * (ch + 22) + 26), (255, 255, 255))
dr = ImageDraw.Draw(sheet)
dr.text((4, 4), f'ROI ({x0},{y0})-({x1},{y1}), nearest x{x.scale}', fill=(0, 0, 0), font=font)
for r, f in enumerate(frames):
    for c, m in enumerate(cols):
        if m.startswith('diff:'):
            a = rgb(cap / m[5:] / f'frame_{f:05d}.png')[y0:y1, x0:x1].astype(np.int16)
            b = rgb(cap / x.diff_base / f'frame_{f:05d}.png')[y0:y1, x0:x1].astype(np.int16)
            img = np.clip(np.abs(a - b) * x.amp, 0, 255).astype(np.uint8)
            label = f'|{m[5:]}-{x.diff_base}| x{x.amp}  f{f}'
        else:
            img = rgb((ref if m == 'SS-Reference' else cap / m) / f'frame_{f:05d}.png')[y0:y1, x0:x1]
            label = f'{m}  f{f}'
        crop = Image.fromarray(img).resize((cw, ch), Image.NEAREST)
        px, py = 4 + c * (cw + 4), 26 + r * (ch + 22)
        sheet.paste(crop, (px, py + 18))
        dr.text((px, py), label, fill=(0, 0, 0), font=font)
Path(x.out).parent.mkdir(parents=True, exist_ok=True)
sheet.save(x.out)
print(x.out, (x0, y0, x1, y1))
