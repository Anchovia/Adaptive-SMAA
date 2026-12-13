"""Ghosting of a moving object under a moving camera (bistro-object-cam; experiment/edge-t2xr-moving-ghost).

bistro-object-cam runs the camera path of bistro (still 0..60, moving 61..180, still 181..239) and moves the scooter of
bistro-object over the same phases. The modes come from one or more capture runs of -improvedSmaaCapture on this
timeline (fixed 60 Hz, warm-up 60, history reset at frame 0); a mode found in several runs must be byte-equal in all of
them (a mismatch is read and compared again: the analysis PC has a memory fault).

Object mask per frame t: pixels where SS-REF of bistro-object-cam differs from SS-REF of bistro (same camera, scooter
at rest; --static) by more than 8 in a channel in frame t, t-1 or t-2, dilated by 4 pixels. It covers the scooter now,
where it was in the two previous frames and the background it uncovered, which is where a history ghost of the
scooter lies.

Metrics against SS-REF per frame (as analyze_edge_t2xr_quality.py): psnr, ssim, mae of the whole frame, psnr and mae
inside the object mask, and
  ghost       pixels with |mode - 1X| > 24 and |mode - ref| > |1X - ref| + 24 (channel max, 1X of the same spatial
              SMAA), in the whole frame;
  obj_ghost   the same inside the object mask.

Without --static (camera scenes bistro and minecraft) the object mask and its metrics are left out. --pair A:B counts
per frame the pixels where mode A differs from mode B (channel max > 0, > 1/255), e.g. the new check against Edge T2x-R.

usage: analyze_edge_t2xr_moving_ghost.py --run <dir> [--run <dir> ...] [--static <bistro run>] [--pair A:B ...] --out <json>
"""
import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import cv2
import numpy as np

from analyze_edge_t2xr_quality import FRAMES, REF, bridge, check, frame, luma, psnr, rgb, ssim_map

PHASES = {'still_before': range(5, 60), 'moving': range(60, 180), 'object': range(62, 181), 'fast': range(75, 106),
          'transition': range(180, 210), 'settled': range(220, 240)}
ORDER = [f'{k}-{m}' for k in 'OA' for m in ('1X', 'T2X-R', 'T2X-OV', 'SEL', 'FR', 'ERDB', 'ERSP', 'ERSP-OV', 'ERSW', 'ERSC', 'ERSC-OV')]
KERNEL = cv2.getStructuringElement(cv2.MORPH_RECT, (9, 9))


def object_mask(run_ref, static_ref, f):
    m = np.zeros((1061, 1920), bool)
    for g in range(max(0, f - 2), f + 1):
        m |= np.abs(rgb(frame(run_ref, g)) - rgb(frame(static_ref, g))).max(-1) > 8
    return cv2.dilate(m.astype(np.uint8), KERNEL).astype(bool)


def frame_job(args):
    where, modes, static, pairs, f = args
    r = rgb(frame(where[REF], f)); rl = luma(r)
    mask = object_mask(where[REF], Path(static) / REF, f) if static else np.zeros(r.shape[:2], bool)
    one_err = {k: np.abs(rgb(frame(where[f'{k}-1X'], f)) - r).max(-1) for k in ('O', 'A')}
    one = {k: rgb(frame(where[f'{k}-1X'], f)) for k in ('O', 'A')}
    out = dict(f=f, mask=int(mask.sum()))
    for m in modes:
        v = rgb(frame(where[m], f)); d = v - r
        k = m[0]
        g = (np.abs(v - one[k]).max(-1) > 24) & (np.abs(d).max(-1) > one_err[k] + 24)
        e = dict(psnr=psnr(float((d * d).mean())), ssim=float(ssim_map(luma(v), rl).mean()), mae=float(np.abs(d).mean()),
                 ghost=int(g.sum()), obj_ghost=int((g & mask).sum()))
        if mask.any():
            dm = d[mask]
            e.update(obj_psnr=psnr(float((dm * dm).mean())), obj_mae=float(np.abs(dm).mean()))
        out[m] = e
    for a, b in pairs:
        d = np.abs(rgb(frame(where[a], f)) - rgb(frame(where[b], f))).max(-1)
        out[f'{a}:{b}'] = dict(any=int((d > 0).sum()), over1=int((d > 1).sum()), max=int(d.max()))
    return out


def phase_mean(rows, fr, m):
    vals = [rows[f][m] for f in fr]
    out = {k: float(np.mean([v[k] for v in vals if v.get(k) is not None])) for k in ('psnr', 'ssim', 'mae', 'ghost', 'obj_ghost')}
    if any('obj_mae' in v for v in vals):
        out.update({k: float(np.mean([v[k] for v in vals if k in v])) for k in ('obj_psnr', 'obj_mae')})
    out.update(ghost_max=int(max(v['ghost'] for v in vals)), obj_ghost_max=int(max(v['obj_ghost'] for v in vals)))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--run', action='append', required=True)
    ap.add_argument('--static')
    ap.add_argument('--pair', action='append', default=[])
    ap.add_argument('--out', required=True)
    x = ap.parse_args()
    found = {}
    for run in x.run:
        for d in sorted(Path(run).iterdir()):
            if d.is_dir():
                found.setdefault(d.name, []).append(d)
    where = {m: ds[0] for m, ds in found.items()}
    modes = [m for m in ORDER if m in where] + sorted(m for m in where if m not in ORDER and m != REF)
    checks = {m: check(where[m]) for m in [REF] + modes}
    bridges = {f'{m}:{i}': bridge(ds[i], ds[0]) for m, ds in found.items() for i in range(1, len(ds))}
    pairs = [tuple(p.split(':')) for p in x.pair]
    res = dict(runs=x.run, static=x.static, pairs=x.pair, modes=modes, reference=REF, checks=checks, bridges=bridges,
               all_checks_pass=all(c['pass_'] for c in checks.values()) and all(b['pass_'] for b in bridges.values()))
    if res['all_checks_pass']:
        with ProcessPoolExecutor(max_workers=6) as ex:
            rows = list(ex.map(frame_job, [(where, modes, x.static, pairs, f) for f in range(FRAMES)], chunksize=4))
        res['summary'] = {ph: {m: phase_mean(rows, fr, m) for m in modes} for ph, fr in PHASES.items()}
        res['summary']['mask_mean'] = {ph: float(np.mean([rows[f]['mask'] for f in fr])) for ph, fr in PHASES.items()}
        for p in x.pair:
            res['summary'][p] = {ph: {k: float(np.mean([rows[f][p][k] for f in fr])) for k in ('any', 'over1', 'max')} | {'max_any': max(rows[f][p]['any'] for f in fr)}
                                 for ph, fr in PHASES.items()}
        res['frames'] = rows
        for ph in ('moving', 'object'):
            print(ph, {m: (round(res['summary'][ph][m]['psnr'], 3), round(res['summary'][ph][m]['obj_ghost'], 1)) for m in modes}, flush=True)
    else:
        print('checks failed', flush=True)
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(res, indent=1) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
