"""Edge T2x-R with the same-phase colour check (O-ERSP, A-ERSP; experiment/edge-t2xr-phase-check) against the
reference, next to Edge T2x-R (ERDB), T2x-R (case 4), Improved (SEL) and SMAA 1x.

Two capture runs per scene of -improvedSmaaCapture: the base run of validation/edge-t2xr-quality (SS-REF and the 13
modes of analyze_edge_t2xr_quality.py) and a new run with O-ERDB, O-ERSP, A-ERDB, A-ERSP from this branch. Both use
the same timeline (fixed 60 Hz, warm-up 60, history reset at frame 0).

Checks
  frames 00000..00239, 1920x1061 and valid PNG chunk CRCs in the new modes;
  O-ERDB and A-ERDB of the new run byte-equal to the base run (same timeline, Edge T2x-R unchanged by the branch); a
  mismatch is read and compared again (the analysis PC has a memory fault).

Metrics against SS-REF per frame, as analyze_edge_t2xr_quality.py (psnr, ssim, mae, ghost; ROI scooter in
bistro-object), and per frame:
  changed   pixels where ERSP differs from ERDB of the same spatial SMAA (channel max > 0) and > 1/255;
  scooter   bistro-object: of the changed pixels > 1/255, those inside the scooter ROI.

usage: analyze_edge_t2xr_phase_check.py --base <scene>=<run> --new <scene>=<run> [...] --out <json>
"""
import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

from analyze_edge_t2xr_quality import FRAMES, PHASES, REF, ROI, bridge, check, frame, luma, metrics, rgb

MODES = ['O-1X', 'O-T2X-R', 'O-SEL', 'O-ERDB', 'O-ERSP', 'A-1X', 'A-T2X-R', 'A-SEL', 'A-ERDB', 'A-ERSP']
NEW = ('O-ERSP', 'A-ERSP')
BRIDGED = ('O-ERDB', 'A-ERDB')


def frame_job(args):
    base, new, scene, f = args
    where = lambda m: Path(new if m in NEW else base) / m
    r = rgb(frame(Path(base) / REF, f)); rl = luma(r)
    one = {k: rgb(frame(where(f'{k}-1X'), f)) for k in ('O', 'A')}
    one_err = {k: np.abs(v - r).max(-1) for k, v in one.items()}
    out = dict(f=f)
    images = {}
    for m in MODES:
        v = rgb(frame(where(m), f)); images[m] = v
        out[m] = metrics(v, r, rl)
        k = m[0]
        g = (np.abs(v - one[k]).max(-1) > 24) & (np.abs(v - r).max(-1) > one_err[k] + 24)
        out[m]['ghost'] = int(g.sum())
        if scene == 'bistro-object':
            out[m]['roi'] = {name: metrics(v, r, rl, rect) for name, rect in ROI.items()}
    for k in ('O', 'A'):
        d = np.abs(images[f'{k}-ERSP'] - images[f'{k}-ERDB']).max(-1)
        c = dict(any=int((d > 0).sum()), over1=int((d > 1).sum()), max=int(d.max()))
        if scene == 'bistro-object':
            x0, y0, x1, y1 = ROI['scooter']
            c['scooter_over1'] = int((d[y0:y1, x0:x1] > 1).sum())
        out[f'{k}-changed'] = c
    return out


def phase_mean(rows, fr, key, sub=None):
    vals = [(rows[f][key]['roi'][sub] if sub else rows[f][key]) for f in fr]
    out = {k: float(np.mean([v[k] for v in vals if v[k] is not None])) for k in ('psnr', 'ssim', 'mae')}
    if sub is None:
        out['ghost'] = float(np.mean([v['ghost'] for v in vals]))
        out['ghost_max'] = int(max(v['ghost'] for v in vals))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--base', action='append', required=True)
    ap.add_argument('--new', action='append', required=True)
    ap.add_argument('--out', required=True)
    x = ap.parse_args()
    bases = dict(r.split('=', 1) for r in x.base)
    news = dict(r.split('=', 1) for r in x.new)
    res = dict(modes=MODES, new_modes=list(NEW), reference=REF, scenes={})
    for scene, new in news.items():
        base = bases[scene]
        checks = {m: check(Path(new) / m) for m in NEW + BRIDGED}
        bridges = {m: bridge(Path(new) / m, Path(base) / m) for m in BRIDGED}
        s = dict(base=base, new=new, checks=checks, bridges=bridges,
                 all_checks_pass=all(c['pass_'] for c in checks.values()) and all(b['pass_'] for b in bridges.values()))
        if not s['all_checks_pass']:
            res['scenes'][scene] = s
            print(scene, 'checks failed', flush=True)
            continue
        with ProcessPoolExecutor(max_workers=6) as ex:
            rows = list(ex.map(frame_job, [(base, new, scene, f) for f in range(FRAMES)], chunksize=4))
        kind = 'object' if scene == 'bistro-object' else 'camera'
        summary = {ph: {m: phase_mean(rows, fr, m) for m in MODES} for ph, fr in PHASES[kind].items()}
        if kind == 'object':
            summary.update({f'{ph}_{k}': {m: phase_mean(rows, fr, m, k) for m in MODES} for k in ROI for ph, fr in PHASES[kind].items()})
        for ph, fr in PHASES[kind].items():
            for k in ('O', 'A'):
                c = [rows[f][f'{k}-changed'] for f in fr]
                summary[ph][f'{k}-changed'] = {n: float(np.mean([v[n] for v in c])) for n in c[0]} | {'max_any': max(v['any'] for v in c)}
        s.update(summary=summary, frames=rows)
        res['scenes'][scene] = s
        main_phase = 'moving' if kind == 'camera' else 'fast'
        print(scene, 'done', {m: round(summary[main_phase][m]['psnr'], 3) for m in MODES}, flush=True)
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(res, indent=1) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
