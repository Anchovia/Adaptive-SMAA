"""Cost-quality scatter of the tier sweep (reads analyze_adaptive_tier_sweep.py outputs).

usage: plot_adaptive_tier_pareto.py <out.png> [--psnr] <sweep.json> [<sweep.json> ...]
x: search iterations relative to O-1X (deterministic cost proxy); y: edge-band reference MAE
change against O-1X (negative = closer to the supersample reference). Run with the quality venv.
"""
import json, sys
from pathlib import Path
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib import font_manager

f = 'C:/Windows/Fonts/malgun.ttf'
font_manager.fontManager.addfont(f)
plt.rcParams['font.family'] = font_manager.FontProperties(fname=f).get_name()
plt.rcParams['axes.unicode_minus'] = False
out = Path(sys.argv[1])
args = sys.argv[2:]
PSNR = '--psnr' in args
args = [a for a in args if a != '--psnr']
KEY = 'psnr_delta_O' if PSNR else 'edge_band_mae_delta_O'
scenes = {}
for p in args:
    for sc, o in json.loads(Path(p).read_text(encoding='utf-8')).items():
        rows = scenes.setdefault(sc, {})
        for r in o['modes']:
            rows[r['name']] = r
fig, axes = plt.subplots(1, len(scenes), figsize=(7 * len(scenes), 5), squeeze=False)
for ax, (sc, rows) in zip(axes[0], scenes.items()):
    rs = list(rows.values())
    def pts(pred):
        sel = [r for r in rs if pred(r['name'])]
        return [r['cost_rel_O'] * 100 for r in sel], [r[KEY] for r in sel], sel
    x, y, _ = pts(lambda n: n.startswith('T3-'))
    ax.scatter(x, y, s=10, c='#F58518', alpha=.6, label='3단계')
    x, y, _ = pts(lambda n: n.startswith('T2-'))
    ax.scatter(x, y, s=12, c='#4C78A8', alpha=.7, label='2단계')
    UNI = ['U-S2-D2', 'U-S3-D2', 'U-S4-D2', 'U-S5-D2', 'U-S6-D3', 'U-S8-D4', 'U-S10-D5', 'U-S12-D6', 'U-S16-D8', 'U-S20-D10', 'U-S24-D12', 'U-S32-D16']
    uni = [(rows[n]['cost_rel_O'] * 100, rows[n][KEY], n) for n in UNI if n in rows]
    ax.plot([o[0] for o in uni], [o[1] for o in uni], '-o', c='#54A24B', ms=4, label='단계 없음 (대각 = 직교/2)')
    x, y, _ = pts(lambda n: n.startswith('U-') and n not in UNI)
    ax.scatter(x, y, s=18, c='#54A24B', marker='^', label='단계 없음 (대각 따로)')
    for o in uni:
        ax.annotate(o[2].split('-')[1], (o[0], o[1]), fontsize=7, xytext=(2, 3), textcoords='offset points')
    for n, mk, c in (('A-1X', '*', 'k'), ('O-1X', 's', 'k'), ('A-1X-NoReduce', 'x', 'k')):
        if n in rows:
            ax.scatter([rows[n]['cost_rel_O'] * 100], [rows[n][KEY]], marker=mk, s=120 if mk == '*' else 50, c=c, label=n, zorder=5)
    ax.axhline(0, c='#999', lw=.8)
    ax.set_xlabel('탐색 반복 비용 (O-1X = 100%)'); ax.set_ylabel('기준 영상 PSNR 변화 dB (O-1X 대비, 높을수록 기준에 가까움)' if PSNR else 'edge 대역 기준 영상 MAE 변화 (O-1X 대비, 낮을수록 기준에 가까움)')
    ax.set_title({'bistro': 'Bistro', 'minecraft': 'Minecraft'}.get(sc, sc)); ax.legend(fontsize=8)
fig.tight_layout(); out.parent.mkdir(parents=True, exist_ok=True); fig.savefig(out, dpi=150)
print(out)
