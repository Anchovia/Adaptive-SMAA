"""Checks the measured GPU's rounding rules (used by FUSED_VELOCITY 5) against the two D3D11 probes' outputs.

texcoord: texcoord_interpolation_probe.exe <W> <H> <file> writes the interpolated TEXCOORD0 of the framework's and
  SMAA's full-screen triangles. Rule for the framework triangle (the velocity pass's): per axis
  step = RZ(2 * other size * 2 * RN(1 / (2W * 2H))), texcoord = RZ((pixel + 0.5) * step); RZ toward zero, RN to nearest.
filter: velocity_filter_probe.exe <W> <H> <n> <seed> <prefix> [tex coords] writes an R16G16_FLOAT texture, float32
  coordinates and the linear sampler's results. Rule: coordinate floored to 21 fractional bits, times the size, minus
  0.5, to 8 fractional bits rounded half up; w11 = (tx * ty + 128) >> 8, w10 = tx - w11, w01 = ty - w11,
  w00 = 256 - tx - ty + w11; per channel the texels of nonzero weight aligned to the largest float16 exponent E
  (subnormals as -14), truncated toward zero to multiples of 2^(E - 14), summed exactly, divided by 256 and rounded to
  float16 to nearest with ties away from zero.

usage: python check_velocity_hardware_rules.py texcoord <file> <W> <H>
       python check_velocity_hardware_rules.py filter <prefix> <W> <H>
"""
import math, sys
from fractions import Fraction as F
import numpy as np


def round_fraction(fr, mode):
    """A positive Fraction to float32 (as a Fraction): 'rz' toward zero, 'rn' to nearest even."""
    if fr == 0:
        return F(0)
    a, e = fr, 0
    while a >= 2:
        a /= 2; e += 1
    while a < 1:
        a *= 2; e -= 1
    s = a * (1 << 23); m = math.floor(s); rem = s - m
    if mode == 'rn':
        m += (rem > F(1, 2)) or (rem == F(1, 2) and m % 2 == 1)
    return F(m, 1 << 23) * F(2) ** e


def texcoord_rule(W, H):
    r = round_fraction(F(1, 4 * W * H), 'rn')
    step_u, step_v = round_fraction(4 * H * r, 'rz'), round_fraction(4 * W * r, 'rz')
    u = np.array([float(round_fraction(F(2 * i + 1, 2) * step_u, 'rz')) for i in range(W)], dtype=np.float32)
    v = np.array([float(round_fraction(F(2 * i + 1, 2) * step_v, 'rz')) for i in range(H)], dtype=np.float32)
    return u, v


def half_units(h):
    """float16 array -> exact integers in units of 2^-24."""
    b = h.view(np.uint16).astype(np.int64); s = np.where(b & 0x8000, -1, 1); e = (b >> 10) & 0x1f; m = b & 0x3ff
    return s * np.where(e == 0, m, (m | 0x400) << np.maximum(e - 1, 0))


def half_exponent(h):
    b = h.view(np.uint16).astype(np.int64); e = (b >> 10) & 0x1f; m = b & 0x3ff
    return np.where((e == 0) & (m == 0), -100, np.where(e == 0, -14, e - 15))


def to_half_ties_away(X, scale_bits):
    """X * 2^-(24 + scale_bits), exact integers -> float16, to nearest, ties away from zero."""
    out = np.empty(X.shape, dtype=np.float16); flat = out.ravel()
    for i, x in enumerate(X.ravel().tolist()):
        a = abs(x)
        if a == 0:
            flat[i] = 0.0; continue
        e = max(a.bit_length() - 1 - (24 + scale_bits), -14)
        sh = e - 10 + 24 + scale_bits
        m = (a + (1 << (sh - 1))) >> sh if sh > 0 else a << -sh
        flat[i] = math.copysign(math.ldexp(m, e - 10), x)
    return out


def filter_rule(tex, coords):
    """tex: H x W float16 (one channel), coords: N x 2 float32 -> N float16."""
    H, W = tex.shape
    q = np.floor(coords.astype(np.float64) * 2 ** 21) / 2 ** 21 * np.array([W, H]) - 0.5
    p = np.floor(q * 256 + 0.5).astype(np.int64); i = p >> 8; t = p & 255
    ix = np.stack([i[:, 0], i[:, 0] + 1], 1).clip(0, W - 1); iy = np.stack([i[:, 1], i[:, 1] + 1], 1).clip(0, H - 1)
    vals = np.stack([tex[iy[:, y], ix[:, x]] for y in (0, 1) for x in (0, 1)], 1)
    tx, ty = t[:, 0], t[:, 1]; w11 = (tx * ty + 128) >> 8
    w = np.stack([256 - tx - ty + w11, tx - w11, ty - w11, w11], 1)
    u = half_units(vals); top = np.where(w > 0, half_exponent(vals), -100).max(1)
    step = np.left_shift(np.int64(1), np.maximum(top + 10, 0))[:, None]   # 2^(E - 14) in units of 2^-24
    return to_half_ties_away(((np.sign(u) * (np.abs(u) // step) * step) * w).sum(1), 8)


def main():
    kind, path, W, H = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
    if kind == 'texcoord':
        a = np.fromfile(path, dtype=np.uint32).reshape(2, H, W, 2).view(np.float32)
        u, v = texcoord_rule(W, H)
        print(f'{W}x{H} framework triangle: u mismatch {int((a[0, ..., 0] != u[None, :]).sum())}, '
              f'v mismatch {int((a[0, ..., 1] != v[:, None]).sum())} of {W * H}; '
              f'SMAA triangle equal u {np.mean(a[1, ..., 0] == a[0, ..., 0]) * 100:.1f}%, v {np.mean(a[1, ..., 1] == a[0, ..., 1]) * 100:.1f}%')
    else:
        tex = np.fromfile(path + '_tex.bin', dtype=np.uint16).reshape(H, W, 2).view(np.float16)
        co = np.fromfile(path + '_coord.bin', dtype=np.float32).reshape(-1, 2)
        out = np.fromfile(path + '_out.bin', dtype=np.float32).reshape(-1, 2)
        for ch in (0, 1):
            r = filter_rule(tex[..., ch], co).astype(np.float32)
            print(f'{W}x{H} channel {ch}: mismatch {int((r != out[:, ch]).sum())} of {len(co)}')


if __name__ == '__main__':
    main()
