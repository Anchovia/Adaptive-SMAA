"""Minimum orthogonal search steps per contrast bin (reads analyze_adaptive_tier_ortho_curve.py outputs).

usage: plot_adaptive_tier_ortho_curve.py <out.png> <scene>=<curve.json> [...]
One panel per scene. x: finalDelta bin (luma levels / 255), y: smallest tested orthogonal step
count whose edge-relative share of pixels changed by more than 8/255 stays within the limit
(the preset maximum 32 when even 24 exceeds it). One step line per limit, an ordinal blue ramp
(light = loose limit). Run with the quality venv (matplotlib).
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
SURFACE, INK, MUTED, GRID = '#fcfcfb', '#0b0b0b', '#52514e', '#e4e3df'
# Ordinal ramp, validated (validate_palette.js --ordinal, light): loose limit light, strict limit dark.
LIMITS = [('0.02', '2%', '#86b6ef'), ('0.01', '1%', '#3987e5'), ('0.005', '0.5%', '#1c5cab'), ('0.001', '0.1%', '#0d366b')]
MAXN = 32
out = Path(sys.argv[1])
scenes = [a.split('=', 1) for a in sys.argv[2:]]
fig, axes = plt.subplots(1, len(scenes), figsize=(6.2 * len(scenes), 4.4), sharey=True, facecolor=SURFACE)
axes = axes if len(scenes) > 1 else [axes]
for ax, (name, path) in zip(axes, scenes):
    d = json.loads(Path(path).read_text(encoding='utf-8'))
    bins = d['bins']
    xs = list(range(len(bins)))
    ax.set_facecolor(SURFACE)
    for key, label, color in LIMITS:
        ys = [d['curve'][f'{lo}-{hi}']['need'][key] or d.get('max', MAXN) for lo, hi in bins]
        ax.step(xs, ys, where='mid', color=color, linewidth=2, label=f'한도 {label}')
        ax.plot(xs, ys, 'o', color=color, markersize=5, markeredgecolor=SURFACE, markeredgewidth=1.5)
    ax.set_xticks(xs)
    ax.set_xticklabels([f'{lo/255:.2f}' for lo, hi in bins], rotation=45, fontsize=8, color=MUTED)
    ax.set_xlabel('finalDelta 구간 시작값 (luma 단계/255)', color=MUTED, fontsize=9)
    ax.set_title(f'{name}: 구간별 필요한 최소 직교 탐색 수 (대각 16 고정)', color=INK, fontsize=10, loc='left')
    ax.set_yticks([1, 4, 8, 12, 16, 20, 24, 32]); ax.set_ylim(0, 34)
    ax.tick_params(colors=MUTED, labelsize=8)
    ax.grid(axis='y', color=GRID, linewidth=0.8); ax.set_axisbelow(True)
    for s in ('top', 'right'):
        ax.spines[s].set_visible(False)
    for s in ('left', 'bottom'):
        ax.spines[s].set_color(GRID)
    for i, (lo, hi) in enumerate(bins):
        n = d['curve'][f'{lo}-{hi}']['edges_per_frame']
        if n < 500:
            ax.annotate(f'{n:.0f}/f', (i, 33.2), ha='center', fontsize=7, color=MUTED)
axes[0].set_ylabel('직교 탐색 수 (32 = 24로도 한도 초과)', color=MUTED, fontsize=9)
axes[-1].legend(frameon=False, fontsize=8, labelcolor=INK, loc='upper left')
fig.text(0.01, 0.005, '한도: 같은 구간 edge 화소 수 대비, 원본보다 채널 차이가 8/255를 넘게 바뀐 출력 화소 비율. 24프레임(10프레임 간격). 작은 숫자는 프레임당 edge 화소 수가 500 미만인 구간.',
         fontsize=7, color=MUTED)
fig.tight_layout(rect=(0, 0.03, 1, 1))
out.parent.mkdir(parents=True, exist_ok=True)
fig.savefig(out, dpi=150, facecolor=SURFACE)
print(out)
