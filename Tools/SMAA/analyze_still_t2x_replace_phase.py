"""Quality analysis of the same-phase colour check (experiment/still-t2x-replace-phase-color, captures c39).

Modes
  O-1X, A-1X        SMAA 1X, from the c28 capture of the base branch (same timeline and settings)
  T2X-R             native case 4 (O-T2X-R), c38 (bridged byte-for-byte to c28)
  final             Adaptive 1% + selected route + (c') Cross5, c38 (bridged to c28)
  now2              final + still-phase T2x stage, immediate decision after 2 still frames, c38 (bridged to
                    the c37 sjn capture)
  swap              now2's jitter; still frames skip the velocity pass, stage frames write the two-frame
                    blend from the neighborhood pass (no blend pass, no selected resolve), c39 (bridged to the
                    c38 capture of experiment/still-t2x-replace)
  phase             swap with the same-phase colour check (blend only where t = t-2 and t-1 = t-3); no blend on
                    the first three replaced frames of a run (Strict), c39
  warm              the same check, but the first three replaced frames blend unchecked as swap, c39
  guard             the same check; the first three replaced frames blend where the previous colour lies in
                    the current input 3x3 range (+2/255), c39
Reference: supersample spatial reference (2x resolution, 3x3 grid, 8xMSAA, no history), c20-ref.

Per frame and mode:
  mse              RGB MSE against the reference (PSNR = 10 log10(255^2 / mse))
  region mse       flat / sub / edge masks as in c28 analysis/region-psnr/region_psnr.py (from O-1X and
                   the reference, the same masks for every mode)
  ghost            pixels with |mode - S| > 24 (channel max) whose reference error (channel max) is more than
                   24 above S's; S = A-1X for the Adaptive modes and O-1X for T2X-R (definition of the
                   c24/c28 ghost screen)
  adjacent         mean channel-max |mode_f - mode_f-1| over the frame and over the non-edge (flat + sub) pixels,
                   and the share of pixels that changed at all: a still camera with a stable image gives 0
  temporal error   MSE of (mode_f - mode_f-1) - (ref_f - ref_f-1): how far the frame-to-frame change departs
                   from the reference's change (a flicker and lag proxy; the reference has no history)
Phases: still-before f5-59, moving f60-179 (camera moves f61-180), transition f180-209, settled f220-239.
Modes whose folder is missing in a run (a capture of an earlier harness) are left out.

usage: analyze_still_t2x_replace_phase.py --bistro <c39 run dir> --minecraft <c39 run dir>
       --swap-bistro <c38 run dir> --swap-minecraft <c38 run dir> --out <json>
"""
import argparse
import hashlib
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path('D:/SMAAResearchCaptures')
SEL = 'ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha'
FINAL = 'A-' + SEL + '+HistoryVelocityPingPongCross5'
C37 = {'T2X-R': 'O-T2X-R', 'final': FINAL, 'now2': FINAL + '+StillT2X2Now', 'swap': FINAL + '+StillT2X2Swap',
       'phase': FINAL + '+StillT2X2SwapPhase', 'warm': FINAL + '+StillT2X2SwapPhaseWarm',
       'guard': FINAL + '+StillT2X2SwapPhaseGuard'}
SJN = {'bistro': ROOT / 'c37/sjn/capture/bistro/20261212_062156', 'minecraft': ROOT / 'c37/sjn/capture/minecraft/20261212_062514'}
C28 = {'bistro': ROOT / 'c28/ac/capture/bistro/20261120_210101', 'minecraft': ROOT / 'c28/ac/capture/minecraft/20261120_210421'}
REF = {'bistro': ROOT / 'c20-adaptive-20261107/c20-ref/reference/bistro/20261107_172725/SS-Reference',
       'minecraft': ROOT / 'c20-adaptive-20261107/c20-ref/reference/minecraft/20261107_172823/SS-Reference'}
MODES = ['O-1X', 'A-1X', 'T2X-R', 'final', 'now2', 'swap', 'phase', 'warm', 'guard']
SPATIAL = {'O-1X': 'O-1X', 'A-1X': 'A-1X', 'T2X-R': 'O-1X', 'final': 'A-1X', 'now2': 'A-1X', 'swap': 'A-1X',
           'phase': 'A-1X', 'warm': 'A-1X', 'guard': 'A-1X'}
PHASES = {'still_before': range(5, 60), 'moving': range(60, 180), 'transition': range(180, 210), 'settled': range(220, 240)}
REGIONS = ['flat', 'sub', 'edge']
T_FLAT, T_EDGE, GHOST = 2.0, 0.05 * 255, 24.0


def paths(scene, run, f, modes):
    name = f'frame_{f:05d}.png'
    p = {'ref': REF[scene] / name, 'O-1X': C28[scene] / 'O-1X' / name, 'A-1X': C28[scene] / 'A-1X' / name}
    for k, d in C37.items():
        if k in modes:
            p[k] = Path(run) / d / name
    return p


def present(runs):
    """Modes whose 240 frames exist in every run."""
    have = [k for k in MODES if k not in C37 or all(len(list((Path(r) / C37[k]).glob('frame_*.png'))) == 240 for r in runs)]
    return have


def load(p):
    with Image.open(p) as im:
        return np.asarray(im.convert('RGB'), dtype=np.float32)


def luma(img):
    return img @ np.array([0.2126, 0.7152, 0.0722], dtype=np.float32)


def grad(y):
    g = np.zeros_like(y)
    d = np.abs(np.diff(y, axis=1)); g[:, 1:] = np.maximum(g[:, 1:], d); g[:, :-1] = np.maximum(g[:, :-1], d)
    d = np.abs(np.diff(y, axis=0)); g[1:, :] = np.maximum(g[1:, :], d); g[:-1, :] = np.maximum(g[:-1, :], d)
    return g


def dilate(m):
    o = m.copy(); o[1:, :] |= m[:-1, :]; o[:-1, :] |= m[1:, :]
    p = o.copy(); p[:, 1:] |= o[:, :-1]; p[:, :-1] |= o[:, 1:]
    return p


def one_frame(args):
    scene, run, f, modes = args
    cur = {k: load(v) for k, v in paths(scene, run, f, modes).items()}
    prev = {k: load(v) for k, v in paths(scene, run, f - 1, modes).items()} if f > 0 else None
    r = cur['ref']
    gr, g1 = grad(luma(r)), grad(luma(cur['O-1X']))
    edge = dilate((gr >= T_EDGE) | (g1 >= T_EDGE))
    flat = (gr < T_FLAT) & (g1 < T_FLAT) & ~edge
    sub = ~edge & ~flat
    masks = {'flat': flat, 'sub': sub, 'edge': edge}
    nonedge = ~edge
    npx = r.shape[0] * r.shape[1]
    refErr = {k: np.abs(cur[k] - r).max(axis=2) for k in modes}
    row = {'f': f, 'share': {k: float(m.sum()) / npx for k, m in masks.items()}, 'modes': {}}
    for k in modes:
        v = cur[k]
        se = ((v - r) ** 2).mean(axis=2)
        e = {'mse': float(se.mean())}
        for rg, m in masks.items():
            e['mse_' + rg] = float(se[m].mean()) if m.any() else 0.0
        s = SPATIAL[k]
        if s != k:
            e['ghost'] = int(((np.abs(v - cur[s]).max(axis=2) > GHOST) & (refErr[k] > refErr[s] + GHOST)).sum())
        if prev is not None:
            a = np.abs(v - prev[k]).max(axis=2)
            e['adj'] = float(a.mean())
            e['adj_nonedge'] = float(a[nonedge].mean())
            e['adj_changed'] = float((a > 0).mean())
            e['terr'] = float((((v - prev[k]) - (r - prev['ref'])) ** 2).mean())
        row['modes'][k] = e
    return row


def psnr(mse):
    return float(10 * np.log10(255 ** 2 / mse)) if mse > 0 else None


def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def bridge(scene, run, swap_run):
    out = {}
    for k in ('T2X-R', 'final', 'now2', 'swap'):
        same = sum(sha(Path(run) / C37[k] / f'frame_{f:05d}.png') == sha(Path(swap_run) / C37[k] / f'frame_{f:05d}.png') for f in range(240))
        out[k + ' vs c38'] = f'{same}/240'
    for k in ('T2X-R', 'final'):
        same = sum(sha(Path(run) / C37[k] / f'frame_{f:05d}.png') == sha(C28[scene] / C37[k] / f'frame_{f:05d}.png') for f in range(240))
        out[k + ' vs c28'] = f'{same}/240'
    same = sum(sha(Path(run) / C37['now2'] / f'frame_{f:05d}.png') == sha(SJN[scene] / C37['now2'] / f'frame_{f:05d}.png') for f in range(240))
    out['now2 vs c37 sjn'] = f'{same}/240'
    return out


def versus_swap(run, k):
    """Per frame: share of pixels where mode k differs from swap, and the largest channel difference."""
    share, worst, same = [], [], []
    for f in range(240):
        a = load(Path(run) / C37[k] / f'frame_{f:05d}.png'); b = load(Path(run) / C37['swap'] / f'frame_{f:05d}.png')
        d = np.abs(a - b).max(axis=2)
        share.append(float((d > 0).mean())); worst.append(int(d.max())); same.append(bool(d.max() == 0))
    return {'identical_frames': [f for f in range(240) if same[f]], 'share_differing': share, 'max_diff': worst}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--bistro', required=True)
    ap.add_argument('--minecraft', required=True)
    ap.add_argument('--swap-bistro', required=True)
    ap.add_argument('--swap-minecraft', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    runs = {'bistro': a.bistro, 'minecraft': a.minecraft}
    swap_runs = {'bistro': a.swap_bistro, 'minecraft': a.swap_minecraft}
    modes = present(runs.values())
    out = {'modes': {**{k: 'c28 ' + k for k in ('O-1X', 'A-1X')}, **{k: 'c39 ' + v for k, v in C37.items() if k in modes}},
           'reference': {s: str(p) for s, p in REF.items()}, 'runs': runs, 'scenes': {}}
    with ProcessPoolExecutor(max_workers=5) as ex:
        for scene, run in runs.items():
            rows = list(ex.map(one_frame, [(scene, run, f, modes) for f in range(240)], chunksize=4))
            res = {'bridge': bridge(scene, run, swap_runs[scene]), 'phase_vs_swap': versus_swap(run, 'phase'),
                   'warm_vs_swap': versus_swap(run, 'warm'), 'phases': {}, 'per_frame': {}}
            if 'guard' in modes:
                res['guard_vs_swap'] = versus_swap(run, 'guard')
            for ph, fr in PHASES.items():
                rs = [rows[f] for f in fr]
                s = {'share': {rg: float(np.mean([x['share'][rg] for x in rs])) for rg in REGIONS}, 'modes': {}}
                for k in modes:
                    e = [x['modes'][k] for x in rs]
                    m = {'psnr': psnr(float(np.mean([x['mse'] for x in e]))),
                         'psnr_frame_mean': float(np.mean([psnr(x['mse']) for x in e]))}
                    for rg in REGIONS:
                        m['psnr_' + rg] = psnr(float(np.mean([x['mse_' + rg] for x in e])))
                    for key in ('ghost', 'adj', 'adj_nonedge', 'adj_changed', 'terr'):
                        if key in e[0]:
                            m[key] = float(np.mean([x[key] for x in e]))
                    if 'ghost' in e[0]:
                        m['ghost_max'] = int(max(x['ghost'] for x in e))
                    s['modes'][k] = m
                res['phases'][ph] = s
            for k in modes:
                res['per_frame'][k] = {'psnr': [psnr(x['modes'][k]['mse']) for x in rows],
                                       'adj': [x['modes'][k].get('adj') for x in rows],
                                       'ghost': [x['modes'][k].get('ghost') for x in rows]}
            out['scenes'][scene] = res
            print(scene, 'bridge', res['bridge'], flush=True)
            for k in ('phase', 'warm', 'guard'):
                v = res.get(k + '_vs_swap')
                if v is None:
                    continue
                print(' ', k, 'differs from swap on frames', [f for f in range(240) if f not in v['identical_frames']], flush=True)
    Path(a.out).write_text(json.dumps(out, indent=1), encoding='utf-8')
    print('wrote', a.out)


if __name__ == '__main__':
    main()
