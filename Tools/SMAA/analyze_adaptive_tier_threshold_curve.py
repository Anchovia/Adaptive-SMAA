"""Edge threshold curve per luma delta level (experiment/adaptive-edge-threshold).

Reads a -smaaAdaptiveTierSample capture of modes/threshold-curve-<preset>.txt: the preset's Original
first (its edges and input luma are dumped every 10th frame), A-<P>-Max (Adaptive path, every edge
at the preset maximum, equal to the Original) and A-<P>-Thr<x> modes whose edge threshold is x/255.
The input luma is R8, so the luma delta of an edge component (left: |L - Lleft|, top: |L - Ltop|) is
an integer level, and raising the threshold from (n-0.5)/255 to (n+0.5)/255 removes exactly the
components at level n.

For every sampled frame an output pixel is "changed" when any 8-bit channel differs by more than
8 (also counted for 4 and 2) from the Original. Per threshold mode the tool reports
  cumulative share: changed pixels / Original edge pixels (pixels with any edge component),
  level share: (changed pixels of this step - changed pixels of the previous step) / edge
           components at the level the step removes (the first step is compared with A-<P>-Max),
and, per limit, the highest threshold whose level shares are all within the limit up to that step.
The Original's edge components come from its GPU edge dump; their levels from the dumped luma.

With --bin-lo/--bin-hi (modes/threshold-bin-*.txt, threshold raised only for pixels whose finalDelta lies
in that bin of luma levels) the components are counted only for pixels of that bin, so the level share
is exact for the bin.

usage: analyze_adaptive_tier_threshold_curve.py --sample <scene run dir> --modes <mode list> --out <json>
         [--bin-lo 13 --bin-hi 15]
"""
import argparse, json, re, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_adaptive_tier_preset_shares import decode_rgb, dump, READ_RETRIES  # noqa: E402

LIMITS = (0.005, 0.01)
CHANGES = (8, 4, 2)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--sample', required=True); ap.add_argument('--modes', required=True); ap.add_argument('--out', required=True)
    ap.add_argument('--bin-lo', type=int, default=-1); ap.add_argument('--bin-hi', type=int, default=-1)
    x = ap.parse_args()
    run = Path(x.sample)
    names = [l.split()[0] for l in Path(x.modes).read_text(encoding='utf-8').splitlines() if l.strip() and not l.startswith('#')]
    base, anchor = names[0], names[1]
    thr = {n: float(re.search(r'Thr([0-9.]+)$', n).group(1)) for n in names[2:]}
    order = sorted(thr, key=thr.get)
    frames = sorted(int(p.stem.split('_')[1]) for p in (run / base).glob('frame_*_edges.bin'))
    assert len(frames) == 24, frames
    hist = np.zeros(256, np.int64)          # edge components per luma delta level
    edge_px = 0
    changed = {n: {c: 0 for c in CHANGES} for n in [anchor] + order}
    for f in frames:
        e = dump(run / base / f'frame_{f:05d}_edges.bin')
        lum = dump(run / base / f'frame_{f:05d}_luma.bin')[..., 0].astype(np.int16)
        P = np.pad(lum, 2, mode='edge')
        c = lambda dy, dx: P[2 + dy:2 + dy + lum.shape[0], 2 + dx:2 + dx + lum.shape[1]]
        L, l, t, r, b, ll, tt = c(0, 0), c(0, -1), c(-1, 0), c(0, 1), c(1, 0), c(0, -2), c(-2, 0)
        ex, ey = e[..., 0] > 0, e[..., 1] > 0
        if x.bin_lo >= 0:   # finalDelta as in the shader, in luma levels
            fd = np.maximum(np.maximum(np.maximum(np.abs(L - l), np.abs(L - r)), np.abs(l - ll)), np.maximum(np.maximum(np.abs(L - t), np.abs(L - b)), np.abs(t - tt)))
            inbin = (fd >= x.bin_lo) & (fd <= x.bin_hi)
            ex, ey = ex & inbin, ey & inbin
        hist += np.bincount(np.abs(L - l)[ex].ravel(), minlength=256)[:256]
        hist += np.bincount(np.abs(L - t)[ey].ravel(), minlength=256)[:256]
        edge_px += int((ex | ey).sum())
        O = decode_rgb(run / base / f'frame_{f:05d}.png').astype(np.int16)
        for n in [anchor] + order:
            d = np.abs(decode_rgb(run / n / f'frame_{f:05d}.png').astype(np.int16) - O).max(axis=2)
            for c in CHANGES:
                changed[n][c] += int((d > c).sum())
        print(run.name, 'frame', f, flush=True)
    res = dict(sample=str(run), base=base, anchor=anchor, frames=frames, edge_pixels=edge_px, bin=[x.bin_lo, x.bin_hi],
               level_hist={str(i): int(v) for i, v in enumerate(hist) if v}, anchor_changed=changed[anchor], steps=[], read_retries=READ_RETRIES['count'])
    prev = changed[anchor]
    for n in order:
        lev = int(thr[n])            # (lev+0.5)/255 removes level lev
        comps = int(hist[lev])
        step = dict(mode=n, threshold_255=thr[n], removed_level=lev, components=comps)
        for c in CHANGES:
            inc = changed[n][c] - prev[c]
            step[f'changed_gt{c}'] = changed[n][c]
            step[f'cumulative_share_gt{c}'] = changed[n][c] / edge_px
            step[f'level_share_gt{c}'] = inc / comps if comps else None
        res['steps'].append(step); prev = changed[n]
    res['pick'] = {}
    for lim in LIMITS:
        best = None
        for s in res['steps']:
            if s['level_share_gt8'] is None or s['level_share_gt8'] > lim:
                break
            best = s['threshold_255']
        res['pick'][str(lim)] = best
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(res, indent=1), encoding='utf-8')
    print(f"{run.name} base {base} edge px {edge_px} anchor changed >8 {changed[anchor][8]}")
    for s in res['steps']:
        print(f"  {s['mode']:14} lvl {s['removed_level']:3d} comps {s['components']:8d}  level >8 "
              f"{(s['level_share_gt8'] or 0)*100:6.2f}%  >4 {(s['level_share_gt4'] or 0)*100:6.2f}%  >2 {(s['level_share_gt2'] or 0)*100:6.2f}%"
              f"  cumulative >8 {s['cumulative_share_gt8']*100:6.3f}%  >4 {s['cumulative_share_gt4']*100:6.3f}%")
    print('  pick (highest threshold/255 within the level limit):', res['pick'])


if __name__ == '__main__':
    main()
