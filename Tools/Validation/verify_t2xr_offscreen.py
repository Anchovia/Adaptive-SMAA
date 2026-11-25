"""PNG identity checks for the demo with SMAA T2x-R and the off-screen history fix (b616dbc).

Identity is SHA-256 of the PNG file; every frame of the new capture must also pass the PNG chunk CRC check.
Required:
  1. SMAA T2x-R unchanged from the T2x-R branch (c34): T2xR-Ultra/High/Medium/Low, T2xR-Reset150 150..239,
     Switch-T2xR-O1X 0..239 and the T2x-R parts (0..89, 150..239) of Switch-T2xR-AT.
  2. Unchanged from the T2x-R branch, whose frames equal these references: SMAA 1X at four presets (c29), Temporal Off
     at four presets (c29 Adaptive 1X), and the still frames 0..59 of SMAA Adaptive + Temporal (Ultra: c28, High/Medium/
     Low: c30).
  3. SMAA Adaptive + Temporal equals the b616dbc build on the same timeline (c35 capture of
     validation/improved-smaa-demo-offscreen-history): AT-Ultra/High/Medium/Low 0..239. In the switch run, frames
     90..149 equal AT-Reset90 (no jitter or history carried over from T2x-R).
Informative: how many moving frames 60..239 of SMAA Adaptive + Temporal differ from the measured final combination
  (Ultra: c28) and from the baseline capture (High/Medium/Low: c30).

usage: python verify_t2xr_offscreen.py --capture <run> --t2xr <c34 run> --b616 <c35 run> --c28 <run> --c29-spatial <run>
           --c30 <run> --out <json>
"""
import argparse, functools, hashlib, json, struct, zlib
from pathlib import Path

FINAL = 'A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+HistoryVelocityPingPongCross5'
PRESETS = (('Ultra', 'A-1X'), ('High', 'A-High'), ('Medium', 'A-Medium'), ('Low', 'A-Low'))


@functools.lru_cache(maxsize=None)
def crc_ok(p):
    data = Path(p).read_bytes()
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        return False
    pos = 8
    while pos + 12 <= len(data):
        n = struct.unpack('>I', data[pos:pos + 4])[0]
        if pos + 12 + n > len(data) or zlib.crc32(data[pos + 4:pos + 8 + n]) & 0xffffffff != struct.unpack('>I', data[pos + 8 + n:pos + 12 + n])[0]:
            return False
        pos += 12 + n
    return pos == len(data)


@functools.lru_cache(maxsize=None)
def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def bridge(new, ref, frames):
    frames = list(frames)
    pairs = [(new / f'frame_{k:05d}.png', ref / f'frame_{k:05d}.png') for k in frames]
    missing = sum(1 for a, b in pairs if not a.is_file() or not b.is_file())
    if missing:
        return dict(new=str(new), reference=str(ref), frames=len(pairs), missing=missing, identical=0, crc_ok=0, pass_=False)
    same = [a for a, b in pairs if sha(str(a)) == sha(str(b))]
    good = sum(crc_ok(str(a)) for a, _ in pairs)
    first = next((a.name for a, b in pairs if a not in same), None)
    return dict(new=str(new), reference=str(ref), first=frames[0], last=frames[-1], frames=len(pairs), missing=0, identical=len(same),
                crc_ok=good, first_different=first, pass_=len(same) == len(pairs) and good == len(pairs))


def main():
    ap = argparse.ArgumentParser()
    for k in ('capture', 't2xr', 'b616', 'c28', 'c29-spatial', 'c30', 'out'):
        ap.add_argument('--' + k, required=True)
    a = ap.parse_args()
    cap, t2, b6, c28, s29, c30 = map(Path, (a.capture, a.t2xr, a.b616, a.c28, a.c29_spatial, a.c30))
    every = range(240)
    req = {}
    for preset in ('Ultra', 'High', 'Medium', 'Low'):
        req[f'1. T2xR-{preset} vs T2x-R branch'] = bridge(cap / f'T2xR-{preset}', t2 / f'T2xR-{preset}', every)
    req['1. T2xR-Reset150 150..239 vs T2x-R branch'] = bridge(cap / 'T2xR-Reset150', t2 / 'T2xR-Reset150', range(150, 240))
    req['1. Switch-T2xR-O1X 0..239 vs T2x-R branch'] = bridge(cap / 'Switch-T2xR-O1X', t2 / 'Switch-T2xR-O1X', every)
    req['1. Switch-T2xR-AT 0..89 vs T2x-R branch'] = bridge(cap / 'Switch-T2xR-AT', t2 / 'Switch-T2xR-AT', range(0, 90))
    req['1. Switch-T2xR-AT 150..239 vs T2x-R branch'] = bridge(cap / 'Switch-T2xR-AT', t2 / 'Switch-T2xR-AT', range(150, 240))
    for name in ('O-1X', 'O-High', 'O-Medium', 'O-Low'):
        req[f'2. {name} vs c29 (= T2x-R branch)'] = bridge(cap / name, s29 / name, every)
    for preset, ref in PRESETS:
        req[f'2. ATOff-{preset} vs c29 {ref} (= T2x-R branch)'] = bridge(cap / f'ATOff-{preset}', s29 / ref, every)
    req['2. AT-Ultra still 0..59 vs c28 (= T2x-R branch)'] = bridge(cap / 'AT-Ultra', c28 / FINAL, range(0, 60))
    for preset in ('High', 'Medium', 'Low'):
        req[f'2. AT-{preset} still 0..59 vs c30 (= T2x-R branch)'] = bridge(cap / f'AT-{preset}', c30 / f'AT-{preset}', range(0, 60))
    for preset in ('Ultra', 'High', 'Medium', 'Low'):
        req[f'3. AT-{preset} vs b616dbc build'] = bridge(cap / f'AT-{preset}', b6 / f'AT-{preset}', every)
    req['3. Switch-T2xR-AT 90..149 vs AT-Reset90'] = bridge(cap / 'Switch-T2xR-AT', cap / 'AT-Reset90', range(90, 150))
    info = {'AT-Ultra moving 60..239 vs c28 final combination': bridge(cap / 'AT-Ultra', c28 / FINAL, range(60, 240))}
    for preset in ('High', 'Medium', 'Low'):
        info[f'AT-{preset} moving 60..239 vs c30'] = bridge(cap / f'AT-{preset}', c30 / f'AT-{preset}', range(60, 240))
    summary = {'required_checks_pass': all(c['pass_'] for c in req.values()), 'required': req, 'informative': info}
    Path(a.out).parent.mkdir(parents=True, exist_ok=True)
    Path(a.out).write_text(json.dumps(summary, indent=1) + '\n', encoding='utf-8')
    for k, v in list(req.items()) + list(info.items()):
        print(f"{k}: {v['identical']}/{v['frames']} identical, crc {v['crc_ok']}, first different {v.get('first_different')}")
    print('required_checks_pass', summary['required_checks_pass'])


if __name__ == '__main__':
    main()
