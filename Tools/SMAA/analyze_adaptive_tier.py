"""Adaptive tier validation analysis (experiment/adaptive-tier-validation).

Reads a -smaaAdaptiveTierDiagnostic capture (SMAA 1X, Original and Adaptive) and the
supersample spatial reference of the same 240-frame timeline, and reports per scene:

  checks      GPU edges identical across modes; O-1X weights == A-1X-NoReduce weights; RGBA8
              and RG8 variants give the same output; a float32 mirror of SMAA luma-raw edge
              detection reproduces the GPU edges and tiers from the dumped input luma.
  tiers       share of edge pixels per tier and the finalDelta histogram of edge pixels.
  weights     edge pixels whose blend weights change between O-1X and A-1X, per tier.
  runs        edge run length along the edge direction (SMAA stopping rule approximated:
              the edge continues while the next pixel has the same edge and no crossing edge),
              per tier, against the search reach of each tier.
  reference   output pixels that differ between O-1X and A-1X, attributed to the tier of the
              changed weights that feed them, and their error against the reference.

usage: analyze_adaptive_tier.py <diagnostic capture dir (holds bistro/, minecraft/)>
                                <reference dir (holds bistro/, minecraft/)> <out.json>
"""
import json, math, sys
from pathlib import Path
import numpy as np
from PIL import Image

W, H = 1920, 1061
TIER_NAMES = ('tier0', 'tier1', 'tier2')
REACH = {'tier0': 4, 'tier1': 8, 'tier2': 32}  # shipped orthogonal search steps (2 px each)


def one(d):
    x = [p for p in Path(d).iterdir() if p.is_dir()]
    assert len(x) == 1, (d, x)
    return x[0]


def dump(path):
    b = Path(path).read_bytes()
    assert b[:8] == b'SMAADMP1', path
    w, h, fmt, bpp = np.frombuffer(b[8:24], np.uint32)
    a = np.frombuffer(b[24:], np.uint8).reshape(h, w, bpp)
    assert (w, h) == (W, H), (path, w, h)
    return a, int(fmt)


def rgb(p):
    with Image.open(p) as im:
        assert im.mode == 'RGB' and im.size == (W, H), (str(p), im.mode, im.size)
        return np.asarray(im).copy()


def phase(f):
    return 'moving' if 61 <= f <= 180 else 'still'


def mirror_edges(luma_u8, t1=0.1, t2=1.0 / 3.0):
    """float32 mirror of SMAALumaRawEdgeDetectionPS (Ultra, no predication) + tier encoding."""
    L = luma_u8.astype(np.float32) / np.float32(255.0)
    P = np.pad(L, 2, mode='edge')
    c = lambda dy, dx: P[2 + dy:2 + dy + H, 2 + dx:2 + dx + W]
    l, t, r, b, ll, tt = c(0, -1), c(-1, 0), c(0, 1), c(1, 0), c(0, -2), c(-2, 0)
    thr = np.float32(0.05)
    dl, dt = np.abs(L - l), np.abs(L - t)
    e_x = (dl >= thr).astype(np.float32); e_y = (dt >= thr).astype(np.float32)
    written = (e_x + e_y) != 0
    md_x = np.maximum(dl, np.abs(L - r)); md_y = np.maximum(dt, np.abs(L - b))
    md_x = np.maximum(md_x, np.abs(l - ll)); md_y = np.maximum(md_y, np.abs(t - tt))
    fd = np.maximum(md_x, md_y)
    two = np.float32(2.0)
    e_x *= (fd <= two * dl); e_y *= (fd <= two * dt)
    tier = np.where(fd < np.float32(t1), 0, np.where(fd < np.float32(t2), 1, 2))
    return e_x > 0, e_y > 0, written, fd, tier


def runs_along_rows(edge, cross_a, cross_b):
    """For each pixel: number of consecutive pixels to the left and to the right that carry the
    same edge and no crossing edge (cross_a/cross_b: crossing-edge masks in the two rows)."""
    cont = edge & ~cross_a & ~cross_b
    left = np.zeros(edge.shape, np.int32); right = np.zeros(edge.shape, np.int32)
    n = edge.shape[1]
    for x in range(1, n):
        left[:, x] = np.where(cont[:, x - 1], left[:, x - 1] + 1, 0)
    for x in range(n - 2, -1, -1):
        right[:, x] = np.where(cont[:, x + 1], right[:, x + 1] + 1, 0)
    return left, right


def scene_report(cap, ref):
    modes = sorted(p.name for p in cap.iterdir() if p.is_dir())
    frames = sorted(int(p.stem.split('_')[1]) for p in (cap / 'A-1X').glob('frame_*_edges.bin'))
    pngs = {m: len(list((cap / m).glob('frame_?????.png'))) for m in modes}
    assert all(n == 240 for n in pngs.values()), pngs
    out = dict(capture=str(cap), reference=str(ref), modes=modes, dumped_frames=frames, checks={}, per_phase={})
    acc = {ph: dict(edge_px=np.zeros(3), changed_px=np.zeros(3), fd_hist=np.zeros(256),
                    run_hist={t: np.zeros(65) for t in TIER_NAMES}, run_changed={t: np.zeros(65) for t in TIER_NAMES},
                    attributed={t: dict(px=0, sum_abs_ref_O=0.0, sum_abs_ref_A=0.0, closer=0, farther=0, sum_abs_AO=0.0, max_abs_AO=0) for t in TIER_NAMES + ('unattributed',)},
                    frames=0) for ph in ('still', 'moving', 'all')}
    chk = dict(edges_identical=0, noreduce_weights_equal_O=0, mirror_edge_mismatch_px=0, mirror_tier_mismatch_px=0,
               tier2_weight_changes=0, formats={})
    for m in modes:
        _, fmt = dump(cap / m / f'frame_{frames[0]:05d}_edges.bin')
        chk['formats'][m] = fmt
    for f in frames:
        e = {m: dump(cap / m / f'frame_{f:05d}_edges.bin')[0] for m in modes}
        w = {m: dump(cap / m / f'frame_{f:05d}_weights.bin')[0] for m in modes}
        meta = dump(cap / 'A-1X' / f'frame_{f:05d}_meta.bin')[0][..., 0]
        luma = dump(cap / 'A-1X' / f'frame_{f:05d}_luma.bin')[0][..., 0]
        rg = {m: e[m][..., :2] for m in modes}
        chk['edges_identical'] += int(all((rg[m] == rg['O-1X']).all() for m in modes))
        if 'A-1X-NoReduce' in w:
            chk['noreduce_weights_equal_O'] += int((w['A-1X-NoReduce'] == w['O-1X']).all())
        ex, ey, written, fd, tier_m = mirror_edges(luma)
        gx, gy = rg['A-1X'][..., 0] > 0, rg['A-1X'][..., 1] > 0
        chk['mirror_edge_mismatch_px'] += int((ex != gx).sum() + (ey != gy).sum())
        gpu_tier = np.where(meta < 64, 0, np.where(meta < 192, 1, 2))
        edge = gx | gy
        chk['mirror_tier_mismatch_px'] += int((edge & (gpu_tier != tier_m)).sum())
        changed = (w['A-1X'] != w['O-1X']).any(axis=2)
        chk['tier2_weight_changes'] += int((changed & (gpu_tier == 2)).sum())
        # Run length along the edge: north edges run horizontally (crossings: west edges in this
        # row and the row above), west edges run vertically (crossings: north edges here and left).
        north, west = gy, gx
        west_up = np.vstack([np.zeros((1, W), bool), west[:-1]])
        lh, rh = runs_along_rows(north, west, west_up)
        north_left = np.hstack([np.zeros((H, 1), bool), north[:, :-1]])
        lv, rv = runs_along_rows(west.T, north.T, north_left.T)
        reach_h = np.maximum(lh, rh); reach_v = np.maximum(lv.T, rv.T)
        run = np.where(north & west, np.maximum(reach_h, reach_v), np.where(north, reach_h, reach_v))
        # Output pixels that differ, attributed to changed weights at p, right(p), down(p).
        A = rgb(cap / 'A-1X' / f'frame_{f:05d}.png').astype(np.int16)
        O = rgb(cap / 'O-1X' / f'frame_{f:05d}.png').astype(np.int16)
        R = rgb(ref / f'frame_{f:05d}.png').astype(np.int16)
        diff = (A != O).any(axis=2)
        big = np.int32(9)
        ct = np.where(changed, gpu_tier, big)
        right = np.hstack([ct[:, 1:], np.full((H, 1), big)]); down = np.vstack([ct[1:], np.full((1, W), big)])
        src = np.minimum(np.minimum(ct, right), down)
        for ph in (phase(f), 'all'):
            a = acc[ph]; a['frames'] += 1
            for t in range(3):
                sel = edge & (gpu_tier == t)
                a['edge_px'][t] += sel.sum(); a['changed_px'][t] += (sel & changed).sum()
                rr = np.minimum(run[sel], 64)
                a['run_hist'][TIER_NAMES[t]] += np.bincount(rr, minlength=65)
                a['run_changed'][TIER_NAMES[t]] += np.bincount(np.minimum(run[sel & changed], 64), minlength=65)
            fdq = np.clip(np.rint(fd[edge] * 255).astype(np.int32), 0, 255)
            a['fd_hist'] += np.bincount(fdq, minlength=256)
            for t, name in enumerate(TIER_NAMES + ('unattributed',)):
                sel = diff & ((src == t) if t < 3 else (src == big))
                if not sel.any():
                    continue
                eo = np.abs(O[sel] - R[sel]).mean(axis=1); ea = np.abs(A[sel] - R[sel]).mean(axis=1)
                d = a['attributed'][name]
                d['px'] += int(sel.sum()); d['sum_abs_ref_O'] += float(eo.sum()); d['sum_abs_ref_A'] += float(ea.sum())
                d['closer'] += int((ea < eo).sum()); d['farther'] += int((ea > eo).sum())
                ao = np.abs(A[sel] - O[sel]).max(axis=1)
                d['sum_abs_AO'] += float(ao.sum()); d['max_abs_AO'] = max(d['max_abs_AO'], int(ao.max()))
        print(cap.parent.name, 'frame', f, 'edges', int(edge.sum()), 'changed', int((edge & changed).sum()), flush=True)
    chk['dumped_frames'] = len(frames)
    out['checks'] = chk
    for ph, a in acc.items():
        o = dict(frames=a['frames'])
        tot = a['edge_px'].sum()
        o['edge_pixels_per_frame'] = float(tot / a['frames'])
        o['tier_share'] = {TIER_NAMES[t]: float(a['edge_px'][t] / tot) for t in range(3)}
        o['weight_changed_share_of_tier'] = {TIER_NAMES[t]: float(a['changed_px'][t] / max(a['edge_px'][t], 1)) for t in range(3)}
        o['weight_changed_share_of_all_edges'] = float(a['changed_px'].sum() / tot)
        o['fd_hist_255'] = [int(x) for x in a['fd_hist']]
        o['runs'] = {}
        for name in TIER_NAMES:
            h = a['run_hist'][name]; hc = a['run_changed'][name]; n = h.sum()
            cdf = np.cumsum(h) / max(n, 1)
            o['runs'][name] = dict(pixels=int(n), hist=[int(x) for x in h], changed_hist=[int(x) for x in hc],
                                   share_run_le={str(k): float(cdf[k]) for k in (2, 4, 8, 16, 32, 64) if k < 65},
                                   share_run_gt_2steps=float(h[2 * REACH[name] + 1:].sum() / max(n, 1)))
        o['reference'] = {}
        for name, d in a['attributed'].items():
            if d['px'] == 0:
                o['reference'][name] = dict(px=0); continue
            o['reference'][name] = dict(px_per_frame=d['px'] / a['frames'], mae_O=d['sum_abs_ref_O'] / d['px'], mae_A=d['sum_abs_ref_A'] / d['px'],
                                        A_closer=d['closer'] / d['px'], A_farther=d['farther'] / d['px'],
                                        mean_max_channel_AO=d['sum_abs_AO'] / d['px'], max_channel_AO=d['max_abs_AO'])
        out['per_phase'][ph] = o
    # Whole-frame reference error over all 240 frames for every mode.
    full = {}
    for m in modes:
        per = {'still': [], 'moving': []}
        for f in range(240):
            a = rgb(cap / m / f'frame_{f:05d}.png').astype(np.float32); r = rgb(ref / f'frame_{f:05d}.png').astype(np.float32)
            d = a - r; mse = float((d * d).mean())
            per[phase(f)].append((float(np.abs(d).mean()), 99.0 if mse == 0 else 10 * math.log10(255 ** 2 / mse)))
        full[m] = {ph: dict(mae=float(np.mean([x[0] for x in v])), psnr=float(np.mean([x[1] for x in v]))) for ph, v in per.items()}
    out['full_frame'] = full
    # Every Adaptive mode against O-1X on the dumped frames: edge pixels whose weights change,
    # output pixels that change, and whether they move towards or away from the reference.
    vs = {}
    for m in modes:
        if m == 'O-1X' or not m.startswith('A-'):
            continue
        s = dict(edge_px=0, changed_px=0, diff_px=0, closer=0, farther=0, sum_eo=0.0, sum_ea=0.0, frames=0)
        for f in frames:
            eO = dump(cap / 'O-1X' / f'frame_{f:05d}_edges.bin')[0][..., :2]
            wO = dump(cap / 'O-1X' / f'frame_{f:05d}_weights.bin')[0]; wM = dump(cap / m / f'frame_{f:05d}_weights.bin')[0]
            edge = (eO > 0).any(axis=2); ch = (wO != wM).any(axis=2)
            O = rgb(cap / 'O-1X' / f'frame_{f:05d}.png').astype(np.int16); M = rgb(cap / m / f'frame_{f:05d}.png').astype(np.int16)
            R = rgb(ref / f'frame_{f:05d}.png').astype(np.int16)
            d = (O != M).any(axis=2)
            eo = np.abs(O[d] - R[d]).mean(axis=1); ea = np.abs(M[d] - R[d]).mean(axis=1)
            s['edge_px'] += int(edge.sum()); s['changed_px'] += int((edge & ch).sum()); s['diff_px'] += int(d.sum())
            s['closer'] += int((ea < eo).sum()); s['farther'] += int((ea > eo).sum())
            s['sum_eo'] += float(eo.sum()); s['sum_ea'] += float(ea.sum()); s['frames'] += 1
        vs[m] = dict(weight_changed_share_of_edges=s['changed_px'] / max(s['edge_px'], 1), output_diff_px_per_frame=s['diff_px'] / s['frames'],
                     diff_mae_O=s['sum_eo'] / max(s['diff_px'], 1), diff_mae_mode=s['sum_ea'] / max(s['diff_px'], 1),
                     closer=s['closer'] / max(s['diff_px'], 1), farther=s['farther'] / max(s['diff_px'], 1))
    out['vs_O1X_dumped_frames'] = vs
    # Output identity between modes that must match.
    same = {}
    for a, b in (('O-1X', 'O-1X-RGBA8'), ('O-1X', 'O-1X-RG8'), ('A-1X', 'A-1X-RGBA8'), ('O-1X', 'A-1X-NoReduce')):
        if a in modes and b in modes:
            same[f'{a} == {b}'] = sum(int((rgb(cap / a / f'frame_{f:05d}.png') == rgb(cap / b / f'frame_{f:05d}.png')).all()) for f in range(240))
    out['identical_frames_of_240'] = same
    return out


if __name__ == '__main__':
    cap_root, ref_root, out_path = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
    scenes = sys.argv[4].split(',') if len(sys.argv) > 4 else ('bistro', 'minecraft')
    res = {}
    for scene in scenes:
        if not (cap_root / scene).exists():
            continue
        res[scene] = scene_report(one(cap_root / scene), one(ref_root / scene) / 'SS-Reference')
    out_path.write_text(json.dumps(res, indent=1), encoding='utf-8')
    for scene, o in res.items():
        print('==', scene, json.dumps(o['checks']))
        print('   identical', o['identical_frames_of_240'])
        for ph in ('still', 'moving', 'all'):
            p = o['per_phase'][ph]
            print(f"   [{ph}] edges/frame {p['edge_pixels_per_frame']:.0f} share", {k: round(v, 4) for k, v in p['tier_share'].items()},
                  'changed', {k: round(v, 4) for k, v in p['weight_changed_share_of_tier'].items()},
                  'run>2*steps', {k: round(v['share_run_gt_2steps'], 4) for k, v in p['runs'].items()})
            for k, v in p['reference'].items():
                if v.get('px_per_frame'):
                    print(f"      ref {k}: px/frame {v['px_per_frame']:.1f} MAE O {v['mae_O']:.3f} A {v['mae_A']:.3f} closer {v['A_closer']:.3f} farther {v['A_farther']:.3f} maxAO {v['max_channel_AO']}")
        for m, v in o['full_frame'].items():
            x = o['vs_O1X_dumped_frames'].get(m)
            extra = '' if x is None else (f" | vs O-1X: weights changed {x['weight_changed_share_of_edges']:.4f} of edges, "
                                          f"out diff {x['output_diff_px_per_frame']:.0f} px/frame, MAE O {x['diff_mae_O']:.3f} -> {x['diff_mae_mode']:.3f}, "
                                          f"closer {x['closer']:.3f} farther {x['farther']:.3f}")
            print(f"   {m:>14}: still PSNR {v['still']['psnr']:.4f} MAE {v['still']['mae']:.4f} | moving PSNR {v['moving']['psnr']:.4f} MAE {v['moving']['mae']:.4f}{extra}")
