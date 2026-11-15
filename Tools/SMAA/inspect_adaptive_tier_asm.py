"""Static DXBC structure of the blending-weight shader for each mode of a tier list.

usage: inspect_adaptive_tier_asm.py <mode list file> [--dump <dir>]

Compiles DX10_SMAABlendingWeightCalculationPS (ps_4_1) with the application's flags
(/Ges /Zi /O3, warnings as errors) and the same macros as check_adaptive_tier_modes.py, then
counts instructions, loops, texture fetches and temp registers in the disassembly. The point is
to see whether the search loops stay dynamic or are unrolled for a given configuration; it says
nothing about run time by itself.
"""
import re, subprocess, sys, tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_adaptive_tier_modes import FXC, SRC, macros  # noqa: E402


def stats(asm):
    body = [l.strip() for l in asm.splitlines() if l.strip() and not l.strip().startswith('//')]
    ops = [l.split()[0] for l in body if not l.startswith('dcl_') and l.split()[0] not in ('ps_4_1', 'vs_4_0')]
    temps = re.search(r'dcl_temps (\d+)', asm)
    m = re.search(r'// Approximately (\d+) instruction slots used', asm)
    return dict(slots=int(m.group(1)) if m else len(ops), ops=len(ops), temps=int(temps.group(1)) if temps else 0,
                loops=sum(o == 'loop' for o in ops), breaks=sum(o.startswith('break') for o in ops),
                fetches=sum(o.startswith(('sample', 'ld', 'gather')) for o in ops), ifs=sum(o.startswith('if') for o in ops))


if __name__ == '__main__':
    path = Path(sys.argv[1]); dump = Path(sys.argv[sys.argv.index('--dump') + 1]) if '--dump' in sys.argv else None
    print(f"{'mode':>32} {'slots':>6} {'ops':>5} {'temps':>5} {'loops':>5} {'breaks':>6} {'fetch':>5} {'ifs':>4}")
    for line in path.read_text().splitlines():
        if not line.strip() or line.startswith('#'):
            continue
        n, a, t1, t2, s0, d0, s1, d1, ms, md, fmt = line.split()
        m = dict(name=n, adaptive=int(a), T1=float(t1), T2=float(t2), S0=int(s0), D0=int(d0), S1=int(s1), D1=int(d1), MaxSteps=int(ms), MaxDiag=int(md))
        with tempfile.TemporaryDirectory() as td:
            out = Path(td) / 'w.asm'
            args = [FXC, '/nologo', '/WX', '/Ges', '/Zi', '/O3', '/T', 'ps_4_1', '/E', 'DX10_SMAABlendingWeightCalculationPS', '/I', str(SRC), '/Fc', str(out), '/Fo', 'NUL']
            for x in macros(m, False):
                args += ['/D', x]
            p = subprocess.run(args + [str(SRC / 'SMAAWrapper.hlsl')], capture_output=True, text=True)
            if p.returncode != 0:
                print(n, 'FAIL', (p.stdout + p.stderr).strip().splitlines()[-1]); continue
            asm = out.read_text(errors='replace')
        if dump:
            dump.mkdir(parents=True, exist_ok=True); (dump / f'{n}.asm').write_text(asm)
        s = stats(asm)
        print(f"{n:>32} {s['slots']:6d} {s['ops']:5d} {s['temps']:5d} {s['loops']:5d} {s['breaks']:6d} {s['fetches']:5d} {s['ifs']:4d}")
