"""Per-pass GPU time of the AA from an -improvedSmaaSmoke / -improvedSmaaBenchmark report run with
IMPROVED_SMAA_STAGES=1 (validation/edge-t2xr-stage-timing).

The stage scopes run every frame inside the SMAA scope (vaSMAAWrapper::SetStageTimers):
  velocity      camera velocity pass (or its clear when the camera did not move)
  objvel        rigid object velocity (draws only in -OV modes while an object moves)
  edges         edge detection with the clears of SMAA::go
  weights       blending weight calculation
  neighborhood  neighborhood blending; in T2x-R Fast and Edge T2x-R it also resolves (fused)
  resolve       the separate resolve pass (T2x-R, the selected route); empty when fused
  other         SMAA minus the six stages (state changes between the passes, the scopes themselves)
For every mode, stage and phase (all, moving, still) it prints the mean of the run means in microseconds, and the
difference to the reference mode (default O-T2X-R, case 4) with a 95% t-interval over the runs (runs pair the modes).
"temporal" is velocity + objvel + resolve; for fused modes the resolve part inside the neighborhood pass is not
separable and is read from neighborhood minus the reference's neighborhood.

usage: python analyze_stage_timing.py <results.csv> [--ref O-T2X-R] [--json out.json]
"""
import argparse
import csv
import json
import math
from collections import defaultdict

T95 = {1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571, 6: 2.447, 7: 2.365, 8: 2.306, 9: 2.262}
STAGES = [('velocity', 'SMAAStageVelocity'), ('objvel', 'SMAAStageObjectVelocity'), ('edges', 'SMAAStageEdges'),
          ('weights', 'SMAAStageWeights'), ('neighborhood', 'SMAAStageNeighborhood'), ('resolve', 'SMAAStageResolve')]
PHASES = [('all', ''), ('moving', '/moving'), ('still', '/still')]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('report')
    ap.add_argument('--ref', default='O-T2X-R')
    ap.add_argument('--json')
    a = ap.parse_args()
    runs = defaultdict(dict)   # (mode, metric) -> run -> mean ms
    fails = []
    for row in csv.reader(open(a.report, encoding='utf-8', errors='replace')):
        row = [c.strip() for c in row]
        if len(row) >= 10 and row[0] == 'timing':
            runs[(row[1], row[3])][int(row[2])] = float(row[5])
        if any(c == 'FAIL' for c in row) or (row and row[0].startswith('Aggregate: FAIL')):
            fails.append(row)
    modes = sorted({m for m, _ in runs}, key=lambda m: (m != a.ref, m))
    out = dict(report=a.report, ref=a.ref, fails=fails, modes={})
    for m in modes:
        out['modes'][m] = {}
        for ph, suffix in PHASES:
            total = runs.get((m, 'x:SMAA' + suffix), {})
            if not total:
                continue
            per = {}
            for key, node in STAGES:
                per[key] = runs.get((m, f'x:{node}{suffix}'), {})
            if any(not v for v in per.values()):
                continue
            rr = sorted(total)
            per['other'] = {r: total[r] - sum(per[k][r] for k, _ in STAGES) for r in rr}
            per['temporal'] = {r: per['velocity'][r] + per['objvel'][r] + per['resolve'][r] for r in rr}
            per['spatial'] = {r: per['edges'][r] + per['weights'][r] + per['neighborhood'][r] for r in rr}
            per['smaa'] = total
            entry = {}
            for k, v in per.items():
                mean = sum(v.values()) / len(v) * 1000.0
                e = dict(mean_us=mean, runs=len(v))
                ref = runs.get((a.ref, 'x:SMAA' + suffix))
                if m != a.ref and ref:
                    rv = out['modes'][a.ref][ph][k]['_runs']
                    d = [(v[r] - rv[r]) * 1000.0 for r in rr if r in rv]
                    if len(d) >= 2:
                        md = sum(d) / len(d)
                        sd = math.sqrt(sum((x - md) ** 2 for x in d) / (len(d) - 1))
                        h = T95.get(len(d) - 1, 1.96) * sd / math.sqrt(len(d))
                        e.update(diff_us=md, ci_us=[md - h, md + h])
                e['_runs'] = v
                entry[k] = e
            out['modes'][m][ph] = entry
    for ph, _ in PHASES:
        print(f'== {ph} (us; diff to {a.ref})')
        keys = ['velocity', 'objvel', 'edges', 'weights', 'neighborhood', 'resolve', 'other', 'smaa']
        print('  ' + 'mode'.ljust(11) + ''.join(k[:8].rjust(10) for k in keys))
        for m in modes:
            e = out['modes'][m].get(ph)
            if not e:
                continue
            print('  ' + m.ljust(11) + ''.join(f'{e[k]["mean_us"]:10.2f}' for k in keys))
            if 'diff_us' in e['smaa']:
                print('  ' + ' ' * 11 + ''.join(f'{e[k]["diff_us"]:+10.2f}' for k in keys))
    for m in out['modes'].values():
        for e in m.values():
            for v in e.values():
                v['runs_ms'] = {str(r): x for r, x in v.pop('_runs').items()}
    if fails:
        print('FAIL rows:', fails)
    if a.json:
        json.dump(out, open(a.json, 'w', encoding='utf-8'), indent=1)


if __name__ == '__main__':
    main()
