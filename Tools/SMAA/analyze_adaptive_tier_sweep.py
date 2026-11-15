"""Dense tier sweep analysis (experiment/adaptive-tier-validation).

Reads -smaaAdaptiveTierSample captures (SMAA 1X; PNG, blend weights and the per-pixel
search-iteration count on every 10th frame; edges and input luma for the first mode, O-1X)
and the supersample spatial reference of the same timeline. Per mode it reports:

  cost       search-loop iterations (edge-texture fetches) per frame, from the counter target:
             deterministic, so configurations can be ranked without timing noise.
  quality    reference RGB MAE on the whole frame and on the edge band (edge pixels dilated by
             one pixel, from O-1X edges), PSNR, and the change against O-1X (Ultra, no tiers):
             share of edge pixels whose weights change, output pixels that change, and how many
             of those move towards / away from the reference.
  pareto     modes not dominated in (cost, edge-band MAE).

usage: analyze_adaptive_tier_sweep.py <sample dir (holds bistro/, minecraft/)> <reference dir>
                                      <mode list file> <out.json> [--check <diagnostic dir>]
--check compares O-1X/A-1X/A-1X-NoReduce weights and PNG with an earlier Diagnostic capture
(built without the counter) to confirm the counter does not change the result.
"""
import argparse, json, math
from pathlib import Path
import numpy as np
from PIL import Image

W, H = 1920, 1061


def one(d):
    x = [p for p in Path(d).iterdir() if p.is_dir()]
    assert len(x) == 1, (d, x)
    return x[0]


def dump(path):
    b = Path(path).read_bytes()
    assert b[:8] == b'SMAADMP1', path
    w, h, fmt, bpp = np.frombuffer(b[8:24], np.uint32)
    raw = np.frombuffer(b[24:], np.uint8)
    if fmt == 54:  # DXGI_FORMAT_R16_FLOAT
        return raw.view(np.float16).reshape(h, w).astype(np.float32)
    return raw.reshape(h, w, bpp)


def rgb(p):
    with Image.open(p) as im:
        assert im.mode == 'RGB' and im.size == (W, H), (str(p), im.mode, im.size)
        return np.asarray(im).copy()


def phase(f):
    return 'moving' if 61 <= f <= 180 else 'still'


def read_modes(path):
    modes = []
    for line in Path(path).read_text().splitlines():
        if not line.strip() or line.startswith('#'):
            continue
        n, a, t1, t2, s0, d0, s1, d1, ms, md, fmt = line.split()
        modes.append(dict(name=n, adaptive=int(a), T1=float(t1), T2=float(t2), S0=int(s0), D0=int(d0), S1=int(s1), D1=int(d1),
                          MaxSteps=int(ms), MaxDiag=int(md), EdgeFormat=int(fmt)))
    return modes


def pareto(rows, cost='cost', err='edge_band_mae'):
    front = []
    for r in rows:
        if not any((o[cost] <= r[cost] and o[err] <= r[err]) and (o[cost] < r[cost] or o[err] < r[err]) for o in rows):
            front.append(r['name'])
    return front


def scene(cap, ref, modes, check):
    frames = sorted(int(p.stem.split('_')[1]) for p in (cap / 'O-1X').glob('frame_*_edges.bin'))
    assert len(frames) == 24, frames
    names = [m['name'] for m in modes]
    for n in names:
        got = sorted(int(p.stem.split('_')[1]) for p in (cap / n).glob('frame_?????.png'))
        assert got == frames, (n, len(got))
    acc = {n: dict(cost=[], tile=[], mae=[], psnr=[], band=[], wch=0, edges=0, diff=0, closer=0, farther=0, sum_eo=0.0, sum_em=0.0, maxdiff=0,
                   cost_ph={'still': [], 'moving': []}, band_ph={'still': [], 'moving': []}) for n in names}
    checks = dict(count_zero_off_edges=0, check_frames=0, check_weight_mismatch=0, check_png_mismatch=0)
    for f in frames:
        e = dump(cap / 'O-1X' / f'frame_{f:05d}_edges.bin')[..., :2] > 0
        edge = e.any(axis=2)
        band = edge.copy()
        band[1:] |= edge[:-1]; band[:-1] |= edge[1:]; band[:, 1:] |= edge[:, :-1]; band[:, :-1] |= edge[:, 1:]
        R = rgb(ref / f'frame_{f:05d}.png').astype(np.int16)
        O = rgb(cap / 'O-1X' / f'frame_{f:05d}.png').astype(np.int16)
        wO = dump(cap / 'O-1X' / f'frame_{f:05d}_weights.bin')
        eo_full = np.abs(O - R).mean(axis=2)
        if check is not None:
            checks['check_frames'] += 1
            for n in ('O-1X', 'A-1X', 'A-1X-NoReduce'):
                if (check / n).exists() and n in names:
                    a = dump(cap / n / f'frame_{f:05d}_weights.bin'); b = dump(check / n / f'frame_{f:05d}_weights.bin')
                    checks['check_weight_mismatch'] += int((a != b).any(axis=2).sum())
                    checks['check_png_mismatch'] += int((rgb(cap / n / f'frame_{f:05d}.png') != rgb(check / n / f'frame_{f:05d}.png')).any(axis=2).sum())
        for n in names:
            a = acc[n]
            c = dump(cap / n / f'frame_{f:05d}_count.bin')
            if c.ndim == 3:  # R8_UNORM count target: the byte is the iteration count
                c = c[..., 0].astype(np.float32)
            checks['count_zero_off_edges'] += int((c[~edge] != 0).sum())
            cost = float(c.sum()); a['cost'].append(cost); a['cost_ph'][phase(f)].append(cost)
            # Warp proxy: lanes of an 8x4 tile wait for its longest search.
            t = c[:H - H % 4, :].reshape(H // 4, 4, W // 8, 8).max(axis=(1, 3))
            a['tile'].append(float(t.sum()))
            M = O if n == 'O-1X' else rgb(cap / n / f'frame_{f:05d}.png').astype(np.int16)
            d = (M - R).astype(np.float32)
            mse = float((d * d).mean())
            a['psnr'].append(99.0 if mse == 0 else 10 * math.log10(255 ** 2 / mse))
            em_full = np.abs(d).mean(axis=2)
            a['mae'].append(float(em_full.mean()))
            bm = float(em_full[band].mean()); a['band'].append(bm); a['band_ph'][phase(f)].append(bm)
            if n != 'O-1X':
                wp = cap / n / f'frame_{f:05d}_weights.bin'
                if wp.exists():  # weights are kept for the anchor modes only
                    w = dump(wp)
                    a['wch'] += int(((w != wO).any(axis=2) & edge).sum()); a['edges'] += int(edge.sum())
                diff = (M != O).any(axis=2)
                a['diff'] += int(diff.sum())
                if diff.any():
                    a['closer'] += int((em_full[diff] < eo_full[diff]).sum()); a['farther'] += int((em_full[diff] > eo_full[diff]).sum())
                    a['sum_eo'] += float(eo_full[diff].sum()); a['sum_em'] += float(em_full[diff].sum())
                    a['maxdiff'] = max(a['maxdiff'], int(np.abs(M - O)[diff].max()))
        print(cap.parent.name, 'frame', f, flush=True)
    rows = []
    for m in modes:
        n = m['name']; a = acc[n]
        r = dict(m)
        r.update(cost=float(np.mean(a['cost'])), cost_tile_max=float(np.mean(a['tile'])), cost_still=float(np.mean(a['cost_ph']['still'])), cost_moving=float(np.mean(a['cost_ph']['moving'])),
                 mae=float(np.mean(a['mae'])), psnr=float(np.mean(a['psnr'])), edge_band_mae=float(np.mean(a['band'])),
                 edge_band_mae_still=float(np.mean(a['band_ph']['still'])), edge_band_mae_moving=float(np.mean(a['band_ph']['moving'])),
                 per_frame_edge_band_mae=[round(x, 6) for x in a['band']])
        if n != 'O-1X':
            r.update(weight_changed_share=(a['wch'] / a['edges']) if a['edges'] else None, output_diff_px_per_frame=a['diff'] / len(frames),
                     diff_closer=a['closer'] / max(a['diff'], 1), diff_farther=a['farther'] / max(a['diff'], 1),
                     diff_mae_O=a['sum_eo'] / max(a['diff'], 1), diff_mae_mode=a['sum_em'] / max(a['diff'], 1), max_channel_diff=a['maxdiff'])
        rows.append(r)
    base = next(r for r in rows if r['name'] == 'O-1X')
    for r in rows:
        r['cost_rel_O'] = r['cost'] / base['cost']
        r['cost_tile_rel_O'] = r['cost_tile_max'] / base['cost_tile_max']
        r['edge_band_mae_delta_O'] = r['edge_band_mae'] - base['edge_band_mae']
        r['psnr_delta_O'] = r['psnr'] - base['psnr']
        # Paired frame test of the edge-band MAE difference against O-1X.
        d = np.array(r['per_frame_edge_band_mae']) - np.array(base['per_frame_edge_band_mae'])
        r['edge_band_mae_delta_frames_worse'] = int((d > 0).sum()); r['edge_band_mae_delta_frames_better'] = int((d < 0).sum())
    return dict(capture=str(cap), reference=str(ref), frames=frames, checks=checks, modes=rows, pareto_edge_band=pareto(rows), pareto_full=pareto(rows, err='mae'))


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('sample'); ap.add_argument('reference'); ap.add_argument('modes'); ap.add_argument('out')
    ap.add_argument('--check'); ap.add_argument('--scenes', default='bistro,minecraft')
    x = ap.parse_args()
    modes = read_modes(x.modes)
    res = {}
    for sc in x.scenes.split(','):
        if not (Path(x.sample) / sc).exists():
            continue
        chk = one(Path(x.check) / sc) if x.check and (Path(x.check) / sc).exists() else None
        res[sc] = scene(one(Path(x.sample) / sc), one(Path(x.reference) / sc) / 'SS-Reference', modes, chk)
    Path(x.out).write_text(json.dumps(res, indent=1), encoding='utf-8')
    for sc, o in res.items():
        print('==', sc, o['checks'])
        print('   pareto(edge band):', o['pareto_edge_band'])
        for r in sorted(o['modes'], key=lambda r: r['cost']):
            print(f"   {r['name']:>36} cost {r['cost_rel_O']*100:6.2f}% tile {r['cost_tile_rel_O']*100:6.2f}% band MAE {r['edge_band_mae']:.5f} ({r['edge_band_mae_delta_O']:+.5f}, worse {r['edge_band_mae_delta_frames_worse']}/24) "
                  f"PSNR {r['psnr']:.4f} ({r['psnr_delta_O']:+.4f}) out-diff {r.get('output_diff_px_per_frame', 0):.0f} px")
