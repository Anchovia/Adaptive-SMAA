"""Tier shares per SMAA preset (experiment/adaptive-tier-validation).

The Adaptive tier of an edge pixel is set from finalDelta, the largest of six luma differences
around it, with the boundaries T1 0.1 and T2 1/3. An edge pixel always has finalDelta >= the
preset edge threshold (one of its left/top differences passed the threshold), so with a
threshold >= T1 (High and Medium 0.1, Low 0.15) the lowest tier is empty.

This tool measures that on real frames: a float32 mirror of SMAALumaRawEdgeDetectionPS with
each preset threshold runs on the input luma dumped by a Diagnostic or Sample capture, and
reports per preset the edge pixels per frame and the share in each tier. The mirror is checked
against GPU results of the same frames: the Ultra edges against the dumped O-1X edges, and every
preset's edge mask against the pixels with a non-zero search count in a Sample capture (every
edge pixel runs at least one search iteration, non-edge pixels none).

usage: analyze_adaptive_tier_preset_shares.py --luma <dir with frame_*_luma.bin [and _edges.bin]>
         [--sample <Sample scene run dir: one folder per mode with frame_*_count.bin>] --out <json>
"""
import argparse, json
from pathlib import Path
import numpy as np

W, H = 1920, 1061
PRESETS = {'Low': (0.15, 0), 'Medium': (0.1, 1), 'High': (0.1, 2), 'Ultra': (0.05, 3)}
COUNT_MODE = {'Ultra': 'O-1X', 'High': 'O-High', 'Medium': 'O-Medium', 'Low': 'O-Low'}


READ_RETRIES = {'count': 0}


def read_stable(path, tries=5):
    """Read a file until two consecutive reads agree. Analysis runs saw rare transient read
    errors (a broken PNG stream, one frame decoding differently although the file bytes match);
    the files themselves were intact on re-read. Retries are counted in READ_RETRIES."""
    a = Path(path).read_bytes()
    for _ in range(tries):
        b = Path(path).read_bytes()
        if a == b:
            return b
        READ_RETRIES['count'] += 1
        a = b
    raise IOError(f'unstable reads: {path}')


def decode_rgb(path, w=1920, h=1061):
    import io
    from PIL import Image
    for _ in range(5):
        data = read_stable(path)
        try:
            with Image.open(io.BytesIO(data)) as im:
                assert im.mode == 'RGB' and im.size == (w, h), (str(path), im.mode, im.size)
                return np.asarray(im).copy()
        except OSError:
            READ_RETRIES['count'] += 1
    raise IOError(f'undecodable after retries: {path}')


def dump(path):
    b = read_stable(path)
    assert b[:8] == b'SMAADMP1', path
    w, h, fmt, bpp = np.frombuffer(b[8:24], np.uint32)
    assert (w, h) == (W, H), path
    return np.frombuffer(b[24:], np.uint8).reshape(h, w, bpp)


def mirror(luma_u8, threshold, t1=0.1, t2=1.0 / 3.0):
    L = luma_u8.astype(np.float32) / np.float32(255.0)
    P = np.pad(L, 2, mode='edge')
    c = lambda dy, dx: P[2 + dy:2 + dy + H, 2 + dx:2 + dx + W]
    l, t, r, b, ll, tt = c(0, -1), c(-1, 0), c(0, 1), c(1, 0), c(0, -2), c(-2, 0)
    thr = np.float32(threshold)
    dl, dt = np.abs(L - l), np.abs(L - t)
    e_x = dl >= thr; e_y = dt >= thr
    fd = np.maximum(np.maximum(np.maximum(dl, np.abs(L - r)), np.abs(l - ll)), np.maximum(np.maximum(dt, np.abs(L - b)), np.abs(t - tt)))
    two = np.float32(2.0)
    e_x &= fd <= two * dl; e_y &= fd <= two * dt
    tier = np.where(fd < np.float32(t1), 0, np.where(fd < np.float32(t2), 1, 2))
    return e_x, e_y, fd, tier


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--luma', required=True); ap.add_argument('--sample'); ap.add_argument('--out', required=True)
    x = ap.parse_args()
    ld = Path(x.luma)
    frames = sorted(int(p.stem.split('_')[1]) for p in ld.glob('frame_*_luma.bin'))
    assert frames, ld
    acc = {p: dict(edges=[], tiers=[[], [], []], fd_min=[]) for p in PRESETS}
    checks = dict(frames=len(frames), ultra_edge_mismatch_px=None, count_mask_mismatch_px={})
    for f in frames:
        lu = dump(ld / f'frame_{f:05d}_luma.bin')[..., 0]
        for name, (thr, _) in PRESETS.items():
            ex, ey, fd, tier = mirror(lu, thr)
            edge = ex | ey
            n = int(edge.sum()); acc[name]['edges'].append(n)
            for k in range(3):
                acc[name]['tiers'][k].append(int((edge & (tier == k)).sum()))
            acc[name]['fd_min'].append(float(fd[edge].min()) if n else None)
            if name == 'Ultra' and (ld / f'frame_{f:05d}_edges.bin').exists():
                g = dump(ld / f'frame_{f:05d}_edges.bin')[..., :2] > 0
                mm = int((g[..., 0] != ex).sum() + (g[..., 1] != ey).sum())
                checks['ultra_edge_mismatch_px'] = (checks['ultra_edge_mismatch_px'] or 0) + mm
            if x.sample:
                cp = Path(x.sample) / COUNT_MODE[name] / f'frame_{f:05d}_count.bin'
                if cp.exists():
                    cm = dump(cp)[..., 0] > 0
                    checks['count_mask_mismatch_px'][name] = checks['count_mask_mismatch_px'].get(name, 0) + int((cm != edge).sum())
    res = dict(luma=str(ld), sample=x.sample, frames=frames, t1=0.1, t2=1 / 3, checks=checks, presets={})
    for name, a in acc.items():
        tot = sum(a['edges'])
        res['presets'][name] = dict(threshold=PRESETS[name][0], edges_per_frame=tot / len(frames),
                                    tier_share=[sum(t) / tot if tot else None for t in a['tiers']],
                                    min_final_delta=min(v for v in a['fd_min'] if v is not None))
    Path(x.out).parent.mkdir(parents=True, exist_ok=True)
    Path(x.out).write_text(json.dumps(res, indent=1), encoding='utf-8')
    print('checks', checks)
    for name, p in res['presets'].items():
        print(f"{name:>7} thr {p['threshold']:.2f} edges/frame {p['edges_per_frame']:9.0f} tiers " + ' '.join(f'{s*100:6.2f}%' for s in p['tier_share']) + f"  min finalDelta {p['min_final_delta']:.4f}")


if __name__ == '__main__':
    main()
