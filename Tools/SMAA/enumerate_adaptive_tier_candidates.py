"""Tier candidates that meet a per-bin tolerance limit, from the bin-isolated orthogonal curves.

For every preset the needed orthogonal steps of a finalDelta bin are the two-scene maximum of the
curve's "need" at the limit (None = even the largest tested N fails, so the preset maximum). The
179-255 bin (tens of edges per frame) is merged into the top tier. Every 2- and 3-tier split at bin
edges is listed with the smallest steps that meet every bin of each tier; splits whose tier steps do
not strictly increase or whose top tier would exceed the preset maximum are dropped. The candidates
are written in the --candidate format of predict_adaptive_tier_cost.py (2-tier: upper bound 255).

usage: enumerate_adaptive_tier_candidates.py --curves <dir with curve[-<preset>-]<scene>.json> --limit 0.01 --out <json>
"""
import argparse, itertools, json
from pathlib import Path

PRESETS = {'ultra': ('', 32), 'high': ('high-', 16), 'medium': ('medium-', 8), 'low': ('low-', 4)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--curves', required=True); ap.add_argument('--limit', required=True); ap.add_argument('--out', required=True)
    x = ap.parse_args()
    out = {}
    for pre, (pf, mx) in PRESETS.items():
        need = {}
        for scene in ('bistro', 'minecraft'):
            curve = json.loads((Path(x.curves) / f'curve-{pf}{scene}.json').read_text(encoding='utf-8'))['curve']
            for b, v in curve.items():
                n = v['need'][x.limit]
                need[b] = max(need.get(b, 0), mx if n is None else n)
        core = [b for b in need if b != '179-255']
        uppers = [int(b.split('-')[1]) for b in core]
        cands = {}
        for k in (1, 2):
            for bounds in itertools.combinations(uppers[:-1], k):
                tiers = [[] for _ in range(k + 1)]
                for b in core:
                    tiers[sum(int(b.split('-')[1]) > u for u in bounds)].append(need[b])
                steps = [max(t) for t in tiers]
                if steps[-1] > mx or any(steps[i] >= steps[i + 1] for i in range(k)):
                    continue
                name = f'T{k + 1}-' + '-'.join(map(str, bounds)) + '_' + '-'.join(map(str, steps))
                b2, s3 = (list(bounds), steps) if k == 2 else ([bounds[0], 255], [steps[0], steps[1], steps[1]])
                cands[name] = dict(bounds=list(bounds), steps=steps,
                                   candidate=f"{name}={','.join(map(str, b2))}:{','.join(map(str, s3))}")
        out[pre] = dict(max=mx, need=need, candidates=cands)
        print(pre, 'need', need, f'{len(cands)} candidates')
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(out, indent=1), encoding='utf-8')


if __name__ == '__main__':
    main()
