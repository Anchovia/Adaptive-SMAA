"""Summary of an -improvedSmaaSmoke / -improvedSmaaBenchmark report (timing rows written by BenchItemImprovedSmaaTiming).

For every mode and metric (x:SMAA = AA pass with the velocity pass, x:WholeFrame = GPU frame; /moving and /still are
the frames of the capture timeline where the camera moves or equals the previous frame's) it prints the mean of the
run means, and against the reference mode (default O-T2X-R, case 4) the mean of the per-run percentage differences
with a 95% t-interval over runs (modes alternate inside each run, so runs pair them).

usage: python analyze_demo_timing.py <results.csv> [--ref O-T2X-R] [--json out.json]
"""
import argparse, csv, json, math
from collections import defaultdict

T95 = {1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571, 6: 2.447, 7: 2.365, 8: 2.306, 9: 2.262}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('report')
    ap.add_argument('--ref', default='O-T2X-R')
    ap.add_argument('--json')
    a = ap.parse_args()
    runs = defaultdict(dict)   # (mode, metric) -> run -> mean
    for row in csv.reader(open(a.report, encoding='utf-8', errors='replace')):
        row = [c.strip() for c in row]
        if len(row) >= 10 and row[0] == 'timing':
            runs[(row[1], row[3])][int(row[2])] = float(row[5])
        if any(c == 'FAIL' for c in row):
            print('FAIL row:', row)
    modes = sorted({m for m, _ in runs}, key=lambda m: (m != a.ref, m))
    metrics = sorted({k for _, k in runs})
    out = {}
    for metric in metrics:
        print(metric)
        ref = runs.get((a.ref, metric), {})
        for m in modes:
            r = runs.get((m, metric))
            if not r:
                continue
            mean = sum(r.values()) / len(r)
            line = f'  {m:10s} {mean:.6f} ms ({len(r)} runs)'
            entry = {'mean_ms': mean, 'runs': len(r)}
            common = sorted(set(r) & set(ref))
            if m != a.ref and common:
                d = [100.0 * (r[i] / ref[i] - 1.0) for i in common]
                dm = sum(d) / len(d)
                if len(d) > 1:
                    sd = math.sqrt(sum((x - dm) ** 2 for x in d) / (len(d) - 1))
                    h = T95.get(len(d) - 1, 1.96) * sd / math.sqrt(len(d))
                    line += f'  vs {a.ref} {dm:+.3f}% [{dm - h:+.3f}, {dm + h:+.3f}]'
                    entry.update(vs_ref_pct=dm, ci95=[dm - h, dm + h])
                else:
                    line += f'  vs {a.ref} {dm:+.3f}%'
                    entry.update(vs_ref_pct=dm)
            print(line)
            out.setdefault(metric, {})[m] = entry
    if a.json:
        open(a.json, 'w', encoding='utf-8').write(json.dumps({'report': a.report, 'ref': a.ref, 'metrics': out}, indent=1) + '\n')


if __name__ == '__main__':
    main()
