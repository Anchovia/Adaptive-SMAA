// SMAA T2x-R with its resolve inside the neighborhood blending pass (built with SMAA_REPROJECTION 1).
// SMAA's T2x-R writes the spatial frame (with the packed velocity alpha) to a history texture and resolves it in a
// second full-screen pass against the previous spatial frame. Here the neighborhood pass writes the same spatial frame
// to the history (SV_TARGET1) and the resolved colour to the output (SV_TARGET0); the resolve reads this frame's colour
// as it would come back from the RGBA8 sRGB history texture, so the arithmetic is that of SMAAResolvePS.
#include "SMAAWrapper.hlsl"

float3 FusedLinearToSRGB(float3 c) {
    c = saturate(c);
    return lerp(1.055 * pow(c, 1.0 / 2.4) - 0.055, 12.92 * c, step(c, 0.0031308));
}
float3 FusedSRGBToLinear(float3 c) {
    return lerp(pow((c + 0.055) / 1.055, 2.4), c / 12.92, step(c, 0.04045));
}
// RGBA8_UNORM_SRGB history round trip as the GPU does it, measured with Tools/Validation/srgb_rounding_probe.cpp on the
// RTX 3060 Ti (2^24 random writes predicted without error). The GPU rounds with reduced precision, so neither the store
// nor the read follows the exact sRGB curve. Table FusedHistoryRounding.h at t11 (512 float4); another GPU may need its
// own table. Element k holds the smallest float stored as k+1 and the values read for k and k+1. The measured thresholds
// lie 0.400..0.600 (colour) and 0.440..0.563 (alpha) codes above k, so k = floor(estimate - bias) with the bias just
// under the smallest offset leaves only k or k+1, and one fetch decides. A buffer goes through the texture cache; an
// immediate constant buffer indexed per pixel was 0.08 ms slower in Bistro.
Buffer<float4> fusedHistoryRounding : register(t11);
float FusedRoundTripChannel(float x, float estimate, float bias, uint base) {
    const float4 e = fusedHistoryRounding[base + uint(clamp(floor(estimate - bias), 0.0, 254.0))];
    return x >= e.x ? e.z : e.y;
}
// The value the history texture returns after this colour was written to it. The resolve weight is a steep function of
// the two alphas, so one alpha code moves the output by up to about 20 levels: the alpha follows the measured table.
// FUSED_COLOUR 0 keeps the colour unrounded (a colour code moves the output by at most one level), 1 rounds it with the
// table as well (byte-equal to T2x-R, one fetch and the sRGB curve per channel). With the previous frame's camera every
// alpha is 0 and its fetch is skipped.
#ifndef FUSED_COLOUR
#define FUSED_COLOUR 0
#endif
float4 FusedHistoryRoundTrip(float4 c) {
    c = saturate(c);
    float alpha = 0.0;
    [branch] if (c.a > 0.0) alpha = FusedRoundTripChannel(c.a, c.a * 255.0, 0.43, 256);
#if FUSED_COLOUR
    const float3 estimate = FusedLinearToSRGB(c.rgb) * 255.0;
    c.rgb = float3(FusedRoundTripChannel(c.r, estimate.r, 0.39, 0), FusedRoundTripChannel(c.g, estimate.g, 0.39, 0), FusedRoundTripChannel(c.b, estimate.b, 0.39, 0));
#endif
    return float4(c.rgb, alpha);
}

// FUSED_VELOCITY 5 (O/A-FRDE, experiment/fused-depth-velocity-diagnostic, Docs/Fused-Depth-Velocity-Exact): frames whose
// camera moved compute the camera velocity in this pass from this frame's depth (t13) and the reprojection constants
// (b1) instead of reading the velocity pass's texture, reproducing on the measured GPU (RTX 3060 Ti) bit for bit what
// the velocity pass writes and the linear sampler reads: the texcoord that pass interpolates (FusedPassTexcoord), the
// float16 store that truncates (f32tof16 truncates as well) and the R16G16_FLOAT filter (FusedLinearFilter). Other GPUs
// may round these differently. Frames with the previous frame's camera use variant 0 (the cleared texture), as FR does.
#ifndef FUSED_VELOCITY
#define FUSED_VELOCITY 0
#endif
#if FUSED_VELOCITY == 5
#if FUSED_EDGE_SELECTIVE
#error FUSED_VELOCITY 5 is for T2x-R Fast only
#endif
#ifndef FUSED_TEXCOORD_STEP
#error FUSED_TEXCOORD_STEP (set by SMAA.cpp) is needed by FUSED_VELOCITY 5
#endif
Texture2D fusedVelocityDepth : register(t13);
// The camera velocity at this pixel before the float16 rounding, as DX10_SMAAGenerateCameraVelocityPS computes it
// from the texcoord it is given.
float2 FusedDepthVelocityUnrounded(int2 pixel, float2 texcoord) {
    float depth = fusedVelocityDepth.Load(int3(pixel, 0)).r;
    float4 currentClip = float4(texcoord.x * 2.0 - 1.0, 1.0 - texcoord.y * 2.0, depth, 1.0);
    float4 worldPosition = mul(g_SMAAReprojection.CurrentViewProjInv, currentClip);
    worldPosition /= worldPosition.w;
    float4 currentUnjitteredClip = mul(g_SMAAReprojection.CurrentUnjitteredViewProj, worldPosition);
    float4 previousClip = mul(g_SMAAReprojection.PreviousViewProj, worldPosition);
    float2 currentUnjitteredNDC = currentUnjitteredClip.xy / currentUnjitteredClip.w;
    float2 previousNDC = previousClip.xy / previousClip.w;
    float2 currentUnjitteredUV = float2(currentUnjitteredNDC.x * 0.5 + 0.5, 0.5 - currentUnjitteredNDC.y * 0.5);
    float2 previousUV = float2(previousNDC.x * 0.5 + 0.5, 0.5 - previousNDC.y * 0.5);
    return currentUnjitteredUV - previousUV;
}
// float32 to float16 bits to nearest with ties away from zero, subnormals kept.
uint FusedHalfBitsTiesAway(float x) {
    const uint f = asuint(x), sign = (f >> 16) & 0x8000, e = (f >> 23) & 0xff;
    uint m = f & 0x7fffff;
    const int he = int(e) - 112;
    if (he >= 31) return sign | 0x7c00;
    uint shift = 13, base = sign | (uint(max(he, 0)) << 10);
    if (he <= 0) {
        if (he < -10) return sign;
        m |= 0x800000;
        shift = uint(14 - he);
    }
    const uint rem = m & ((1u << shift) - 1u);
    return (base | (m >> shift)) + (rem >= (1u << (shift - 1u)) ? 1u : 0u);
}
// 2^k for k in -126..127, exact.
float FusedPow2(int k) { return asfloat(uint(k + 127) << 23); }
// a * b rounded toward zero (a, b positive and normal, the product normal).
float FusedMulTowardZero(float a, float b) {
    const float p = a * b;   // to nearest
    const uint ua = asuint(a), ub = asuint(b), up = asuint(p);
    const uint ma = (ua & 0x7fffff) | 0x800000, mb = (ub & 0x7fffff) | 0x800000, mp = (up & 0x7fffff) | 0x800000;
    // p lies above a * b when mp * 2^s > ma * mb, s = exponent(p) - exponent(a) - exponent(b) + 150 (23 or 24). The
    // difference is below 2^23 in magnitude, so the low 32 bits of both sides decide it.
    const uint s = ((up >> 23) & 0xff) + 150 - ((ua >> 23) & 0xff) - ((ub >> 23) & 0xff);
    return asint((mp << s) - ma * mb) > 0 ? asfloat(up - 1) : p;
}
// The texcoord the velocity pass gets at this pixel from the framework's full-screen triangle on the measured GPU:
// (pixel + 0.5) * step rounded toward zero, step = (2 * height, 2 * width) * RN(1 / (2 width * 2 height)) rounded
// toward zero (FUSED_TEXCOORD_STEP from SMAA.cpp). SMAA's own triangle interpolates another v, so this pass's
// texcoord.y cannot stand in for it.
float2 FusedPassTexcoord(int2 pixel) {
    const float2 step = FUSED_TEXCOORD_STEP;
    return float2(FusedMulTowardZero(float(pixel.x) + 0.5, step.x), FusedMulTowardZero(float(pixel.y) + 0.5, step.y));
}
// What the velocity texture holds at this pixel (clamped to the screen).
float2 FusedDepthVelocity(int2 pixel) {
    pixel = clamp(pixel, int2(0, 0), int2(SMAA_RT_METRICS.zw) - 1);
    return f16tof32(f32tof16(FusedDepthVelocityUnrounded(pixel, FusedPassTexcoord(pixel))));
}
// The linear sampler's read of an R16G16_FLOAT texture on the measured GPU (Tools/Validation/velocity_filter_probe.cpp
// on the diagnostic branch, exact on random texels and coordinates): the coordinate to 21 fractional bits, to texels
// minus half a texel, to 8 fractional bits rounded half up (FusedLinearFilterTexel); the corner weights
// w11 = t.x * t.y / 256 rounded half up and its complements in its row and column (sum 256); per channel the texels of
// nonzero weight aligned to the largest exponent with 4 more bits, truncated toward zero, summed exactly and rounded to
// float16 to nearest with ties away from zero.
int2 FusedLinearFilterTexel(float2 coord, out int2 t) {
    const int2 size = int2(SMAA_RT_METRICS.zw), c = int2(floor(coord * 2097152.0)), high = c >> 13, low = c & 8191;
    const int2 p = high * size + ((low * size + 4096) >> 13) - 128;   // floor(c * size / 2^13 + 0.5) - 128
    t = p & 255;
    return p >> 8;
}
float FusedLinearFilterChannel(float4 v, int4 w) {
    const int4 e = max(int4((asuint(v) >> 23) & 0xff) - 127, -14);
    const int4 used = (w > 0 && v != 0.0) ? e : -1000;
    const int top = max(max(used.x, used.y), max(used.z, used.w));
    if (top < -14) return 0.0;
    const int4 q = int4(v * FusedPow2(14 - top));   // toward zero
    const int sum = q.x * w.x + q.y * w.y + q.z * w.z + q.w * w.w;
    return f16tof32(FusedHalfBitsTiesAway(float(sum) * FusedPow2(top - 22)));
}
// FusedLinearFilter on depth velocities at coord; texels of zero weight are not computed.
float2 FusedDepthVelocityFiltered(float2 coord) {
    int2 t;
    const int2 i = FusedLinearFilterTexel(coord, t);
    const int w11 = (t.x * t.y + 128) >> 8;
    const int4 w = int4(256 - t.x - t.y + w11, t.x - w11, t.y - w11, w11);   // texels 00, 10, 01, 11
    float2 v00 = float2(0.0, 0.0), v10 = v00, v01 = v00, v11 = v00;
    [branch] if (w.x > 0) v00 = FusedDepthVelocity(i);
    [branch] if (w.y > 0) v10 = FusedDepthVelocity(i + int2(1, 0));
    [branch] if (w.z > 0) v01 = FusedDepthVelocity(i + int2(0, 1));
    [branch] if (w.w > 0) v11 = FusedDepthVelocity(i + int2(1, 1));
    return float2(FusedLinearFilterChannel(float4(v00.x, v10.x, v01.x, v11.x), w),
                  FusedLinearFilterChannel(float4(v00.y, v10.y, v01.y, v11.y), w));
}
// SMAANeighborhoodBlendingPS with SMAA_REPROJECTION, its velocity reads replaced by the depth velocity; also returns
// the velocity at this pixel for the resolve (the point read at texcoord is this pixel's texel).
float4 FusedNeighborhood(int2 pixel, float2 texcoord, float4 offset, out float2 pixelVelocity) {
    pixelVelocity = FusedDepthVelocity(pixel);
    float4 a;
    a.x = SMAASample(blendTex, offset.xy).a; // Right
    a.y = SMAASample(blendTex, offset.zw).g; // Top
    a.wz = SMAASample(blendTex, texcoord).xz; // Bottom / Left
    SMAA_BRANCH
    if (dot(a, float4(1.0, 1.0, 1.0, 1.0)) < 1e-5) {
        float4 color = SMAASampleLevelZero(colorTex, texcoord);
        color.a = sqrt(5.0 * length(pixelVelocity));
        return color;
    } else {
        bool h = max(a.x, a.z) > max(a.y, a.w); // max(horizontal) > max(vertical)
        float4 blendingOffset = float4(0.0, a.y, 0.0, a.w);
        float2 blendingWeight = a.yw;
        SMAAMovc(bool4(h, h, h, h), blendingOffset, float4(a.x, 0.0, a.z, 0.0));
        SMAAMovc(bool2(h, h), blendingWeight, a.xz);
        blendingWeight /= dot(blendingWeight, float2(1.0, 1.0));
        float4 blendingCoord = mad(blendingOffset, float4(SMAA_RT_METRICS.xy, -SMAA_RT_METRICS.xy), texcoord.xyxy);
        float4 color = blendingWeight.x * SMAASampleLevelZero(colorTex, blendingCoord.xy);
        color += blendingWeight.y * SMAASampleLevelZero(colorTex, blendingCoord.zw);
        float2 velocity = blendingWeight.x * FusedDepthVelocityFiltered(blendingCoord.xy);
        velocity += blendingWeight.y * FusedDepthVelocityFiltered(blendingCoord.zw);
        color.a = sqrt(5.0 * length(velocity));
        return color;
    }
}
#endif

#if FUSED_EDGE_SELECTIVE
// Edge T2x-R (FUSED_EDGE_SELECTIVE 1): SMAA T2x's paired jitter stays on in every frame, but only pixels next to an
// SMAA edge take the resolve; every other pixel shows this frame's spatial colour. A pixel is next to an edge when it
// holds an edge flag (SMAA stores left and top edges in R and G) or its right neighbour has a left edge or its lower
// neighbour has a top edge, i.e. both pixels of every edge. The jitter moves both of them, so marking only the pixel
// with the flag (as the selected route does) would leave the other one alternating. The current and the
// camera-reprojected previous raw edges both count: each holds one jitter phase, so an edge found in one phase only
// still selects its pixels in both. EDGE_SELECT_SIDES 3 widens the selection to the 3x3 neighbourhood of every
// flagged pixel (it contains both sides and the diagonal neighbours, which the diagonal jitter also changes at corners).
// EDGE_SELECT_SIDES 1 keeps only the flagged pixel and EDGE_SELECT_PREVIOUS 0 drops the previous edges (ablations).
//
// EDGE_SELECT_DETAIL 1 also selects detail that the jitter changes but SMAA does not mark (texture and highlights below the
// edge threshold): a pixel whose previous colour differs from this frame's by more than EDGE_DETAIL_THRESHOLD and lies in
// the range of this frame's 3x3 input colours (widened by EDGE_DETAIL_TOLERANCE). The other jitter phase samples the same
// surface half a pixel away, so its colour stays in that range; a disoccluded or moving surface usually does not, and
// those pixels stay unselected. Compared in square-root space (close to the display encoding).
// EDGE_DETAIL_RANGE 9 tests the 3x3 range, 5 the centre and its four axis neighbours (cheaper), 0 no range at all but an
// upper bound EDGE_DETAIL_MAX on the difference (no extra reads; the history is the previous spatial frame, so a wrong
// pick blends in one frame of another surface at most). The history is the spatial frame, as in SMAA T2x-R, so the selection never feeds back.
#ifndef EDGE_SELECT_SIDES
#define EDGE_SELECT_SIDES 2
#endif
#ifndef EDGE_SELECT_PREVIOUS
#define EDGE_SELECT_PREVIOUS 1
#endif
#ifndef EDGE_SELECT_DETAIL
#define EDGE_SELECT_DETAIL 0
#endif
#ifndef EDGE_DETAIL_THRESHOLD
#define EDGE_DETAIL_THRESHOLD (3.0 / 255.0)
#endif
#ifndef EDGE_DETAIL_RANGE
#define EDGE_DETAIL_RANGE 9
#endif
#ifndef EDGE_DETAIL_MAX
#define EDGE_DETAIL_MAX (32.0 / 255.0)
#endif
#ifndef EDGE_DETAIL_TOLERANCE
#define EDGE_DETAIL_TOLERANCE (1.0 / 255.0)
#endif
// EDGE_PHASE_CHECK 1: same-phase colour check (Killzone Shadow Fall, Valient 2014; HRAA, Drobot 2014; Filmic SMAA, Jimenez
// 2016 compare frames N and N-2). The code runs this variant only while frames t, t-1 and t-2 have the same camera; with
// another camera it uses the variant without the check. The paired jitter alternates two phases, so frames t and t-2 are
// drawn with the same projection, and a selected pixel whose spatial colour differs from frame t-2 has changed without
// a camera velocity (an object that moves under a still camera, which camera-only reprojection cannot follow). Such a
// pixel keeps this frame's colour, and so does a pixel whose previous frame was marked: the previous frame then differed
// from frame t-3, so the history itself may hold the old position. The mark is the spatial alpha (the velocity alpha,
// zero under a still camera, so a marked pixel also takes weight 0 in the first frame after the camera moves again).
// Frame t-2 is 8-bit sRGB and this frame's colour is not rounded yet: the check compares sRGB-encoded values with a
// tolerance, as the selected route's still phase does.
//
// EDGE_PHASE_CHECK 2 (edge variant 6, the frames where variant 5 cannot run because the camera moved in t-2..t): the same
// comparison with frame t-2 reprojected by the camera. This pixel's world position (this frame's depth) is projected with
// frame t-2's unjittered view-projection; both frames have the same jitter, so the position in frame t-2's image is
// texcoord minus (current unjittered UV - t-2 UV), as the T2x-R velocity is applied. A static surface comes back in the
// 2x2 texels around that position (the camera moved the pixel grid, not the surface), so the pixel counts as changed when
// its colour lies outside their per-channel range by more than EDGE_MOTION_TOLERANCE (square-root space, close to the
// display encoding). A moving object or the surface it uncovers does not: such a pixel keeps this frame's colour. The
// mark is the spatial alpha set to 1 (the velocity alpha stays far below 0.5: 0.5 is a motion of about 96 pixels per
// frame at 1920 wide), so the next frame's velocity weight and its explicit test reject this pixel's history too. A
// position outside the screen in frame t-2 is not tested (as variant 4). Needs this frame's depth (t13) and the
// reprojection constants (b1).
// EDGE_PHASE_REVERSE 1 (edge variant 7): a pixel outside that range still counts as unchanged when frame t-2's colour
// there (the nearest texel) lies inside the per-channel range of this frame's input colour around the pixel (3x3, same
// tolerance). A static line thinner than a pixel can be hit by this frame's samples and missed by frame t-2's (the pixel
// grid moved with the camera): this frame's colour is then the line and frame t-2's the surface behind it, which this
// frame's neighbourhood still shows. On a moving object frame t-2 shows the object where this frame shows the background
// (or the reverse), which the 3x3 neighbourhood does not contain except within about a pixel of the object's edge. The
// reverse test runs only for pixels that failed the first one.
//
// EDGE_PHASE_CHECK 3 (edge variant 8, the frames where variant 5 cannot run): a two-sided neighbourhood test against the
// history itself (frame t-1 at the camera-reprojected position, the texel the resolve mixes in). The history counts as
// wrong when this frame's colour lies outside the per-channel range of the 2x2 history texels around that position AND
// the history colour lies outside the per-channel range of this frame's input colour around the pixel (3x3), both with
// EDGE_MOTION_TOLERANCE in square-root space. One side alone fails on static detail: the two frames have different jitter
// phases, so a line thinner than a pixel can be hit by one frame's samples and missed by the other's, and each side then
// still contains the other's colour. A moving object (camera-only velocity) or the background it uncovers fails both
// sides except within about a pixel of its edge. Such a pixel keeps this frame's colour (weight 0).
//
// EDGE_PHASE_CHECK 4 (edge variant 9, the frames whose camera moved in t-2..t): the history counts as wrong only when both
// tests fail, variant 8's against the history (frame t-1) and variant 7's against frame t-2 reprojected by the camera.
// Each one alone also fails on static content: the t-1 test on fine texture seen at a grazing angle (different jitter
// phases sample different texels), the t-2 test in the band that became visible behind a near edge one frame before
// (frame t-2 still shows the near surface there, while the history is already right). A moving object fails both. A
// position outside the screen in frame t-2 counts as consistent. The four range tests run in order of cost and stop at
// the first one that passes.
#ifndef EDGE_PHASE_CHECK
#define EDGE_PHASE_CHECK 0
#endif
#define EDGE_PHASE_TOLERANCE (1.5 / 255.0)
#ifndef EDGE_MOTION_TOLERANCE
#define EDGE_MOTION_TOLERANCE (2.0 / 255.0)
#endif
#ifndef EDGE_PHASE_REVERSE
#define EDGE_PHASE_REVERSE 0
#endif
Texture2D fusedPrevious2 : register(t12);
Texture2D fusedDepth : register(t13);
#if EDGE_PHASE_CHECK == 3
bool FusedHistoryInconsistent(int2 p, float2 historyUV, float3 colour, float3 history) {
    const int2 b = int2(floor(historyUV * SMAA_RT_METRICS.zw - 0.5)), last = int2(SMAA_RT_METRICS.zw) - 1;
    float3 lo = 1.0, hi = 0.0;
    [unroll] for (int i = 0; i < 4; ++i) {
        const float3 s = sqrt(saturate(colorTexPrev.Load(int3(clamp(b + int2(i & 1, i >> 1), int2(0, 0), last), 0)).rgb));
        lo = min(lo, s); hi = max(hi, s);
    }
    const float3 a = sqrt(saturate(colour));
    if (all(a >= lo - EDGE_MOTION_TOLERANCE) && all(a <= hi + EDGE_MOTION_TOLERANCE))
        return false;
    const float3 h = sqrt(saturate(history));
    float3 clo = 1.0, chi = 0.0;
    [unroll] for (int y = -1; y <= 1; ++y)
        [unroll] for (int x = -1; x <= 1; ++x) {
            const float3 s = sqrt(saturate(colorTex.Load(int3(clamp(p + int2(x, y), int2(0, 0), last), 0)).rgb));
            clo = min(clo, s); chi = max(chi, s);
        }
    return any(h < clo - EDGE_MOTION_TOLERANCE) || any(h > chi + EDGE_MOTION_TOLERANCE);
}
#endif
#if EDGE_PHASE_CHECK == 4
bool FusedInRange2x2(Texture2D t, float2 uv, float3 a) {
    const int2 b = int2(floor(uv * SMAA_RT_METRICS.zw - 0.5)), last = int2(SMAA_RT_METRICS.zw) - 1;
    float3 lo = 1.0, hi = 0.0;
    [unroll] for (int i = 0; i < 4; ++i) {
        const float3 s = sqrt(saturate(t.Load(int3(clamp(b + int2(i & 1, i >> 1), int2(0, 0), last), 0)).rgb));
        lo = min(lo, s); hi = max(hi, s);
    }
    return all(a >= lo - EDGE_MOTION_TOLERANCE) && all(a <= hi + EDGE_MOTION_TOLERANCE);
}
bool FusedMovingGhost(int2 p, float2 texcoord, float2 historyUV, float3 colour, float3 history) {
    const int2 last = int2(SMAA_RT_METRICS.zw) - 1;
    const float3 a = sqrt(saturate(colour));
    if (FusedInRange2x2(colorTexPrev, historyUV, a))
        return false;
    float3 clo = 1.0, chi = 0.0;
    [unroll] for (int y = -1; y <= 1; ++y)
        [unroll] for (int x = -1; x <= 1; ++x) {
            const float3 s = sqrt(saturate(colorTex.Load(int3(clamp(p + int2(x, y), int2(0, 0), last), 0)).rgb));
            clo = min(clo, s); chi = max(chi, s);
        }
    const float3 h = sqrt(saturate(history));
    if (all(h >= clo - EDGE_MOTION_TOLERANCE) && all(h <= chi + EDGE_MOTION_TOLERANCE))
        return false;
    const float depth = fusedDepth.Load(int3(p, 0)).r;
    float4 world = mul(g_SMAAReprojection.CurrentViewProjInv, float4(texcoord.x * 2.0 - 1.0, 1.0 - texcoord.y * 2.0, depth, 1.0));
    world /= world.w;
    const float4 c = mul(g_SMAAReprojection.CurrentUnjitteredViewProj, world);
    const float4 q = mul(g_SMAAReprojection.PreviousViewProj2, world);
    const float2 currentUV = float2(c.x / c.w * 0.5 + 0.5, 0.5 - c.y / c.w * 0.5);
    const float2 phaseUV = texcoord - (currentUV - float2(q.x / q.w * 0.5 + 0.5, 0.5 - q.y / q.w * 0.5));
    if (any(phaseUV < 0.0) || any(phaseUV >= 1.0) || FusedInRange2x2(fusedPrevious2, phaseUV, a))
        return false;
    const float3 n = sqrt(saturate(fusedPrevious2.Load(int3(clamp(int2(phaseUV * SMAA_RT_METRICS.zw), int2(0, 0), last), 0)).rgb));
    return any(n < clo - EDGE_MOTION_TOLERANCE) || any(n > chi + EDGE_MOTION_TOLERANCE);
}
#endif
#if EDGE_PHASE_CHECK == 2
bool FusedChangedSincePhase(int2 p, float2 texcoord, float3 colour) {
    const float depth = fusedDepth.Load(int3(p, 0)).r;
    float4 world = mul(g_SMAAReprojection.CurrentViewProjInv, float4(texcoord.x * 2.0 - 1.0, 1.0 - texcoord.y * 2.0, depth, 1.0));
    world /= world.w;
    const float4 c = mul(g_SMAAReprojection.CurrentUnjitteredViewProj, world);
    const float4 q = mul(g_SMAAReprojection.PreviousViewProj2, world);
    const float2 currentUV = float2(c.x / c.w * 0.5 + 0.5, 0.5 - c.y / c.w * 0.5);
    const float2 phaseUV = texcoord - (currentUV - float2(q.x / q.w * 0.5 + 0.5, 0.5 - q.y / q.w * 0.5));
    if (any(phaseUV < 0.0) || any(phaseUV >= 1.0))
        return false;
    const int2 b = int2(floor(phaseUV * SMAA_RT_METRICS.zw - 0.5)), last = int2(SMAA_RT_METRICS.zw) - 1;
    float3 lo = 1.0, hi = 0.0;
    [unroll] for (int i = 0; i < 4; ++i) {
        const float3 s = sqrt(saturate(fusedPrevious2.Load(int3(clamp(b + int2(i & 1, i >> 1), int2(0, 0), last), 0)).rgb));
        lo = min(lo, s); hi = max(hi, s);
    }
    const float3 a = sqrt(saturate(colour));
    if (all(a >= lo - EDGE_MOTION_TOLERANCE) && all(a <= hi + EDGE_MOTION_TOLERANCE))
        return false;
#if EDGE_PHASE_REVERSE
    const float3 n = sqrt(saturate(fusedPrevious2.Load(int3(clamp(int2(phaseUV * SMAA_RT_METRICS.zw), int2(0, 0), last), 0)).rgb));
    float3 clo = 1.0, chi = 0.0;
    [unroll] for (int y = -1; y <= 1; ++y)
        [unroll] for (int x = -1; x <= 1; ++x) {
            const float3 s = sqrt(saturate(colorTex.Load(int3(clamp(p + int2(x, y), int2(0, 0), last), 0)).rgb));
            clo = min(clo, s); chi = max(chi, s);
        }
    if (all(n >= clo - EDGE_MOTION_TOLERANCE) && all(n <= chi + EDGE_MOTION_TOLERANCE))
        return false;
#endif
    return true;
}
#endif
Texture2D fusedPreviousEdges : register(t10);
bool FusedJitterDetail(int2 p, float3 current, float3 previous) {
    const float3 a = sqrt(saturate(current)), b = sqrt(saturate(previous)), d = abs(a - b);
    const float maxDiff = max(d.r, max(d.g, d.b));
#if EDGE_DETAIL_RANGE == 0
    return maxDiff > EDGE_DETAIL_THRESHOLD && maxDiff < EDGE_DETAIL_MAX;
#else
    bool inRange = false;
    [branch] if (maxDiff > EDGE_DETAIL_THRESHOLD) {
        const int2 last = int2(SMAA_RT_METRICS.zw) - 1;
        float3 lo = 1.0, hi = 0.0;
        [unroll] for (int y = -1; y <= 1; ++y)
            [unroll] for (int x = -1; x <= 1; ++x) {
                if (EDGE_DETAIL_RANGE == 5 && x != 0 && y != 0) continue;
                const float3 s = sqrt(saturate(colorTex.Load(int3(clamp(p + int2(x, y), int2(0, 0), last), 0)).rgb));
                lo = min(lo, s); hi = max(hi, s);
            }
        inRange = all(b >= lo - EDGE_DETAIL_TOLERANCE) && all(b <= hi + EDGE_DETAIL_TOLERANCE);
    }
    return inRange;
#endif
}
bool FusedNearEdge(Texture2D edges, int2 p) {
    const int2 last = int2(SMAA_RT_METRICS.zw) - 1;
#if EDGE_SELECT_SIDES == 3
    bool near = false;
    [unroll] for (int y = -1; y <= 1; ++y)
        [unroll] for (int x = -1; x <= 1; ++x)
            near = near || any(edges.Load(int3(clamp(p + int2(x, y), int2(0, 0), last), 0)).rg > 0.0);
#else
    bool near = any(edges.Load(int3(p, 0)).rg > 0.0);
#if EDGE_SELECT_SIDES == 2
    near = near || edges.Load(int3(min(p + int2(1, 0), last), 0)).r > 0.0 || edges.Load(int3(min(p + int2(0, 1), last), 0)).g > 0.0;
#endif
#endif
    return near;
}
#endif

void FusedT2xReprojectionNeighborhoodPS(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0, float4 offset : TEXCOORD1,
                                        out float4 output : SV_TARGET0, out float4 spatial : SV_TARGET1) {
#if FUSED_VELOCITY == 5
    float2 pixelVelocity;
    spatial = FusedNeighborhood(int2(position.xy), texcoord, offset, pixelVelocity);
    float2 velocity = -pixelVelocity;
#else
    spatial = DX10_SMAANeighborhoodBlendingPS(position, texcoord, offset);
    float2 velocity = -SMAA_DECODE_VELOCITY(SMAASamplePoint(velocityTex, texcoord).rg);
#endif
#if FUSED_EDGE_SELECTIVE
    bool selected = FusedNearEdge(edgesTex, int2(position.xy));
#if EDGE_SELECT_PREVIOUS
    const float2 previousUV = texcoord + velocity;
    if (!selected && all(previousUV >= 0.0) && all(previousUV < 1.0))
        selected = FusedNearEdge(fusedPreviousEdges, int2(floor(previousUV * SMAA_RT_METRICS.zw)));
#endif
#if EDGE_SELECT_DETAIL
    float4 previous = SMAASamplePoint(colorTexPrev, texcoord + velocity);
    [branch] if (!selected) selected = FusedJitterDetail(int2(position.xy), spatial.rgb, previous.rgb);
#endif
    output = spatial;
    [branch] if (selected) {
#endif
    float4 current = FusedHistoryRoundTrip(spatial);
#if !(FUSED_EDGE_SELECTIVE && EDGE_SELECT_DETAIL)
    float4 previous = SMAASamplePoint(colorTexPrev, texcoord + velocity);
#endif
    float delta = abs(current.a * current.a - previous.a * previous.a) / 5.0;
    float weight = 0.5 * saturate(1.0 - sqrt(delta) * SMAA_REPROJECTION_WEIGHT_SCALE);
#if FUSED_EDGE_SELECTIVE && EDGE_PHASE_CHECK == 1
    const float3 sameDiff = abs(FusedLinearToSRGB(spatial.rgb) - FusedLinearToSRGB(fusedPrevious2.Load(int3(int2(position.xy), 0)).rgb));
    const bool changed = any(sameDiff > EDGE_PHASE_TOLERANCE);
    spatial.a = changed ? 1.0 : 0.0;
    current.a = spatial.a;
    if (changed || previous.a >= 0.5) weight = 0.0;
#elif FUSED_EDGE_SELECTIVE && EDGE_PHASE_CHECK == 4
    [branch] if (weight > 0.0 && FusedMovingGhost(int2(position.xy), texcoord, texcoord + velocity, spatial.rgb, previous.rgb))
        weight = 0.0;
#elif FUSED_EDGE_SELECTIVE && EDGE_PHASE_CHECK == 3
    [branch] if (weight > 0.0 && FusedHistoryInconsistent(int2(position.xy), texcoord + velocity, spatial.rgb, previous.rgb))
        weight = 0.0;
#elif FUSED_EDGE_SELECTIVE && EDGE_PHASE_CHECK == 2
    [branch] if (FusedChangedSincePhase(int2(position.xy), texcoord, spatial.rgb)) {
        spatial.a = 1.0;
        weight = 0.0;
    }
    if (previous.a >= 0.5) weight = 0.0;
#endif
    output = lerp(current, previous, weight);
#if FUSED_EDGE_SELECTIVE
    }
#endif
}
