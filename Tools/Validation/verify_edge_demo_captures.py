"""Compares the captures of the Edge T2x-R demo baseline (validation/final-smaa-demo-edge-t2xr) with the reference captures.

For every PASS run under --root (run.json of run_edge_demo_validation.ps1) it compares each mode's 240 PNGs with:
  - SMAA 1X and SMAA Adaptive at four presets, and S2x: the validated captures of the previous baseline d5b6396 (c39);
  - SMAA Adaptive + Temporal (AT-Ultra): A-ERSP-OV of experiment/edge-t2xr-object-velocity (c45) and, on the camera
    paths, A-ERSP of experiment/edge-t2xr-selection-cost (c48).
Byte-identical PNGs count as identical; for the others it reports the decoded RGB difference (as compare_capture_modes.py).

usage: python verify_edge_demo_captures.py --root D:/SMAAResearchCaptures/c49 --head 32d79cf --out <json>
"""
import argparse, hashlib, json
from pathlib import Path
import numpy as np
from PIL import Image

D = Path('D:/SMAAResearchCaptures')
PRESET_MODES = ['O-1X', 'O-High', 'O-Medium', 'O-Low', 'A-1X', 'A-High', 'A-Medium', 'A-Low']
S2X_MODES = ['O-S2X', 'O-S2X-High', 'O-S2X-Medium', 'O-S2X-Low']
REFERENCES = {
    ('Capture', 'bistro'): [(D / 'c39/cap-b/capture/bistro/20261213_045938', [(m, m) for m in PRESET_MODES]),
                            (D / 'c45/ov-bistro-try1/capture/bistro/20261213_230205', [('AT-Ultra', 'A-ERSP-OV')]),
                            (D / 'c48/sc-bistro-try1/capture/bistro/20261214_020502', [('AT-Ultra', 'A-ERSP')])],
    ('Capture', 'minecraft'): [(D / 'c39/cap-m2/capture/minecraft/20261213_051955', [(m, m) for m in PRESET_MODES]),
                               (D / 'c45/ov-minecraft-try1/capture/minecraft/20261213_230755', [('AT-Ultra', 'A-ERSP-OV')]),
                               (D / 'c48/sc-minecraft-try2/capture/minecraft/20261214_021252', [('AT-Ultra', 'A-ERSP')])],
    ('Capture', 'bistro-object'): [(D / 'c45/ov-bistro-object-try1/capture/bistro-object/20261213_225743', [('AT-Ultra', 'A-ERSP-OV')])],
    ('Capture', 'bistro-object-cam'): [(D / 'c45/ov-bistro-object-cam-try1/capture/bistro-object-cam/20261213_225318', [('AT-Ultra', 'A-ERSP-OV')])],
    ('S2x', 'minecraft'): [(D / 'c39/s2x-m/s2x/minecraft/20261213_054220', [(m, m) for m in S2X_MODES])],
}


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def compare(new_dir, ref_dir):
    fa = sorted(new_dir.glob('frame_*.png'))
    fb = sorted(ref_dir.glob('frame_*.png'))
    if [p.name for p in fa] != [p.name for p in fb] or not fa:
        return {'error': f'frame lists differ: {len(fa)} vs {len(fb)}'}
    same, rows = 0, []
    for pa, pb in zip(fa, fb):
        if digest(pa) == digest(pb):
            same += 1
            continue
        x = np.asarray(Image.open(pa).convert('RGB')).astype(np.int16)
        y = np.asarray(Image.open(pb).convert('RGB')).astype(np.int16)
        d = np.abs(x - y).max(axis=2)
        rows.append({'frame': int(pa.stem.split('_')[1]), 'pixels': int((d > 0).sum()), 'max': int(d.max())})
    r = {'frames': len(fa), 'identical': same, 'different': len(rows)}
    if rows:
        r['max'] = max(q['max'] for q in rows)
        r['frames_differing'] = [q['frame'] for q in rows][:20]
        r['worst'] = sorted(rows, key=lambda q: -q['pixels'])[:5]
    return r


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--root', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--head', required=True, help='git head of the harness runs to compare (other runs under --root are skipped)')
    a = ap.parse_args()
    result, all_same = {}, True
    for run in sorted(Path(a.root).glob('*/run.json')):
        info = json.loads(run.read_text(encoding='utf-8-sig'))
        if info['result'] != 'PASS' or not info['git_head'].startswith(a.head):
            continue
        key = (info['mode'], info['scene'])
        new_root = Path(info['capture_root'])
        for ref_root, pairs in REFERENCES.get(key, []):
            for mode, ref_mode in pairs:
                r = compare(new_root / mode, ref_root / ref_mode)
                r.update({'new': str(new_root / mode), 'reference': str(ref_root / ref_mode)})
                name = f'{info["label"]}: {mode} = {ref_root.parts[2]}/{ref_mode}'
                result[name] = r
                all_same &= r.get('identical') == r.get('frames') == 240
                print(name, {k: v for k, v in r.items() if k not in ('worst', 'new', 'reference')})
    Path(a.out).write_text(json.dumps({'all_identical': all_same, 'comparisons': result}, indent=1) + '\n', encoding='utf-8')
    print('all identical:', all_same, 'comparisons:', len(result))


if __name__ == '__main__':
    main()
