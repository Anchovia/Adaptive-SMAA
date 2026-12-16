"""How evenly the Edge T2x-R (ERSP) selection fills pixel-shader warps, from the O-ERSP-SO mask captures.

The mask frames are white where ERSP would resolve (before the same-phase check) and black elsewhere
(Docs/Edge-T2xR-Selection-Mask-Figure/readme-ko.md). A pixel-shader warp runs the resolve branch when any of its
pixels takes it, so the work of the branch follows the tiles with at least one selected pixel, not the selected
pixels. The warp's pixel layout is not documented; the tile shapes below (quad, 32-pixel and 64-pixel tiles, screen
aligned, partial tiles at the borders counted with their pixels on screen) bracket it. Frame 0 (history reset)
is the ordinary output and is skipped.

For each frame and tile shape: selected pixel share, share of pixels in tiles with any selected pixel (the share of
lanes that run the branch), share of tiles fully selected, and the efficiency selected / lanes running.

usage: python analyze_selection_tile_uniformity.py --mask <O-ERSP-SO dir> [--mask ...] --out <json> [--md <markdown>]
"""
import argparse, json
from pathlib import Path
import numpy as np
from PIL import Image

TILES = [(2, 2), (8, 4), (4, 8), (16, 2), (8, 8)]
PHASES = [('still before', 0, 60), ('moving', 60, 180), ('still after', 180, 240)]


def tile_stats(mask, tw, th):
    h, w = mask.shape
    H, W = -(-h // th) * th, -(-w // tw) * tw
    pad = np.zeros((H, W), dtype=bool)
    pad[:h, :w] = mask
    on = np.zeros((H, W), dtype=bool)
    on[:h, :w] = True
    t = pad.reshape(H // th, th, W // tw, tw).sum(axis=(1, 3))
    n = on.reshape(H // th, th, W // tw, tw).sum(axis=(1, 3))
    any_ = t > 0
    return {'lanes_running': float(n[any_].sum() / n.sum()), 'tiles_full': float((t == n).sum() / t.size),
            'tiles_any': float(any_.sum() / t.size)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--mask', action='append', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--md')
    a = ap.parse_args()
    result = {}
    for m in a.mask:
        d = Path(m)
        scene = d.parent.parent.name
        frames = []
        for p in sorted(d.glob('frame_*.png')):
            x = np.asarray(Image.open(p).convert('RGB'))
            if not set(np.unique(x).tolist()) <= {0, 255}:
                assert p.stem == 'frame_00000', p   # the first frame (history reset) is the ordinary output
                continue
            mask = x[..., 0] == 255
            row = {'frame': int(p.stem.split('_')[1]), 'selected': float(mask.mean())}
            for tw, th in TILES:
                row[f'{tw}x{th}'] = tile_stats(mask, tw, th)
            frames.append(row)
        phases = {}
        for name, f0, f1 in PHASES:
            rows = [r for r in frames if f0 <= r['frame'] < f1]
            s = {'frames': len(rows), 'selected': float(np.mean([r['selected'] for r in rows]))}
            for tw, th in TILES:
                k = f'{tw}x{th}'
                lanes = float(np.mean([r[k]['lanes_running'] for r in rows]))
                s[k] = {'lanes_running': lanes, 'tiles_full': float(np.mean([r[k]['tiles_full'] for r in rows])),
                        'efficiency': s['selected'] / lanes if lanes else 0.0}
            phases[name] = s
        result[scene] = {'mask': str(d), 'frames': len(frames), 'phases': phases, 'per_frame': frames}
        print(scene, json.dumps(phases, indent=1))
    Path(a.out).write_text(json.dumps(result, indent=1) + '\n', encoding='utf-8')
    if a.md:
        lines = ['| 장면 | 구간 | 선택 화소 | ' + ' | '.join(f'{tw}×{th} 실행 lane' for tw, th in TILES) + ' |',
                 '|---|---|---:|' + '---:|' * len(TILES)]
        for scene, r in result.items():
            for name, s in r['phases'].items():
                lines.append(f'| {scene} | {name} | {s["selected"]*100:.2f}% | ' +
                             ' | '.join(f'{s[f"{tw}x{th}"]["lanes_running"]*100:.2f}%' for tw, th in TILES) + ' |')
        Path(a.md).write_text('\n'.join(lines) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
