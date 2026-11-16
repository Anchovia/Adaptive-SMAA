"""Paired GPU timing summary of the Adaptive tier timing set (Profile/Benchmark reports).

usage: analyze_adaptive_tier_timing.py --out <json> --report <scene>=<results.csv> [...]
                                       [--sweep <sweep.json> ...] [--control O-High ...]

Each report holds timing rows (type,mode,run,metric,samples,mean,median,p95,p99,stddev,
1%-low fps) for every mode of ONE clean process. Changes are computed per repeat against
modes of the same process (the --control modes, default O-1X and A-1X; a mixed-preset set
lists each preset's Original), then averaged; a Student-t 95% interval over the
repeats (df = repeats-1, no multiple-comparison correction) describes repeat-to-repeat
variation. Absolute times from different processes are never used as denominators.

With --sweep, the deterministic search-iteration cost of each mode (analyze_adaptive_tier_sweep.py
output, relative to O-1X) is joined by name and the measured SP_Weights time is regressed on it
(least squares over the default-format modes) to check the iteration proxy against GPU time.
"""
import argparse, json, math, re, statistics
from pathlib import Path

T95 = {1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571, 6: 2.447, 7: 2.365, 8: 2.306, 9: 2.262}
BASE = ['SMAA', 'WholeFrame', 'SP_Edge', 'SP_Weights', 'SP_Blend']
METRICS = [m + s for m in BASE for s in ('', '@still', '@moving')]
ALIAS = {'C3-': '', 'C2-': ''}
CONTROLS = ['O-1X', 'A-1X']


def parse(report):
    text = Path(report).read_text(encoding='utf-8-sig')
    assert 'Aggregate: PASS' in text and not re.search(r',\s*FAIL\s*(?:,|$)', text, re.M), report
    out = {}
    for m in re.finditer(r'^timing,\s*([^,]+),\s*(\d+),\s*([^,]+),\s*(\d+),\s*([-\d.]+),\s*([-\d.]+),\s*([-\d.]+),\s*([-\d.]+),\s*([-\d.]+),\s*([-\d.]+)', text, re.M):
        out[(m.group(1).strip(), int(m.group(2)), m.group(3).strip())] = dict(
            samples=int(m.group(4)), mean=float(m.group(5)), median=float(m.group(6)), p95=float(m.group(7)),
            p99=float(m.group(8)), stddev=float(m.group(9)), low1_fps=float(m.group(10)))
    fmt = {m.group(1).strip(): int(m.group(2)) for m in re.finditer(r'^edge_format,\s*([^,]+),\s*(\d+)', text, re.M)}
    order = [m.group(1).strip() for m in re.finditer(r'^mode,\s*([^,]+),', text, re.M)]
    return out, fmt, order


def ci(values):
    n = len(values); mean = statistics.fmean(values)
    if n < 2:
        return dict(mean=mean, ci95=None, runs=values)
    half = T95.get(n - 1, 1.96) * statistics.stdev(values) / math.sqrt(n)
    return dict(mean=mean, ci95=[mean - half, mean + half], runs=values)


def fit(xs, ys):
    n = len(xs); mx = statistics.fmean(xs); my = statistics.fmean(ys)
    sxx = sum((x - mx) ** 2 for x in xs); sxy = sum((x - mx) * (y - my) for x, y in zip(xs, ys))
    slope = sxy / sxx; icpt = my - slope * mx
    ss_res = sum((y - (icpt + slope * x)) ** 2 for x, y in zip(xs, ys)); ss_tot = sum((y - my) ** 2 for y in ys)
    return dict(n=n, slope=slope, intercept=icpt, r2=1 - ss_res / ss_tot if ss_tot else None,
                max_abs_residual=max(abs(y - (icpt + slope * x)) for x, y in zip(xs, ys)))


def cost_table(paths):
    table = {}
    for p in paths:
        for sc, o in json.loads(Path(p).read_text(encoding='utf-8')).items():
            for r in o['modes']:
                table.setdefault(sc, {})[r['name']] = dict(cost=r['cost_rel_O'], tile=r['cost_tile_rel_O'], psnr=r['psnr_delta_O'],
                                                         band=r['edge_band_mae_delta_O'])
    return table


def lookup(costs, name):
    n = name
    for k, v in ALIAS.items():
        if n.startswith(k):
            n = v + n[len(k):]
    for suffix in ('-RGBA8', '-RG8'):
        if n.endswith(suffix):
            n = n[:-len(suffix)]
    return costs.get(n)


def summarize(scene, report, costs):
    r, fmt, order = parse(report)
    modes = order; runs = sorted({k[1] for k in r})
    metrics = [m for m in METRICS if any(k[2] == m for k in r)]
    for mode in modes:
        for run in runs:
            for metric in metrics:
                assert (mode, run, metric) in r, (scene, mode, run, metric)
    assert set(fmt) == set(modes), (scene, 'edge_format rows', sorted(set(modes) - set(fmt)))
    res = dict(scene=scene, report=str(report), modes=modes, repeats=len(runs), edge_format=fmt,
               samples_per_repeat={m: r[(modes[0], runs[0], m)]['samples'] for m in metrics}, absolute={}, paired={}, proxy={})
    for mode in modes:
        res['absolute'][mode] = {m: dict(ci([r[(mode, run, m)]['mean'] for run in runs]),
                                         median=statistics.fmean(r[(mode, run, m)]['median'] for run in runs),
                                         p95=statistics.fmean(r[(mode, run, m)]['p95'] for run in runs),
                                         p99=statistics.fmean(r[(mode, run, m)]['p99'] for run in runs),
                                         within_run_stddev=statistics.fmean(r[(mode, run, m)]['stddev'] for run in runs)) for m in metrics}
    for control in [c for c in CONTROLS if c in modes]:
        for mode in modes:
            if mode == control:
                continue
            res['paired'][f'{mode} vs {control}'] = {m: dict(
                percent=ci([100 * (r[(mode, run, m)]['mean'] / r[(control, run, m)]['mean'] - 1) for run in runs]),
                delta_ms=ci([r[(mode, run, m)]['mean'] - r[(control, run, m)]['mean'] for run in runs])) for m in metrics}
    sc = costs.get(scene, {})
    if sc:
        pts = []
        for mode in modes:
            c = lookup(sc, mode)
            if c is None or mode.endswith('-RGBA8') or mode.endswith('-RG8'):
                continue
            pts.append(dict(mode=mode, cost=c['cost'], tile=c['tile'], psnr_delta_O=c['psnr'], band_delta_O=c['band'],
                            weights_ms=res['absolute'][mode]['SP_Weights']['mean'] if 'SP_Weights' in metrics else None,
                            weights_pct_O=res['paired'].get(f'{mode} vs O-1X', {}).get('SP_Weights', {}).get('percent', {}).get('mean', 0.0),
                            smaa_pct_O=res['paired'].get(f'{mode} vs O-1X', {}).get('SMAA', {}).get('percent', {}).get('mean', 0.0)))
        res['proxy']['points'] = pts
        if 'SP_Weights' in metrics and len(pts) >= 3:
            res['proxy']['weights_ms_on_cost'] = fit([p['cost'] for p in pts], [p['weights_ms'] for p in pts])
            res['proxy']['weights_ms_on_tile_cost'] = fit([p['tile'] for p in pts], [p['weights_ms'] for p in pts])
            uni = [p for p in pts if p['mode'].startswith('U-') or p['mode'] == 'O-1X']
            if len(uni) >= 3:
                res['proxy']['weights_ms_on_cost_no_tier_only'] = fit([p['cost'] for p in uni], [p['weights_ms'] for p in uni])
    return res


def show(res):
    print(f"== {res['scene']}: {len(res['modes'])} modes x {res['repeats']} repeats, samples {res['samples_per_repeat'].get('SMAA')}")
    print('   edge formats:', res['edge_format'])
    ab = res['absolute']; ms = [m for m in ('SMAA', 'SP_Edge', 'SP_Weights', 'SP_Blend', 'WholeFrame') if m in ab[res['modes'][0]]]
    print(f"{'mode':>32} " + ' '.join(f'{m:>11}' for m in ms) + '   (ms, mean of repeats)')
    for mode in res['modes']:
        print(f'{mode:>32} ' + ' '.join(f"{ab[mode][m]['mean']:11.6f}" for m in ms))
    for control in [c for c in CONTROLS if c in res['modes']]:
        print(f'-- paired vs {control}: percent mean [95% CI]')
        for mode in res['modes']:
            key = f'{mode} vs {control}'
            if key not in res['paired']:
                continue
            cells = []
            for m in ms:
                p = res['paired'][key][m]['percent']
                cells.append(f"{p['mean']:+6.2f}[{p['ci95'][0]:+.2f},{p['ci95'][1]:+.2f}]" if p['ci95'] else f"{p['mean']:+6.2f}")
            print(f'{mode:>32} ' + ' '.join(f'{c:>22}' for c in cells))
    pr = res['proxy']
    if pr.get('weights_ms_on_cost'):
        for k in ('weights_ms_on_cost', 'weights_ms_on_tile_cost', 'weights_ms_on_cost_no_tier_only'):
            if k in pr:
                f = pr[k]; print(f"-- {k}: n={f['n']} slope {f['slope']:.6f} ms per 100% cost, intercept {f['intercept']:.6f} ms, R2 {f['r2']:.4f}, max|res| {f['max_abs_residual']:.6f}")
        for p in pr['points']:
            f = pr['weights_ms_on_cost']
            print(f"   {p['mode']:>32} cost {p['cost']*100:6.2f}% tile {p['tile']*100:6.2f}% weights {p['weights_ms']:.6f} ms (fit {f['intercept']+f['slope']*p['cost']:.6f}) "
                  f"weights {p['weights_pct_O']:+6.2f}% SMAA {p['smaa_pct_O']:+6.2f}% PSNR {p['psnr_delta_O']:+.4f}")


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', required=True)
    ap.add_argument('--report', action='append', required=True, help='<scene>=<results.csv>')
    ap.add_argument('--sweep', action='append', default=[])
    ap.add_argument('--control', action='append', default=[], help='paired control mode (repeatable); default O-1X and A-1X')
    x = ap.parse_args()
    if x.control:
        CONTROLS[:] = x.control
    costs = cost_table(x.sweep)
    out = []
    for item in x.report:
        scene, path = item.split('=', 1)
        out.append(summarize(scene, path, costs)); show(out[-1])
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(out, indent=1) + '\n', encoding='utf-8')
    print(x.out)
