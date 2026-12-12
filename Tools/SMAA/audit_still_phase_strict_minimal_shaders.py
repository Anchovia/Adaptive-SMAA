"""FXC audit for tooling/still-phase-strict-minimal.

1. Every SMAA and selected-route entry point of the base (tooling/adaptive-selected-cross5-minimal, ccca7b5)
   compiles to the same DXBC, Original and Adaptive, four presets, with and without reprojection
   (selected-route shaders with reprojection only). The branch only adds entry points.
2. The three new entry points (SelectedNeighborhoodStillT2XPS, SelectedNeighborhoodStillPhasePS,
   SelectedNeighborhoodStillPhaseUncheckedPS) compile to the same DXBC as the entries of the same name on
   experiment/still-t2x-replace-phase-color (2094a9b), with and without reprojection (production compiles
   the first without SMAA_REPROJECTION and the other two with it).

The macros follow SMAA::SMAA and the profiles of vaSMAAWrapperDX11::CreateTechnique.

usage: audit_still_phase_strict_minimal_shaders.py --base ccca7b5 --experiment 2094a9b --out <json>
"""
import argparse, hashlib, json, subprocess, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FXC = Path('C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/fxc.exe')
FILES = ['SMAA.hlsl', 'SMAAWrapper.hlsl', 'SelectedTemporal.hlsl', 'CatmullRomHistory5Tap.hlsli']
W, T = 'SMAAWrapper.hlsl', 'SelectedTemporal.hlsl'
CORE = [(W, 'DX10_SMAAEdgeDetectionVS', 'vs_4_0'), (W, 'DX10_SMAABlendingWeightCalculationVS', 'vs_4_0'),
        (W, 'DX10_SMAANeighborhoodBlendingVS', 'vs_4_0'), (W, 'DX10_SMAAResolveVS', 'vs_4_0')]
CORE += [(W, f'DX10_SMAA{k}EdgeDetectionPS', 'ps_4_1') for k in ('LumaRaw', 'Luma', 'Color', 'Depth')]
CORE += [(W, e, 'ps_4_1') for e in ('DX10_SMAABlendingWeightCalculationPS', 'DX10_SMAANeighborhoodBlendingPS', 'DX10_SMAAResolvePS')]
SELECTED = [(T, f'Selected{k}{v}EdgePS', 'ps_5_0') for k in ('LumaRaw', 'Luma', 'Color', 'Depth') for v in ('', 'Velocity')]
SELECTED += [(T, e, 'ps_5_0') for e in ('SelectedNeighborhoodPS', 'SelectedResolvePS', 'SelectedSeedResolvePS',
                                        'SelectedResolveVelocityCross5PS')]
NEW = [(T, e, 'ps_5_0') for e in ('SelectedNeighborhoodStillT2XPS', 'SelectedNeighborhoodStillPhasePS',
                                  'SelectedNeighborhoodStillPhaseUncheckedPS')]
PRESETS = ['LOW', 'MEDIUM', 'HIGH', 'ULTRA']


def extract(commit, out):
    out.mkdir(parents=True, exist_ok=True)
    for f in FILES:
        (out / f).write_bytes(subprocess.run(['git', '-c', 'gc.auto=0', '-C', str(ROOT), 'show', f'{commit}:Projects/CMAA2/SMAA/{f}'],
                                             capture_output=True, check=True).stdout)
    return out


def compile_(src, file, entry, profile, out, preset, reprojection, adaptive):
    d = ['SMAA_RT_METRICS=float4(1.0 / 1920, 1.0 / 1061, 1920, 1061)', f'SMAA_PRESET_{preset}']
    if reprojection:
        d.append('SMAA_REPROJECTION=1')
    if adaptive:
        d.append('SMAA_ADAPTIVE_SEARCH=1')
    args = [str(FXC), '/nologo', '/T', profile, '/E', entry, '/I', str(src)]
    for x in d:
        args += ['/D', x]
    args += ['/Fo', str(out), str(src / file)]
    p = subprocess.run(args, capture_output=True, text=True)
    if p.returncode:
        return None, (p.stdout + p.stderr)[-400:]
    return hashlib.sha256(out.read_bytes()).hexdigest()[:16], ''


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--base', required=True)
    ap.add_argument('--experiment', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    head_src = ROOT / 'Projects/CMAA2/SMAA'
    rows, new_rows = [], []
    with tempfile.TemporaryDirectory() as t:
        tmp = Path(t)
        base_src = extract(a.base, tmp / 'base')
        exp_src = extract(a.experiment, tmp / 'exp')
        for adaptive in (False, True):
            for file, entry, profile in CORE + SELECTED:
                for reprojection in ((True,) if file == T else (False, True)):
                    for preset in PRESETS:
                        h, eh = compile_(head_src, file, entry, profile, tmp / 'h.o', preset, reprojection, adaptive)
                        b, eb = compile_(base_src, file, entry, profile, tmp / 'b.o', preset, reprojection, adaptive)
                        rows.append({'entry': entry, 'adaptive': adaptive, 'reprojection': reprojection, 'preset': preset,
                                     'head': h, 'base': b, 'same': h is not None and h == b, 'error': eh or eb})
            for file, entry, profile in NEW:
                for reprojection in (False, True):
                    for preset in PRESETS:
                        h, eh = compile_(head_src, file, entry, profile, tmp / 'n.o', preset, reprojection, adaptive)
                        x, ex = compile_(exp_src, file, entry, profile, tmp / 'x.o', preset, reprojection, adaptive)
                        new_rows.append({'entry': entry, 'adaptive': adaptive, 'reprojection': reprojection, 'preset': preset,
                                         'head': h, 'experiment': x, 'same': h is not None and h == x, 'error': eh or ex})
    same = sum(r['same'] for r in rows)
    same_new = sum(r['same'] for r in new_rows)
    result = {'base': a.base, 'experiment': a.experiment, 'fxc': str(FXC), 'unchanged': f'{same}/{len(rows)}',
              'new_same_as_experiment': f'{same_new}/{len(new_rows)}',
              'pass': same == len(rows) and same_new == len(new_rows), 'rows': rows, 'new_rows': new_rows}
    Path(a.out).write_text(json.dumps(result, indent=1), encoding='utf-8')
    print('unchanged', result['unchanged'], 'new = experiment', result['new_same_as_experiment'], 'PASS' if result['pass'] else 'FAIL')
    for r in rows + new_rows:
        if r['error'] or not r['same']:
            print(r['entry'], r['adaptive'], r['reprojection'], r['preset'], r['error'][:300])


if __name__ == '__main__':
    main()
