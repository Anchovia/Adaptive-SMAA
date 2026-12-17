"""Quality of O-ERSP-NP (Edge T2x-R without the previous-edge test) next to O-ERSP, case 4 (O-T2X-R), O-FR and O-1X
(validation/ersp-np-quality).

One -improvedSmaaCapture run per scene with IMPROVED_SMAA_ONLY=SS-REF,O-1X,O-T2X-R,O-FR,O-ERSP,O-ERSP-NP. SS-REF (2x
resolution, 3x3 grid, 8x MSAA, no history) is a spatial reference of each frame, not temporal ground truth.

Checks: frames 00000..00239, 1920x1061 and valid PNG chunk CRCs in every mode.

Per mode and frame f (RGB 0..255, channel max where a pixel test is named):
  psnr     RGB PSNR against SS-REF
  flicker  mean |(I_f - R_f) - (I_{f-1} - R_{f-1})|: how much the error against the reference changes between frames
  alt8     share of pixels whose channel-max change |I_f - I_{f-1}| exceeds 8 levels (the metric of
           Docs/Final-SMAA-Demo-Edge-T2xR/readme-ko.md; with a still camera only jitter, history and objects change it)
NP against ERSP per frame: pixels that differ at all and by more than 8 levels; in frames f >= 1, pixels whose change
exceeds 8 levels in NP but not in ERSP (np_only_alt8) and the reverse (ersp_only_alt8). Maps of these counts summed over
each phase, in 16x16 blocks (npy and a heat-map PNG), and the blocks with the largest sums, to choose sheet ROIs.

Phases of the camera timeline (still 60 / move 120 / still 60): still_before f6-59, moving f61-179, transition
f180-209, settled f201-230 (the still window of the earlier alternation numbers), last f220-239.

usage: python analyze_ersp_np_quality.py --run bistro=<capture dir> --run minecraft=<capture dir> --out <dir>
"""
import argparse
import json
import zlib
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

MODES = ['O-1X', 'O-T2X-R', 'O-FR', 'O-ERSP', 'O-ERSP-NP']
REF = 'SS-REF'
FRAMES = 240
SIZE = (1920, 1061)
BLOCK = 16
PHASES = {'still_before': range(6, 60), 'moving': range(61, 180), 'transition': range(180, 210),
          'settled': range(201, 231), 'last': range(220, 240)}


def frame(d, f):
    return Path(d) / f'frame_{f:05d}.png'


def crc_ok(p):
    b = p.read_bytes()
    if b[:8] != b'\x89PNG\r\n\x1a\n':
        return False
    i = 8
    while i < len(b):
        n = int.from_bytes(b[i:i + 4], 'big')
        kind, data, crc = b[i + 4:i + 8], b[i + 8:i + 8 + n], b[i + 8 + n:i + 12 + n]
        if len(crc) != 4 or zlib.crc32(kind + data) != int.from_bytes(crc, 'big'):
            return False
        i += 12 + n
        if kind == b'IEND':
            return True
    return False


def load(p):
    with Image.open(p) as im:
        return np.asarray(im.convert('RGB'), dtype=np.int16)


def blocks(mask):
    h, w = mask.shape
    ph, pw = -h % BLOCK, -w % BLOCK
    m = np.pad(mask.astype(np.int32), ((0, ph), (0, pw)))
    return m.reshape((h + ph) // BLOCK, BLOCK, (w + pw) // BLOCK, BLOCK).sum((1, 3))


def frame_job(args):
    run, f = args
    cur = {m: load(frame(Path(run) / m, f)) for m in MODES + [REF]}
    prev = {m: load(frame(Path(run) / m, f - 1)) for m in MODES + [REF]} if f > 0 else None
    out = dict(f=f, modes={})
    r = cur[REF]
    for m in MODES:
        d = cur[m] - r
        mse = float((d.astype(np.float64) ** 2).mean())
        row = dict(psnr=float(10 * np.log10(255 ** 2 / mse)) if mse > 0 else None)
        if prev is not None:
            row['flicker'] = float(np.abs(d - (prev[m] - prev[REF])).mean())
            row['alt8'] = float((np.abs(cur[m] - prev[m]).max(-1) > 8).mean())
        out['modes'][m] = row
    diff = np.abs(cur['O-ERSP-NP'] - cur['O-ERSP']).max(-1)
    out['differ_any'] = int((diff > 0).sum())
    out['differ8'] = int((diff > 8).sum())
    out['differ8_map'] = blocks(diff > 8)
    if prev is not None:
        a_np = np.abs(cur['O-ERSP-NP'] - prev['O-ERSP-NP']).max(-1) > 8
        a_er = np.abs(cur['O-ERSP'] - prev['O-ERSP']).max(-1) > 8
        out['np_only_alt8'] = int((a_np & ~a_er).sum())
        out['ersp_only_alt8'] = int((a_er & ~a_np).sum())
        out['np_only_map'] = blocks(a_np & ~a_er)
    return out


def check(d):
    expect = [f'frame_{i:05d}.png' for i in range(FRAMES)]
    names = sorted(p.name for p in Path(d).glob('frame_*.png'))
    bad = [n for n in expect if not (Path(d) / n).is_file() or not crc_ok(Path(d) / n)]
    with Image.open(Path(d) / expect[0]) as im:
        size = im.size
    return dict(frames=len(names), exact_names=names == expect, damaged_or_missing=bad[:10], size=list(size),
                pass_=names == expect and not bad and size == SIZE)


def heat(m, path):
    v = m.astype(np.float64)
    v = v / v.max() if v.max() > 0 else v
    img = (np.stack([v, v * 0.3, 1 - v], -1) * 255).astype(np.uint8)
    Image.fromarray(img).resize((m.shape[1] * 4, m.shape[0] * 4), Image.NEAREST).save(path)


def top_blocks(m, n=8):
    idx = np.argsort(m.ravel())[::-1][:n]
    return [dict(x=int(i % m.shape[1]) * BLOCK, y=int(i // m.shape[1]) * BLOCK, count=int(m.ravel()[i])) for i in idx
            if m.ravel()[i] > 0]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--run', action='append', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    result = {}
    for spec in a.run:
        scene, run = spec.split('=', 1)
        checks = {m: check(Path(run) / m) for m in MODES + [REF]}
        with ProcessPoolExecutor(6) as ex:
            rows = sorted(ex.map(frame_job, [(run, f) for f in range(FRAMES)]), key=lambda r: r['f'])
        phases = {}
        for name, fr in PHASES.items():
            p = {}
            for m in MODES:
                vals = [rows[f]['modes'][m] for f in fr]
                p[m] = {k: float(np.mean([v[k] for v in vals if v.get(k) is not None])) for k in ('psnr', 'flicker', 'alt8')}
            px = SIZE[0] * SIZE[1]
            p['np_vs_ersp'] = dict(
                differ_any=float(np.mean([rows[f]['differ_any'] for f in fr])) / px,
                differ8=float(np.mean([rows[f]['differ8'] for f in fr])) / px,
                differ8_max=max(rows[f]['differ8'] for f in fr) / px,
                np_only_alt8=float(np.mean([rows[f]['np_only_alt8'] for f in fr])) / px,
                ersp_only_alt8=float(np.mean([rows[f]['ersp_only_alt8'] for f in fr])) / px)
            d8 = sum(rows[f]['differ8_map'] for f in fr)
            na = sum(rows[f]['np_only_map'] for f in fr)
            np.save(out / f'{scene}_{name}_differ8.npy', d8)
            np.save(out / f'{scene}_{name}_np_only_alt8.npy', na)
            heat(d8, out / f'{scene}_{name}_differ8.png')
            heat(na, out / f'{scene}_{name}_np_only_alt8.png')
            p['top_differ8'] = top_blocks(d8)
            p['top_np_only_alt8'] = top_blocks(na)
            phases[name] = p
        per_frame = [dict(f=r['f'], differ_any=r['differ_any'], differ8=r['differ8'],
                          np_only_alt8=r.get('np_only_alt8'), ersp_only_alt8=r.get('ersp_only_alt8'),
                          alt8={m: r['modes'][m].get('alt8') for m in MODES}) for r in rows]
        result[scene] = dict(run=run, checks=checks, checks_pass=all(c['pass_'] for c in checks.values()),
                             phases=phases, per_frame=per_frame)
    (out / 'np_quality.json').write_text(json.dumps(result, indent=1), encoding='utf-8')
    for scene, s in result.items():
        print(f'== {scene} checks {"PASS" if s["checks_pass"] else "FAIL"}')
        for name, p in s['phases'].items():
            print(f'  {name}')
            for m in MODES:
                v = p[m]
                print(f'    {m:10s} psnr {v["psnr"]:7.3f}  flicker {v["flicker"]:.4f}  alt8 {100 * v["alt8"]:7.3f}%')
            n = p['np_vs_ersp']
            print(f'    NP vs ERSP: differ {100 * n["differ_any"]:.3f}%  >8 {100 * n["differ8"]:.4f}% (max {100 * n["differ8_max"]:.4f}%)'
                  f'  NP-only alt8 {100 * n["np_only_alt8"]:.4f}%  ERSP-only alt8 {100 * n["ersp_only_alt8"]:.4f}%')


if __name__ == '__main__':
    main()
