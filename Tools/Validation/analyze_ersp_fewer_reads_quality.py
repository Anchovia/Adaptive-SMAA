"""Quality of the fewer-reads switches of Edge T2x-R (experiment/ersp-fewer-reads).

Modes (one -improvedSmaaCapture run per scene, IMPROVED_SMAA_ONLY=O-FR,O-FR-VD,O-ERSP,O-ERSP-VD,O-ERSP-BW,O-ERSP-PH,
O-ERSP-VDPH,O-ERSP-ALL):
  VD   reuses SMAA's velocity read (expected the same output as the mode without it)
  PH   reads the previous frame's selection from an R8 flag instead of the previous raw edges (expected the same output)
  BW   selects by SMAA's blending weights instead of the current raw edges (another output)
  VDPH = VD + PH, ALL = VD + PH + BW

Checks: frames 00000..00239, 1920x1061 and valid PNG chunk CRCs in every mode. Same-output pairs (O-FR-VD = O-FR,
O-ERSP-VD / -PH / -VDPH = O-ERSP) compared on decoded RGB per frame. The controls O-FR and O-ERSP also against an earlier
capture of the same build line (--ref), which also gives SS-REF (2x resolution, 3x3 grid, 8x MSAA, no history; a spatial
reference of each frame, not temporal ground truth), O-T2X-R (case 4) and O-1X.

BW and ALL against O-ERSP, per phase: pixels that differ at all and by more than 8 levels; PSNR against SS-REF;
flicker = mean |(I_f - R_f) - (I_{f-1} - R_{f-1})|; alt8 = share of pixels whose channel-max change between frames
exceeds 8 levels; mode-only alt8 = pixels that change by more than 8 levels in the mode but not in O-ERSP. In the settled
still window (frame pairs 202..230) the pixels that change by more than 8 levels in at least 25 of the 29 pairs in the
mode but not in O-ERSP (steady alternation the mode adds). Maps of these counts in 16x16 blocks, and the largest blocks
to choose sheet ROIs.

Phases (still 60 / move 120 / still 60): still_before f6-59, moving f61-179, transition f180-209, settled f201-230,
last f220-239.

usage: python analyze_ersp_fewer_reads_quality.py --run bistro=<dir> [--ref bistro=<dir with SS-REF ...>] ... --out <dir>
"""
import argparse
import json
import zlib
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

MODES = ['O-FR', 'O-FR-VD', 'O-ERSP', 'O-ERSP-VD', 'O-ERSP-BW', 'O-ERSP-PH', 'O-ERSP-VDPH', 'O-ERSP-ALL']
SAME = [('O-FR-VD', 'O-FR'), ('O-ERSP-VD', 'O-ERSP'), ('O-ERSP-PH', 'O-ERSP'), ('O-ERSP-VDPH', 'O-ERSP')]
CHANGED = ['O-ERSP-BW', 'O-ERSP-ALL']
REF_MODES = ['O-1X', 'O-T2X-R', 'O-FR', 'O-ERSP']
REF = 'SS-REF'
FRAMES = 240
SIZE = (1920, 1061)
BLOCK = 16
PHASES = {'still_before': range(6, 60), 'moving': range(61, 180), 'transition': range(180, 210),
          'settled': range(201, 231), 'last': range(220, 240)}
SETTLED_PAIRS = range(202, 231)
STEADY = 25


def frame(d, f):
    return Path(d) / f'frame_{f:05d}.png'


def crc_ok(p):
    b = p.read_bytes()
    if b[:8] != b'\x89PNG\r\n\x1a\n':
        return False
    i = 8
    while i < len(b):
        n = int.from_bytes(b[i:i + 4], 'big')
        kind, data, crc = b[i + 4:i + 8], b[i + 8:i + 8 + n], b[i + 8 + n:i + 12 + n]
        if len(crc) != 4 or zlib.crc32(kind + data) != int.from_bytes(crc, 'big'):
            return False
        i += 12 + n
        if kind == b'IEND':
            return True
    return False


def load(p):
    with Image.open(p) as im:
        return np.asarray(im.convert('RGB'), dtype=np.int16)


def blocks(mask):
    h, w = mask.shape
    ph, pw = -h % BLOCK, -w % BLOCK
    m = np.pad(mask.astype(np.int32), ((0, ph), (0, pw)))
    return m.reshape((h + ph) // BLOCK, BLOCK, (w + pw) // BLOCK, BLOCK).sum((1, 3))


def check(d):
    expect = [f'frame_{i:05d}.png' for i in range(FRAMES)]
    names = sorted(p.name for p in Path(d).glob('frame_*.png'))
    bad = [n for n in expect if not (Path(d) / n).is_file() or not crc_ok(Path(d) / n)]
    with Image.open(Path(d) / expect[0]) as im:
        size = im.size
    return dict(frames=len(names), exact_names=names == expect, damaged_or_missing=bad[:10], size=list(size),
                pass_=names == expect and not bad and size == SIZE)


def frame_job(args):
    run, ref, f = args
    cur = {m: load(frame(Path(run) / m, f)) for m in MODES}
    prev = {m: load(frame(Path(run) / m, f - 1)) for m in MODES} if f > 0 else None
    out = dict(f=f, same={}, cross={}, changed={}, modes={})
    for a, b in SAME:
        d = np.abs(cur[a] - cur[b]).max(-1)
        out['same'][f'{a}|{b}'] = dict(differ=int((d > 0).sum()), max=int(d.max()))
    refs = {}
    if ref:
        refs = {m: load(frame(Path(ref) / m, f)) for m in REF_MODES + [REF]}
        prefs = {m: load(frame(Path(ref) / m, f - 1)) for m in REF_MODES + [REF]} if f > 0 else None
        for m in ('O-FR', 'O-ERSP'):
            d = np.abs(cur[m] - refs[m]).max(-1)
            out['cross'][m] = dict(differ=int((d > 0).sum()), max=int(d.max()))
    a_er = np.abs(cur['O-ERSP'] - prev['O-ERSP']).max(-1) > 8 if prev is not None else None
    for m in CHANGED:
        d = np.abs(cur[m] - cur['O-ERSP']).max(-1)
        row = dict(differ_any=int((d > 0).sum()), differ8=int((d > 8).sum()), max=int(d.max()), differ8_map=blocks(d > 8))
        if prev is not None:
            a_m = np.abs(cur[m] - prev[m]).max(-1) > 8
            row['only_alt8'] = int((a_m & ~a_er).sum())
            row['ersp_only_alt8'] = int((a_er & ~a_m).sum())
            row['only_map'] = blocks(a_m & ~a_er)
            if f in SETTLED_PAIRS:
                row['only_mask'] = np.packbits(a_m & ~a_er)
        out['changed'][m] = row
    # Per mode: PSNR against SS-REF, flicker and alt8 (this run's modes and the reference run's controls).
    allcur = dict(cur)
    allprev = dict(prev) if prev is not None else None
    for m in ('O-1X', 'O-T2X-R'):
        if ref:
            allcur['ref:' + m] = refs[m]
            if prev is not None:
                allprev['ref:' + m] = prefs[m]
    for m, img in allcur.items():
        row = {}
        if ref:
            d = img - refs[REF]
            mse = float((d.astype(np.float64) ** 2).mean())
            row['psnr'] = float(10 * np.log10(255 ** 2 / mse)) if mse > 0 else None
            if prev is not None:
                row['flicker'] = float(np.abs(d - (allprev[m] - prefs[REF])).mean())
        if prev is not None:
            row['alt8'] = float((np.abs(img - allprev[m]).max(-1) > 8).mean())
        out['modes'][m] = row
    return out


def heat(m, path):
    v = m.astype(np.float64)
    v = v / v.max() if v.max() > 0 else v
    img = (np.stack([v, v * 0.3, 1 - v], -1) * 255).astype(np.uint8)
    Image.fromarray(img).resize((m.shape[1] * 4, m.shape[0] * 4), Image.NEAREST).save(path)


def top_blocks(m, n=8):
    idx = np.argsort(m.ravel())[::-1][:n]
    return [dict(x=int(i % m.shape[1]) * BLOCK, y=int(i // m.shape[1]) * BLOCK, count=int(m.ravel()[i])) for i in idx
            if m.ravel()[i] > 0]


def mean(vals):
    vals = [v for v in vals if v is not None]
    return float(np.mean(vals)) if vals else None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--run', action='append', required=True)
    ap.add_argument('--ref', action='append', default=[])
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    refs = dict(s.split('=', 1) for s in a.ref)
    px = SIZE[0] * SIZE[1]
    result = {}
    for spec in a.run:
        scene, run = spec.split('=', 1)
        ref = refs.get(scene)
        checks = {m: check(Path(run) / m) for m in MODES}
        if ref:
            checks.update({'ref:' + m: check(Path(ref) / m) for m in REF_MODES + [REF]})
        with ProcessPoolExecutor(6) as ex:
            rows = sorted(ex.map(frame_job, [(run, ref, f) for f in range(FRAMES)]), key=lambda r: r['f'])
        same = {}
        for key in rows[0]['same']:
            v = [r['same'][key] for r in rows]
            same[key] = dict(frames_equal=sum(x['differ'] == 0 for x in v), frames=len(v),
                             max_differ_pixels=max(x['differ'] for x in v), max_level=max(x['max'] for x in v),
                             frames_differing=[r['f'] for r in rows if r['same'][key]['differ'] > 0][:40])
        cross = {}
        for m in rows[0]['cross']:
            v = [r['cross'][m] for r in rows]
            cross[m] = dict(frames_equal=sum(x['differ'] == 0 for x in v), frames=len(v),
                            max_differ_pixels=max(x['differ'] for x in v), max_level=max(x['max'] for x in v))
        phases = {}
        for name, fr in PHASES.items():
            p = {'modes': {}}
            for m in rows[0]['modes']:
                p['modes'][m] = {k: mean([rows[f]['modes'][m].get(k) for f in fr]) for k in ('psnr', 'flicker', 'alt8')}
            for m in CHANGED:
                c = [rows[f]['changed'][m] for f in fr]
                p[m] = dict(differ_any=mean([x['differ_any'] for x in c]) / px, differ8=mean([x['differ8'] for x in c]) / px,
                            differ8_max=max(x['differ8'] for x in c) / px, max_level=max(x['max'] for x in c),
                            only_alt8=mean([x.get('only_alt8') for x in c]) / px,
                            ersp_only_alt8=mean([x.get('ersp_only_alt8') for x in c]) / px)
                d8 = sum(x['differ8_map'] for x in c)
                oa = sum(x['only_map'] for x in c if 'only_map' in x)
                tag = m.replace('O-ERSP-', '').lower()
                np.save(out / f'{scene}_{name}_{tag}_differ8.npy', d8)
                np.save(out / f'{scene}_{name}_{tag}_only_alt8.npy', oa)
                heat(d8, out / f'{scene}_{name}_{tag}_differ8.png')
                heat(oa, out / f'{scene}_{name}_{tag}_only_alt8.png')
                p[m]['top_differ8'] = top_blocks(d8)
                p[m]['top_only_alt8'] = top_blocks(oa)
            phases[name] = p
        steady = {}
        for m in CHANGED:
            count = sum(np.unpackbits(rows[f]['changed'][m]['only_mask'])[:px].reshape(SIZE[1], SIZE[0]).astype(np.int32)
                        for f in SETTLED_PAIRS)
            tag = m.replace('O-ERSP-', '').lower()
            np.save(out / f'{scene}_settled_{tag}_only_count.npy', count)
            ys, xs = np.nonzero(count >= STEADY)
            steady[m] = dict(pixels=int(len(xs)), pairs=len(SETTLED_PAIRS), threshold=STEADY,
                             top=top_blocks(blocks(count >= STEADY)),
                             examples=[dict(x=int(x), y=int(y), count=int(count[y, x])) for x, y in list(zip(xs, ys))[:10]])
        per_frame = [dict(f=r['f'], same={k: v['differ'] for k, v in r['same'].items()},
                          changed={m: dict(differ8=r['changed'][m]['differ8'], only_alt8=r['changed'][m].get('only_alt8'))
                                   for m in CHANGED}) for r in rows]
        result[scene] = dict(run=run, ref=ref, checks=checks, checks_pass=all(c['pass_'] for c in checks.values()),
                             same=same, cross=cross, phases=phases, settled_steady=steady, per_frame=per_frame)
    (out / 'fewer_reads_quality.json').write_text(json.dumps(result, indent=1), encoding='utf-8')
    for scene, s in result.items():
        print(f'== {scene} checks {"PASS" if s["checks_pass"] else "FAIL"}')
        for k, v in s['same'].items():
            print(f'  same {k:22s} equal {v["frames_equal"]}/{v["frames"]}  max pixels {v["max_differ_pixels"]}  max level {v["max_level"]}')
        for k, v in s['cross'].items():
            print(f'  vs earlier capture {k:8s} equal {v["frames_equal"]}/{v["frames"]}  max pixels {v["max_differ_pixels"]}')
        for name, p in s['phases'].items():
            print(f'  {name}')
            for m, v in p['modes'].items():
                ps = f'{v["psnr"]:7.3f}' if v['psnr'] is not None else '    -  '
                fl = f'{v["flicker"]:.4f}' if v['flicker'] is not None else '  -   '
                al = f'{100 * v["alt8"]:7.3f}%' if v['alt8'] is not None else '   -'
                print(f'    {m:14s} psnr {ps}  flicker {fl}  alt8 {al}')
            for m in CHANGED:
                n = p[m]
                print(f'    {m} vs ERSP: differ {100 * n["differ_any"]:.3f}%  >8 {100 * n["differ8"]:.4f}% (max {100 * n["differ8_max"]:.4f}%, level {n["max_level"]})'
                      f'  only alt8 {100 * n["only_alt8"]:.4f}%  ERSP-only alt8 {100 * n["ersp_only_alt8"]:.4f}%')
        for m, v in s['settled_steady'].items():
            print(f'  settled steady alternation only in {m}: {v["pixels"]} pixels (>= {v["threshold"]} of {v["pairs"]} pairs)')


if __name__ == '__main__':
    main()
