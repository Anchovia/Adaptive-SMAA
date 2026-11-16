"""Pixel comparison of the post-fix capture (modes/endfix-0p5.txt, after 4cf063c) with the pre-fix
verify captures of experiment/adaptive-tier-validation, mode by mode (A-*-Max against the earlier
A-*-U). Original-path modes are expected to be identical; Adaptive modes whose top tier equals the
mode's maximum search (MaxSteps column, or the preset maximum) are expected to change.

usage: compare_adaptive_tier_prefix.py <scene> <endfix run dir> <out json>"""
import json, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, r'C:\Users\USER\Desktop\research\tmp\worktrees\c24-adaptive-tier\Tools\SMAA')
from analyze_adaptive_tier_preset_shares import decode_rgb, READ_RETRIES, read_stable
R = Path('D:/SMAAResearchCaptures/c24-adaptive-tier-20261115')
RUN = {('ultra','bistro'):'20261116_171213',('ultra','minecraft'):'20261116_171616',('high','bistro'):'20261116_173218',('high','minecraft'):'20261116_173516',
       ('medium','bistro'):'20261116_173808',('medium','minecraft'):'20261116_174103',('low','bistro'):'20261116_174354',('low','minecraft'):'20261116_174633'}
# new mode, preset of the old capture, old mode, expectation
MAP = [('O-1X','ultra','O-1X','same'),('A-U-T3','ultra','A-U-T3','change'),('A-U-T2','ultra','A-U-T2','change'),('A-1X','ultra','A-1X','change'),
       ('O-High','high','O-High','same'),('A-H-T3','high','A-H-T3','change'),('A-H-Max','high','A-H-U','change'),('A-High-Fixed','high','A-High-Fixed','change'),
       ('O-Medium','medium','O-Medium','same'),('A-M-T3','medium','A-M-T3','change'),('A-M-Max','medium','A-M-U','change'),
       ('O-Low','low','O-Low','same'),('A-L-T2','low','A-L-T2','change'),('A-L-Max','low','A-L-U','change')]
scene, new, out = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])
res = {}
for nm, pr, om, exp in MAP:
    old = R / f'verify-{pr}' / 'capture' / scene / RUN[(pr, scene)] / om
    a = dict(old=str(old), expect=exp, file_identical=0, pixel_identical=0, diff_px=0, changed8=0, maxdiff=0, frames=0)
    for f in range(240):
        p, q = new / nm / f'frame_{f:05d}.png', old / f'frame_{f:05d}.png'
        a['frames'] += 1
        if read_stable(p) == read_stable(q):
            a['file_identical'] += 1; a['pixel_identical'] += 1; continue
        d = np.abs(decode_rgb(p).astype(np.int16) - decode_rgb(q)).max(axis=2)
        nd = int((d > 0).sum())
        a['pixel_identical'] += int(nd == 0); a['diff_px'] += nd; a['changed8'] += int((d > 8).sum()); a['maxdiff'] = max(a['maxdiff'], int(d.max()))
    a['diff_px_per_frame'] = a['diff_px'] / 240; a['changed8_per_frame'] = a['changed8'] / 240
    res[nm] = a
    print(f"{scene} {nm:>13} vs pre-fix {om:<13} expect {exp:<6} pixel-identical {a['pixel_identical']}/240 diff/frame {a['diff_px_per_frame']:.1f} >8/frame {a['changed8_per_frame']:.1f} max {a['maxdiff']}", flush=True)
res['read_retries'] = READ_RETRIES['count']
out.parent.mkdir(parents=True, exist_ok=True); out.write_text(json.dumps(res, indent=1), encoding='utf-8')
print('read retries', READ_RETRIES['count'])
