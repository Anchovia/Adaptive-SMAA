"""Scooter path of bistro-object, screen (980, 560)-(1340, 770): per frame and mode the ghost pixels (as in
analyze_still_phase_quality.py), the mean absolute reference error and the pixels more than 24 off the reference.
usage: analyze_bistro_object_roi.py <capture run dir> <out json>
"""
import json, sys
from pathlib import Path
import numpy as np
from PIL import Image
sys.path.insert(0, str(Path(__file__).parent))
from analyze_still_phase_quality import MODES, load
run = Path(sys.argv[1]); out = Path(sys.argv[2])
X0, Y0, X1, Y1 = 980, 560, 1340, 770
keys = [k for k in MODES if (run / MODES[k]).is_dir()]
rows = []
for f in range(240):
    n = f'frame_{f:05d}.png'
    ref = load(run / 'SS-Reference' / n)[Y0:Y1, X0:X1]
    im = {k: load(run / MODES[k] / n)[Y0:Y1, X0:X1] for k in keys}
    ef = np.abs(im['final'] - ref).max(2)
    r = {'f': f}
    for k in keys:
        e = np.abs(im[k] - ref).max(2)
        r[k] = {'ghost': int(((np.abs(im[k] - im['final']).max(2) > 24) & (e > ef + 24)).sum()),
                'mae': float(np.abs(im[k] - ref).mean()), 'err24': int((e > 24).sum())}
    rows.append(r)
summ = {}
for name, fr in {'static_before f6-60': range(6, 61), 'moving f61-180': range(61, 181), 'static_after f186-239': range(186, 240), 'fast f75-105': range(75, 106)}.items():
    summ[name] = {k: {m: float(np.mean([rows[f][k][m] for f in fr])) for m in ('ghost', 'mae', 'err24')} for k in keys}
    print(name, {k: (round(v['ghost'], 1), round(v['mae'], 3), round(v['err24'], 1)) for k, v in summ[name].items()})
out.write_text(json.dumps({'roi': [X0, Y0, X1, Y1], 'summary': summ, 'rows': rows}, indent=1), encoding='utf-8')
worst = {k: sorted(range(240), key=lambda f: -rows[f][k]['ghost'])[:8] for k in keys}
print('worst ghost frames', worst)
