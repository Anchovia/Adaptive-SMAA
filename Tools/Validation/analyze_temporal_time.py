"""Temporal processing time from the JSON of analyze_stage_timing.py (IMPROVED_SMAA_STAGES=1 runs).

Temporal time of a mode = its AA time (x:SMAA) minus the spatial passes (edges + weights + neighborhood) of the T2X-R of
the same spatial SMAA in the same run (O-* against O-T2X-R = case 4, A-* against A-T2X-R). For a mode that resolves
inside the neighborhood pass this counts the longer neighborhood pass as temporal work. Components per mode: the
velocity stage, the neighborhood pass minus the reference's, the separate resolve and the rest (object velocity,
state changes). Differences to the reference are paired by run with a 95% t-interval; percentages are of the
reference's temporal time.

usage: python analyze_temporal_time.py <stage.json> [--md out.md]
"""
import argparse, json, math

T95 = {1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571, 6: 2.447, 7: 2.365, 8: 2.306, 9: 2.262}


def runs(entry, key):
    return {int(r): v * 1000.0 for r, v in entry[key]['runs_ms'].items()}


def mean_ci(d):
    m = sum(d) / len(d)
    if len(d) < 2:
        return m, None
    sd = math.sqrt(sum((x - m) ** 2 for x in d) / (len(d) - 1))
    h = T95.get(len(d) - 1, 1.96) * sd / math.sqrt(len(d))
    return m, (m - h, m + h)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('stage_json')
    ap.add_argument('--md')
    a = ap.parse_args()
    data = json.load(open(a.stage_json, encoding='utf-8'))
    modes = data['modes']
    lines = []
    for phase in ('moving', 'still', 'all'):
        lines.append(f'### {phase}')
        lines.append('')
        lines.append('| mode | velocity | neighborhood extra | resolve | other | temporal | vs same-spatial T2X-R | % of its temporal |')
        lines.append('|---|---:|---:|---:|---:|---:|---:|---:|')
        for m, e in modes.items():
            if phase not in e:
                continue
            ref = ('A' if m.startswith('A-') else 'O') + '-T2X-R'
            if ref not in modes or phase not in modes[ref]:
                continue
            r = modes[ref][phase]
            e = e[phase]
            spatial_ref = {k: runs(r, 'edges')[k] + runs(r, 'weights')[k] + runs(r, 'neighborhood')[k] for k in runs(r, 'smaa')}
            smaa = runs(e, 'smaa')
            common = sorted(set(smaa) & set(spatial_ref))
            temporal = {k: smaa[k] - spatial_ref[k] for k in common}
            ref_temporal = {k: runs(r, 'smaa')[k] - spatial_ref[k] for k in common}
            vel = runs(e, 'velocity')
            nbh = {k: runs(e, 'neighborhood')[k] - runs(r, 'neighborhood')[k] for k in common}
            res = runs(e, 'resolve')
            other = {k: temporal[k] - vel[k] - nbh[k] - res[k] for k in common}
            t = sum(temporal.values()) / len(common)
            rt = sum(ref_temporal.values()) / len(common)
            cell = ''
            if m != ref:
                dm, ci = mean_ci([temporal[k] - ref_temporal[k] for k in common])
                cell = f'{dm:+.1f}' + (f' [{ci[0]:+.1f}, {ci[1]:+.1f}]' if ci else '')
                pct = f'{100.0 * t / rt:.1f}%'
            else:
                pct = '100%'
            avg = lambda d: sum(d[k] for k in common) / len(common)
            lines.append(f'| {m} | {avg(vel):.1f} | {avg(nbh):+.1f} | {avg(res):.1f} | {avg(other):+.1f} | {t:.1f} | {cell} | {pct} |')
        lines.append('')
    text = '\n'.join(lines)
    print(text)
    if a.md:
        open(a.md, 'w', encoding='utf-8').write(text + '\n')


if __name__ == '__main__':
    main()
