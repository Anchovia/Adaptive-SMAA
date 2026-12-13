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
#ifndef EDGE_PHASE_CHECK
#define EDGE_PHASE_CHECK 0
#endif
#define EDGE_PHASE_TOLERANCE (1.5 / 255.0)
Texture2D fusedPrevious2 : register(t12);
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
    spatial = DX10_SMAANeighborhoodBlendingPS(position, texcoord, offset);
    float2 velocity = -SMAA_DECODE_VELOCITY(SMAASamplePoint(velocityTex, texcoord).rg);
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
#if FUSED_EDGE_SELECTIVE && EDGE_PHASE_CHECK
    const float3 sameDiff = abs(FusedLinearToSRGB(spatial.rgb) - FusedLinearToSRGB(fusedPrevious2.Load(int3(int2(position.xy), 0)).rgb));
    const bool changed = any(sameDiff > EDGE_PHASE_TOLERANCE);
    spatial.a = changed ? 1.0 : 0.0;
    current.a = spatial.a;
    if (changed || previous.a >= 0.5) weight = 0.0;
#endif
    output = lerp(current, previous, weight);
#if FUSED_EDGE_SELECTIVE
    }
#endif
}
