"""Display-rate view of the -improvedSmaaMicro captures (rendering at about 1000 FPS, a 60 Hz display).

The micro timeline simulates 1000 FPS, so one 60 Hz refresh spans about 16 rendered frames. This averages every
mode's frames over non-overlapping blocks of N frames (default 16) in linear light, the supersample reference
(SS-REF) likewise, and reports per block
  error     mean |B_mode - B_ref| (sRGB 0..255 after averaging)       how far the displayed image is from the reference
  flicker   mean |(B_mode,k - B_mode,k-1) - (B_ref,k - B_ref,k-1)|    change between refreshes the reference does not have
The camera rows of the report mark the moving frames; a block is 'moving' if any of its frames moved, 'still' if
none did. ROIs (--roi x,y,w,h) are reported separately. This is a model of temporal integration (the eye and the
display mixing many frames), not a measurement of a real display: tearing and the eye are not modelled.

usage: python analyze_micro_perceived.py --capture <micro run dir> --report <results.csv> --out <dir> [--block 16] [--roi ...]
"""
import argparse, csv, json
from pathlib import Path
import numpy as np
from PIL import Image


def srgb_to_linear(c):
    c = c / 255.0
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def linear_to_srgb(c):
    c = np.clip(c, 0, 1)
    return 255.0 * np.where(c <= 0.0031308, 12.92 * c, 1.055 * c ** (1 / 2.4) - 0.055)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--capture', required=True)
    ap.add_argument('--report', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--block', type=int, default=16)
    ap.add_argument('--roi', action='append', default=[])
    a = ap.parse_args()
    cap, out = Path(a.capture), Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    rois = [tuple(int(v) for v in r.split(',')) for r in a.roi]
    moved = {}
    for row in csv.reader(open(a.report, encoding='utf-8', errors='replace')):
        row = [c.strip() for c in row]
        if len(row) >= 4 and row[0] == 'camera':
            moved[int(row[1])] = row[3] == 'moved'
    n = len(moved)
    names = sorted(p.name for p in cap.iterdir() if p.is_dir())
    assert 'SS-REF' in names
    B = a.block
    blocks = [(s, min(s + B, n)) for s in range(1, n, B) if s + B <= n]   # frame 0 is the reset frame
    lut = srgb_to_linear(np.arange(256, dtype=np.float64)).astype(np.float32)
    avg = {}
    for m in names:
        res = []
        for s, e in blocks:
            acc = None
            for f in range(s, e):
                img = lut[np.asarray(Image.open(cap / m / f'frame_{f:05d}.png').convert('RGB'))]
                acc = img if acc is None else acc + img
            res.append(linear_to_srgb(acc / (e - s)).astype(np.float32))
        avg[m] = res
        print('averaged', m, flush=True)
    rows = []
    for m in names:
        if m == 'SS-REF':
            continue
        for k, (s, e) in enumerate(blocks):
            kind = 'moving' if any(moved[f] for f in range(s, e)) else 'still'
            d = avg[m][k] - avg['SS-REF'][k]
            r = {'mode': m, 'block': k, 'first': s, 'last': e - 1, 'kind': kind, 'error': float(np.abs(d).mean())}
            for i, (x, y, w, h) in enumerate(rois):
                r[f'error_roi{i}'] = float(np.abs(d[y:y + h, x:x + w]).mean())
            if k > 0:
                dd = d - (avg[m][k - 1] - avg['SS-REF'][k - 1])
                r['flicker'] = float(np.abs(dd).mean())
                for i, (x, y, w, h) in enumerate(rois):
                    r[f'flicker_roi{i}'] = float(np.abs(dd[y:y + h, x:x + w]).mean())
            rows.append(r)
    keys = sorted({k for r in rows for k in r}, key=lambda k: (k not in ('mode', 'block', 'first', 'last', 'kind'), k))
    with open(out / f'perceived_b{B}.csv', 'w', newline='', encoding='utf-8') as fh:
        w = csv.DictWriter(fh, fieldnames=keys)
        w.writeheader()
        w.writerows(rows)
    summary = {'capture': str(cap), 'block': B, 'rois': rois, 'modes': {}}
    metrics = [k for k in keys if k.startswith('error') or k.startswith('flicker')]
    for m in sorted({r['mode'] for r in rows}):
        s = {}
        for kind in ('moving', 'still', 'all'):
            pr = [r for r in rows if r['mode'] == m and (kind == 'all' or r['kind'] == kind)]
            s[kind] = {k: float(np.mean([r[k] for r in pr if k in r])) for k in metrics if any(k in r for r in pr)}
        summary['modes'][m] = s
        print(m, {kind: {k: round(v, 4) for k, v in s[kind].items() if k in ('error', 'flicker')} for kind in s})
    (out / f'perceived_b{B}.json').write_text(json.dumps(summary, indent=1) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
