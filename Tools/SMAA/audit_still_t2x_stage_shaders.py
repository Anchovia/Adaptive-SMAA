"""FXC audit for experiment/still-jitter-t2x-stage.

1. Every SMAA, selected-route and history-filter entry point compiles to the same DXBC as the base
   commit (experiment/adaptive-selected-cross5 4a26f7c), Original and Adaptive, four presets, with and
   without reprojection (selected-route shaders with reprojection only). The branch only adds an entry
   point, so nothing else may change.
2. The new SelectedStillT2XStagePS, SelectedStillT2XStageClampPS, SelectedStillT2XStageDepthPS and
   SelectedStillT2XStagePhaseDepthPS (and SelectedStillT2XStagePhaseHybridPS) compile in
   the same combinations. With --stage-base, the stage entry points that already exist at that commit (the
   guard branch e64affa has the first two) must also compile to the same DXBC as there.

The macros follow SMAA::SMAA and the profiles of vaSMAAWrapperDX11::CreateTechnique, as in
audit_adaptive_selected_cross5_shaders.py.

usage: audit_still_t2x_stage_shaders.py --base 4a26f7c [--stage-base e64affa] --out <json>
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
                                        'SelectedResolveClampPS', 'SelectedResolveDepthPS', 'SelectedResolveVelocityPS',
                                        'SelectedNeighborhoodVelocityAlphaPS', 'SelectedResolveVelocityPingPongPS',
                                        'SelectedResolveVelocityPingPongKeepPS', 'SelectedResolveVelocityCross5PS',
                                        'SelectedResolveVelocityFootprint12PS')]
NEW = [(T, 'SelectedStillT2XStagePS', 'ps_5_0'), (T, 'SelectedStillT2XStageClampPS', 'ps_5_0'),
       (T, 'SelectedStillT2XStageDepthPS', 'ps_5_0'), (T, 'SelectedStillT2XStagePhaseDepthPS', 'ps_5_0'),
       (T, 'SelectedStillT2XStagePhaseHybridPS', 'ps_5_0')]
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
    ap.add_argument('--stage-base')
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    head_src = ROOT / 'Projects/CMAA2/SMAA'
    rows, new_rows = [], []
    with tempfile.TemporaryDirectory() as t:
        tmp = Path(t)
        base_src = extract(a.base, tmp / 'base')
        stage_src = extract(a.stage_base, tmp / 'stage') if a.stage_base else None
        stage_text = (stage_src / T).read_text(encoding='utf-8') if stage_src else ''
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
                        row = {'entry': entry, 'adaptive': adaptive, 'reprojection': reprojection, 'preset': preset,
                               'head': h, 'compiled': h is not None, 'error': eh}
                        if stage_src and entry in stage_text:
                            sb, esb = compile_(stage_src, file, entry, profile, tmp / 's.o', preset, reprojection, adaptive)
                            row.update(stage_base=sb, same_as_stage_base=h is not None and h == sb)
                            row['error'] = row['error'] or esb
                        new_rows.append(row)
    same = sum(r['same'] for r in rows)
    compiled = sum(r['compiled'] for r in new_rows)
    staged = [r for r in new_rows if 'same_as_stage_base' in r]
    stage_same = sum(r['same_as_stage_base'] for r in staged)
    result = {'base': a.base, 'stage_base': a.stage_base, 'fxc': str(FXC), 'unchanged': f'{same}/{len(rows)}',
              'new_compiled': f'{compiled}/{len(new_rows)}', 'stage_unchanged': f'{stage_same}/{len(staged)}',
              'pass': same == len(rows) and compiled == len(new_rows) and stage_same == len(staged), 'rows': rows, 'new_rows': new_rows}
    Path(a.out).write_text(json.dumps(result, indent=1), encoding='utf-8')
    print('unchanged', result['unchanged'], 'new compiled', result['new_compiled'], 'stage unchanged', result['stage_unchanged'],
          'PASS' if result['pass'] else 'FAIL')
    for r in rows + new_rows:
        if r['error']:
            print(r['entry'], r['preset'], r['error'][:300])
            break


if __name__ == '__main__':
    main()
