"""Search-iteration cost of tier candidates, predicted from a bin-isolated curve Sample.

In a B<lo>-<hi>-S<N> mode only the edge pixels of that finalDelta bin search N orthogonal steps,
so the counter target restricted to those pixels gives iter(bin, N); A-Max gives iter(bin, max).
A tier configuration assigns one N to every bin, and its predicted cost is the sum over bins.
The prediction is checked against the measured count of the uniform U-S<N>-D<d> modes.
The iteration count is a deterministic proxy; it did not predict GPU time of tiered configs
(readme, GPU timing section), so it ranks candidates only within that limitation.

--axis diag reads the diagonal curve (B<lo>-<hi>-D<N>, diagonal steps of one bin reduced, uniform
U-S<max>-D<N>); the counter includes orthogonal and diagonal iterations, so the cost is still of the
whole search. --max is then the preset's diagonal maximum.

usage: predict_adaptive_tier_cost.py --sample <scene run dir> --threshold 0.05 --max 32 --out <json> [--axis ortho|diag]
         --candidate "name=b1,b2:s0,s1,s2" ... (b = upper luma level of tiers 0/1, s = steps per tier)
"""
import argparse, json, re, sys
from pathlib import Path
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_adaptive_tier_preset_shares import dump, mirror  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--sample', required=True); ap.add_argument('--threshold', type=float, required=True)
    ap.add_argument('--max', type=int, required=True); ap.add_argument('--base', default='O-1X'); ap.add_argument('--out', required=True)
    ap.add_argument('--candidate', action='append', default=[])
    ap.add_argument('--axis', choices=('ortho', 'diag'), default='ortho')
    x = ap.parse_args()
    L = 'S' if x.axis == 'ortho' else 'D'
    UNI = r'U-S(\d+)-D\d+$' if x.axis == 'ortho' else r'U-S\d+-D(\d+)$'
    cap = Path(x.sample)
    names = [p.name for p in cap.iterdir() if p.is_dir()]
    bins = sorted({(int(m.group(1)), int(m.group(2))) for n in names for m in [re.match(rf'B(\d+)-(\d+)-{L}\d+$', n)] if m})
    bin_ns = sorted({int(n.rsplit('-' + L, 1)[1]) for n in names if re.match(rf'B\d+-\d+-{L}\d+$', n)})
    uni = {int(m.group(1)): n for n in names for m in [re.match(UNI, n)] if m}
    frames = sorted(int(p.stem.split('_')[1]) for p in (cap / x.base).glob('frame_*_luma.bin'))
    it = {b: {n: 0.0 for n in bin_ns + [x.max]} for b in bins}
    uni_meas = {n: 0.0 for n in uni}; base_meas = 0.0
    cnt = lambda n, f: dump(cap / n / f'frame_{f:05d}_count.bin')[..., 0].astype(np.float64)
    for f in frames:
        ex, ey, fd, _ = mirror(dump(cap / x.base / f'frame_{f:05d}_luma.bin')[..., 0], x.threshold)
        lev = np.rint(fd * 255.0).astype(np.int32); edge = ex | ey
        masks = {b: edge & (lev >= b[0]) & (lev <= b[1]) for b in bins}
        am = cnt('A-Max', f)
        for b in bins:
            it[b][x.max] += float(am[masks[b]].sum())
            for n in bin_ns:
                it[b][n] += float(cnt(f'B{b[0]:03d}-{b[1]:03d}-{L}{n}', f)[masks[b]].sum())
        for n, name in uni.items():
            uni_meas[n] += float(cnt(name, f).sum())
        base_meas += float(cnt(x.base, f).sum())
    full = sum(it[b][x.max] for b in bins)
    res = dict(sample=str(cap), axis=x.axis, threshold=x.threshold, max=x.max, frames=len(frames), base_iterations=base_meas / len(frames),
               a_max_iterations=full / len(frames), uniform_check={}, candidates={})
    for n, name in uni.items():
        if n in bin_ns:
            pred = sum(it[b][n] for b in bins)
            res['uniform_check'][n] = dict(predicted=pred / full, measured_vs_base=uni_meas[n] / base_meas)

    def steps_for(b, bounds, steps):
        k = 0 if b[1] <= bounds[0] else (1 if b[1] <= bounds[1] else 2)
        return min(steps[k], x.max)
    for c in x.candidate:
        name, rest = c.split('=')
        bd, st = rest.split(':')
        bounds = [int(v) for v in bd.split(',')]; steps = [int(v) for v in st.split(',')]
        for b in bins:
            n = steps_for(b, bounds, steps)
            assert n in it[b], (c, b, n, 'step count not sampled')
        cost = sum(it[b][steps_for(b, bounds, steps)] for b in bins)
        res['candidates'][name] = dict(bounds=bounds, steps=steps, cost_vs_amax=cost / full,
                                       per_bin={f'{b[0]}-{b[1]}': steps_for(b, bounds, steps) for b in bins})
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(res, indent=1), encoding='utf-8')
    print('uniform check (predicted from bins vs measured Original):')
    for n, u in res['uniform_check'].items():
        print(f"  {L}{n:<3} pred {u['predicted']*100:6.2f}%  meas {u['measured_vs_base']*100:6.2f}%")
    for name, c in res['candidates'].items():
        print(f"{name:>14} cost {c['cost_vs_amax']*100:6.2f}%  steps by bin {list(c['per_bin'].values())}")


if __name__ == '__main__':
    main()
