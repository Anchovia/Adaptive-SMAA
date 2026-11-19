"""Pre-compile every mode of a tier sweep list with FXC /WX before a run.

The framework compiles with D3DCOMPILE_WARNINGS_ARE_ERRORS and shows a modal MessageBox on
failure, which blocks a hidden-window run (a diagonal search of 1 step triggers X3557). This
check compiles the SMAA entry points of each distinct configuration with the same macros and
warnings as errors, and fails if any configuration would not compile in the application.

usage: check_adaptive_tier_modes.py <mode list file> [--count]

Mode lines: name adaptive T1 T2 S0 D0 S1 D1 MaxSteps MaxDiag EdgeFormat [Preset [TierRule [MetaClear [MetaProbe [EdgeThreshold]]]]]
(Preset 0 Low..3 Ultra, default 3; TierRule 1 = preset-relative lower tiers; MetaClear 0 (default)
skips the per-frame tier-target clear, 1 clears it; Adaptive only, no shader change; MetaProbe 1/2
add SMAA_RESEARCH_META_CONSTANT / also SMAA_RESEARCH_META_NO_OUTPUT, Adaptive only; EdgeFormat 3/4 add
SMAA_ADAPTIVE_TIER_IN_EDGES and EdgeThreshold >= 0 adds SMAA_RESEARCH_THRESHOLD, Adaptive only;
branch experiment/adaptive-edge-threshold, where column 16 is the edge threshold).
"""
import subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / 'Projects/CMAA2/SMAA'
FXC = 'C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/fxc.exe'
SHIPPED = dict(T1=0.1, T2=1 / 3, S0=4, D0=3, S1=8)
ENTRIES = [('DX10_SMAALumaRawEdgeDetectionPS', 'ps_4_1'), ('DX10_SMAABlendingWeightCalculationPS', 'ps_4_1'),
           ('DX10_SMAABlendingWeightCalculationVS', 'vs_4_0'), ('DX10_SMAANeighborhoodBlendingPS', 'ps_4_1')]


PRESETS = ('SMAA_PRESET_LOW', 'SMAA_PRESET_MEDIUM', 'SMAA_PRESET_HIGH', 'SMAA_PRESET_ULTRA')


def parse(line):
    f = line.split()
    assert 11 <= len(f) <= 18, line
    n, a, t1, t2, s0, d0, s1, d1, ms, md, fmt = f[:11]
    preset = int(f[11]) if len(f) > 11 else 3
    rule = int(f[12]) if len(f) > 12 else 0
    clear = int(f[13]) if len(f) > 13 else 0
    probe = int(f[14]) if len(f) > 14 else 0
    thr = float(f[15]) if len(f) > 15 else -1.0
    blo = int(f[16]) if len(f) > 16 else -1
    bhi = int(f[17]) if len(f) > 17 else -1
    assert thr <= 1.0 and (thr < 0 or int(a)) and (int(fmt) < 3 or int(a)), line
    assert 0 <= preset <= 3 and rule in (0, 1) and (rule == 0 or int(a)), line
    assert clear in (0, 1) and probe in (0, 1, 2) and (probe == 0 or int(a)), line
    return dict(name=n, adaptive=int(a), T1=float(t1), T2=float(t2), S0=int(s0), D0=int(d0), S1=int(s1), D1=int(d1),
                MaxSteps=int(ms), MaxDiag=int(md), EdgeFormat=int(fmt), Preset=preset, TierRule=rule, MetaClear=clear, MetaProbe=probe, EdgeThreshold=thr, BinLo=blo, BinHi=bhi)


def macros(m, count):
    d = [PRESETS[m.get('Preset', 3)] + '=1', 'SMAA_REPROJECTION=0', 'SMAA_RT_METRICS=float4(1.0/1920.0,1.0/1061.0,1920.0,1061.0)']
    if count:
        d.append('SMAA_RESEARCH_COUNT_SEARCH=1')
    if m['MaxSteps'] >= 0:
        d.append(f"SMAA_RESEARCH_MAX_SEARCH_STEPS={m['MaxSteps']}")
    if m['MaxDiag'] >= 0:
        d.append(f"SMAA_RESEARCH_MAX_SEARCH_STEPS_DIAG={m['MaxDiag']}")
    if m['adaptive']:
        d.append('SMAA_ADAPTIVE_SEARCH=1')
        if m.get('MetaProbe', 0) >= 1: d.append('SMAA_RESEARCH_META_CONSTANT=1')
        if m.get('MetaProbe', 0) >= 2: d.append('SMAA_RESEARCH_META_NO_OUTPUT=1')
        if m['EdgeFormat'] in (3, 4): d.append('SMAA_ADAPTIVE_TIER_IN_EDGES=1')
        if m.get('EdgeThreshold', -1.0) >= 0:
            import numpy as np
            d.append(f"SMAA_RESEARCH_THRESHOLD={float(np.float32(m['EdgeThreshold'])):.9g}")
            if m.get('BinLo', -1) >= 0:
                d += [f"SMAA_RESEARCH_THRESHOLD_BIN_LO={m['BinLo']}", f"SMAA_RESEARCH_THRESHOLD_BIN_HI={m['BinHi']}"]
        import numpy as np
        f32 = lambda v: float(np.float32(v))
        if f32(m['T1']) != f32(SHIPPED['T1']): d.append(f"SMAA_ADAPTIVE_T1={f32(m['T1']):.9g}")
        if f32(m['T2']) != f32(SHIPPED['T2']): d.append(f"SMAA_ADAPTIVE_T2={f32(m['T2']):.9g}")
        if m.get('TierRule', 0) == 1:
            d.append('SMAA_ADAPTIVE_PRESET_RELATIVE=1')
            return d
        if m['S0'] != SHIPPED['S0']: d.append(f"SMAA_ADAPTIVE_STEPS0={m['S0']}")
        if m['D0'] != SHIPPED['D0']: d.append(f"SMAA_ADAPTIVE_DIAG0={m['D0']}")
        if m['S1'] != SHIPPED['S1']: d.append(f"SMAA_ADAPTIVE_STEPS1={m['S1']}")
        if m['D1'] >= 0: d.append(f"SMAA_ADAPTIVE_DIAG1={m['D1']}")
    return d


if __name__ == '__main__':
    path = Path(sys.argv[1]); count = '--count' in sys.argv
    modes = []
    for line in path.read_text().splitlines():
        if not line.strip() or line.startswith('#'):
            continue
        modes.append(parse(line))
    seen, failed = set(), []
    for m in modes:
        d = tuple(macros(m, count))
        if d in seen:
            continue
        seen.add(d)
        for entry, profile in ENTRIES:
            args = [FXC, '/nologo', '/WX', '/T', profile, '/E', entry, '/I', str(SRC), '/Fo', 'NUL']
            for x in d:
                args += ['/D', x]
            p = subprocess.run(args + [str(SRC / 'SMAAWrapper.hlsl')], capture_output=True, text=True)
            if p.returncode != 0:
                failed.append((m['name'], entry, (p.stdout + p.stderr).strip().splitlines()[-1]))
    print(f'{len(modes)} modes, {len(seen)} distinct macro sets, {len(failed)} failures')
    for f in failed[:20]:
        print('  FAIL', f)
    sys.exit(1 if failed else 0)
