"""Formal (visible, borderless fullscreen) GPU timing of the minimal still-phase branch: case 4 (O-T2X-R), the final
combination (A + selected route + (c') Cross5), the same with Swap, with Strict and with Strict + DepthEarly (the 3x3
depth range test on the first two replaced frames, experiment/still-phase-depth-rescue), one clean-process report per
scene.

Paired changes are taken per repeat (same run index, i.e. the same position in the alternating order) against
modes of the SAME process (case 4, the final combination, Swap, Strict) and averaged with a Student-t 95% interval over
the repeats. Metrics with /still and /moving are the frames of the still phases (0-60, 181-239) and of the moving
phase (61-180) of each 240-frame loop. Frame statistics (WallFrame, WholeFrame): mean with its interval, and the
per-run median, p95, p99, within-run standard deviation and 1% low fps averaged over the runs.

With --hidden <timing.json of experiment/still-t2x-replace-phase-color> the hidden-window engineering changes
are listed next to these; only ratios are compared, since the window sizes differ.

usage: analyze_still_phase_strict_formal_timing.py --report bistro=<csv> --report minecraft=<csv>
         --resolution 1920x1080 [--hidden <json>] --out <json>
"""
import argparse, csv, json, math, re, statistics
from pathlib import Path

T975 = {1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571, 6: 2.447, 7: 2.365, 8: 2.306, 9: 2.262}
FINAL = ('A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory'
         '+NoVelocityAlpha+HistoryVelocityPingPongCross5')
MODES = [('T2X-R', 'O-T2X-R'), ('final', FINAL), ('swap', FINAL + '+StillT2X2Swap'), ('strict', FINAL + '+StillT2X2SwapPhase'),
         ('early', FINAL + '+StillT2X2SwapPhaseDepthEarly')]
BASES = ['T2X-R', 'final', 'swap', 'strict']
METRICS = ['SMAA', 'SMAA/still', 'SMAA/moving', 'WholeFrame', 'WholeFrame/still', 'WholeFrame/moving',
           'SR_CameraVelocity', 'SR_CameraVelocity/still', 'SR_CameraVelocity/moving', 'SF_Spatial', 'SF_Spatial/still',
           'SF_Spatial/moving', 'SR_Resolve', 'SR_Resolve/still', 'SR_Resolve/moving', 'WallFrame']
HIDDEN_KEY = {'swap': 'swap', 'strict': 'phase', 'final': 'final'}


def ci(v):
    m = statistics.mean(v)
    h = T975.get(len(v) - 1, 1.96) * statistics.stdev(v) / math.sqrt(len(v)) if len(v) > 1 else 0.0
    return dict(mean=m, ci95=[m - h, m + h], runs=len(v))


def read(path):
    rows = {}
    text = Path(path).read_text(encoding='utf-8-sig', errors='replace')
    for r in csv.reader(text.splitlines()):
        r = [x.strip() for x in r]
        if r and r[0] == 'timing':
            rows[(r[1], int(r[2]), r[3])] = dict(samples=int(r[4]), mean=float(r[5]), median=float(r[6]), p95=float(r[7]),
                                                 p99=float(r[8]), stddev=float(r[9]), low1_fps=float(r[10]))
    return rows, text


def scene(path):
    rows, text = read(path)
    res = re.search(r'Resolution:\s*(\d+)\s*x\s*(\d+)', text)
    full = re.search(r'(?m)^Fullscreen:\s*(.+?)\s*$', text)
    names = dict(MODES)
    assert {k[0] for k in rows} == set(names.values()), sorted({k[0] for k in rows})
    runs = sorted({k[1] for k in rows})
    for _, m in MODES:
        for run in runs:
            for metric in METRICS:
                assert (m, run, metric) in rows, (m, run, metric)
    val = lambda m, run, metric: rows[(names[m], run, metric)]['mean']
    out = dict(report=str(path), aggregate_pass='Aggregate: PASS' in text, resolution=[int(res.group(1)), int(res.group(2))] if res else None,
               fullscreen=full.group(1) if full else None, repeats=len(runs),
               samples_per_repeat={metric: rows[(names['final'], runs[0], metric)]['samples'] for metric in ('SMAA', 'SMAA/still', 'SMAA/moving')},
               absolute={}, frame_stats={})
    for k, _ in MODES:
        out['absolute'][k] = {metric: ci([val(k, run, metric) for run in runs]) for metric in METRICS}
        out['frame_stats'][k] = {}
        # SMAA and SF_Spatial on still frames too: DepthEarly's extra work falls on a few frames after each stop.
        for metric in ('WallFrame', 'WholeFrame', 'SMAA/still', 'SF_Spatial/still'):
            r = [rows[(names[k], run, metric)] for run in runs]
            mean = ci([x['mean'] for x in r])
            out['frame_stats'][k][metric] = dict(mean_ms=mean, fps_from_mean=1000.0 / mean['mean'],
                                                 median_ms=statistics.mean(x['median'] for x in r), p95_ms=statistics.mean(x['p95'] for x in r),
                                                 p99_ms=statistics.mean(x['p99'] for x in r), within_run_stddev_ms=statistics.mean(x['stddev'] for x in r),
                                                 low1_fps=statistics.mean(x['low1_fps'] for x in r))
    for base in BASES:
        out['vs_' + base] = {}
        for k, _ in MODES:
            if k == base:
                continue
            d = {}
            for metric in METRICS:
                a = [val(k, run, metric) for run in runs]
                b = [val(base, run, metric) for run in runs]
                entry = dict(delta_us=ci([1000 * (x - y) for x, y in zip(a, b)]))
                if min(b) > 0:
                    entry['percent'] = ci([100 * (x / y - 1) for x, y in zip(a, b)])
                d[metric] = entry
            out['vs_' + base][k] = d
    return out


def fmt(c, unit='%', digits=2):
    lo, hi = c['ci95']
    return f"{c['mean']:+.{digits}f}{unit} [{lo:+.{digits}f}, {hi:+.{digits}f}]"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--report', action='append', required=True)
    ap.add_argument('--resolution', required=True)
    ap.add_argument('--hidden')
    ap.add_argument('--out', required=True)
    x = ap.parse_args()
    want = [int(v) for v in x.resolution.lower().split('x')]
    result = dict(classification='formal', window='visible', expected_resolution=want, scenes={})
    hidden = json.loads(Path(x.hidden).read_text(encoding='utf-8')) if x.hidden else None
    for a in x.report:
        name, path = a.split('=', 1)
        s = scene(path)
        assert s['aggregate_pass'], name
        assert s['resolution'] == want, (name, s['resolution'], want)
        if hidden and name in hidden:
            h = hidden[name]
            s['hidden_engineering'] = {}
            for base, hb in (('T2X-R', 'T2X-R'), ('final', 'final')):
                for k in ('final', 'swap', 'strict'):
                    if k == base:
                        continue
                    he = h.get('change_pct_vs_' + hb, {}).get(HIDDEN_KEY[k], {})
                    s['hidden_engineering'][f'{k} vs {base}'] = {m: dict(formal_percent=s['vs_' + base][k][m]['percent']['mean'],
                                                                          hidden_percent=he[m]['pct'] if m in he else None)
                                                                 for m in ('SMAA', 'SMAA/still', 'SMAA/moving', 'WholeFrame')}
        result['scenes'][name] = s
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(result, indent=1) + '\n', encoding='utf-8')
    for name, s in result['scenes'].items():
        print(f"## {name} ({s['repeats']} repeats, {s['resolution'][0]}x{s['resolution'][1]}, {s['fullscreen']}, samples {s['samples_per_repeat']})")
        for k, _ in MODES:
            a, f = s['absolute'][k], s['frame_stats'][k]
            print(f"  {k:7} SMAA {a['SMAA']['mean']*1000:7.2f} us (still {a['SMAA/still']['mean']*1000:7.2f}, moving {a['SMAA/moving']['mean']*1000:7.2f})"
                  f"  vel {a['SR_CameraVelocity']['mean']*1000:6.2f}  spatial {a['SF_Spatial']['mean']*1000:7.2f}  resolve {a['SR_Resolve']['mean']*1000:6.2f}"
                  f"  Whole {f['WholeFrame']['mean_ms']['mean']:.4f} ms  Wall {f['WallFrame']['mean_ms']['mean']:.4f} ms ({f['WallFrame']['fps_from_mean']:.1f} fps,"
                  f" p95 {f['WallFrame']['p95_ms']:.3f}, p99 {f['WallFrame']['p99_ms']:.3f}, 1%low {f['WallFrame']['low1_fps']:.1f})")
        for base in BASES:
            for k, e in s['vs_' + base].items():
                line = (f"  {k:6} vs {base:6} SMAA {fmt(e['SMAA']['percent'])}  still {fmt(e['SMAA/still']['percent'])}"
                        f"  moving {fmt(e['SMAA/moving']['percent'])}  Whole {fmt(e['WholeFrame']['percent'])}")
                he = s.get('hidden_engineering', {}).get(f'{k} vs {base}')
                if he and he['SMAA']['hidden_percent'] is not None:
                    line += f"  | hidden SMAA {he['SMAA']['hidden_percent']:+.2f}%"
                print(line)
        for k, _ in MODES:
            f = s['frame_stats'][k]
            print(f"  {k:7} still SMAA median {f['SMAA/still']['median_ms']*1000:7.2f} p95 {f['SMAA/still']['p95_ms']*1000:7.2f}"
                  f" p99 {f['SMAA/still']['p99_ms']*1000:7.2f} us; still spatial median {f['SF_Spatial/still']['median_ms']*1000:7.2f}"
                  f" p95 {f['SF_Spatial/still']['p95_ms']*1000:7.2f} us")


if __name__ == '__main__':
    main()
