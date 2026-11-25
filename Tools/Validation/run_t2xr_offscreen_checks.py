"""Runs the remaining captures for the T2x-R + off-screen history checks in order, one clean CMAA2 process each.

Each capture goes through run_improved_smaa_validation.ps1 (no CMAA2 process, GPU P8, no user input for 60 s before it
starts; while any of them fails, including another CMAA2 being open, it waits, up to --wait minutes). After each capture the results are verified and frames that are
byte-identical to existing references are removed with a hash manifest, because D: has little free space.
  1. b616dbc timeline reference, Minecraft (validation/improved-smaa-demo-offscreen-history build): keep AT-*.
  2. Combined build timeline, Bistro and Minecraft (this branch): verify_t2xr_offscreen.py, then remove SMAA 1X and
     Temporal Off (identical to c29).
  3. Combined build with the translation harness (validation/improved-smaa-demo-t2x-r-offscreen-translation): the seven
     c33 paths with Off and On; compare_runs_identical.py against c33, then remove the frames that matched.
Stops at the first failure. Progress goes to --log.

usage: python run_t2xr_offscreen_checks.py --log <file> [--wait 480]
"""
import argparse, glob, json, shutil, subprocess, sys, time
from pathlib import Path

ROOT = Path(r'C:\Users\USER\Desktop\research\tmp\worktrees')
V1 = ROOT / 'improved-smaa-demo-t2x-r-offscreen-validation'
V2 = ROOT / 'improved-smaa-demo-t2x-r-offscreen-translation'
REF = ROOT / 'improved-smaa-demo-offscreen-history-validation'
D = Path('D:/SMAAResearchCaptures')
DOC1 = V1 / 'Docs/Improved-SMAA-Demo-T2x-R-Offscreen-Validation'
DOC2 = V2 / 'Docs/Improved-SMAA-Demo-T2x-R-Offscreen-Translation'
SCENES = {'bistro': dict(c28='c28/ac/capture/bistro/20261120_210101', s29='c29/acm-1x/spatial/bistro/20261120_234822',
                         t29='c29/acm/capture/bistro/20261120_234106', c30='c30/cap-b/capture/bistro/20261124_162100',
                         c34='c34/cap-b/capture/bistro/20261125_182416', ref='c35/ref-b616-b'),
          'minecraft': dict(c28='c28/ac/capture/minecraft/20261120_210421', s29='c29/acm-1x/spatial/minecraft/20261120_235212',
                            t29='c29/acm/capture/minecraft/20261120_234452', c30='c30/cap-m/capture/minecraft/20261124_162635',
                            c34='c34/cap-m/capture/minecraft/20261125_183943', ref='c35/ref-b616-m')}
PATHS = [('fix-m-v', 'minecraft', 'v', '2.0', 'dt-m'), ('fix-m35-v', 'minecraft', 'v', '3.5', 'dt-m'), ('fix-m35-h', 'minecraft', 'h', '3.5', 'dt-m'),
         ('fix-m-h', 'minecraft', 'h', '2.0', 'dt-m'), ('fix-m35-y', 'minecraft', 'y', '3.5', 'dt-m'), ('fix-b-h', 'bistro', 'h', '2.0', 'dt-b'),
         ('fix-b-v', 'bistro', 'v', '2.0', 'dt-b')]
LOG = None


def log(msg):
    line = time.strftime('%Y-%m-%d %H:%M:%S ') + msg
    print(line, flush=True)
    with open(LOG, 'a', encoding='utf-8') as f:
        f.write(line + '\n')


def run(cmd, cwd=None):
    log('run: ' + ' '.join(str(c) for c in cmd))
    r = subprocess.run([str(c) for c in cmd], cwd=cwd, capture_output=True, text=True, encoding='utf-8', errors='replace')
    tail = (r.stdout + r.stderr).strip().splitlines()[-6:]
    for t in tail:
        log('   ' + t)
    if r.returncode != 0:
        log(f'FAILED ({r.returncode})')
        sys.exit(1)


def capture(worktree, args):
    run(['pwsh', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', worktree / 'Tools/Validation/run_improved_smaa_validation.ps1'] + args, cwd=worktree)


def root_of(label, scene):
    return Path(glob.glob(str(D / label / 'capture' / scene / '*'))[0])


def main():
    global LOG
    ap = argparse.ArgumentParser()
    ap.add_argument('--log', required=True)
    ap.add_argument('--wait', default='480')
    a = ap.parse_args()
    LOG = a.log
    py = sys.executable
    prune = V1 / 'Tools/Validation/prune_identical_modes.py'
    o_off = 'O-1X,O-High,O-Medium,O-Low,ATOff-Ultra,ATOff-High,ATOff-Medium,ATOff-Low'
    m = SCENES['minecraft']
    # 1. b616dbc timeline reference for Minecraft
    if not (D / 'c35/ref-b616-m/run.json').is_file():
        # This branch's runner (waits while any CMAA2 is open) drives the b616dbc build in its own worktree, which stays untouched.
        capture(V1, ['-Mode', 'Capture', '-Root', str(REF), '-Scene', 'minecraft', '-Label', 'ref-b616-m', '-OutputRoot', str(D / 'c35'), '-WaitForIdleMinutes', a.wait])
    r = root_of('c35/ref-b616-m', 'minecraft')
    if not (DOC1 / 'pruned-c35-minecraft.json').is_file():
      run([py, prune, '--capture', r, '--c29-spatial', D / m['s29'], '--c29-temporal', D / m['t29'], '--c30', D / m['c30'], '--modes', o_off,
         '--manifest', DOC1 / 'pruned-c35-minecraft.json'])
    for extra in ('AT-Toggle', 'AT-Reset150'):
        shutil.rmtree(r / extra, ignore_errors=True)
    # 2. combined build timeline
    for scene, label in (('bistro', 'cap-b'), ('minecraft', 'cap-m')):
        s = SCENES[scene]
        if not (D / 'c36' / label / 'run.json').is_file():
            capture(V1, ['-Mode', 'Capture', '-Scene', scene, '-Label', label, '-OutputRoot', str(D / 'c36'), '-WaitForIdleMinutes', a.wait])
        cap = root_of(f'c36/{label}', scene)
        out = DOC1 / f'verify-{scene}.json'
        run([py, V1 / 'Tools/Validation/verify_t2xr_offscreen.py', '--capture', cap, '--t2xr', D / s['c34'], '--b616', root_of(s['ref'], scene),
             '--c28', D / s['c28'], '--c29-spatial', D / s['s29'], '--c30', D / s['c30'], '--out', out])
        if not json.loads(out.read_text(encoding='utf-8'))['required_checks_pass']:
            log(f'required checks failed for {scene}')
            sys.exit(1)
        if not (DOC1 / f'pruned-c36-{scene}.json').is_file():
          run([py, prune, '--capture', cap, '--c29-spatial', D / s['s29'], '--c29-temporal', D / s['t29'], '--c30', D / s['c30'], '--modes', o_off,
             '--manifest', DOC1 / f'pruned-c36-{scene}.json'])
    # 3. the seven c33 translation paths with the combined build
    DOC2.mkdir(parents=True, exist_ok=True)
    for label, scene, direction, start, dt in PATHS:
        new_label = label.replace('fix-', 'comb-')
        if not (D / 'c36' / new_label / 'run.json').is_file():
            capture(V2, ['-Mode', 'Translation', '-OnOff', '-OutputRoot', str(D / 'c36'), '-Scene', scene, '-Direction', direction, '-StartTime', start,
                         '-DtCsv', str(D / 'c32' / dt / 'dt.csv'), '-Label', new_label, '-TimeoutSeconds', '1800', '-WaitForIdleMinutes', a.wait])
        new = Path(glob.glob(str(D / 'c36' / new_label / 'translation' / '*' / '*'))[0])
        ref = Path(glob.glob(str(D / 'c33' / label / 'translation' / '*' / '*'))[0])
        out = DOC2 / f'compare-{new_label}.json'
        run([py, V2 / 'Tools/Validation/compare_runs_identical.py', '--new', new, '--reference', ref, '--out', out])
        if not json.loads(out.read_text(encoding='utf-8'))['pass']:
            log(f'{new_label} differs from {label}')
            sys.exit(1)
        for cond in ('fixed60', 'fixed300', 'fixedmean', 'recorded'):
            shutil.rmtree(new / cond, ignore_errors=True)
        log(f'{new_label}: identical to {label}; frames removed')
    log('all done')


if __name__ == '__main__':
    main()
