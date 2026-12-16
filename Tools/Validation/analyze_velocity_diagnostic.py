"""Counts of the T2x-R Fast depth-velocity diagnostic (FUSED_VELOCITY 4, modes O-FRDX / A-FRDX).

The diagnostic frames carry exact 8-bit codes; the bit meanings are documented at FusedVelocityDiagnostic in
Projects/CMAA2/SMAA/FusedT2xReprojection.hlsl and named in R_BITS / G_BITS below (they changed between runs; the
labels match the shader of the same commit). Frames identical to the O-FR frame of the same index are ordinary
T2x-R Fast frames (camera still, first frame).

usage: python analyze_velocity_diagnostic.py --capture <dir> [--diag O-FRDX] [--fr O-FR] [--out json]
"""
import argparse, hashlib, json
from pathlib import Path
import numpy as np
from PIL import Image

# Labels of the bits of the current FusedVelocityDiagnostic.
R_BITS = ['velocity5', 'velocity5_nearest_even', 'velocity_from_this_pass_texcoord']
G_BITS = ['filter_model', 'filter_earlier_model']


def load(p):
    return np.asarray(Image.open(p).convert('RGB')).astype(np.int32)


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--capture', required=True)
    ap.add_argument('--diag', default='O-FRDX')
    ap.add_argument('--fr', default='O-FR')
    ap.add_argument('--out')
    a = ap.parse_args()
    c = Path(a.capture)
    rows, ordinary = [], 0
    for p in sorted((c / a.diag).glob('frame_*.png')):
        if digest(p) == digest(c / a.fr / p.name):
            ordinary += 1
            continue
        x = load(p)
        r, g, b = x[..., 0], x[..., 1], x[..., 2]
        blended = (b & 1) != 0
        row = {'frame': int(p.stem.split('_')[1]), 'pixels': int(r.size), 'blended': int(blended.sum())}
        for k, name in enumerate(R_BITS):
            row[f'pixel_{name}_differs'] = int((((r >> k) & 1) != 0).sum())
        row['pixel_velocity5_distance_max'] = int((r >> 4).max())
        for k, name in enumerate(G_BITS):
            row[f'blended_{name}_differs'] = int((((g >> k) & 1) != 0).sum())
        row['unblended_sampler_vs_texel'] = int(((b & 2) != 0).sum())
        row['sanity'] = int(((b & 4) != 0).sum())
        row['alpha_variant5_differs_unblended'] = int((((b & 8) != 0) & ~blended).sum())
        row['alpha_variant5_differs_blended'] = int((((b & 8) != 0) & blended).sum())
        row['alpha_filter_model_on_texture_differs'] = int((((b & 16) != 0) & blended).sum())
        rows.append(row)
    total = {}
    for row in rows:
        for k, v in row.items():
            if k != 'frame':
                total[k] = total.get(k, 0) + v
    result = {'capture': str(c), 'diagnostic_frames': len(rows), 'ordinary_frames': ordinary, 'total': total, 'frames': rows}
    print(json.dumps({k: v for k, v in result.items() if k != 'frames'}, indent=1))
    if a.out:
        Path(a.out).write_text(json.dumps(result, indent=1) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
