"""Object-motion stress scene (camera fixed, a dark occluder slides and a rotor turns 1.2 rev/s) for the
still-phase T2x stage. Modes from one capture: O-T2X-R (case 4), final (A + selected + Cross5), stage1,
stage4, guard (stage1 + motion guard), clamp (guard + 3x3 clamp), now1/now2 (immediate decision), swap (now2 jitter with the still-phase replacement,
experiment/still-t2x-replace), phase/warm (swap with the same-phase colour check, Strict and Warm,
experiment/still-t2x-replace-phase-color) and the supersample reference (2x, 3x3 grid, 8xMSAA, no history).
ROIs are the fractions of the July stress analyzer at 1920x1061 (as in the case 22 check, c22_stress.py).
Averages skip f0-5 (history start; stage4 starts at f5). Modes whose folder is missing are left out.
usage: analyze_still_t2x_stage_stress.py <capture run dir> <out json> <sheet dir>
"""
import json, math, sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

SEL = 'ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha'
FINAL = 'A-' + SEL + '+HistoryVelocityPingPongCross5'
MODES = {'T2X-R': 'O-T2X-R', 'final': FINAL, 'stage1': FINAL + '+StillT2XStage1', 'stage4': FINAL + '+StillT2XStage4',
         'guard': FINAL + '+StillT2X1Guard', 'clamp': FINAL + '+StillT2X1GuardClamp',
         'now1': FINAL + '+StillT2X1Now', 'now2': FINAL + '+StillT2X2Now', 'swap': FINAL + '+StillT2X2Swap',
         'phase': FINAL + '+StillT2X2SwapPhase', 'warm': FINAL + '+StillT2X2SwapPhaseWarm',
         'guard': FINAL + '+StillT2X2SwapPhaseGuard', 'ref': 'SS-Reference'}
W, H = 1920, 1061
FR = {'occluder_path': (0.30, 0.45, 0.70, 0.73), 'rotor': (0.30, 0.24, 0.46, 0.48)}
ROIS = {k: (round(a * W), round(b * H), round(c * W), round(d * H)) for k, (a, b, c, d) in FR.items()}


def rgb(p):
    with Image.open(p) as im:
        assert im.size == (W, H), (p, im.size)
        return np.asarray(im.convert('RGB')).astype(np.float32)


def main():
    cap, out, sheets = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
    sheets.mkdir(parents=True, exist_ok=True)
    have = {k: m for k, m in MODES.items() if (cap / m).is_dir()}
    for m in have.values():
        assert len(list((cap / m).glob('frame_*.png'))) == 240, m
    assert {'ref', 'final'} <= set(have)
    keys = [k for k in have if k != 'ref']
    acc = {k: {'mse': [], 'roi': {n: [] for n in ROIS}, 'adj': {n: [] for n in ROIS}, 'ghost': {n: [] for n in ROIS}} for k in keys}
    same = {k: [] for k in ('stage1', 'stage4', 'guard', 'clamp', 'now1', 'now2', 'swap', 'phase', 'warm', 'guard') if k in have}
    prev = {}
    for f in range(240):
        ref = rgb(cap / MODES['ref'] / f'frame_{f:05d}.png')
        imgs = {k: rgb(cap / MODES[k] / f'frame_{f:05d}.png') for k in keys}
        for k in same:
            same[k].append(bool((imgs[k] == imgs['final']).all()))
        errFinal = np.abs(imgs['final'] - ref).max(axis=2)
        for k in keys:
            d = imgs[k] - ref
            acc[k]['mse'].append(float((d * d).mean()))
            err = np.abs(d).max(axis=2)
            for n, (x0, y0, x1, y1) in ROIS.items():
                acc[k]['roi'][n].append(float(np.abs(d[y0:y1, x0:x1]).mean()))
                # pixels that moved more than 24 away from the final combo and moved away from the reference
                g = (np.abs(imgs[k] - imgs['final']).max(axis=2) > 24) & (err > errFinal + 24)
                acc[k]['ghost'][n].append(int(g[y0:y1, x0:x1].sum()))
                acc[k].setdefault('ghost_frames', {}).setdefault(n, []).append(int(g[y0:y1, x0:x1].sum()))
                if k in prev:
                    acc[k]['adj'][n].append(float(np.abs(imgs[k][y0:y1, x0:x1] - prev[k][y0:y1, x0:x1]).mean()))
        prev = imgs
    res = {'capture': str(cap), 'rois': ROIS, 'stage_equal_final_frames': {k: [f for f, s in enumerate(v) if s] for k, v in same.items()}, 'modes': {}}
    for k in keys:
        a = acc[k]
        res['modes'][k] = {'psnr_f6_239': 10 * math.log10(255 ** 2 / float(np.mean(a['mse'][6:]))),
                           'roi_reference_mae': {n: float(np.mean(v[6:])) for n, v in a['roi'].items()},
                           'roi_adjacent_mae': {n: float(np.mean(v[5:])) for n, v in a['adj'].items()},
                           'roi_ghost_pixels_mean': {n: float(np.mean(v[6:])) for n, v in a['ghost'].items()},
                           'roi_ghost_pixels_f0_11': {n: v[:12] for n, v in a['ghost'].items()}}
    out.write_text(json.dumps(res, indent=1), encoding='utf-8')
    for k, v in res['modes'].items():
        print(k, json.dumps(v))
    for k, v in res['stage_equal_final_frames'].items():
        print(k, 'equal to final at', v[:8], '...', len(v))
    rows = [r for r in ('ref', 'T2X-R', 'final', 'stage1', 'clamp', 'now1', 'now2', 'swap', 'phase', 'warm', 'guard') if r in have]
    for n, box in ROIS.items():
        for frames in (range(2, 8), range(100, 106)):
            w, h = box[2] - box[0], box[3] - box[1]
            S = Image.new('RGB', (90 + 6 * (w + 5), 20 + len(rows) * (h + 18)), (20, 20, 20))
            D = ImageDraw.Draw(S)
            for i, r in enumerate(rows):
                y = 20 + i * (h + 18)
                D.text((4, y + h // 2), r, fill=(255, 255, 255))
                for j, f in enumerate(frames):
                    if i == 0:
                        D.text((90 + j * (w + 5), 4), f'f{f}', fill=(220, 220, 220))
                    S.paste(Image.open(cap / MODES[r] / f'frame_{f:05d}.png').convert('RGB').crop(box), (90 + j * (w + 5), y + 14))
            p = sheets / f'stress_{n}_f{frames[0]}-{frames[-1]}_x1.png'
            S.save(p)
            print(p)


if __name__ == '__main__':
    main()
