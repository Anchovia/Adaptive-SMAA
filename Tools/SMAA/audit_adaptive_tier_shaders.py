"""FXC audit for the Adaptive tier parameterisation (experiment/adaptive-tier-validation).

1. With no tier macros, every SMAA entry point that the DX11 path uses must compile to the
   same DXBC as the base commit (Original and Adaptive, reprojection Off and On).
2. Each sweep configuration must compile, and its weights shader must differ from the default
   only when the configuration actually changes it.
"""
import argparse, hashlib, json, subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / 'Projects/CMAA2/SMAA'
FXC = Path('C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/fxc.exe')
FILES = ['SMAA.hlsl', 'SMAAWrapper.hlsl', 'SelectedTemporal.hlsl', 'CatmullRomHistory5Tap.hlsli']
# (file, entry, profile): profiles as in vaSMAAWrapperDX11::CreateTechnique.
ENTRIES = [('SMAAWrapper.hlsl', 'DX10_SMAALumaRawEdgeDetectionPS', 'ps_4_1'),
           ('SMAAWrapper.hlsl', 'DX10_SMAALumaEdgeDetectionPS', 'ps_4_1'),
           ('SMAAWrapper.hlsl', 'DX10_SMAAColorEdgeDetectionPS', 'ps_4_1'),
           ('SMAAWrapper.hlsl', 'DX10_SMAABlendingWeightCalculationPS', 'ps_4_1'),
           ('SMAAWrapper.hlsl', 'DX10_SMAANeighborhoodBlendingPS', 'ps_4_1'),
           ('SMAAWrapper.hlsl', 'DX10_SMAAResolvePS', 'ps_4_1'),
           ('SelectedTemporal.hlsl', 'SelectedLumaRawEdgePS', 'ps_5_0'),
           ('SelectedTemporal.hlsl', 'SelectedLumaRawVelocityEdgePS', 'ps_5_0'),
           ('SelectedTemporal.hlsl', 'SelectedNeighborhoodPS', 'ps_5_0'),
           ('SelectedTemporal.hlsl', 'SelectedResolvePS', 'ps_5_0')]
SWEEP = {'T1=0.075': {'SMAA_ADAPTIVE_T1': '0.075'}, 'T2=0.5': {'SMAA_ADAPTIVE_T2': '0.5'},
         'S0=2': {'SMAA_ADAPTIVE_STEPS0': '2'}, 'S1=16': {'SMAA_ADAPTIVE_STEPS1': '16'},
         'NoReduce(T1=T2=0)': {'SMAA_ADAPTIVE_T1': '0.0', 'SMAA_ADAPTIVE_T2': '0.0'},
         'Max=8/4': {'SMAA_RESEARCH_MAX_SEARCH_STEPS': '8', 'SMAA_RESEARCH_MAX_SEARCH_STEPS_DIAG': '4'},
         'CountSearch': {'SMAA_RESEARCH_COUNT_SEARCH': '1'}}


def compile_(src, file, entry, profile, out, adaptive, reprojection, extra=None):
    d = ['SMAA_PRESET_ULTRA=1', f'SMAA_REPROJECTION={reprojection}',
         'SMAA_RT_METRICS=float4(1.0/1920.0,1.0/1061.0,1920.0,1061.0)']
    if adaptive:
        d.append('SMAA_ADAPTIVE_SEARCH=1')
    for k, v in (extra or {}).items():
        d.append(f'{k}={v}')
    args = [str(FXC), '/nologo', '/T', profile, '/E', entry, '/I', str(src)]
    for x in d:
        args += ['/D', x]
    args += ['/Fo', str(out), str(src / file)]
    p = subprocess.run(args, capture_output=True)
    assert p.returncode == 0, (file, entry, p.stdout + p.stderr)
    return out.read_bytes()


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('--base', required=True)
    ap.add_argument('--out', required=True)
    x = ap.parse_args()
    out = Path(x.out); out.mkdir(parents=True, exist_ok=True)
    base = out / 'base-src'; base.mkdir(exist_ok=True)
    for f in FILES:
        (base / f).write_bytes(subprocess.run(['git', '-C', str(ROOT), 'show', f'{x.base}:Projects/CMAA2/SMAA/{f}'],
                                              capture_output=True, check=True).stdout)
    rows = []
    for adaptive in (0, 1):
        for r in (0, 1):
            for file, entry, profile in ENTRIES:
                tag = f'{entry}-A{adaptive}-R{r}'
                a = compile_(SRC, file, entry, profile, out / f'{tag}-head.dxbc', adaptive, r)
                b = compile_(base, file, entry, profile, out / f'{tag}-base.dxbc', adaptive, r)
                rows.append(dict(entry=entry, adaptive=adaptive, reprojection=r, byte_identical=a == b,
                                 sha256=hashlib.sha256(a).hexdigest()))
    sweep = []
    for name, macros in SWEEP.items():
        for file, entry in (('SMAAWrapper.hlsl', 'DX10_SMAALumaRawEdgeDetectionPS'),
                            ('SMAAWrapper.hlsl', 'DX10_SMAABlendingWeightCalculationPS')):
            d = compile_(SRC, file, entry, 'ps_4_1', out / f'{entry}-default.dxbc', 1, 1)
            v = compile_(SRC, file, entry, 'ps_4_1', out / f'{entry}-{len(sweep)}.dxbc', 1, 1, macros)
            sweep.append(dict(config=name, entry=entry, differs_from_default=d != v))
    res = dict(compiler=str(FXC), base=x.base, default_entries=rows,
               default_all_identical=all(r['byte_identical'] for r in rows), sweep=sweep)
    (out / 'adaptive-tier-shader-audit.json').write_text(json.dumps(res, indent=1) + '\n', encoding='utf-8')
    print(json.dumps(dict(default_all_identical=res['default_all_identical'], checked=len(rows)), indent=1))
    for s in sweep:
        print(s['config'], s['entry'], 'differs' if s['differs_from_default'] else 'same')
