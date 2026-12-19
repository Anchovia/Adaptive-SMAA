"""One-at-a-time removal from A-FR-OV, the paper method (experiment/afr-ov-ablation).

One -improvedSmaaCapture run per scene with IMPROVED_SMAA_ONLY set to SS-REF and the 6 modes below, all on Adaptive
SMAA: A-FR-OV (T2x-R Fast with rigid object velocity) and A-FR-OV without one part each: object velocity (A-FR), the
still-frame velocity skip (A-FR-OV-NS) and the fused resolve, which also drops the skip (A-T2X-OV, the separate
T2x-R resolve with object velocity); A-1X and A-T2X-R as references. SS-REF is a spatial reference of each frame (2x
resolution, 3x3 grid, 8x MSAA, no history), not temporal ground truth.

Checks
  frames 00000..00239, 1920x1061 and valid PNG chunk CRCs in every mode;
  bridges: A-1X, A-T2X-R, A-FR and A-FR-OV against c74 and A-T2X-OV against c45, first bytes, then decoded RGB; a
  mismatch is read and compared again (the analysis PC has a memory fault);
  pairs inside the run: A-FR-OV-NS vs A-FR-OV in every scene, A-FR-OV vs A-FR and A-T2X-OV vs A-T2X-R in the scenes
  without a moving object (expected all identical), and each mode vs A-FR-OV (reported, not a pass condition).

Metrics per frame, then the mean over the frames of a phase
  psnr, ssim, mae   against SS-REF (RGB PSNR over 8-bit values; SSIM of the BT.709 luma, 11x11 Gaussian sigma 1.5)
  ghost             pixels with |mode - 1X| > 24 and reference error > error(1X) + 24 (channel max), 1X of the same
                    spatial SMAA (the c28 definition)
  change8           % of pixels whose channel-max difference to the previous frame of the same mode exceeds 8
                    levels (the 3.18 measure; in still phases the reference does not change, so this is flicker)
  same_1x           % of pixels equal to the same-spatial 1X in all three channels
Phases: camera scenes (bistro, minecraft, bistro-object-cam): still_before f5-59, moving f60-179, transition
f180-209, settled f220-239. bistro-object (camera still, scooter moving in phases 61..180): still f6-60, object
f62-180, fast f75-105, after f190-239; ROI scooter (980,560)-(1340,770).

usage: analyze_afr_ov_ablation.py --run bistro=<run> [--run minecraft=<run> ...] --out <json>
"""
import argparse
import json
import zlib
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import cv2
import numpy as np
from PIL import Image

MODES = ['A-1X', 'A-T2X-R', 'A-T2X-OV', 'A-FR', 'A-FR-OV', 'A-FR-OV-NS']
FULL = 'A-FR-OV'
SAME = {s: [('A-FR-OV-NS', 'A-FR-OV')] + ([('A-FR-OV', 'A-FR'), ('A-T2X-OV', 'A-T2X-R')] if s in ('bistro', 'minecraft') else [])
        for s in ('bistro', 'minecraft', 'bistro-object', 'bistro-object-cam')}
REF = 'SS-REF'
FRAMES = 240
SIZE = (1920, 1061)
PHASES = {
    'camera': {'still_before': range(5, 60), 'moving': range(60, 180), 'transition': range(180, 210), 'settled': range(220, 240)},
    'object': {'still': range(6, 61), 'object': range(62, 181), 'fast': range(75, 106), 'after': range(190, 240)},
}
ROI = {'scooter': (980, 560, 1340, 770)}
D = Path('D:/SMAAResearchCaptures')
C74 = {'bistro': D / 'c74/frc-capture-bistro-try1/capture/bistro/20261219_004926',
       'minecraft': D / 'c74/frc-capture-minecraft-try1/capture/minecraft/20261219_005320',
       'bistro-object': D / 'c74/frc-capture-bistro-object-try1/capture/bistro-object/20261219_005639',
       'bistro-object-cam': D / 'c74/frc-capture-bistro-object-cam-try1/capture/bistro-object-cam/20261219_010027'}
C45 = {'bistro': D / 'c45/ov-bistro-try1/capture/bistro/20261213_230205',
       'minecraft': D / 'c45/ov-minecraft-try1/capture/minecraft/20261213_230755',
       'bistro-object': D / 'c45/ov-bistro-object-try1/capture/bistro-object/20261213_225743',
       'bistro-object-cam': D / 'c45/ov-bistro-object-cam-try1/capture/bistro-object-cam/20261213_225318'}
BRIDGES = {s: {**{m: C74[s] / m for m in ('A-1X', 'A-T2X-R', 'A-FR', 'A-FR-OV')}, 'A-T2X-OV': C45[s] / 'A-T2X-OV'} for s in C74}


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


def rgb8(p):
    with Image.open(p) as im:
        return np.asarray(im.convert('RGB'), dtype=np.uint8)


def luma(a):
    return a[..., 0] * 0.2126 + a[..., 1] * 0.7152 + a[..., 2] * 0.0722


def ssim_map(x, y):
    c1, c2 = (0.01 * 255) ** 2, (0.03 * 255) ** 2
    g = lambda z: cv2.GaussianBlur(z, (11, 11), 1.5, borderType=cv2.BORDER_REFLECT)
    mx, my = g(x), g(y)
    sxx, syy, sxy = g(x * x) - mx * mx, g(y * y) - my * my, g(x * y) - mx * my
    return ((2 * mx * my + c1) * (2 * sxy + c2)) / ((mx * mx + my * my + c1) * (sxx + syy + c2))


def psnr(mse):
    return float(10 * np.log10(255 ** 2 / mse)) if mse > 0 else None


def metrics(v, r, rl, rect=None):
    s = ssim_map(luma(v), rl)
    if rect is not None:
        x0, y0, x1, y1 = rect
        v, r, s = v[y0:y1, x0:x1], r[y0:y1, x0:x1], s[y0:y1, x0:x1]
    d = v - r
    return dict(psnr=psnr(float((d * d).mean())), ssim=float(s.mean()), mae=float(np.abs(d).mean()))


def frame_job(args):
    run, scene, f = args
    r = rgb8(frame(Path(run) / REF, f)).astype(np.float64); rl = luma(r)
    one8 = {k: rgb8(frame(Path(run) / f'{k}-1X', f)) for k in ('A',)}
    one = {k: v.astype(np.float64) for k, v in one8.items()}
    one_err = {k: np.abs(v - r).max(-1) for k, v in one.items()}
    out = dict(f=f)
    for m in MODES:
        v8 = rgb8(frame(Path(run) / m, f)); v = v8.astype(np.float64)
        out[m] = metrics(v, r, rl)
        k = m[0]
        g = (np.abs(v - one[k]).max(-1) > 24) & (np.abs(v - r).max(-1) > one_err[k] + 24)
        out[m]['ghost'] = int(g.sum())
        out[m]['same_1x'] = float(100.0 * np.all(v8 == one8[k], axis=-1).mean())
        if f > 0:
            p8 = rgb8(frame(Path(run) / m, f - 1))
            out[m]['change8'] = float(100.0 * (np.abs(v8.astype(np.int16) - p8.astype(np.int16)).max(-1) > 8).mean())
        if scene == 'bistro-object':
            out[m]['roi'] = {n: metrics(v, r, rl, rect) for n, rect in ROI.items()}
    if f > 0:
        p = rgb8(frame(Path(run) / REF, f - 1))
        out[REF] = dict(change8=float(100.0 * (np.abs(r.astype(np.int16) - p.astype(np.int16)).max(-1) > 8).mean()))
    return out


def check(d):
    expect = [f'frame_{i:05d}.png' for i in range(FRAMES)]
    names = sorted(p.name for p in Path(d).glob('frame_*.png'))
    bad = [n for n in expect if not (Path(d) / n).is_file() or not crc_ok(Path(d) / n)]
    with Image.open(Path(d) / expect[0]) as im:
        size = im.size
    return dict(frames=len(names), exact_names=names == expect, damaged_or_missing=bad, size=list(size),
                pass_=names == expect and not bad and size == SIZE)


def bridge(a, b):
    same, differ = 0, []
    for f in range(FRAMES):
        pa, pb = frame(a, f), frame(b, f)
        ok = pa.read_bytes() == pb.read_bytes()
        if not ok:   # decoded RGB, read twice (memory fault)
            ok = np.array_equal(rgb8(pa), rgb8(pb)) or np.array_equal(rgb8(pa), rgb8(pb))
        if ok:
            same += 1
        else:
            differ.append(f)
    return dict(a=str(a), b=str(b), identical=same, frames=FRAMES, differ=differ[:20], pass_=same == FRAMES)


def phase_mean(rows, fr, key, sub=None):
    vals = [(rows[f][key]['roi'][sub] if sub else rows[f][key]) for f in fr]
    out = {k: float(np.mean([v[k] for v in vals if v[k] is not None])) for k in ('psnr', 'ssim', 'mae')}
    if sub is None:
        out['ghost'] = float(np.mean([v['ghost'] for v in vals]))
        out['ghost_max'] = int(max(v['ghost'] for v in vals))
        out['same_1x'] = float(np.mean([v['same_1x'] for v in vals]))
        ch = [v['change8'] for v in vals if 'change8' in v]
        out['change8'] = float(np.mean(ch)) if ch else None
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--run', action='append', required=True)
    ap.add_argument('--out', required=True)
    x = ap.parse_args()
    runs = dict(r.split('=', 1) for r in x.run)
    res = dict(modes=MODES, reference=REF, scenes={})
    for scene, run in runs.items():
        checks = {m: check(Path(run) / m) for m in [REF] + MODES}
        bridges = {m: bridge(Path(run) / m, b) for m, b in BRIDGES.get(scene, {}).items() if b.is_dir()}
        same = {f'{a}={b}': bridge(Path(run) / a, Path(run) / b) for a, b in SAME.get(scene, [])}
        vs_full = {m: bridge(Path(run) / m, Path(run) / FULL) for m in MODES if m not in (FULL, 'A-1X')}
        s = dict(run=run, checks=checks, bridges=bridges, same=same, vs_full={m: dict(identical=v['identical'], differ=v['differ'])
                 for m, v in vs_full.items()}, all_checks_pass=all(c['pass_'] for c in checks.values()),
                 all_bridges_pass=all(b['pass_'] for b in bridges.values()), all_same_pass=all(v['pass_'] for v in same.values()))
        if not s['all_checks_pass']:
            res['scenes'][scene] = s
            print(scene, 'frame checks failed', flush=True)
            continue
        with ProcessPoolExecutor(max_workers=4) as ex:
            rows = list(ex.map(frame_job, [(run, scene, f) for f in range(FRAMES)], chunksize=4))
        kind = 'object' if scene == 'bistro-object' else 'camera'
        summary = {ph: {m: phase_mean(rows, fr, m) for m in MODES} for ph, fr in PHASES[kind].items()}
        for ph, fr in PHASES[kind].items():
            summary[ph][REF] = dict(change8=float(np.mean([rows[f][REF]['change8'] for f in fr if f > 0])))
        if kind == 'object':
            summary.update({f'{ph}_{k}': {m: phase_mean(rows, fr, m, k) for m in MODES} for k in ROI for ph, fr in PHASES[kind].items()})
        s.update(summary=summary, frames=rows)
        res['scenes'][scene] = s
        main_phase = 'moving' if kind == 'camera' else 'object'
        print(scene, 'bridges', s['all_bridges_pass'], 'same', s['all_same_pass'], {m: round(summary[main_phase][m]['psnr'], 3) for m in MODES}, flush=True)
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(res, indent=1) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
