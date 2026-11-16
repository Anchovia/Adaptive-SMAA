"""Orthogonal or diagonal search-step curve per contrast bin (experiment/adaptive-tier-validation).

Reads a -smaaAdaptiveTierSample capture of modes/ultra-ortho-curve.txt (or the same pattern for
another preset): O-1X (or O-<preset>) with full search, A-Max (Adaptive path, every edge at the
preset maximum), uniform U-S<N>-D<diag> modes, and bin-isolated B<lo>-<hi>-S<N> modes in which
only edge pixels with finalDelta in luma levels [lo, hi] search N orthogonal steps (diagonal and
every other edge at the preset maximum).

Tolerance metric: an output pixel is "changed" when any 8-bit channel differs by more than 8
from the full-search output. For a bin mode the changed pixels are attributed to the bin and
divided by the number of edge pixels in that bin (float32 mirror of the luma edge detection on
the dumped input luma, checked against the GPU edge dump): the "edge-relative share". The
whole-frame share (changed / 1920x1061) is reported beside it.

The curve gives, per bin and limit, the smallest tested N whose share is within the limit for
that N and every larger tested N. The bin modes are compared with A-Max, so the end-coordinate
difference between the Adaptive and Original paths (A-Max vs O-1X, reported as the floor) is not
counted as a search-length effect. Uniform modes are compared with O-1X.

--axis diag reads the diagonal curve (modes/diag-curve-*.txt) instead: bin modes B<lo>-<hi>-D<N>
reduce only the diagonal steps of one bin (orthogonal at the preset maximum) and the uniform
modes U-S<max>-D<N> are keyed by their diagonal steps. Pass --max with the preset's diagonal maximum.

usage: analyze_adaptive_tier_ortho_curve.py --sample <scene run dir> --modes <mode list> --out <json>
         [--threshold 0.05] [--base O-1X] [--max 32] [--axis ortho|diag] [--reference <SS-Reference dir>]
"""
import argparse, json, math, re, sys
from pathlib import Path
import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_adaptive_tier_preset_shares import READ_RETRIES, decode_rgb, dump, mirror  # noqa: E402

W, H = 1920, 1061
LIMITS = [0.0005, 0.001, 0.0025, 0.005, 0.01, 0.02]
CHANGE = 8


def rgb(p):
    return decode_rgb(p, W, H)


def segment(f):
    return 'moving' if 61 <= f <= 180 else 'still'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--sample', required=True); ap.add_argument('--modes', required=True); ap.add_argument('--out', required=True)
    ap.add_argument('--threshold', type=float, default=0.05); ap.add_argument('--base', default='O-1X'); ap.add_argument('--reference')
    ap.add_argument('--max', type=int, default=32)
    ap.add_argument('--axis', choices=('ortho', 'diag'), default='ortho')
    x = ap.parse_args()
    L = 'S' if x.axis == 'ortho' else 'D'       # step letter of the bin modes
    UNI = r'U-S(\d+)-D\d+$' if x.axis == 'ortho' else r'U-S\d+-D(\d+)$'
    cap = Path(x.sample)
    names = [l.split()[0] for l in Path(x.modes).read_text().splitlines() if l.strip() and not l.startswith('#')]
    base = x.base
    frames = sorted(int(p.stem.split('_')[1]) for p in (cap / base).glob('frame_*_luma.bin'))
    assert len(frames) == 24, frames
    for n in names:
        got = sorted(int(p.stem.split('_')[1]) for p in (cap / n).glob('frame_?????.png'))
        assert got == frames, (n, len(got))
    bins = sorted({(int(m.group(1)), int(m.group(2))) for n in names for m in [re.match(rf'B(\d+)-(\d+)-{L}\d+$', n)] if m})
    uni = {int(m.group(1)): n for n in names for m in [re.match(UNI, n)] if m}
    ns = sorted(uni)
    bin_ns = sorted({int(n.rsplit('-' + L, 1)[1]) for n in names if n.startswith('B')})
    keys = ('all', 'moving', 'still')
    edges = {b: {k: 0 for k in keys} for b in bins}
    edges_total = {k: 0 for k in keys}
    nframes = {k: 0 for k in keys}
    chg = {n: {k: 0 for k in keys} for n in names}          # changed vs the comparison base of the mode
    anyd = {n: 0 for n in names}
    maxd = {n: 0 for n in names}
    chg_vs_o = {n: 0 for n in names}                         # every mode also against O-1X
    ref_err = {n: [] for n in names}
    checks = dict(edge_mismatch_px=0, frames=len(frames))
    for f in frames:
        lu = dump(cap / base / f'frame_{f:05d}_luma.bin')[..., 0]
        ex, ey, fd, _ = mirror(lu, x.threshold)
        edge = ex | ey
        ep = cap / base / f'frame_{f:05d}_edges.bin'
        if ep.exists():
            g = dump(ep)[..., :2] > 0
            checks['edge_mismatch_px'] += int((g[..., 0] != ex).sum() + (g[..., 1] != ey).sum())
        lev = np.rint(fd * 255.0).astype(np.int32)
        seg = segment(f)
        for k in ('all', seg):
            nframes[k] += 1; edges_total[k] += int(edge.sum())
            for lo, hi in bins:
                edges[(lo, hi)][k] += int((edge & (lev >= lo) & (lev <= hi)).sum())
        O = rgb(cap / base / f'frame_{f:05d}.png').astype(np.int16)
        AM = rgb(cap / 'A-Max' / f'frame_{f:05d}.png').astype(np.int16) if 'A-Max' in names else O
        R = rgb(Path(x.reference) / f'frame_{f:05d}.png').astype(np.int16) if x.reference else None
        for n in names:
            M = O if n == base else rgb(cap / n / f'frame_{f:05d}.png').astype(np.int16)
            ref = AM if n.startswith('B') else O
            d = np.abs(M - ref).max(axis=2)
            c = int((d > CHANGE).sum())
            for k in ('all', seg):
                chg[n][k] += c
            anyd[n] += int((d > 0).sum()); maxd[n] = max(maxd[n], int(d.max()))
            chg_vs_o[n] += int((np.abs(M - O).max(axis=2) > CHANGE).sum())
            if R is not None:
                e = (M - R).astype(np.float32); mse = float((e * e).mean())
                ref_err[n].append(99.0 if mse == 0 else 10 * math.log10(255 ** 2 / mse))
        print(cap.name, 'frame', f, flush=True)
    px = W * H
    res = dict(sample=str(cap), modes_file=x.modes, axis=x.axis, threshold=x.threshold, base=base, max=x.max, change_threshold=CHANGE, frames=frames,
               checks=checks, read_retries=READ_RETRIES, bins=[list(b) for b in bins], ns=ns, bin_ns=bin_ns, limits=LIMITS,
               edges_per_frame={k: edges_total[k] / nframes[k] for k in keys},
               bin_edges_per_frame={f'{lo}-{hi}': {k: edges[(lo, hi)][k] / nframes[k] for k in keys} for lo, hi in bins},
               modes={}, curve={}, uniform={}, additivity={})
    for n in names:
        r = dict(changed_per_frame={k: chg[n][k] / nframes[k] for k in keys}, any_diff_per_frame=anyd[n] / len(frames), max_channel_diff=maxd[n],
                 changed_vs_base_per_frame=chg_vs_o[n] / len(frames), frame_share=chg[n]['all'] / nframes['all'] / px,
                 edge_share={k: chg[n][k] / max(edges_total[k], 1) for k in keys})
        m = re.match(rf'B(\d+)-(\d+)-{L}(\d+)$', n)
        if m:
            b = (int(m.group(1)), int(m.group(2)))
            r['bin_share'] = {k: chg[n][k] / max(edges[b][k], 1) for k in keys}
        if ref_err[n]:
            r['psnr_ref'] = float(np.mean(ref_err[n]))
        res['modes'][n] = r
    for lo, hi in bins:
        sh = {nn: res['modes'][f'B{lo:03d}-{hi:03d}-{L}{nn}']['bin_share']['all'] for nn in bin_ns}
        row = dict(edges_per_frame=edges[(lo, hi)]['all'] / nframes['all'], share=sh,
                   share_moving={nn: res['modes'][f'B{lo:03d}-{hi:03d}-{L}{nn}']['bin_share']['moving'] for nn in bin_ns},
                   share_still={nn: res['modes'][f'B{lo:03d}-{hi:03d}-{L}{nn}']['bin_share']['still'] for nn in bin_ns},
                   frame_share={nn: res['modes'][f'B{lo:03d}-{hi:03d}-{L}{nn}']['frame_share'] for nn in bin_ns}, need={})
        for lim in LIMITS:
            need = None
            for nn in sorted(bin_ns, reverse=True):
                if sh[nn] <= lim:
                    need = nn
                else:
                    break
            row['need'][str(lim)] = need  # None: even the largest tested N exceeds the limit (the preset maximum is needed)
        row['need_or_max'] = {k: (v if v is not None else x.max) for k, v in row['need'].items()}
        res['curve'][f'{lo}-{hi}'] = row
    for nn in ns:
        u = res['modes'][uni[nn]]
        if u:
            res['uniform'][nn] = dict(edge_share=u['edge_share']['all'], frame_share=u['frame_share'], changed_per_frame=u['changed_per_frame']['all'],
                                      psnr_ref=u.get('psnr_ref'))
            if nn in bin_ns:
                s = sum(res['modes'][f'B{lo:03d}-{hi:03d}-{L}{nn}']['changed_per_frame']['all'] for lo, hi in bins)
                res['additivity'][nn] = dict(sum_of_bins_per_frame=s, uniform_per_frame=u['changed_per_frame']['all'])
    if 'A-Max' in names:
        a = res['modes']['A-Max']
        res['floor'] = dict(changed_per_frame=a['changed_per_frame']['all'], edge_share=a['edge_share']['all'], any_diff_per_frame=a['any_diff_per_frame'],
                            max_channel_diff=a['max_channel_diff'])
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(res, indent=1), encoding='utf-8')
    print('checks', checks, 'edges/frame', round(res['edges_per_frame']['all']), 'floor', res.get('floor'))
    print('bin       edges/f ' + ' '.join(f'{L}{nn:<5}' for nn in bin_ns))
    for k, row in res['curve'].items():
        print(f"{k:>8} {row['edges_per_frame']:8.0f} " + ' '.join(f"{row['share'][nn]*100:6.2f}" for nn in bin_ns))
    print('need N per limit (edge-relative share):')
    for k, row in res['curve'].items():
        print(f"{k:>8} " + ' '.join(f"{lim*100:g}%:{row['need'][str(lim)]}" for lim in LIMITS))
    print('uniform (vs base):')
    for nn, u in res['uniform'].items():
        ad = res['additivity'].get(nn)
        print(f"  {L}{nn:<3} edge {u['edge_share']*100:6.3f}% frame {u['frame_share']*100:6.3f}%" + (f"  sum-of-bins/uniform {ad['sum_of_bins_per_frame']/max(ad['uniform_per_frame'],1):.2f}" if ad else ''))


if __name__ == '__main__':
    main()
