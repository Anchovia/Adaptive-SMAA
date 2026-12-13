"""Object velocity on Edge T2x-R (experiment/edge-t2xr-object-velocity): bistro-object (camera still, scooter moving 61..180) for the -OV modes: PSNR and MAE against SS-REF in the whole frame
and in the scooter ROI (980,560)-(1340,770) of analyze_edge_t2xr_quality.py, per phase; pixels per frame where a -OV
mode differs from its mode without object velocity; byte bridges for modes found in several runs (a mismatch is read
again: the analysis PC has a memory fault).
usage: analyze_edge_t2xr_ov_still.py <out json> <run> [<run> ...]"""
import hashlib
import json
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_edge_t2xr_quality import frame, rgb, psnr

PHASES = {'still': range(6, 61), 'object': range(62, 181), 'fast': range(75, 106), 'after': range(190, 240)}
X0, Y0, X1, Y1 = 980, 560, 1340, 770
ORDER = [f'{k}-{m}' for k in 'OA' for m in ('1X', 'T2X-R', 'T2X-OV', 'SEL', 'ERDB', 'ERSP', 'ERSP-OV', 'ERSC', 'ERSC-OV')]
PAIRS = [(f'{k}-{a}-OV', f'{k}-{a}' if a != 'T2X' else f'{k}-T2X-R') for k in 'OA' for a in ('T2X', 'ERSP', 'ERSC')]


def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def same(a, b):
    for _ in range(3):
        if sha(a) == sha(b):
            return True
    return False


def job(args):
    where, modes, pairs, f = args
    r = rgb(frame(where['SS-REF'], f))
    out = dict(f=f)
    vals = {}
    for m in modes:
        v = rgb(frame(where[m], f)); vals[m] = v; d = v - r; dr = d[Y0:Y1, X0:X1]
        out[m] = dict(psnr=psnr(float((d * d).mean())), mae=float(np.abs(d).mean()),
                      roi_psnr=psnr(float((dr * dr).mean())), roi_mae=float(np.abs(dr).mean()))
    for a, b in pairs:
        dd = np.abs(vals[a] - vals[b]).max(-1)
        out[f'{a}:{b}'] = dict(any=int((dd > 0).sum()), over1=int((dd > 1).sum()), roi_any=int((dd[Y0:Y1, X0:X1] > 0).sum()))
    return out


def main():
    outp, runs = sys.argv[1], sys.argv[2:]
    found = {}
    for run in runs:
        for d in sorted(Path(run).iterdir()):
            if d.is_dir():
                found.setdefault(d.name, []).append(d)
    where = {m: ds[0] for m, ds in found.items()}
    modes = [m for m in ORDER if m in where]
    pairs = [p for p in PAIRS if p[0] in where and p[1] in where]
    bridges = {}
    for m, ds in found.items():
        for d in ds[1:]:
            bad = [f for f in range(240) if not same(frame(d, f), frame(ds[0], f))]
            bridges[f'{m}:{d}'] = dict(frames=240, mismatch=len(bad), first=bad[:5])
    count = {m: len(list(Path(where[m]).glob('frame_*.png'))) for m in ['SS-REF'] + modes}
    ok = all(b['mismatch'] == 0 for b in bridges.values()) and all(c == 240 for c in count.values())
    res = dict(runs=runs, modes=modes, roi=[X0, Y0, X1, Y1], counts=count, bridges=bridges, pass_=ok)
    if ok:
        with ProcessPoolExecutor(max_workers=6) as ex:
            rows = list(ex.map(job, [(where, modes, pairs, f) for f in range(240)], chunksize=4))
        res['summary'] = {ph: {m: {k: float(np.mean([rows[f][m][k] for f in fr])) for k in ('psnr', 'mae', 'roi_psnr', 'roi_mae')}
                               for m in modes} for ph, fr in PHASES.items()}
        res['pairs'] = {f'{a}:{b}': {ph: {k: float(np.mean([rows[f][f'{a}:{b}'][k] for f in fr])) for k in ('any', 'over1', 'roi_any')}
                                     for ph, fr in PHASES.items()} for a, b in pairs}
        res['identical_frames'] = {f'{a}:{b}': [f for f in range(240) if rows[f][f'{a}:{b}']['any'] == 0] for a, b in pairs}
        res['frames'] = rows
        for ph in PHASES:
            print(ph, {m: (round(res['summary'][ph][m]['roi_psnr'], 3), round(res['summary'][ph][m]['roi_mae'], 3)) for m in modes})
    else:
        print('checks failed', bridges, count)
    Path(outp).write_text(json.dumps(res, indent=1) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
