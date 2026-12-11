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
  StillT2X<N>NowDepth  the same with the depth gate (the route is that of StillT2X<N>Now)
  StillT2X<N>NowPhase  the same with the same-phase depth gate; its phase_check rows give the depth tests
              of each stage frame (-1 on other frames): with still count s (frames whose camera equals the previous one, this
              frame included) the test of frames t and t-2 needs s-2 >= N and that of t-1 and t-3 s-3 >= N
  StillT2X<N>NowHybrid  the same-phase gate plus the 3x3 fallback (same route and phase_check rows)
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
    for suffix in ('Depth', 'Phase', 'Hybrid'):
        if name.endswith('Now' + suffix):
            name = name[:-len(suffix)]
    now = name.endswith('Now')
    if now:
        n = int(name[-4])
        stage = f >= n if stress else (n <= f <= 60 or f >= n + 180)
        return stage, 'still_t2x_stage' if stage else 'no_stage'
    base = name.rsplit('+', 1)[0] + '+StillT2XStage1' if guard else name
    n = 1 if base.endswith('StillT2XStage1') else 4 if base.endswith('StillT2XStage4') else 0
    if n == 0:
        return False, 'no_stage'
    stage = f >= n + 1 if stress else (n + 1 <= f <= 61 or f >= n + 181)
    label = ('still_t2x_stage_guarded' if guard and not stress and f == 61 else 'still_t2x_stage') if stage else 'no_stage'
    return stage, label


def still_count(f, stress):
    if stress:
        return f
    return f if f <= 60 else 0 if f <= 180 else f - 180


def main():
    path, stress = sys.argv[1], '--stress' in sys.argv
    rows = defaultdict(dict)
    phase = defaultdict(dict)
    with open(path, encoding='utf-8', errors='replace') as fh:
        for r in csv.reader(fh):
            r = [x.strip() for x in r]
            while r and r[-1] == "":
                r.pop()
            if r and r[0] == 'mode_check':
                rows[r[1]][int(r[2])] = r
            if r and r[0] == 'phase_check':
                phase[r[1]][int(r[2])] = int(r[3])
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
        stages = [f for f in range(240) if f in frames and frames[f][5].startswith('still_t2x_stage')]
        guarded = [f for f in range(240) if f in frames and frames[f][5] == 'still_t2x_stage_guarded']
        if name.endswith('NowPhase') or name.endswith('NowHybrid'):
            n = int(name.rsplit('StillT2X', 1)[1][0])
            for f in range(240):
                s = still_count(f, stress)
                want = (int(s - 2 >= n) + int(s - 3 >= n)) if s >= n else -1     # -1: no stage frame
                if phase[name].get(f) != want:
                    bad.append((f, 'phase tests', phase[name].get(f), want))
        out[name] = {'frames': len(frames), 'mismatch': len(bad), 'first_mismatches': bad[:5],
                     'stage_frames': f'{len(stages)} ({stages[0]}..{stages[-1]})' if stages else '0', 'guarded_frames': guarded}
    print(json.dumps(out, indent=1))
    sys.exit(0 if all(v['mismatch'] == 0 and v['frames'] == 240 for v in out.values()) else 1)


if __name__ == '__main__':
    main()
