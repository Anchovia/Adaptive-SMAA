"""Reference quality of the five Temporal methods of the demo and SMAA 1x, with Original and Adaptive SMAA
(validation/edge-t2xr-quality).

One capture run per scene of -improvedSmaaCapture with IMPROVED_SMAA_ONLY set to the 13 modes below. The
reference SS-REF is in the same run: 2x resolution, 3x3 grid, 8x MSAA, no history. It is a spatial reference of
each frame, not temporal ground truth.

Checks
  frames 00000..00239, 1920x1061 and valid PNG chunk CRCs in every mode;
  byte bridges to the earlier captures of the same build line (c42: er3-cap, erd2-cap); a mismatch is read and
  compared again (the analysis PC has a memory fault);
  bistro/minecraft: the per-frame O-1X PSNR against the new reference next to the same number against the deleted
  c20 reference (D:/SMAAResearchCaptures/c28/analysis/quality-<scene>.json), to show whether the reference matches.

Metrics against SS-REF, per frame, then the mean over the frames of a phase
  psnr   RGB PSNR (MSE over the three channels, 8-bit values)
  ssim   SSIM of the luma (BT.709 weights on the 8-bit sRGB values), Gaussian window 11x11 sigma 1.5,
         K1 0.01, K2 0.03, L 255; the mean of the SSIM map
  mae    mean absolute RGB difference (0..255)
  ghost  pixels with |mode - 1X| > 24 and reference error > error(1X) + 24 (channel max), 1X of the same spatial
         SMAA (O-1X for O modes, A-1X for A modes); the definition of the c28 analysis
Phases: bistro/minecraft (camera timeline still 60 / move 120 / still 60): moving f60-179, transition f180-209,
settled f220-239, as in the c28 analysis; also still_before f5-59.
bistro-object (camera still, scooter moving in phases 61..180): still f6-60, object f62-180, fast f75-105 (the
fastest part), after f190-239; ROI scooter (980,560)-(1340,770) with psnr/ssim/mae inside it, as in the
experiment/still-phase-bistro-moving-object analysis.

usage: analyze_edge_t2xr_quality.py --run bistro=<run> --run minecraft=<run> --run bistro-object=<run> --out <json>
"""
import argparse
import json
import zlib
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import cv2
import numpy as np
from PIL import Image

MODES = ['O-1X', 'O-T2X', 'O-T2X-R', 'O-SEL', 'O-FR', 'O-ERDB', 'A-1X', 'A-T2X', 'A-T2X-R', 'A-SEL', 'A-FR', 'A-ERDB']
REF = 'SS-REF'
FRAMES = 240
SIZE = (1920, 1061)
PHASES = {
    'camera': {'still_before': range(5, 60), 'moving': range(60, 180), 'transition': range(180, 210), 'settled': range(220, 240)},
    'object': {'still': range(6, 61), 'object': range(62, 181), 'fast': range(75, 106), 'after': range(190, 240)},
}
ROI = {'scooter': (980, 560, 1340, 770)}
C42 = Path('C:/SMAAResearchCaptures/c42')
BRIDGES = {
    'bistro': {**{m: C42 / 'er3-cap-bistro/capture/bistro/20261213_163354' / m for m in ('O-1X', 'O-T2X-R', 'O-SEL', 'A-SEL', 'O-FR', 'A-FR')},
               **{m: C42 / 'erd2-cap-bistro/capture/bistro/20261213_172413' / m for m in ('O-ERDB', 'A-ERDB')}},
    'minecraft': {**{m: C42 / 'er3-cap-minecraft/capture/minecraft/20261213_163846' / m for m in ('O-1X', 'O-T2X-R', 'O-SEL', 'A-SEL', 'O-FR', 'A-FR')},
                  **{m: C42 / 'erd2-cap-minecraft/capture/minecraft/20261213_172717' / m for m in ('O-ERDB', 'A-ERDB')}},
}
C28 = Path('D:/SMAAResearchCaptures/c28/analysis')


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


def rgb(p):
    with Image.open(p) as im:
        return np.asarray(im.convert('RGB'), dtype=np.float64)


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
    r = rgb(frame(Path(run) / REF, f)); rl = luma(r)
    one = {k: rgb(frame(Path(run) / f'{k}-1X', f)) for k in ('O', 'A')}
    one_err = {k: np.abs(v - r).max(-1) for k, v in one.items()}
    out = dict(f=f)
    for m in MODES:
        v = rgb(frame(Path(run) / m, f))
        out[m] = metrics(v, r, rl)
        k = m[0]
        g = (np.abs(v - one[k]).max(-1) > 24) & (np.abs(v - r).max(-1) > one_err[k] + 24)
        out[m]['ghost'] = int(g.sum())
        if scene == 'bistro-object':
            out[m]['roi'] = {k: metrics(v, r, rl, rect) for k, rect in ROI.items()}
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
        if pa.read_bytes() == pb.read_bytes() or pa.read_bytes() == pb.read_bytes():   # second read: memory fault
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
        s = dict(run=run, checks=checks, bridges=bridges, all_checks_pass=all(c['pass_'] for c in checks.values()))
        if not s['all_checks_pass']:
            res['scenes'][scene] = s
            print(scene, 'frame checks failed', flush=True)
            continue
        with ProcessPoolExecutor(max_workers=6) as ex:
            rows = list(ex.map(frame_job, [(run, scene, f) for f in range(FRAMES)], chunksize=4))
        kind = 'object' if scene == 'bistro-object' else 'camera'
        summary = {ph: {m: phase_mean(rows, fr, m) for m in MODES} for ph, fr in PHASES[kind].items()}
        if kind == 'object':
            summary.update({f'{ph}_{k}': {m: phase_mean(rows, fr, m, k) for m in MODES} for k in ROI for ph, fr in PHASES[kind].items()})
        c28 = C28 / f'quality-{scene}.json'
        if c28.is_file():
            old = json.loads(c28.read_text(encoding='utf-8'))['frames']
            dif = [abs(rows[f]['O-1X']['psnr'] - old[f]['O-1X']['psnr']) for f in range(FRAMES)]
            s['c20_reference_check'] = dict(o1x_psnr_abs_diff_mean=float(np.mean(dif)), o1x_psnr_abs_diff_max=float(max(dif)),
                                            new_moving=summary['moving']['O-1X']['psnr'],
                                            c28_moving=float(np.mean([old[f]['O-1X']['psnr'] for f in PHASES['camera']['moving']])))
        s.update(summary=summary, frames=rows)
        res['scenes'][scene] = s
        print(scene, 'done', {m: round(summary['moving' if kind == 'camera' else 'object'][m]['psnr'], 3) for m in MODES}, flush=True)
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(res, indent=1) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
