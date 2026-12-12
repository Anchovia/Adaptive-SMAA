"""Quality of the still-phase replacement in one capture run per scene (experiment/still-phase-bistro-moving-object,
experiment/still-phase-depth-rescue). Modes whose folder is missing are left out.

Modes of one capture run (same process, same timeline):
  T2X-R   native case 4 (O-T2X-R)
  final   Adaptive 1% + selected route + (c') Cross5
  swap    final + still-phase replacement (Swap)
  strict  Swap + same-phase colour check (Strict), no blend on the first three replaced frames of a run
  early   Strict + 3x3 depth range test on the first two replaced frames (their flag is the depth result)
  all     Strict + 3x3 depth range test on every replaced frame
Reference: bistro/minecraft the c20 supersample reference (2x resolution, 3x3 grid, 8xMSAA, no history); the
stress scene and bistro-object the SS-Reference folder of the run (the same definition). Not temporal ground truth.

Per scene:
  bridge     T2X-R/final/swap/strict byte-for-byte against the capture of the minimal branch (bf2c9a0); a
             mismatch is hashed again (the analysis PC has a memory fault)
  vs_strict  frames where early/all differ from strict, share of differing pixels, largest difference
  psnr       RGB PSNR against the reference, per frame and per phase
  ghost      pixels with |mode - final| > 24 (channel max) whose reference error is more than 24 above final's
             (the definition of the earlier stress analysis); object-motion in its two ROIs, bistro-object over
             the frame
  flicker    pixels where the reference is unchanged over f-2..f but the mode changes by more than 8 between
             f-1 and f; ping-pong when the pixel also returns to within 2 of frame f-2
Phases: bistro/minecraft still-before f5-59, moving f60-179, stop f182-184 (Strict's unblended frames after the
camera stops), transition f180-209, settled f220-239; start f2-4 (the same at the start). object-motion and
bistro-object: start f2-4, all f6-239, object frames (object-motion f100-179, bistro-object f62-180).

usage: analyze_still_phase_depth.py --run scene=<capture run dir> [...] --base scene=<minimal-branch run dir> [...]
       --out <json>
"""
import argparse
import hashlib
import json
import math
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

SEL = 'ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha'
FINAL = 'A-' + SEL + '+HistoryVelocityPingPongCross5'
MODES = {'T2X-R': 'O-T2X-R', 'final': FINAL, 'swap': FINAL + '+StillT2X2Swap', 'strict': FINAL + '+StillT2X2SwapPhase',
         'early': FINAL + '+StillT2X2SwapPhaseDepthEarly', 'all': FINAL + '+StillT2X2SwapPhaseDepthAll'}
ROOT = Path('D:/SMAAResearchCaptures')
C20 = {'bistro': ROOT / 'c20-adaptive-20261107/c20-ref/reference/bistro/20261107_172725/SS-Reference',
       'minecraft': ROOT / 'c20-adaptive-20261107/c20-ref/reference/minecraft/20261107_172823/SS-Reference'}
W, H = 1920, 1061
FR = {'occluder_path': (0.30, 0.45, 0.70, 0.73), 'rotor': (0.30, 0.24, 0.46, 0.48)}
ROIS = {'object-motion': {k: (round(a * W), round(b * H), round(c * W), round(d * H)) for k, (a, b, c, d) in FR.items()},
        'bistro-object': {'frame': (0, 0, W, H)}}
CAMERA_PHASES = {'still_before': range(5, 60), 'moving': range(60, 180), 'stop': range(182, 185),
                 'transition': range(180, 210), 'settled': range(220, 240), 'start': range(2, 5)}
OBJECT_FRAMES = {'object-motion': range(100, 180), 'bistro-object': range(62, 181)}
FIXED_PHASES = {'start': range(2, 5), 'all': range(6, 240)}


def ref_dir(scene, run):
    return C20[scene] if scene in C20 else Path(run) / 'SS-Reference'


def load(p):
    # The analysis PC has a memory fault: a decode can fail on a flipped bit, so a failed read is retried.
    for attempt in range(3):
        try:
            with Image.open(p) as im:
                assert im.size == (W, H), (p, im.size)
                return np.asarray(im.convert('RGB'), dtype=np.int16)
        except OSError:
            if attempt == 2:
                raise


def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def psnr(mse):
    return 10 * math.log10(255 ** 2 / mse) if mse > 0 else None


def one_frame(args):
    scene, run, f, keys = args
    name = f'frame_{f:05d}.png'
    ref = load(ref_dir(scene, run) / name)
    imgs = {k: load(Path(run) / MODES[k] / name) for k in keys}
    errFinal = np.abs(imgs['final'] - ref).max(axis=2)
    row = {}
    for k in keys:
        d = (imgs[k] - ref).astype(np.float32)
        e = {'mse': float((d * d).mean())}
        if scene in ROIS:
            g = (np.abs(imgs[k] - imgs['final']).max(axis=2) > 24) & (np.abs(d).max(axis=2) > errFinal + 24)
            e['ghost'] = {n: int(g[y0:y1, x0:x1].sum()) for n, (x0, y0, x1, y1) in ROIS[scene].items()}
            e['roi_mae'] = {n: float(np.abs(d[y0:y1, x0:x1]).mean()) for n, (x0, y0, x1, y1) in ROIS[scene].items()}
        if k != 'strict' and 'strict' in imgs:
            x = np.abs(imgs[k] - imgs['strict']).max(axis=2)
            e['vs_strict'] = (float((x > 0).mean()), int(x.max()))
        row[k] = e
    if f >= 2:
        prevs = [{k: load(Path(run) / MODES[k] / f'frame_{g:05d}.png') for k in keys} for g in (f - 1, f - 2)]
        r1, r2 = load(ref_dir(scene, run) / f'frame_{f - 1:05d}.png'), load(ref_dir(scene, run) / f'frame_{f - 2:05d}.png')
        static = (np.abs(ref - r1).max(2) == 0) & (np.abs(r1 - r2).max(2) == 0)
        for k in keys:
            a, b, c = imgs[k], prevs[0][k], prevs[1][k]
            changed = static & (np.abs(a - b).max(2) > 8)
            row[k]['flicker'] = int(changed.sum())
            row[k]['ping_pong'] = int((changed & (np.abs(a - c).max(2) <= 2)).sum())
    return f, row


def bridge(run, base, keys):
    out = {}
    for k in keys:
        if k in ('early', 'all') or not (Path(base) / MODES[k]).is_dir():
            continue
        bad = []
        for f in range(240):
            a, b = Path(run) / MODES[k] / f'frame_{f:05d}.png', Path(base) / MODES[k] / f'frame_{f:05d}.png'
            if sha(a) != sha(b) and sha(a) != sha(b):
                bad.append(f)
        out[k] = {'equal': 240 - len(bad), 'differ': bad}
    if (Path(base) / 'SS-Reference').is_dir() and (Path(run) / 'SS-Reference').is_dir():
        bad = [f for f in range(240) if sha(Path(run) / 'SS-Reference' / f'frame_{f:05d}.png') != sha(Path(base) / 'SS-Reference' / f'frame_{f:05d}.png')]
        out['ref'] = {'equal': 240 - len(bad), 'differ': bad}
    return out


def summarize(rows, keys, frames):
    s = {}
    for k in keys:
        e = [rows[f][k] for f in frames]
        m = {'psnr': psnr(float(np.mean([x['mse'] for x in e])))}
        if 'ghost' in e[0]:
            m['ghost_mean'] = {n: float(np.mean([x['ghost'][n] for x in e])) for n in e[0]['ghost']}
            m['ghost_max'] = {n: int(max(x['ghost'][n] for x in e)) for n in e[0]['ghost']}
            m['roi_mae'] = {n: float(np.mean([x['roi_mae'][n] for x in e])) for n in e[0]['roi_mae']}
        if 'flicker' in e[0]:
            m['flicker_mean'] = float(np.mean([x['flicker'] for x in e]))
            m['ping_pong_mean'] = float(np.mean([x['ping_pong'] for x in e]))
            m['ping_pong_max'] = int(max(x['ping_pong'] for x in e))
        s[k] = m
    return s


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--run', action='append', required=True)
    ap.add_argument('--base', action='append', default=[])
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    runs = dict(x.split('=', 1) for x in a.run)
    bases = dict(x.split('=', 1) for x in a.base)
    out = {'modes': MODES, 'runs': runs, 'bases': bases, 'scenes': {}}
    with ProcessPoolExecutor(max_workers=5) as ex:
        for scene, run in runs.items():
            keys = [k for k in MODES if (Path(run) / MODES[k]).is_dir()]
            for k in keys + ['ref']:
                d = ref_dir(scene, run) if k == 'ref' else Path(run) / MODES[k]
                assert len(list(d.glob('frame_*.png'))) == 240, d
            rows = dict(ex.map(one_frame, [(scene, run, f, keys) for f in range(240)], chunksize=4))
            res = {'keys': keys}
            if scene in bases:
                res['bridge'] = bridge(run, bases[scene], keys)
                print(scene, 'bridge', {k: v['equal'] for k, v in res['bridge'].items()}, flush=True)
            res['vs_strict'] = {k: {'differ_frames': [f for f in range(240) if rows[f][k]['vs_strict'][1] > 0],
                                    'share': [rows[f][k]['vs_strict'][0] for f in range(240)],
                                    'max': [rows[f][k]['vs_strict'][1] for f in range(240)]} for k in keys if k in ('early', 'all')}
            phases = CAMERA_PHASES if scene in C20 else dict(FIXED_PHASES, object=OBJECT_FRAMES[scene])
            res['phases'] = {ph: summarize(rows, keys, fr) for ph, fr in phases.items()}
            res['per_frame'] = {k: {'psnr': [psnr(rows[f][k]['mse']) for f in range(240)],
                                    'ghost': [rows[f][k].get('ghost') for f in range(240)],
                                    'ping_pong': [rows[f][k].get('ping_pong') for f in range(240)]} for k in keys}
            out['scenes'][scene] = res
            for ph, s in res['phases'].items():
                print(scene, ph, {k: (round(v['psnr'], 2), v.get('ghost_mean'), v.get('ping_pong_mean')) for k, v in s.items()}, flush=True)
            for k, v in res['vs_strict'].items():
                print(scene, k, 'differs from strict on', len(v['differ_frames']), 'frames, first', v['differ_frames'][:12], flush=True)
    Path(a.out).write_text(json.dumps(out, indent=1), encoding='utf-8')
    print('wrote', a.out)


if __name__ == '__main__':
    main()
