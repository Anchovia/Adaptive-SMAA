"""Per-frame route check of a still-phase T2x stage capture report (mode_check rows).

Expected, timeline still 60 / move 120 / still 60 with a history reset at frame 0 (the camera differs from
the previous frame at frames 61..180):
  O-T2X-R     jitter +-0.25 every frame, no stage
  final       jitter 0, no stage
  stage N     stage and jitter +-0.25 at frames N+1..61 and N+181..239, else jitter 0 and no stage
              (the decision of a frame is made at the end of the previous one, so frame 61, the first
              moving frame, still has the stage)
  StillT2X1Guard(Clamp)  stage 1 with the motion guard: frame 61 is jittered but skips the blend
              (still_t2x_stage_guarded); the 3x3 clamp does not change the route
  StillT2X<N>Now  immediate decision: the jitter follows the frame's own camera, so the stage runs on
              frames N..60 and N+180..239 (camera equal to the previous frame for N frames)
  StillT2X<N>Swap  the same stage frames (still_t2x_stage_replaced); the velocity pass is skipped on
              frames 1..60 and 181..239 (velocity column, experiment/still-t2x-replace)
usage: check_still_t2x_stage_routes.py <results.csv> [--stress]   (--stress: camera fixed for all 240 frames)
"""
import csv, json, sys
from collections import defaultdict


def expected(name, f, stress):
    if name == 'O-T2X-R':
        return True, 'no_stage'
    if name == 'SS-Reference':
        return None
    guard = name.endswith('+StillT2X1Guard') or name.endswith('+StillT2X1GuardClamp')
    now = name.endswith('Now')
    swap = name.endswith('Swap')
    if now or swap:
        n = int(name[-4] if now else name[-5])
        stage = f >= n if stress else (n <= f <= 60 or f >= n + 180)
        return stage, ('still_t2x_stage_replaced' if swap else 'still_t2x_stage') if stage else 'no_stage'
    base = name.rsplit('+', 1)[0] + '+StillT2XStage1' if guard else name
    n = 1 if base.endswith('StillT2XStage1') else 4 if base.endswith('StillT2XStage4') else 0
    if n == 0:
        return False, 'no_stage'
    stage = f >= n + 1 if stress else (n + 1 <= f <= 61 or f >= n + 181)
    label = ('still_t2x_stage_guarded' if guard and not stress and f == 61 else 'still_t2x_stage') if stage else 'no_stage'
    return stage, label


def main():
    path, stress = sys.argv[1], '--stress' in sys.argv
    rows = defaultdict(dict)
    with open(path, encoding='utf-8', errors='replace') as fh:
        for r in csv.reader(fh):
            r = [x.strip() for x in r]
            while r and r[-1] == "":
                r.pop()
            if r and r[0] == 'mode_check':
                rows[r[1]][int(r[2])] = r
    out = {}
    for name, frames in rows.items():
        bad = []
        for f in range(240):
            r = frames.get(f)
            e = expected(name, f, stress)
            if r is None:
                bad.append((f, 'missing')); continue
            if r[-1] != 'PASS':
                bad.append((f, 'harness FAIL'))
            if e is None:
                continue
            jittered = abs(float(r[3])) == 0.25 and abs(float(r[4])) == 0.25
            zero = float(r[3]) == 0 and float(r[4]) == 0
            if not ((jittered if e[0] else zero) and r[5] == e[1]):
                bad.append((f, r[3:6]))
            # Rows with the velocity column (experiment/still-t2x-replace): Swap skips the velocity pass on
            # the frames whose camera equals the previous frame's (1..60 and 181..239), no other mode does.
            if len(r) >= 8:
                same = f >= 1 if stress else (1 <= f <= 60 or f >= 181)
                want = 'velocity_skipped' if name.endswith('Swap') and same else 'velocity_computed'
                if r[6] != want:
                    bad.append((f, r[6]))
        stages = [f for f in range(240) if f in frames and frames[f][5].startswith('still_t2x_stage')]
        guarded = [f for f in range(240) if f in frames and frames[f][5] == 'still_t2x_stage_guarded']
        out[name] = {'frames': len(frames), 'mismatch': len(bad), 'first_mismatches': bad[:5],
                     'stage_frames': f'{len(stages)} ({stages[0]}..{stages[-1]})' if stages else '0', 'guarded_frames': guarded}
    print(json.dumps(out, indent=1))
    sys.exit(0 if all(v['mismatch'] == 0 and v['frames'] == 240 for v in out.values()) else 1)


if __name__ == '__main__':
    main()
