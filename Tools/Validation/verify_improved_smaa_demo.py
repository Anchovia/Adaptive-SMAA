"""PNG identity of baseline/final-smaa-demo captures against the research captures.

Every compared frame must pass the PNG chunk CRC check in the new capture; identity is SHA-256 of the PNG file.
Required:
  SMAA 1X (O-1X, O-High, O-Medium, O-Low) and SMAA Adaptive (A-1X, A-High, A-Medium, A-Low), frames 0..239,
      against the SpatialCapture of tooling/adaptive-selected-cross5-minimal (c29).
  SMAA Adaptive + Temporal at Ultra (AT-Ultra), frames 0..239, against the research capture of the final
      temporal with the depth ping-pong (DepthEarlyP of experiment/still-phase-depth-pingpong, recaptured on
      experiment/still-phase-depth-mask-split) and against DepthEarly (depth copy), which has the same output.
  SMAA Adaptive + Temporal at every preset, frames 0 and 1 (the reset frame and the first still frame, neither
      jittered), against SMAA Adaptive of the same preset (c29).
Informative:
  AT-Ultra against the final combination without the still phase (c29), per part of the timeline.
  AT-High/Medium/Low have no temporal reference: how many of their frames differ from SMAA Adaptive of the
      same preset in the still parts (2..60, 181..239) and the moving part (61..180).

usage: python verify_improved_smaa_demo.py --capture <run> --research <run> --c29-temporal <run>
           --c29-spatial <run> --out <json>
"""
import argparse, hashlib, json, struct, zlib
from pathlib import Path

FINAL = 'A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+HistoryVelocityPingPongCross5'
EARLY = FINAL + '+StillT2X2SwapPhaseDepthEarly'


def crc_ok(p):
    data = p.read_bytes()
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        return False
    pos = 8
    while pos + 12 <= len(data):
        n = struct.unpack('>I', data[pos:pos + 4])[0]
        if pos + 12 + n > len(data) or zlib.crc32(data[pos + 4:pos + 8 + n]) & 0xffffffff != struct.unpack('>I', data[pos + 8 + n:pos + 12 + n])[0]:
            return False
        pos += 12 + n
    return pos == len(data)


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def bridge(new, ref, frames):
    names = [f'frame_{i:05d}.png' for i in frames]
    missing = [n for n in names if not (new / n).is_file() or not (ref / n).is_file()]
    if missing:
        return dict(new=str(new), reference=str(ref), frames=len(names), missing=len(missing), identical=0, crc_ok=0, pass_=False)
    # A difference is read twice: this PC has a known RAM fault.
    same = [n for n in names if sha(new / n) == sha(ref / n) or sha(new / n) == sha(ref / n)]
    good = sum(crc_ok(new / n) for n in names)
    return dict(new=str(new), reference=str(ref), frames=len(names), missing=0, identical=len(same), crc_ok=good,
                first_different=next((n for n in names if n not in same), None), pass_=len(same) == len(names) and good == len(names))


def main():
    ap = argparse.ArgumentParser()
    for k in ('capture', 'research', 'c29-temporal', 'c29-spatial', 'out'):
        ap.add_argument('--' + k, required=True)
    a = ap.parse_args()
    cap, research, t29, s29 = map(Path, (a.capture, a.research, a.c29_temporal, a.c29_spatial))
    all_frames = range(240)
    parts = {'frames 0-1': range(0, 2), 'still 2-60': range(2, 61), 'moving 61-180': range(61, 181), 'still 181-239': range(181, 240)}
    checks = {}
    for name in ('O-1X', 'O-High', 'O-Medium', 'O-Low', 'A-1X', 'A-High', 'A-Medium', 'A-Low'):
        checks[f'{name} vs c29'] = bridge(cap / name, s29 / name, all_frames)
    checks['AT-Ultra vs research DepthEarlyP'] = bridge(cap / 'AT-Ultra', research / (EARLY + 'P'), all_frames)
    checks['AT-Ultra vs research DepthEarly'] = bridge(cap / 'AT-Ultra', research / EARLY, all_frames)
    presets = (('Ultra', 'A-1X'), ('High', 'A-High'), ('Medium', 'A-Medium'), ('Low', 'A-Low'))
    for preset, ref in presets:
        checks[f'AT-{preset} frames 0-1 vs c29 {ref}'] = bridge(cap / f'AT-{preset}', s29 / ref, parts['frames 0-1'])
    info = {}
    for part, frames in parts.items():
        info[f'AT-Ultra {part} vs c29 final combination (no still phase)'] = bridge(cap / 'AT-Ultra', t29 / FINAL, frames)
    for preset, ref in presets:
        for part in ('still 2-60', 'moving 61-180', 'still 181-239'):
            info[f'AT-{preset} {part} vs c29 {ref}'] = bridge(cap / f'AT-{preset}', s29 / ref, parts[part])
    summary = {'required_checks_pass': all(c['pass_'] for c in checks.values()), 'required': checks, 'informative': info}
    Path(a.out).parent.mkdir(parents=True, exist_ok=True)
    Path(a.out).write_text(json.dumps(summary, indent=1) + '\n', encoding='utf-8')
    for k, v in list(checks.items()) + list(info.items()):
        print(f"{k}: {v['identical']}/{v['frames']} identical, crc {v['crc_ok']}, first different {v.get('first_different')}")
    print('required_checks_pass', summary['required_checks_pass'])


if __name__ == '__main__':
    main()
