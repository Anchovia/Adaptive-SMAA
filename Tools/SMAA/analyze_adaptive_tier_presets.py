"""Preset-relative Adaptive tier analysis (experiment/adaptive-tier-validation).

Reads a -smaaAdaptiveTierCapture run (SMAA 1X, every frame of the 240-frame timeline, one
folder per mode) and the supersample spatial reference of the same timeline. Per mode and
timeline segment (still_pre 0-60, moving 61-180, still_post 181-239, all) it reports:

  quality    RGB MAE, PSNR (mean of per-frame values) and luma SSIM (Gaussian 11x11, sigma 1.5,
             BT.709 luma of the 8-bit sRGB values) against the reference, plus the RGB MAE on
             a reference edge band: pixels whose reference luma differs from the left or top
             neighbour by >= 0.05 (the Ultra threshold), on either side, dilated by one pixel.
             The band is mode independent, so presets with different thresholds share it.
  pairs      for A vs B: metric deltas (A - B), output pixels that differ per frame and that differ
             by more than 8/255 in some channel (the tolerance metric), frames
             that are identical, the largest channel difference, and on the differing pixels
             how many are closer to / farther from the reference under A, with both MAEs.
  bridge     optional: pixel equality of named modes against an earlier capture.

usage: analyze_adaptive_tier_presets.py --capture <scene run dir holding one folder per mode>
         --reference <SS-Reference dir> --out <json> [--pair A:B ...] [--bridge <dir> --bridge-modes O-1X,A-1X]
Without --pair the preset ladder pairs of modes/preset-relative.txt are used.
"""
import argparse, hashlib, json, math
from pathlib import Path
import cv2
import numpy as np
from PIL import Image

W, H = 1920, 1061
SEGMENTS = {'still_pre': range(0, 61), 'moving': range(61, 181), 'still_post': range(181, 240), 'all': range(0, 240)}
DEFAULT_PAIRS = [
    ('A-1X', 'O-1X'), ('A-Ultra-Rel', 'O-1X'), ('A-Ultra-Rel', 'O-High'), ('A-Ultra-Rel', 'A-1X'),
    ('A-High-Fixed', 'O-High'), ('A-High-Rel', 'O-High'), ('A-High-Rel', 'O-Medium'), ('A-High-Rel', 'A-High-Fixed'),
    ('A-Medium-Fixed', 'O-Medium'), ('A-Medium-Rel', 'O-Medium'), ('A-Medium-Rel', 'O-Low'), ('A-Medium-Rel', 'A-Medium-Fixed'),
    ('A-Low-Fixed', 'O-Low'), ('A-Low-Rel', 'O-Low'), ('A-Low-Rel', 'A-Low-Fixed'),
    ('O-High', 'O-1X'), ('O-Medium', 'O-High'), ('O-Low', 'O-Medium')]
LUMA = np.array([0.2126, 0.7152, 0.0722], np.float32)


import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_adaptive_tier_preset_shares import READ_RETRIES, decode_rgb, read_stable  # noqa: E402


def rgb(p):
    return decode_rgb(p, W, H)


def luma(a):
    return a.astype(np.float32) @ LUMA


def ssim(x, y):
    # Wang et al. 2004 with the usual constants on 8-bit luma.
    c1, c2 = (0.01 * 255) ** 2, (0.03 * 255) ** 2
    blur = lambda a: cv2.GaussianBlur(a, (11, 11), 1.5, borderType=cv2.BORDER_REFLECT)
    mx, my = blur(x), blur(y)
    sxx, syy, sxy = blur(x * x) - mx * mx, blur(y * y) - my * my, blur(x * y) - mx * my
    m = ((2 * mx * my + c1) * (2 * sxy + c2)) / ((mx * mx + my * my + c1) * (sxx + syy + c2))
    return float(m[5:-5, 5:-5].mean())


def edge_band(ref_luma):
    y = ref_luma / 255.0
    e = np.zeros(y.shape, bool)
    dx = np.abs(y[:, 1:] - y[:, :-1]) >= 0.05
    dy = np.abs(y[1:, :] - y[:-1, :]) >= 0.05
    e[:, 1:] |= dx; e[:, :-1] |= dx; e[1:, :] |= dy; e[:-1, :] |= dy
    return cv2.dilate(e.astype(np.uint8), np.ones((3, 3), np.uint8)).astype(bool)


def segment_of(f):
    return [s for s, r in SEGMENTS.items() if f in r]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--capture', required=True); ap.add_argument('--reference', required=True); ap.add_argument('--out', required=True)
    ap.add_argument('--pair', action='append', default=[]); ap.add_argument('--bridge'); ap.add_argument('--bridge-modes', default='O-1X,A-1X')
    x = ap.parse_args()
    cap, ref = Path(x.capture), Path(x.reference)
    modes = sorted(p.name for p in cap.iterdir() if p.is_dir())
    for n in modes:
        got = sorted(int(p.stem.split('_')[1]) for p in (cap / n).glob('frame_?????.png'))
        assert got == list(range(240)), (n, len(got))
    pairs = [tuple(p.split(':')) for p in x.pair] or [p for p in DEFAULT_PAIRS if p[0] in modes and p[1] in modes]
    seg_acc = {n: {s: dict(mae=[], psnr=[], ssim=[], band=[]) for s in SEGMENTS} for n in modes}
    pair_acc = {p: {s: dict(diff=0, changed8=0, identical=0, frames=0, maxdiff=0, closer=0, farther=0, sum_ea=0.0, sum_eb=0.0) for s in SEGMENTS} for p in pairs}
    band_share = []
    bridge = {}
    bmodes = [m for m in x.bridge_modes.split(',') if x.bridge and m in modes]
    for m in bmodes:
        bridge[m] = dict(pixel_identical_frames=0, file_identical_frames=0, frames=0)
    hashes = {n: hashlib.sha256() for n in modes}
    for f in range(240):
        R = rgb(ref / f'frame_{f:05d}.png')
        Rl = luma(R); band = edge_band(Rl); band_share.append(float(band.mean()))
        Ri = R.astype(np.int16)
        img, err = {}, {}
        for n in modes:
            p = cap / n / f'frame_{f:05d}.png'
            hashes[n].update(read_stable(p))
            M = rgb(p); img[n] = M
            d = (M.astype(np.int16) - Ri).astype(np.float32)
            e = np.abs(d).mean(axis=2); err[n] = e
            mse = float((d * d).mean())
            vals = dict(mae=float(e.mean()), psnr=99.0 if mse == 0 else 10 * math.log10(255 ** 2 / mse),
                        ssim=ssim(luma(M), Rl), band=float(e[band].mean()))
            for s in segment_of(f):
                for k, v in vals.items():
                    seg_acc[n][s][k].append(v)
            if n in bridge:
                q = Path(x.bridge) / n / f'frame_{f:05d}.png'
                bridge[n]['frames'] += 1
                bridge[n]['file_identical_frames'] += int(read_stable(q) == read_stable(p))
                bridge[n]['pixel_identical_frames'] += int(np.array_equal(rgb(q), M))
        for a, b in pairs:
            ad = np.abs(img[a].astype(np.int16) - img[b]).max(axis=2)
            diff = ad > 0
            nd = int(diff.sum()); n8 = int((ad > 8).sum())
            for s in segment_of(f):
                pa = pair_acc[(a, b)][s]
                pa['frames'] += 1; pa['diff'] += nd; pa['changed8'] += n8; pa['identical'] += int(nd == 0)
                if nd:
                    pa['maxdiff'] = max(pa['maxdiff'], int(ad.max()))
                    ea, eb = err[a][diff], err[b][diff]
                    pa['closer'] += int((ea < eb).sum()); pa['farther'] += int((ea > eb).sum())
                    pa['sum_ea'] += float(ea.sum()); pa['sum_eb'] += float(eb.sum())
        if f % 20 == 0:
            print(cap.name, 'frame', f, flush=True)
    res = dict(capture=str(cap), reference=str(ref), modes=modes, band_share=float(np.mean(band_share)), read_retries=READ_RETRIES['count'],
               sha256={n: h.hexdigest() for n, h in hashes.items()}, per_mode={}, pairs={}, bridge=dict(dir=x.bridge, modes=bridge))
    for n in modes:
        res['per_mode'][n] = {s: {k: float(np.mean(v)) for k, v in d.items()} for s, d in seg_acc[n].items()}
    for (a, b), segs in pair_acc.items():
        out = {}
        for s, pa in segs.items():
            ma, mb = res['per_mode'][a][s], res['per_mode'][b][s]
            out[s] = dict(d_mae=ma['mae'] - mb['mae'], d_psnr=ma['psnr'] - mb['psnr'], d_ssim=ma['ssim'] - mb['ssim'], d_band=ma['band'] - mb['band'],
                          diff_px_per_frame=pa['diff'] / pa['frames'], changed8_per_frame=pa['changed8'] / pa['frames'],
                          changed8_frame_share=pa['changed8'] / pa['frames'] / (W * H), identical_frames=pa['identical'], frames=pa['frames'], max_channel_diff=pa['maxdiff'],
                          diff_closer=pa['closer'] / max(pa['diff'], 1), diff_farther=pa['farther'] / max(pa['diff'], 1),
                          diff_mae_a=pa['sum_ea'] / max(pa['diff'], 1), diff_mae_b=pa['sum_eb'] / max(pa['diff'], 1))
        res['pairs'][f'{a} vs {b}'] = out
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(res, indent=1), encoding='utf-8')
    print('band share', round(res['band_share'], 4), 'read retries', READ_RETRIES['count'])
    for n in modes:
        m = res['per_mode'][n]['all']
        print(f"{n:>16} PSNR {m['psnr']:.4f} SSIM {m['ssim']:.6f} MAE {m['mae']:.5f} band {m['band']:.5f}")
    for k, v in res['pairs'].items():
        a = v['all']
        print(f"{k:>30} dPSNR {a['d_psnr']:+.4f} dSSIM {a['d_ssim']:+.6f} dMAE {a['d_mae']:+.5f} dBand {a['d_band']:+.5f} diff/frame {a['diff_px_per_frame']:.0f} >8: {a['changed8_per_frame']:.0f} identical {a['identical_frames']}/240")
    for n, b in bridge.items():
        print('bridge', n, b)


if __name__ == '__main__':
    main()
