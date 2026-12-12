"""Nearest-zoom sheets of a capture run: rows = reference and modes, columns = frames.
Usage: run out.png x0 y0 x1 y1 scale gain f1 f2 ...  (bistro/minecraft runs read the c20 reference, others the run's own SS-Reference)"""
import sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, str(Path(__file__).parent))
from analyze_still_phase_quality import C20, MODES, load
run, out = Path(sys.argv[1]), sys.argv[2]
x0, y0, x1, y1, sc = map(int, sys.argv[3:8]); gain = float(sys.argv[8]); frames = [int(v) for v in sys.argv[9:]]
scene = run.parent.name
rows = [('ref', C20[scene] if scene in C20 else run / 'SS-Reference')] + [(k, run / MODES[k]) for k in MODES if (run / MODES[k]).is_dir()]
w, h = (x1 - x0) * sc, (y1 - y0) * sc
sheet = Image.new('RGB', (90 + len(frames) * (w + 4), 20 + len(rows) * (h + 4)), (40, 40, 40))
d = ImageDraw.Draw(sheet)
for j, f in enumerate(frames):
    d.text((90 + j * (w + 4) + 4, 4), f'f{f}', fill=(255, 255, 0))
for i, (k, m) in enumerate(rows):
    d.text((4, 20 + i * (h + 4) + h // 2), k, fill=(255, 255, 255))
    for j, f in enumerate(frames):
        a = load(m / f'frame_{f:05d}.png')[y0:y1, x0:x1].astype(np.float32) * gain
        im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).resize((w, h), Image.NEAREST)
        sheet.paste(im, (90 + j * (w + 4), 20 + i * (h + 4)))
sheet.save(out)
print(out, sheet.size)
