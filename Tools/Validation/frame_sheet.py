"""Sheet of consecutive frames for direct inspection: one row per mode, one column per frame, an ROI of the original
PNGs enlarged with nearest-neighbour (pixels kept, no filtering, no colour change). A label above each row names the
mode, a label above each column the frame index.

usage: python frame_sheet.py --capture <dir> --modes O-T2X-R,O-FR --frames 120-127 --roi x,y,w,h --zoom 4 --out sheet.png
       [--capture2 <dir> to take modes named 2:<mode> from a second capture]
       [--gain 3: every value multiplied by 3 and clipped, for dark scenes; the row labels say so. Default 1 = original]
"""
import argparse
from pathlib import Path
from PIL import Image, ImageDraw


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--capture', required=True)
    ap.add_argument('--capture2')
    ap.add_argument('--modes', required=True)
    ap.add_argument('--frames', required=True)
    ap.add_argument('--roi', required=True)
    ap.add_argument('--zoom', type=int, default=4)
    ap.add_argument('--gain', type=float, default=1.0)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    x, y, w, h = (int(v) for v in a.roi.split(','))
    if '-' in a.frames:
        f0, f1 = (int(v) for v in a.frames.split('-'))
        frames = list(range(f0, f1 + 1))
    else:
        frames = [int(v) for v in a.frames.split(',')]
    modes = a.modes.split(',')
    z, pad, label = a.zoom, 4, 16
    W, H = w * z, h * z
    sheet = Image.new('RGB', (len(frames) * (W + pad) + pad, len(modes) * (H + label + pad) + label + pad), (32, 32, 32))
    d = ImageDraw.Draw(sheet)
    for j, f in enumerate(frames):
        d.text((pad + j * (W + pad), 2), f'f{f}', fill=(255, 255, 255))
    for i, m in enumerate(modes):
        root = Path(a.capture)
        if m.startswith('2:'):
            root, m = Path(a.capture2), m[2:]
        top = label + pad + i * (H + label + pad)
        d.text((pad, top), f'{m}  roi {x},{y},{w},{h}  x{z} nearest' + (f'  brightness x{a.gain:g}' if a.gain != 1 else ''), fill=(255, 255, 0))
        for j, f in enumerate(frames):
            img = Image.open(root / m / f'frame_{f:05d}.png').convert('RGB').crop((x, y, x + w, y + h))
            if a.gain != 1:
                img = img.point(lambda v: min(255, int(v * a.gain + 0.5)))
            sheet.paste(img.resize((W, H), Image.NEAREST), (pad + j * (W + pad), top + label))
    Path(a.out).parent.mkdir(parents=True, exist_ok=True)
    sheet.save(a.out)
    print(a.out, sheet.size)


if __name__ == '__main__':
    main()
