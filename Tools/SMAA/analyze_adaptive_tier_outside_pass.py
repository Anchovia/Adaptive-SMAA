"""Where the fixed Adaptive cost sits: SMAA scope time outside the three pass timers.

For every repeat of a Profile report, outside = SMAA - (SP_Edge + SP_Weights + SP_Blend). Each
Adaptive mode is paired with the same preset's Original in the same repeat; a mode named <twin>-NC
(per-frame tier-target clear skipped) is also paired with its cleared twin, a tier-target probe
<base>-P1 / <base>-P2 (MetaProbe column) with <base> / <base>-P1, and <twin>-E3 / <twin>-E4 (tier in the
B5G6R5 / RGBA8 edge target, EdgeFormat 3 / 4) with its RG8 twin. The table gives the
paired mean and a Student-t 95% half-width over the repeats for SMAA, each pass and outside.
Input is the analyze_adaptive_tier_timing.py JSON (absolute.<mode>.<metric>.runs).

usage: analyze_adaptive_tier_outside_pass.py <timing.json> [<out json>]
"""
import json, math, statistics, sys

T95 = {1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571, 6: 2.447, 7: 2.365}
ORIGINAL = {'U': 'O-1X', 'H': 'O-High', 'M': 'O-Medium', 'L': 'O-Low'}
METRICS = ('SMAA', 'SP_Edge', 'SP_Weights', 'SP_Blend', 'outside')


def main():
    data = json.load(open(sys.argv[1], encoding='utf-8'))
    out = {}
    for e in data:
        A = e['absolute']
        def runs(m, k):
            if k == 'outside':
                return [s - a - b - c for s, a, b, c in zip(*(A[m][x]['runs'] for x in ('SMAA', 'SP_Edge', 'SP_Weights', 'SP_Blend')))]
            return A[m][k]['runs']
        pairs = [(m, ORIGINAL[m[2]]) for m in A if m.startswith('A-') and len(m) > 2 and m[2] in ORIGINAL and m[3] == '-']
        pairs += [(m, 'O-1X') for m in ('A-1X', 'A-1X-NC') if m in A]
        pairs += [(m, m[:-3]) for m in A if m.endswith('-NC') and m[:-3] in A]
        pairs += [(m, m[:-3]) for m in A if m.endswith('-P1') and m[:-3] in A]
        pairs += [(m, m[:-1] + '1') for m in A if m.endswith('-P2') and m[:-1] + '1' in A]
        pairs += [(m, m[:-3]) for m in A if m[-3:] in ('-E3', '-E4') and m[:-3] in A]
        pairs += [(o, 'O-1X') for o in ('O-High',) if o in A]
        rows = {}
        print('==', e['scene'], {o: round(statistics.mean(runs(o, 'outside')) * 1000, 3) for o in ORIGINAL.values() if o in A}, 'us outside (Original)')
        for a, b in pairs:
            r = {}
            for k in METRICS:
                d = [x - y for x, y in zip(runs(a, k), runs(b, k))]
                r[k] = dict(mean_us=statistics.mean(d) * 1000, ci95_us=T95[len(d) - 1] * statistics.stdev(d) / math.sqrt(len(d)) * 1000)
            rows[f'{a} vs {b}'] = r
            print(f"  {a:12} vs {b:9}" + ''.join(f"  {k} {r[k]['mean_us']:+6.3f}+-{r[k]['ci95_us']:.3f}" for k in METRICS) + ' us')
        out[e['scene']] = rows
    if len(sys.argv) > 2:
        json.dump(out, open(sys.argv[2], 'w', encoding='utf-8'), indent=1)


if __name__ == '__main__':
    main()
