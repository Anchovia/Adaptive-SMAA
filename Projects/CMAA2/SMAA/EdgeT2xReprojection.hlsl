// Edge T2x-R: SMAA T2x-R whose resolve runs inside the neighborhood blending pass and only at pixels next to an SMAA edge
// (built with SMAA_REPROJECTION 1, MODE_SMAA_T2X). Taken from experiment/edge-t2xr-object-velocity (197a4b5,
// FusedT2xReprojection.hlsl, edge variants 4 and 5) with the other variants left out.
//
// SMAA's T2x-R writes the spatial frame (with the packed velocity alpha) to a history texture and resolves it in a second
// full-screen pass against the previous spatial frame. Here the neighborhood pass writes the same spatial frame to the
// history (SV_TARGET1) and the resolved colour to the output (SV_TARGET0); the resolve reads this frame's colour as it
// would come back from the RGBA8 sRGB history texture, so the arithmetic is that of SMAAResolvePS.
#include "SMAAWrapper.hlsl"

float3 FusedLinearToSRGB(float3 c) {
    c = saturate(c);
    return lerp(1.055 * pow(c, 1.0 / 2.4) - 0.055, 12.92 * c, step(c, 0.0031308));
}
// RGBA8_UNORM_SRGB history round trip as the GPU does it, measured on the RTX 3060 Ti (2^24 random writes predicted
// without error). The GPU rounds with reduced precision, so neither the store nor the read follows the exact sRGB curve.
// Table FusedHistoryRounding.h at t11 (512 float4); another GPU may need its own table. Element k holds the smallest float
// stored as k+1 and the values read for k and k+1. The measured alpha thresholds lie 0.440..0.563 codes above k, so
// k = floor(estimate - bias) with the bias just under the smallest offset leaves only k or k+1, and one fetch decides.
Buffer<float4> fusedHistoryRounding : register(t11);
float FusedRoundTripChannel(float x, float estimate, float bias, uint base) {
    const float4 e = fusedHistoryRounding[base + uint(clamp(floor(estimate - bias), 0.0, 254.0))];
    return x >= e.x ? e.z : e.y;
}
// The value the history texture returns after this colour was written to it. The resolve weight is a steep function of
// the two alphas, so one alpha code moves the output by up to about 20 levels: the alpha follows the measured table. The
// colour stays unrounded (a colour code moves the output by at most one level). With the previous frame's camera every
// alpha is 0 and its fetch is skipped.
float4 FusedHistoryRoundTrip(float4 c) {
    c = saturate(c);
    float alpha = 0.0;
    [branch] if (c.a > 0.0) alpha = FusedRoundTripChannel(c.a, c.a * 255.0, 0.43, 256);
    return float4(c.rgb, alpha);
}

// SMAA T2x's paired jitter stays on in every frame, but only pixels next to an SMAA edge take the resolve; every other
// pixel shows this frame's spatial colour. A pixel is next to an edge when it holds an edge flag (SMAA stores left and top
// edges in R and G) or its right neighbour has a left edge or its lower neighbour has a top edge, i.e. both pixels of
// every edge. The jitter moves both of them, so marking only the pixel with the flag would leave the other one
// alternating. The current and the camera-reprojected previous raw edges both count: each holds one jitter phase, so an
// edge found in one phase only still selects its pixels in both.
//
// The test on the current edges is also written to an R8 flag (SV_TARGET2). The next frame reads that one texel at the
// reprojected position (t10) instead of the three previous raw edges there: it is the same test on the same edges, so
// the selection does not change. EDGE_PREVIOUS_FLAG 0 is a frame without a flag from the previous frame (the first edge
// frame after a reset, or after a frame without Edge T2x-R); it reads the previous raw edges at t10 instead.
//
// Detail that the jitter changes but SMAA does not mark (texture and highlights below the edge threshold) is selected too:
// a pixel whose previous colour differs from this frame's by more than EDGE_DETAIL_THRESHOLD and less than
// EDGE_DETAIL_MAX, compared in square-root space (close to the display encoding). The history is the previous spatial
// frame, as in SMAA T2x-R, so the selection never feeds back and a wrong pick blends in one frame of another surface at most.
#define EDGE_DETAIL_THRESHOLD (3.0 / 255.0)
#define EDGE_DETAIL_MAX (32.0 / 255.0)
// EDGE_PHASE_CHECK 1: same-phase colour check (Killzone Shadow Fall, Valient 2014; HRAA, Drobot 2014; Filmic SMAA, Jimenez
// 2016 compare frames N and N-2). The code runs this variant only while frames t, t-1 and t-2 have the same camera; with
// another camera it uses the variant without the check. The paired jitter alternates two phases, so frames t and t-2 are
// drawn with the same projection, and a selected pixel whose spatial colour differs from frame t-2 has changed without
// a camera velocity (an object that moves under a still camera that its velocity does not cover). Such a pixel keeps
// this frame's colour, and so does a pixel whose previous frame was marked: the previous frame then differed from frame
// t-3, so the history itself may hold the old position. The mark is the spatial alpha (the velocity alpha, zero under a
// still camera, so a marked pixel also takes weight 0 in the first frame after the camera moves again). Frame t-2 is
// 8-bit sRGB and this frame's colour is not rounded yet: the check compares sRGB-encoded values with a tolerance.
#ifndef EDGE_PHASE_CHECK
#define EDGE_PHASE_CHECK 0
#endif
#define EDGE_PHASE_TOLERANCE (1.5 / 255.0)
#ifndef EDGE_PREVIOUS_FLAG
#define EDGE_PREVIOUS_FLAG 0
#endif
Texture2D fusedPreviousEdges : register(t10);
Texture2D fusedPrevious2 : register(t12);
bool FusedJitterDetail(float3 current, float3 previous) {
    const float3 a = sqrt(saturate(current)), b = sqrt(saturate(previous)), d = abs(a - b);
    const float maxDiff = max(d.r, max(d.g, d.b));
    return maxDiff > EDGE_DETAIL_THRESHOLD && maxDiff < EDGE_DETAIL_MAX;
}
bool FusedNearEdge(Texture2D edges, int2 p) {
    const int2 last = int2(SMAA_RT_METRICS.zw) - 1;
    bool near = any(edges.Load(int3(p, 0)).rg > 0.0);
    near = near || edges.Load(int3(min(p + int2(1, 0), last), 0)).r > 0.0 || edges.Load(int3(min(p + int2(0, 1), last), 0)).g > 0.0;
    return near;
}

void EdgeT2xReprojectionNeighborhoodPS(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0, float4 offset : TEXCOORD1,
                                       out float4 output : SV_TARGET0, out float4 spatial : SV_TARGET1, out float flag : SV_TARGET2) {
    spatial = DX10_SMAANeighborhoodBlendingPS(position, texcoord, offset);
    float2 velocity = -SMAA_DECODE_VELOCITY(SMAASamplePoint(velocityTex, texcoord).rg);
    bool selected = FusedNearEdge(edgesTex, int2(position.xy));
    flag = selected ? 1.0 : 0.0;
    const float2 previousUV = texcoord + velocity;
    if (!selected && all(previousUV >= 0.0) && all(previousUV < 1.0))
#if EDGE_PREVIOUS_FLAG
        selected = fusedPreviousEdges.Load(int3(int2(floor(previousUV * SMAA_RT_METRICS.zw)), 0)).r > 0.5;
#else
        selected = FusedNearEdge(fusedPreviousEdges, int2(floor(previousUV * SMAA_RT_METRICS.zw)));
#endif
    float4 previous = SMAASamplePoint(colorTexPrev, texcoord + velocity);
    [branch] if (!selected) selected = FusedJitterDetail(spatial.rgb, previous.rgb);
    output = spatial;
    [branch] if (selected) {
        float4 current = FusedHistoryRoundTrip(spatial);
        float delta = abs(current.a * current.a - previous.a * previous.a) / 5.0;
        float weight = 0.5 * saturate(1.0 - sqrt(delta) * SMAA_REPROJECTION_WEIGHT_SCALE);
#if EDGE_PHASE_CHECK
        const float3 sameDiff = abs(FusedLinearToSRGB(spatial.rgb) - FusedLinearToSRGB(fusedPrevious2.Load(int3(int2(position.xy), 0)).rgb));
        const bool changed = any(sameDiff > EDGE_PHASE_TOLERANCE);
        spatial.a = changed ? 1.0 : 0.0;
        current.a = spatial.a;
        if (changed || previous.a >= 0.5) weight = 0.0;
#endif
        output = lerp(current, previous, weight);
    }
}
