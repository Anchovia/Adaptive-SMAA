"""Figures for the Adaptive tier validation (reads analyze_adaptive_tier.py output).

usage: plot_adaptive_tier.py <analysis.json> <out dir>
Run with the research quality venv (matplotlib).
"""
import json, sys
from pathlib import Path
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib import font_manager

for f in ('C:/Windows/Fonts/malgun.ttf',):
    if Path(f).exists():
        font_manager.fontManager.addfont(f)
        plt.rcParams['font.family'] = font_manager.FontProperties(fname=f).get_name()
plt.rcParams['axes.unicode_minus'] = False

data = json.loads(Path(sys.argv[1]).read_text(encoding='utf-8'))
out = Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True)
SCENE = {'bistro': 'Bistro', 'minecraft': 'Minecraft'}
COL = {'tier0': '#4C78A8', 'tier1': '#F58518', 'tier2': '#54A24B'}
LABEL = {'tier0': '0단계 (<0.1, 4회)', 'tier1': '1단계 (0.1~1/3, 8회)', 'tier2': '2단계 (≥1/3, 32회)'}
REACH_PX = {'tier0': 8, 'tier1': 16, 'tier2': 64}

# 1. finalDelta histogram of edge pixels with the tier boundaries.
fig, axes = plt.subplots(1, len(data), figsize=(6 * len(data), 3.6), squeeze=False)
for ax, (scene, o) in zip(axes[0], data.items()):
    h = np.array(o['per_phase']['all']['fd_hist_255'], float)
    x = np.arange(256) / 255
    ax.bar(x, h / h.sum() * 100, width=1 / 255, color='#777')
    for t in (0.1, 1 / 3):
        ax.axvline(t, color='k', ls='--', lw=1)
    ax.set_xlim(0, 1); ax.set_xlabel('finalDelta (감마 luma 차이 최댓값)'); ax.set_ylabel('edge 픽셀 비율 (%)')
    share = o['per_phase']['all']['tier_share']
    ax.set_title(f"{SCENE[scene]}: 0단계 {share['tier0']*100:.1f}% · 1단계 {share['tier1']*100:.1f}% · 2단계 {share['tier2']*100:.1f}%")
fig.tight_layout(); fig.savefig(out / 'finaldelta-histogram.png', dpi=150); plt.close(fig)

# 2. Run-length CDF per tier with the search reach of each tier.
fig, axes = plt.subplots(1, len(data), figsize=(6 * len(data), 3.6), squeeze=False)
for ax, (scene, o) in zip(axes[0], data.items()):
    for t, r in o['per_phase']['all']['runs'].items():
        h = np.array(r['hist'], float); cdf = np.cumsum(h) / max(h.sum(), 1) * 100
        ax.plot(np.arange(len(h)), cdf, color=COL[t], label=LABEL[t])
        ax.axvline(REACH_PX[t], color=COL[t], ls=':', lw=1)
    ax.set_xlim(0, 64); ax.set_ylim(0, 100.5); ax.set_xlabel('edge가 한쪽으로 이어지는 길이 (픽셀, 64 이상은 64)'); ax.set_ylabel('누적 비율 (%)')
    ax.set_title(f'{SCENE[scene]}: 단계별 edge 연속 길이 (점선: 탐색이 닿는 거리)'); ax.legend(fontsize=8, loc='lower right')
fig.tight_layout(); fig.savefig(out / 'run-length-cdf.png', dpi=150); plt.close(fig)

# 3. Share of edge pixels whose weights change, by run length, per tier.
fig, axes = plt.subplots(1, len(data), figsize=(6 * len(data), 3.6), squeeze=False)
for ax, (scene, o) in zip(axes[0], data.items()):
    for t in ('tier0', 'tier1'):
        r = o['per_phase']['all']['runs'][t]
        h = np.array(r['hist'], float); hc = np.array(r['changed_hist'], float)
        ok = h >= 50
        ax.plot(np.arange(len(h))[ok], (hc[ok] / h[ok]) * 100, color=COL[t], marker='.', label=LABEL[t])
        ax.axvline(REACH_PX[t], color=COL[t], ls=':', lw=1)
    ax.set_xlim(0, 64); ax.set_ylim(0, 100); ax.set_xlabel('edge 연속 길이 (픽셀)'); ax.set_ylabel('weight가 바뀐 비율 (%)')
    ax.set_title(f'{SCENE[scene]}: 연속 길이별 weight 변화 (표본 50 이상)'); ax.legend(fontsize=8)
fig.tight_layout(); fig.savefig(out / 'weight-change-by-run.png', dpi=150); plt.close(fig)
print('figures in', out)
