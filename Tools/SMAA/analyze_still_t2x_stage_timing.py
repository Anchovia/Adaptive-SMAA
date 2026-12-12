"""Timing summary of the still-phase T2x stage harness (ColorBlendOptimization Smoke/Benchmark reports).

For every mode and metric: mean over runs of the run mean with its 95% interval (t, runs-1 degrees of freedom),
and the change against the final combo (A + selected + Cross5) and against case 4 (O-T2X-R), taken per run
(same run index, i.e. the same position in the alternating order) with its 95% interval. Metrics with /still and /moving are
the frames of the still phases (0-60, 181-239) and of the moving phase (61-180) of each 240-frame loop.
usage: analyze_still_t2x_stage_timing.py <out json> <scene>=<results.csv> [...]
"""
import csv, json, math, statistics, sys
from collections import defaultdict

T975 = {1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571, 6: 2.447, 7: 2.365, 8: 2.306, 9: 2.262}


def ci(v):
    if len(v) < 2:
        return 0.0
    return T975.get(len(v) - 1, 1.96) * statistics.stdev(v) / math.sqrt(len(v))


SEL = 'ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha'
FINAL = 'A-' + SEL + '+HistoryVelocityPingPongCross5'
SHORT = {'O-T2X-R': 'T2X-R', FINAL: 'final', FINAL + '+StillT2XStage1': 'stage1', FINAL + '+StillT2XStage4': 'stage4',
         FINAL + '+StillT2X1Guard': 'guard', FINAL + '+StillT2X1GuardClamp': 'clamp',
         FINAL + '+StillT2X1Now': 'now1', FINAL + '+StillT2X2Now': 'now2', FINAL + '+StillT2X2Swap': 'swap',
         FINAL + '+StillT2X2SwapPhase': 'phase', FINAL + '+StillT2X2SwapPhaseWarm': 'warm',
         FINAL + '+StillT2X2SwapPhaseGuard': 'guard'}
METRICS = ['SMAA', 'SMAA/still', 'SMAA/moving', 'WholeFrame', 'WholeFrame/still', 'WholeFrame/moving',
           'SR_Resolve', 'SR_Resolve/still', 'SR_StillT2XStage/still', 'SF_Spatial', 'SF_Spatial/still', 'SR_CameraVelocity',
           'SR_CameraVelocity/still', 'WallFrame']


def main():
    out = {}
    for arg in sys.argv[2:]:
        scene, path = arg.split('=', 1)
        runs = defaultdict(list)
        p95 = defaultdict(list)
        aggregate = None
        with open(path, encoding='utf-8', errors='replace') as fh:
            for r in csv.reader(fh):
                r = [x.strip() for x in r]
                if r and r[0] == 'timing':
                    runs[(SHORT.get(r[1], r[1]), r[3])].append(float(r[5]))
                    p95[(SHORT.get(r[1], r[1]), r[3])].append(float(r[7]))
                elif r and r[0].startswith('Aggregate'):
                    aggregate = r[0]
        text = open(path, encoding='utf-8', errors='replace').read()
        res = {'report': path, 'aggregate_pass': 'Aggregate: PASS' in text, 'modes': {}}
        for mode in ('T2X-R', 'final', 'stage1', 'stage4', 'guard', 'clamp', 'now1', 'now2', 'swap', 'phase', 'warm', 'guard'):
            m = {}
            for metric in METRICS:
                v = runs.get((mode, metric))
                if not v:
                    continue
                m[metric] = {'runs': len(v), 'mean_ms': statistics.mean(v), 'ci95_ms': ci(v), 'min_run': min(v), 'max_run': max(v),
                             'p95_ms_mean': statistics.mean(p95[(mode, metric)])}
            res['modes'][mode] = m
        for base in ('final', 'T2X-R', 'swap'):
            for mode in ('stage1', 'stage4', 'guard', 'clamp', 'now1', 'now2', 'swap', 'phase', 'warm', 'guard', 'final'):
                if mode == base or mode not in res['modes'] or not res['modes'][mode]:
                    continue
                d = {}
                for metric in METRICS:
                    a, b = runs.get((mode, metric)), runs.get((base, metric))
                    if a and b and len(a) == len(b) and min(b) > 0:
                        r = [100 * (x / y - 1) for x, y in zip(a, b)]
                        d[metric] = {'pct': statistics.mean(r), 'ci95': ci(r), 'pct_of_means': 100 * (statistics.mean(a) / statistics.mean(b) - 1)}
                res.setdefault('change_pct_vs_' + base, {})[mode] = d
        out[scene] = res
        print(scene, 'aggregate PASS' if res['aggregate_pass'] else 'aggregate NOT PASS')
        for mode, m in res['modes'].items():
            if m:
                print(' ', mode, {k: round(v['mean_ms'], 4) for k, v in m.items() if k.startswith(('SMAA', 'SR_', 'SF_', 'WholeFrame'))})
        for k in ('change_pct_vs_final', 'change_pct_vs_T2X-R', 'change_pct_vs_swap'):
            for mode, d in res.get(k, {}).items():
                print(' ', k, mode, {m: '%.2f+-%.2f' % (x['pct'], x['ci95']) for m, x in d.items() if m.startswith(('SMAA', 'WholeFrame'))})
    open(sys.argv[1], 'w', encoding='utf-8').write(json.dumps(out, indent=1))


if __name__ == '__main__':
    main()
