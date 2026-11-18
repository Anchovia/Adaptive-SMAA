"""Selected-temporal cases with the data-derived Ultra tiers (+Tier05 and +Tier1p modes of ColorBlendOptimization).

Reads one Capture run of the case harness (15 modes with +Tier05, or 20 with +Tier1p as well; 240
frames) and reports
  regression  every mode that also exists in the earlier capture against it. Against the 2026-11-11
              8-case capture (c23-b) Original modes must be identical and Adaptive modes change only
              by the search-end fix (4cf063c) and the dropped tier-target clear (no output effect);
              against the 2026-11-17 case capture (c24-cases) every shared mode must be identical.
  tier05      every +Tier05 mode against its shipped-tier twin and against the Original twin
  tier1p      every +Tier1p mode against the same two twins and against its +Tier05 twin
  tier1p_rgba8 every +Tier1pRGBA8 mode (1% tiers with the tier in an RGBA8 edge target) against the
              same twins and against its +Tier1p twin, which it must equal pixel for pixel
              (same route and reprojection): output pixels with any channel changed by more than
              8/255 per frame, also divided by the scene's mean SMAA 1X Ultra edge count (52,545
              Bistro, 346,768 Minecraft, from the tier curves; temporal frames differ, so this is a
              scale reference only), per timeline phase.
  reference   RGB MAE and PSNR against the supersample spatial reference per phase (moving f60-179,
              transition f180-209, settled f220-239) and RGB MAE in the thin-structure ROI while moving.
The reference is a spatial proxy, not temporal ground truth.

usage: compare_adaptive_tier_cases.py <scene> <capture run dir> <earlier capture run dir> <SS-Reference dir> <out json>
"""
import json, math, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_adaptive_tier_preset_shares import decode_rgb, READ_RETRIES  # noqa: E402

EDGES = {'bistro': 52545, 'minecraft': 346768}
ROIS = {'bistro': ('thin-chair', (1230, 582, 1358, 670)), 'minecraft': ('thin-seam', (956, 524, 1020, 620))}
CHANGE = 8
TIERS = {'+Tier05': 'tier05', '+Tier1p': 'tier1p', '+Tier1pRGBA8': 'tier1p_rgba8'}


def phase(f):
    return 'moving' if 60 <= f < 180 else 'transition' if 180 <= f < 210 else 'settled' if f >= 220 else None


def main():
    scene, cap, prev, ref, out = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3]), Path(sys.argv[4]), Path(sys.argv[5])
    modes = sorted(p.name for p in cap.iterdir() if p.is_dir())
    suffix = {m: x for m in modes for x in TIERS if m.endswith(x)}
    tier = [m for m in modes if m in suffix]
    base = [m for m in modes if m not in tier]
    present = sorted(set(suffix.values()))
    assert present[:1] == ['+Tier05'] and len(base) == 10 and len(tier) == 5 * len(present), modes
    for m in modes:
        assert sorted(p.name for p in (cap / m).glob('frame_*.png')) == [f'frame_{f:05d}.png' for f in range(240)], m
    twin = {m: m[:-len(suffix[m])] for m in tier}
    orig = {m: twin[m][2:] if twin[m][2:] in base else 'O-' + twin[m][2:] for m in tier}   # A-ABL-x -> ABL-x, A-T2X -> O-T2X
    refs = {m: [('vs_shipped', twin[m]), ('vs_original', orig[m])] + ([('vs_tier05', twin[m] + '+Tier05')] if suffix[m] != '+Tier05' else [])
            + ([('vs_tier1p', twin[m] + '+Tier1p')] if suffix[m] == '+Tier1pRGBA8' else []) for m in tier}
    for m in tier:
        assert all(o in modes for _, o in refs[m]), m
    shared = [m for m in modes if (prev / m).is_dir()]
    x0, y0, x1, y1 = ROIS[scene][1]
    phases = ('moving', 'transition', 'settled')
    reg = {m: dict(identical=0, changed_px=0, max_diff=0) for m in shared}
    chg = {m: {k: {p: 0 for p in phases + ('all',)} for k, _ in refs[m]} for m in tier}
    exact = {m: {k: dict(identical_frames=0, max_diff=0) for k, _ in refs[m]} for m in tier}
    nph = {p: 0 for p in phases + ('all',)}
    err = {m: {p: [] for p in phases} for m in modes}
    mse = {m: {p: [] for p in phases} for m in modes}
    roi = {m: [] for m in modes}
    for f in range(240):
        ph = phase(f)
        R = decode_rgb(ref / f'frame_{f:05d}.png').astype(np.float32)
        img = {m: decode_rgb(cap / m / f'frame_{f:05d}.png').astype(np.int16) for m in modes}
        nph['all'] += 1
        if ph:
            nph[ph] += 1
        for m in shared:
            P = decode_rgb(prev / m / f'frame_{f:05d}.png').astype(np.int16)
            d = np.abs(img[m] - P).max(axis=2)
            reg[m]['identical'] += int(d.max() == 0); reg[m]['changed_px'] += int((d > CHANGE).sum()); reg[m]['max_diff'] = max(reg[m]['max_diff'], int(d.max()))
        for m in tier:
            for k, o in refs[m]:
                d = np.abs(img[m] - img[o]).max(axis=2)
                exact[m][k]['identical_frames'] += int(d.max() == 0); exact[m][k]['max_diff'] = max(exact[m][k]['max_diff'], int(d.max()))
                c = int((d > CHANGE).sum())
                chg[m][k]['all'] += c
                if ph:
                    chg[m][k][ph] += c
        if ph:
            for m in modes:
                e = img[m].astype(np.float32) - R
                err[m][ph].append(float(np.abs(e).mean())); mse[m][ph].append(float((e * e).mean()))
                if ph == 'moving':
                    roi[m].append(float(np.abs(e[y0:y1, x0:x1]).mean()))
        print(scene, 'frame', f, flush=True)
    res = dict(scene=scene, capture=str(cap), previous=str(prev), reference=str(ref), change_threshold=CHANGE,
               edges_per_frame_scale=EDGES[scene], roi=ROIS[scene], read_retries=READ_RETRIES, regression={},
               **{TIERS[x]: {} for x in present}, reference_error={})
    for m in shared:
        r = reg[m]; res['regression'][m] = dict(identical_frames=r['identical'], changed_px_per_frame=r['changed_px'] / 240, max_diff=r['max_diff'])
    for m in tier:
        res[TIERS[suffix[m]]][m] = {k: {p: dict(px_per_frame=v / nph[p], edge_scale_share=v / nph[p] / EDGES[scene]) for p, v in chg[m][k].items()}
                                    for k in chg[m]} | dict(shipped_twin=twin[m], original_twin=orig[m], exact=exact[m])
    for m in modes:
        res['reference_error'][m] = {p: dict(rgb_mae=float(np.mean(err[m][p])),
                                             psnr=float(np.mean([10 * math.log10(255 ** 2 / max(v, 1e-9)) for v in mse[m][p]]))) for p in phases}
        res['reference_error'][m]['roi_moving_rgb_mae'] = float(np.mean(roi[m]))
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(res, indent=1), encoding='utf-8')
    print('regression vs the earlier capture (identical frames / changed px per frame / max):')
    for m, r in res['regression'].items():
        print(f"  {m[:60]:60} {r['identical_frames']:3d}/240 {r['changed_px_per_frame']:9.1f} {r['max_diff']}")
    for x in present:
        print(f'{x} changed px per frame (edge-scale share) moving / transition / settled:')
        for m, r in res[TIERS[x]].items():
            for k, _ in refs[m]:
                print(f"  {m[-60:]:60} {k:11} " + '  '.join(f"{r[k][p]['px_per_frame']:8.1f} ({r[k][p]['edge_scale_share']*100:.3f}%)" for p in phases)
                      + f"  identical {r['exact'][k]['identical_frames']}/240 max {r['exact'][k]['max_diff']}")
    print('reference RGB MAE (PSNR) moving / transition / settled, ROI moving MAE:')
    for m, r in res['reference_error'].items():
        print(f"  {m[:60]:60} " + ' '.join(f"{r[p]['rgb_mae']:.4f} ({r[p]['psnr']:.3f})" for p in phases) + f"  roi {r['roi_moving_rgb_mae']:.4f}")


if __name__ == '__main__':
    main()
