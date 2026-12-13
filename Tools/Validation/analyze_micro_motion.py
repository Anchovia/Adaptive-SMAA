"""Quality of the -improvedSmaaMicro captures against the supersample reference of the same frame.

For every mode and frame f (RGB, 0..255):
  error      mean |I_f - R_f|                                   distance from the supersample reference
  flicker    mean |(I_f - R_f) - (I_{f-1} - R_{f-1})|           how much that error changes from one frame to
                                                                the next: crawling or popping aliasing (moire)
                                                                that the reference does not have
  change     mean |I_f - I_{f-1}|                               plain frame-to-frame change (scene motion included)
Means are over the whole frame and over the ROIs given with --roi x,y,w,h (any number).
The camera rows of the report give the parts of the timeline (moving runs and still runs).
Also writes, per mode, a 16x16-block map of the flicker summed over the moving frames and over the still
frames (npy and a heat-map PNG) to find where the aliasing changes.

usage: python analyze_micro_motion.py --capture <micro run dir> --report <results.csv> --out <dir> [--roi x,y,w,h ...]
"""
import argparse, csv, json
from pathlib import Path
import numpy as np
from PIL import Image

MODES = ['SS-REF', 'O-1X', 'O-T2X', 'O-T2X-R', 'O-SEL', 'A-SEL', 'O-FR', 'A-FR', 'O-ER', 'A-ER', 'O-ER3', 'A-ER3', 'O-ERD', 'A-ERD', 'O-ERD5', 'A-ERD5', 'O-ERDB', 'A-ERDB']


def load(p):
    return np.asarray(Image.open(p).convert('RGB')).astype(np.int16)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--capture', required=True)
    ap.add_argument('--report', required=True)
    ap.add_argument('--out', required=True)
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
    frames = sorted(moved)
    assert frames == list(range(len(frames))), 'camera rows missing'
    n = len(frames)
    # Parts: runs of moving frames and of still frames (frame 0 is the reset frame, counted as its own part).
    parts, start = [], 1
    for f in range(2, n + 1):
        if f == n or moved[f] != moved[start]:
            parts.append(('moving' if moved[start] else 'still', start, f - 1))
            start = f
    names = [m for m in MODES if (cap / m).is_dir()]
    assert names[0] == 'SS-REF', 'no reference'
    H, W = load(cap / 'SS-REF' / 'frame_00000.png').shape[:2]
    bh, bw = H // 16, W // 16
    rows = []
    maps = {m: {'moving': np.zeros((bh, bw)), 'still': np.zeros((bh, bw))} for m in names[1:]}
    prev_ref = None
    prev = {}
    for f in range(n):
        ref = load(cap / 'SS-REF' / f'frame_{f:05d}.png')
        for m in names[1:]:
            img = load(cap / m / f'frame_{f:05d}.png')
            e = img - ref
            r = {'mode': m, 'frame': f, 'moved': int(moved[f]), 'error': float(np.abs(e).mean())}
            for i, (x, y, w, h) in enumerate(rois):
                r[f'error_roi{i}'] = float(np.abs(e[y:y + h, x:x + w]).mean())
            if f > 0:
                pe, pimg = prev[m]
                d = np.abs(e - pe)
                r['flicker'] = float(d.mean())
                r['change'] = float(np.abs(img - pimg).mean())
                for i, (x, y, w, h) in enumerate(rois):
                    r[f'flicker_roi{i}'] = float(d[y:y + h, x:x + w].mean())
                    r[f'change_roi{i}'] = float(np.abs(img - pimg)[y:y + h, x:x + w].mean())
                blocks = d.sum(axis=2)[:bh * 16, :bw * 16].reshape(bh, 16, bw, 16).sum(axis=(1, 3))
                maps[m]['moving' if moved[f] else 'still'] += blocks
            prev[m] = (e, img)
            rows.append(r)
        if f > 0:
            rows.append({'mode': 'SS-REF', 'frame': f, 'moved': int(moved[f]), 'change': float(np.abs(ref - prev_ref).mean()),
                         **{f'change_roi{i}': float(np.abs(ref - prev_ref)[y:y + h, x:x + w].mean()) for i, (x, y, w, h) in enumerate(rois)}})
        prev_ref = ref
    keys = sorted({k for r in rows for k in r}, key=lambda k: (k not in ('mode', 'frame', 'moved'), k))
    with open(out / 'per_frame.csv', 'w', newline='', encoding='utf-8') as fh:
        w = csv.DictWriter(fh, fieldnames=keys)
        w.writeheader()
        w.writerows(rows)
    summary = {'capture': str(cap), 'rois': rois, 'parts': parts, 'modes': {}}
    metrics = [k for k in keys if k not in ('mode', 'frame', 'moved')]
    for m in names:
        mr = [r for r in rows if r['mode'] == m]
        s = {}
        for kind, a0, a1 in parts:
            pr = [r for r in mr if a0 <= r['frame'] <= a1]
            s[f'{kind} {a0}-{a1}'] = {k: float(np.mean([r[k] for r in pr if k in r])) for k in metrics if any(k in r for r in pr)}
        for kind in ('moving', 'still'):
            pr = [r for r in mr if r['frame'] > 0 and bool(r['moved']) == (kind == 'moving')]
            s[f'all {kind}'] = {k: float(np.mean([r[k] for r in pr if k in r])) for k in metrics if any(k in r for r in pr)}
        summary['modes'][m] = s
    (out / 'summary.json').write_text(json.dumps(summary, indent=1) + '\n', encoding='utf-8')
    top = max(float(v.max()) for mm in maps.values() for v in mm.values()) or 1.0
    for m, mm in maps.items():
        for kind, v in mm.items():
            np.save(out / f'flicker_blocks_{m}_{kind}.npy', v)
            img = (np.clip(v / (top * 0.25), 0, 1) * 255).astype(np.uint8)
            Image.fromarray(img).resize((bw * 4, bh * 4), Image.NEAREST).save(out / f'flicker_blocks_{m}_{kind}.png')
    for m in names[1:]:
        print(m, {k: round(v.get('flicker', float('nan')), 4) for k, v in summary['modes'][m].items() if k.startswith('all')},
              {k: round(v.get('error', float('nan')), 4) for k, v in summary['modes'][m].items() if k.startswith('all')})


if __name__ == '__main__':
    main()
