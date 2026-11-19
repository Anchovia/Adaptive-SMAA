"""Per-finalDelta-bin screening of the edge threshold curve (experiment/adaptive-edge-threshold).

Uses the same Sample capture as analyze_adaptive_tier_threshold_curve.py (Original first with its
edge and luma dumps, A-<P>-Max, A-<P>-Thr<x>). The curve raised the threshold for every edge at
once, so each step removed the components at one luma delta level in every finalDelta bin. This
tool splits that step by the finalDelta bin (tier-work bins, luma levels, of the pixel the
component belongs to; finalDelta from the dumped luma, as in the shader) without new captures:

  removed components of bin b at step k: Original edge components at the removed level whose pixel
      has finalDelta in b;
  newly changed pixels of step k: pixels changed by more than c (8, 4, 2) against the Original at
      step k but not at step k-1 (A-<P>-Max for the first step);
  attribution: a newly changed pixel is counted for bin b when it lies within the 3x3 neighbourhood
      of a removed component of b. "upper" counts every such pixel (pixels near components of several
      bins count for each), "exclusive" only pixels near components of b alone. Newly changed pixels
      near no removed component are reported as unattributed.

Per bin and step the shares are upper / components and exclusive / components. Removing an edge
also changes searches farther away, so this is a screen: a bin whose upper share stays within a
limit is a candidate for an exact bin-isolated capture; a bin whose exclusive share is far above the
limit is not.

usage: analyze_adaptive_tier_threshold_bins.py --sample <scene run dir> --modes <mode list> --out <json>
"""
import argparse, json, re, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_adaptive_tier_preset_shares import decode_rgb, dump, READ_RETRIES  # noqa: E402

BINS = [(13, 15), (16, 19), (20, 25), (26, 31), (32, 38), (39, 51), (52, 63), (64, 76), (77, 102), (103, 127), (128, 178), (179, 255)]
CHANGES = (8, 4, 2)


def dilate3(m):
    P = np.pad(m, 1)
    out = np.zeros_like(m)
    for dy in (0, 1, 2):
        for dx in (0, 1, 2):
            out |= P[dy:dy + m.shape[0], dx:dx + m.shape[1]]
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--sample', required=True); ap.add_argument('--modes', required=True); ap.add_argument('--out', required=True)
    x = ap.parse_args()
    run = Path(x.sample)
    names = [l.split()[0] for l in Path(x.modes).read_text(encoding='utf-8').splitlines() if l.strip() and not l.startswith('#')]
    base, anchor = names[0], names[1]
    thr = {n: float(re.search(r'Thr([0-9.]+)$', n).group(1)) for n in names[2:]}
    order = sorted(thr, key=thr.get)
    frames = sorted(int(p.stem.split('_')[1]) for p in (run / base).glob('frame_*_edges.bin'))
    assert len(frames) == 24, frames
    nb = len(BINS)
    binof = np.full(256, -1, np.int64)
    for i, (lo, hi) in enumerate(BINS):
        binof[lo:hi + 1] = i
    comps = np.zeros((len(order), nb), np.int64)
    up = np.zeros((len(order), len(CHANGES), nb), np.int64)
    ex = np.zeros_like(up)
    newly = np.zeros((len(order), len(CHANGES)), np.int64)
    unattr = np.zeros_like(newly)
    bin_components = np.zeros(nb, np.int64)          # all Original components per finalDelta bin
    for f in frames:
        e = dump(run / base / f'frame_{f:05d}_edges.bin')
        lum = dump(run / base / f'frame_{f:05d}_luma.bin')[..., 0].astype(np.int16)
        P = np.pad(lum, 2, mode='edge')
        c = lambda dy, dx: P[2 + dy:2 + dy + lum.shape[0], 2 + dx:2 + dx + lum.shape[1]]
        L, l, t, r, b, ll, tt = c(0, 0), c(0, -1), c(-1, 0), c(0, 1), c(1, 0), c(0, -2), c(-2, 0)
        dl, dt = np.abs(L - l), np.abs(L - t)
        fd = np.maximum(np.maximum(np.maximum(dl, np.abs(L - r)), np.abs(l - ll)), np.maximum(np.maximum(dt, np.abs(L - b)), np.abs(t - tt)))
        fbin = binof[np.clip(fd, 0, 255)]
        exm, eym = e[..., 0] > 0, e[..., 1] > 0
        for i in range(nb):
            bin_components[i] += int((exm & (fbin == i)).sum() + (eym & (fbin == i)).sum())
        O = decode_rgb(run / base / f'frame_{f:05d}.png').astype(np.int16)
        prev = [np.abs(decode_rgb(run / anchor / f'frame_{f:05d}.png').astype(np.int16) - O).max(axis=2) > cc for cc in CHANGES]
        for k, n in enumerate(order):
            lev = int(thr[n])
            rem = (exm & (dl == lev)) | (eym & (dt == lev))       # pixels holding a removed component
            remx, remy = exm & (dl == lev), eym & (dt == lev)
            masks = []
            for i in range(nb):
                comps[k, i] += int((remx & (fbin == i)).sum() + (remy & (fbin == i)).sum())
                masks.append(dilate3(rem & (fbin == i)))
            anym = np.zeros_like(rem)
            cnt = np.zeros(rem.shape, np.int16)
            for m in masks:
                anym |= m; cnt += m
            d = np.abs(decode_rgb(run / n / f'frame_{f:05d}.png').astype(np.int16) - O).max(axis=2)
            for j, cc in enumerate(CHANGES):
                cur = d > cc
                new = cur & ~prev[j]
                newly[k, j] += int(new.sum()); unattr[k, j] += int((new & ~anym).sum())
                for i, m in enumerate(masks):
                    up[k, j, i] += int((new & m).sum()); ex[k, j, i] += int((new & m & (cnt == 1)).sum())
                prev[j] = cur
        print(run.name, 'frame', f, flush=True)
    res = dict(sample=str(run), base=base, anchor=anchor, bins=[f'{lo}-{hi}' for lo, hi in BINS],
               bin_components=bin_components.tolist(), steps=[], read_retries=READ_RETRIES['count'])
    for k, n in enumerate(order):
        st = dict(mode=n, threshold_255=thr[n], removed_level=int(thr[n]), components=comps[k].tolist(),
                  newly_changed={str(cc): int(newly[k, j]) for j, cc in enumerate(CHANGES)},
                  unattributed={str(cc): int(unattr[k, j]) for j, cc in enumerate(CHANGES)}, bins={})
        for i, (lo, hi) in enumerate(BINS):
            if comps[k, i] == 0:
                continue
            st['bins'][f'{lo}-{hi}'] = {f'gt{cc}': dict(upper=up[k, j, i] / comps[k, i], exclusive=ex[k, j, i] / comps[k, i]) for j, cc in enumerate(CHANGES)} | dict(components=int(comps[k, i]))
        res['steps'].append(st)
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(res, indent=1), encoding='utf-8')
    print(f'{run.name} {base}')
    for st in res['steps']:
        un = st['unattributed']['8'] / max(st['newly_changed']['8'], 1)
        print(f"  {st['mode']:13} lvl {st['removed_level']:3d}  unattributed >8 {un*100:5.1f}%")
        for b, v in st['bins'].items():
            print(f"      bin {b:8} comps {v['components']:8d}  >8 upper {v['gt8']['upper']*100:6.2f}% excl {v['gt8']['exclusive']*100:6.2f}%"
                  f"  >4 upper {v['gt4']['upper']*100:6.2f}%  >2 upper {v['gt2']['upper']*100:6.2f}%")


if __name__ == '__main__':
    main()
