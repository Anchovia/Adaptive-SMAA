"""A-ERSP-OV with the accumulated history of the selected route on its selected pixels
(experiment/aersp-ov-thin-line-history).

One capture run per scene of -improvedSmaaCapture with IMPROVED_SMAA_ONLY =
SS-REF,A-1X,O-T2X-R,A-SEL,A-ERSP-OV,A-ERSP-OV-AC,A-ERSP-OV-A8. SS-REF is in the same run (2x resolution, 3x3 grid,
8x MSAA, no history): a spatial reference of each frame, not temporal ground truth. For bistro and minecraft the
capture of A+selected route+Cross5 (c37, jitter off, same camera path) is added as FINAL when it exists.

Checks
  frames 00000..00239, 1920x1061 and valid PNG chunk CRCs in every mode;
  byte bridges of O-T2X-R and A-ERSP-OV to the c45 captures (the build A-ERSP-OV was chosen with); a mismatch is
  read again (the analysis PC has a memory fault).

Metrics against SS-REF per frame, then the mean over a phase
  psnr, ssim, mae  as analyze_edge_t2xr_quality.py (RGB PSNR, luma SSIM 11x11 sigma 1.5, mean abs RGB)
  ghost            pixels with |mode - A-1X| > 24 and reference error > error(A-1X) + 24 (channel max); A-1X is the
                   1X for every mode here (O-T2X-R included, whose own 1X is not in the run)
ROI metrics (thin lines and edges used in the report figures)
  psnr, mae        inside the ROI
  sharp            mean Sobel gradient magnitude of the luma in the ROI divided by the same for SS-REF
                   (below 1: softer than the reference, above 1: harsher)
  flicker          mean |luma(t) - luma(t-1)| in the ROI minus the same for SS-REF (temporal change the reference
                   does not have; with a moving camera both include the scene motion)
Phases: camera path (still 60 / move 120 / still 60): moving f60-179, transition f180-209, settled f220-239.
bistro-object (camera still, scooter moving 61..180): object f62-180, fast f75-105, after f190-239.
bistro-object-cam (camera path and scooter together): moving f60-179, fast f75-105, transition f180-209.

experiment/aersp-ov-history-cheap: --modes picks the modes (A-1X must stay in), e.g. the c51 run with
A-ERSP-OV-AV and A-ERSP-OV-AB; A-ERSP-OV-AC is then also bridged to the c50 capture (the build it was timed with).

usage: analyze_aersp_ov_thin_line.py --run <scene>=<run dir> ... --out <json> [--modes A-1X,O-T2X-R,...]
"""
import argparse
import glob
import json
import zlib
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import cv2
import numpy as np
from PIL import Image

MODES = ['A-1X', 'O-T2X-R', 'A-SEL', 'A-ERSP-OV', 'A-ERSP-OV-AC', 'A-ERSP-OV-A8']
REF = 'SS-REF'
FRAMES = 240
SIZE = (1920, 1061)
CAP = Path('D:/SMAAResearchCaptures')
FINAL_COMBO = 'A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+HistoryVelocityPingPongCross5'
PHASES = {
    'bistro': {'moving': range(60, 180), 'transition': range(180, 210), 'settled': range(220, 240)},
    'minecraft': {'moving': range(60, 180), 'transition': range(180, 210), 'settled': range(220, 240)},
    'bistro-object': {'object': range(62, 181), 'fast': range(75, 106), 'after': range(190, 240)},
    'bistro-object-cam': {'moving': range(60, 180), 'fast': range(75, 106), 'transition': range(180, 210)},
}
# (x, y, w, h)
ROIS = {
    'bistro': {'chair': (1230, 582, 128, 88), 'rail': (1200, 576, 96, 64), 'roof': (600, 260, 96, 64)},
    'minecraft': {'seam': (956, 524, 64, 96), 'leaf': (7, 718, 128, 88), 'block': (1352, 776, 96, 64)},
    'bistro-object': {'scooter': (980, 560, 360, 210)},
    'bistro-object-cam': {'scooter': (1050, 600, 150, 140)},
}
C45 = {
    'bistro': CAP / 'c45/ov-bistro-try1/capture/bistro/20261213_230205',
    'minecraft': CAP / 'c45/ov-minecraft-try1/capture/minecraft/20261213_230755',
    'bistro-object': CAP / 'c45/ov-bistro-object-try1/capture/bistro-object/20261213_225743',
    'bistro-object-cam': CAP / 'c45/ov-bistro-object-cam-try1/capture/bistro-object-cam/20261213_225318',
}


def c50_dir(scene):
    g = glob.glob(str(CAP / f'c50/cap-{scene}-try1/capture' / scene / '*'))
    return Path(g[0]) if g else None


def final_dir(scene):
    g = glob.glob(str(CAP / 'c37/sjh/capture' / scene / '*' / FINAL_COMBO))
    return Path(g[0]) if g else None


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


def grad(l):
    gx = cv2.Sobel(l, cv2.CV_64F, 1, 0, ksize=3)
    gy = cv2.Sobel(l, cv2.CV_64F, 0, 1, ksize=3)
    return float(np.sqrt(gx * gx + gy * gy).mean())


def crop(a, r):
    x, y, w, h = r
    return a[y:y + h, x:x + w]


def frame_job(args):
    scene, dirs, f = args
    r = rgb(frame(dirs[REF], f)); rl = luma(r)
    rp = luma(rgb(frame(dirs[REF], f - 1))) if f > 0 else None
    one = rgb(frame(dirs['A-1X'], f)); one_err = np.abs(one - r).max(-1)
    out = dict(f=f)
    for m, d in dirs.items():
        if m == REF:
            continue
        v = rgb(frame(d, f)); vl = luma(v)
        dd = v - r
        e = dict(psnr=psnr(float((dd * dd).mean())), ssim=float(ssim_map(vl, rl).mean()), mae=float(np.abs(dd).mean()))
        e['ghost'] = int(((np.abs(v - one).max(-1) > 24) & (np.abs(dd).max(-1) > one_err + 24)).sum())
        vp = luma(rgb(frame(d, f - 1))) if f > 0 else None
        roi = {}
        for k, rect in ROIS[scene].items():
            cv, cr = crop(v, rect), crop(r, rect)
            q = cv - cr
            x = dict(psnr=psnr(float((q * q).mean())), mae=float(np.abs(q).mean()),
                     sharp=grad(crop(vl, rect)) / max(grad(crop(rl, rect)), 1e-9))
            if f > 0:
                x['flicker'] = float(np.abs(crop(vl, rect) - crop(vp, rect)).mean() - np.abs(crop(rl, rect) - crop(rp, rect)).mean())
            roi[k] = x
        e['roi'] = roi
        out[m] = e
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


def mean(vals):
    vals = [v for v in vals if v is not None]
    return float(np.mean(vals)) if vals else None


def summarize(rows, modes, scene):
    s = {}
    for ph, fr in PHASES[scene].items():
        s[ph] = {}
        for m in modes:
            e = {k: mean([rows[f][m][k] for f in fr]) for k in ('psnr', 'ssim', 'mae', 'ghost')}
            e['ghost_max'] = int(max(rows[f][m]['ghost'] for f in fr))
            e['roi'] = {k: {q: mean([rows[f][m]['roi'][k].get(q) for f in fr]) for q in ('psnr', 'mae', 'sharp', 'flicker')}
                        for k in ROIS[scene]}
            s[ph][m] = e
    return s


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--run', action='append', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--modes', default=','.join(MODES))
    x = ap.parse_args()
    modes_arg = x.modes.split(',')
    assert 'A-1X' in modes_arg
    runs = dict(r.split('=', 1) for r in x.run)
    res = dict(modes=modes_arg, reference=REF, scenes={})
    for scene, run in runs.items():
        dirs = {m: Path(run) / m for m in [REF] + modes_arg}
        fd = final_dir(scene)
        if fd is not None:
            dirs['FINAL'] = fd
        checks = {m: check(d) for m, d in dirs.items()}
        bridges = {m: bridge(Path(run) / m, C45[scene] / m) for m in ('O-T2X-R', 'A-ERSP-OV') if (C45[scene] / m).is_dir()}
        c50 = c50_dir(scene)
        if 'A-ERSP-OV-AC' in modes_arg and c50 is not None and Path(run).resolve() != c50.resolve() and (c50 / 'A-ERSP-OV-AC').is_dir():
            bridges['A-ERSP-OV-AC'] = bridge(Path(run) / 'A-ERSP-OV-AC', c50 / 'A-ERSP-OV-AC')
        s = dict(run=run, final=str(fd) if fd else None, checks=checks, bridges=bridges,
                 all_checks_pass=all(c['pass_'] for c in checks.values()))
        if not s['all_checks_pass']:
            res['scenes'][scene] = s
            print(scene, 'frame checks failed', flush=True)
            continue
        with ProcessPoolExecutor(max_workers=6) as ex:
            rows = list(ex.map(frame_job, [(scene, dirs, f) for f in range(FRAMES)], chunksize=4))
        modes = [m for m in dirs if m != REF]
        s.update(summary=summarize(rows, modes, scene), frames=rows)
        res['scenes'][scene] = s
        first = next(iter(PHASES[scene]))
        print(scene, 'bridges', {m: b['identical'] for m, b in bridges.items()},
              first, {m: round(s['summary'][first][m]['psnr'], 3) for m in modes}, flush=True)
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(res, indent=1) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
