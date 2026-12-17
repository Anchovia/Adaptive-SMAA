"""FXC audit for baseline/final-smaa-demo with Edge T2x-R (A-ERSP-OV) reading the previous selection from an R8 flag (PH).

As audit_final_smaa_demo_edge_shaders.py, except check 4: the Edge T2x-R neighborhood pass now writes its selection flag
and reads the previous frame's flag (EDGE_PREVIOUS_FLAG 1) or, without one, the previous raw edges (0). Both are compared
with experiment/aersp-ov-ph (87529f2) FusedT2xReprojection.hlsl compiled with the macros of edge variants 4 and 5 and
edgeImpl 9 (EDGE_PREVIOUS_FLAG 1, and 2 for its first frame of a run).

Compiles the SMAA shader entry points of a worktree with the macros SMAA.cpp passes (SMAA_RT_METRICS, the preset,
SMAA_REPROJECTION=1 for the temporal option, SMAA_ADAPTIVE_SEARCH=1 for the Adaptive items) and compares the DXBC with
reference commits. Every check runs twice: with the app's macros and with SMAA_HLSL_4_1=1 added (the earlier audit's set).
  1. Original SMAA (no Adaptive, no reprojection), four presets: every entry point against the previous baseline (d5b6396).
  2. SMAA Adaptive 1x (Adaptive, no reprojection), four presets: every entry point against d5b6396.
  3. SMAA Adaptive + Temporal (Adaptive with SMAA_REPROJECTION=1), four presets: every entry point against
     experiment/edge-t2xr-object-velocity (197a4b5), whose A-ERSP-OV mode the option now runs.
  4. The Edge T2x-R neighborhood pass, four presets, without and with the same-phase check: the new
     EdgeT2xReprojection.hlsl (EDGE_PHASE_CHECK 0 or 1) against 197a4b5's FusedT2xReprojection.hlsl compiled with the
     macros of edge variants 4 and 5.
  5. The camera and object velocity shaders (no macros) against 197a4b5. The camera velocity shader's constant buffer no
     longer holds PreviousViewProj2 (read only by edge variants 6, 7 and 9), so its reflection data differs; group
     'velocity code' compares the three shaders again compiled with /Qstrip_reflect.

usage: python audit_final_smaa_demo_edge_shaders.py --repo <repo root> --worktree <worktree> --out <json>
"""
import argparse, hashlib, json, subprocess, tempfile
from pathlib import Path

FXC = Path('C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/fxc.exe')
FILES = ['SMAA.hlsl', 'SMAAWrapper.hlsl', 'FusedT2xReprojection.hlsl', 'EdgeT2xReprojection.hlsl']
W = 'SMAAWrapper.hlsl'
CORE = [(W, 'DX10_SMAAEdgeDetectionVS', 'vs_4_0'), (W, 'DX10_SMAABlendingWeightCalculationVS', 'vs_4_0'),
        (W, 'DX10_SMAANeighborhoodBlendingVS', 'vs_4_0'), (W, 'DX10_SMAAResolveVS', 'vs_4_0')]
CORE += [(W, f'DX10_SMAA{k}EdgeDetectionPS', 'ps_4_1') for k in ('LumaRaw', 'Luma', 'Color', 'Depth')]
CORE += [(W, e, 'ps_4_1') for e in ('DX10_SMAABlendingWeightCalculationPS', 'DX10_SMAANeighborhoodBlendingPS', 'DX10_SMAAResolvePS')]
PREVIOUS, EDGE_LINE, PH_LINE = 'd5b6396', '197a4b5', '87529f2'
PRESETS = ['LOW', 'MEDIUM', 'HIGH', 'ULTRA']


def extract(repo, commit, out):
    out.mkdir(parents=True, exist_ok=True)
    for f in FILES:
        p = subprocess.run(['git', '-c', 'gc.auto=0', '-C', str(repo), 'show', f'{commit}:Projects/CMAA2/SMAA/{f}'], capture_output=True)
        if p.returncode == 0:
            (out / f).write_bytes(p.stdout)
    return out


def compile_(src, file, entry, profile, out, macros, strip=False):
    if not (src / file).is_file():
        return None
    args = [str(FXC), '/nologo', '/T', profile, '/E', entry, '/I', str(src)] + (['/Qstrip_reflect'] if strip else [])
    for m in macros:
        args += ['/D', m]
    args += ['/Fo', str(out), str(src / file)]
    p = subprocess.run(args, capture_output=True, text=True)
    return hashlib.sha256(out.read_bytes()).hexdigest() if p.returncode == 0 else None


def app_macros(preset, adaptive, reprojection, hlsl41):
    m = ['SMAA_RT_METRICS=float4(1.0 / 1920, 1.0 / 1061, 1920, 1061)', f'SMAA_PRESET_{preset}']
    if reprojection:
        m.append('SMAA_REPROJECTION=1')
    if adaptive:
        m.append('SMAA_ADAPTIVE_SEARCH=1')
    return m + (['SMAA_HLSL_4_1=1'] if hlsl41 else [])


def edge_ph_macros(phase_check, previous_flag):
    # SMAA.cpp of 87529f2, edge variant 4 (phase_check 0) or 5 (phase_check 1) with edgeImpl 9 (previous_flag 1, or 2 on
    # the first frame of a run).
    return ['FUSED_EDGE_SELECTIVE=1', 'EDGE_SELECT_SIDES=2', 'EDGE_SELECT_DETAIL=1', 'EDGE_DETAIL_RANGE=0',
            f'EDGE_PHASE_CHECK={phase_check}', 'EDGE_PHASE_REVERSE=0', 'EDGE_ACCUM=0', 'EDGE_ACCUM_CROSS5=1',
            'EDGE_SELECT_GATHER=0', 'EDGE_SELECT_ORDER=0', 'EDGE_SELECT_PREVIOUS=1', 'EDGE_SELECT_ONLY=0',
            'FUSED_VELOCITY_REUSE=0', 'EDGE_SELECT_BLEND=0', f'EDGE_PREVIOUS_FLAG={previous_flag}']


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--repo', required=True)
    ap.add_argument('--worktree', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    new = Path(a.worktree) / 'Projects/CMAA2/SMAA'
    rows, ok = [], True
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        previous = extract(a.repo, PREVIOUS, tmp / PREVIOUS)
        edge_line = extract(a.repo, EDGE_LINE, tmp / EDGE_LINE)
        ph_line = extract(a.repo, PH_LINE, tmp / PH_LINE)

        def check(group, ref_name, ref_dir, file, ref_file, entry, ref_entry, profile, new_macros, ref_macros, strip=False):
            nonlocal ok
            h_new = compile_(new, file, entry, profile, tmp / 'n.bin', new_macros, strip)
            h_ref = compile_(ref_dir, ref_file, ref_entry, profile, tmp / 'r.bin', ref_macros, strip)
            same = h_new is not None and h_new == h_ref
            ok &= same
            rows.append({'group': group, 'reference': ref_name, 'file': file, 'reference_file': ref_file, 'entry': entry,
                         'reference_entry': ref_entry, 'macros': new_macros, 'reference_macros': ref_macros,
                         'new_sha256': h_new, 'reference_sha256': h_ref, 'same': same})

        for hlsl41 in (False, True):
            for preset in PRESETS:
                for file, entry, profile in CORE:
                    m = app_macros(preset, False, False, hlsl41)
                    check('original', PREVIOUS, previous, file, file, entry, entry, profile, m, m)
                    m = app_macros(preset, True, False, hlsl41)
                    check('adaptive 1x', PREVIOUS, previous, file, file, entry, entry, profile, m, m)
                    m = app_macros(preset, True, True, hlsl41)
                    check('adaptive temporal', EDGE_LINE, edge_line, file, file, entry, entry, profile, m, m)
                for phase_check in (0, 1):
                    for previous_flag in (0, 1):
                        m = app_macros(preset, True, True, hlsl41)
                        check('edge resolve', PH_LINE, ph_line, 'EdgeT2xReprojection.hlsl', 'FusedT2xReprojection.hlsl',
                              'EdgeT2xReprojectionNeighborhoodPS', 'FusedT2xReprojectionNeighborhoodPS', 'ps_4_1',
                              m + [f'EDGE_PHASE_CHECK={phase_check}', f'EDGE_PREVIOUS_FLAG={previous_flag}'],
                              m + edge_ph_macros(phase_check, previous_flag or 2))
        for entry, profile in (('DX10_SMAAGenerateCameraVelocityPS', 'ps_5_0'), ('DX10_SMAAGenerateObjectVelocityVS', 'vs_5_0'),
                               ('DX10_SMAAGenerateObjectVelocityPS', 'ps_5_0')):
            check('velocity', EDGE_LINE, edge_line, W, W, entry, entry, profile, [], [])
            check('velocity code', EDGE_LINE, edge_line, W, W, entry, entry, profile, [], [], strip=True)
    groups = ('original', 'adaptive 1x', 'adaptive temporal', 'edge resolve', 'velocity', 'velocity code')
    summary = {'fxc': str(FXC), 'all_same': ok, 'compared': len(rows), 'same': sum(r['same'] for r in rows),
               'by_group': {g: [sum(r['same'] for r in rows if r['group'] == g), sum(r['group'] == g for r in rows)] for g in groups},
               'rows': rows}
    Path(a.out).parent.mkdir(parents=True, exist_ok=True)
    Path(a.out).write_text(json.dumps(summary, indent=1) + '\n', encoding='utf-8')
    print(json.dumps({k: v for k, v in summary.items() if k != 'rows'}))
    for r in rows:
        if not r['same']:
            print('DIFF', r['group'], r['entry'], r['macros'], r['new_sha256'] and r['new_sha256'][:12], r['reference_sha256'] and r['reference_sha256'][:12])


if __name__ == '__main__':
    main()
