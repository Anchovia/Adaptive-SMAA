"""FXC audit for experiment/still-phase-depth-rescue.

1. Every entry point of the minimal still-phase branch (bf2c9a0), the three still-phase entries included, compiles
   to the same DXBC (Original and Adaptive, four presets, with and without reprojection): the depth argument of the
   still-phase macro is false for the existing entries, so Strict is unchanged.
2. The two new entries (SelectedNeighborhoodStillPhaseDepthPS, SelectedNeighborhoodStillPhaseDepthUncheckedPS)
   compile in the same configurations, and differ from the entries without the depth test.

usage: audit_still_phase_depth_shaders.py --base bf2c9a0 --out <json>
"""
import argparse, json, tempfile
from pathlib import Path

from audit_still_phase_strict_minimal_shaders import CORE, NEW, PRESETS, ROOT, SELECTED, T, compile_, extract

DEPTH = [(T, 'SelectedNeighborhoodStillPhaseDepthPS', 'ps_5_0', 'SelectedNeighborhoodStillPhasePS'),
         (T, 'SelectedNeighborhoodStillPhaseDepthUncheckedPS', 'ps_5_0', 'SelectedNeighborhoodStillPhaseUncheckedPS')]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--base', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    head = ROOT / 'Projects/CMAA2/SMAA'
    rows, depth_rows = [], []
    with tempfile.TemporaryDirectory() as t:
        tmp = Path(t)
        base = extract(a.base, tmp / 'base')
        for adaptive in (False, True):
            for file, entry, profile in CORE + SELECTED + NEW:
                for reprojection in ((True,) if file == T and (file, entry, profile) not in NEW else (False, True)):
                    for preset in PRESETS:
                        h, eh = compile_(head, file, entry, profile, tmp / 'h.o', preset, reprojection, adaptive)
                        b, eb = compile_(base, file, entry, profile, tmp / 'b.o', preset, reprojection, adaptive)
                        rows.append({'entry': entry, 'adaptive': adaptive, 'reprojection': reprojection, 'preset': preset,
                                     'head': h, 'base': b, 'same': h is not None and h == b, 'error': eh or eb})
            for file, entry, profile, plain in DEPTH:
                for reprojection in (False, True):
                    for preset in PRESETS:
                        h, eh = compile_(head, file, entry, profile, tmp / 'd.o', preset, reprojection, adaptive)
                        p, ep = compile_(head, file, plain, profile, tmp / 'p.o', preset, reprojection, adaptive)
                        depth_rows.append({'entry': entry, 'adaptive': adaptive, 'reprojection': reprojection, 'preset': preset,
                                           'head': h, 'without_depth': p, 'compiled': h is not None, 'differs': h is not None and h != p,
                                           'error': eh or ep})
    same = sum(r['same'] for r in rows)
    ok = sum(r['compiled'] and r['differs'] for r in depth_rows)
    result = {'base': a.base, 'unchanged': f'{same}/{len(rows)}', 'depth_compiled_and_different': f'{ok}/{len(depth_rows)}',
              'pass': same == len(rows) and ok == len(depth_rows), 'rows': rows, 'depth_rows': depth_rows}
    Path(a.out).write_text(json.dumps(result, indent=1), encoding='utf-8')
    print('unchanged', result['unchanged'], 'depth entries', result['depth_compiled_and_different'], 'PASS' if result['pass'] else 'FAIL')
    for r in rows + depth_rows:
        if r['error']:
            print(r['entry'], r['adaptive'], r['reprojection'], r['preset'], r['error'][:300])


if __name__ == '__main__':
    main()
