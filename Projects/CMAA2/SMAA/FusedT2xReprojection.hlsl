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

#ifndef FUSED_PHASE_CHECK
#define FUSED_PHASE_CHECK 0
#endif
#if FUSED_PHASE_CHECK && !FUSED_EDGE_SELECTIVE
// FUSED_PHASE_CHECK 1 (experiment/aersp-ov-fr-comparison): T2x-R Fast with Edge T2x-R variant 5's same-phase colour check
// (EDGE_PHASE_CHECK 1, described below) on every pixel instead of the selected ones; the code binds frame t-2 (t12) only
// while frames t, t-1 and t-2 have the same camera, and uses the technique without the check otherwise.
Texture2D fusedPrevious2 : register(t12);
#define EDGE_PHASE_TOLERANCE (1.5 / 255.0)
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
// Selection cost (experiment/edge-t2xr-selection-cost; variants 4 and 5 only). EDGE_SELECT_GATHER 1 reads the three
// texels of each near-edge test with two gathers. EDGE_SELECT_ORDER 1 runs the difference band before the previous-edge
// test, so pixels that the band selects skip those reads. Both select the same pixels as 0. Diagnostics (the output
// differs): EDGE_SELECT_PREVIOUS 0 drops the previous-edge test, EDGE_SELECT_ONLY 1 selects but never resolves and
// writes the selection to the screen output as a white/black mask (the history stays the spatial frame).
// Fewer reads (experiment/ersp-fewer-reads; variants 4 and 5, and T2x-R Fast for the first switch only):
// FUSED_VELOCITY_REUSE 1 takes the reprojection velocity from SMAA's own velocity read where SMAA does not blend the pixel
// (SMAANeighborhoodBlendingPS reads the centre texel there to pack the velocity alpha), and reads it as before only where
// SMAA blends. EDGE_SELECT_BLEND 1 selects by SMAA's blending weights instead of the current raw edges: the weights the
// pass already reads lie on the same four sides of the pixel as the near-edge test, but an edge whose weight is zero no
// longer selects (the output differs). EDGE_PREVIOUS_FLAG 1 writes this frame's current test (near edge or blending) to
// an R8 target (SV_TARGET2) and the next frame reads that flag at the reprojected texel (t10) instead of the three
// previous raw edges there; the flag is the same test on the same edges, so the selection does not change. 2 is the first
// frame of such a run (no flag from the previous frame yet): the previous raw edges as before, and the flag written.
#ifndef FUSED_VELOCITY_REUSE
#define FUSED_VELOCITY_REUSE 0
#endif
#ifndef EDGE_SELECT_BLEND
#define EDGE_SELECT_BLEND 0
#endif
#ifndef EDGE_PREVIOUS_FLAG
#define EDGE_PREVIOUS_FLAG 0
#endif
#ifndef EDGE_SELECT_GATHER
#define EDGE_SELECT_GATHER 0
#endif
#ifndef EDGE_SELECT_ORDER
#define EDGE_SELECT_ORDER 0
#endif
#ifndef EDGE_SELECT_ONLY
#define EDGE_SELECT_ONLY 0
#endif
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
// EDGE_ACCUM (edge variants 10 and 11, experiment/aersp-ov-thin-line-history): the selected pixels of frames whose camera
// moved take the accumulated history of the selected route instead of the previous spatial frame. The history is the
// previous frame's output (t14, written by every frame of these variants as SV_TARGET2), read at the camera-reprojected
// position with the 5-tap Catmull-Rom filter, and mixed with weight 0.8 in squared display-encoded space, as
// SelectedResolveVelocityCross5PS does. EDGE_ACCUM_CROSS5 1 scales the weight with Cross5 (the previous-frame velocity
// that differs most in speed among the texel under the history position and its four axis neighbours, t15); 0 keeps 0.8.
// The selection is variant 4's and the jitter stays on. EDGE_ACCUM 2 is variant 5's still frame (same-phase check, no
// accumulation) that also writes its output to SV_TARGET2, so the history is the shown image in every frame.
// Cheaper reads (edge variants 13 and 14, experiment/aersp-ov-history-cheap): EDGE_ACCUM_ALPHA 1 takes the weight from
// the velocity alphas that T2x-R's resolve uses (this frame's spatial alpha after the history round trip and the
// previous spatial frame's alpha at the history position, already read for the difference band), scaled to 0.8, so
// neither the previous velocity texture nor the five Cross5 reads are needed. EDGE_ACCUM_BILINEAR 1 reads the history
// with one bilinear fetch instead of the 5-tap Catmull-Rom filter.
// EDGE_ACCUM 3 (technique 17, for variants 15 and 16): the first frame whose camera moved after a frame with an unmoved
// camera. That frame's velocity (and its spatial alpha) is zero everywhere, so neither weight can tell a surface that
// became visible from one that was there; the accumulated history would carry the hidden surface on for several frames
// at 0.8 per frame. This frame resolves as variant 4 (the previous spatial frame, T2x-R's weight) and writes its
// spatial colour, not its output, to SV_TARGET2, so the next frame accumulates from a history without that surface.
#ifndef EDGE_ACCUM
#define EDGE_ACCUM 0
#endif
#ifndef EDGE_ACCUM_CROSS5
#define EDGE_ACCUM_CROSS5 1
#endif
#ifndef EDGE_ACCUM_ALPHA
#define EDGE_ACCUM_ALPHA 0
#endif
#ifndef EDGE_ACCUM_BILINEAR
#define EDGE_ACCUM_BILINEAR 0
#endif
// experiment/aersp-ov-history-linear (variants 18..20, all with variant 15's first-frame restart): EDGE_ACCUM_LINEAR 1
// mixes the history in linear colour (the textures' sRGB views decode it) instead of the squared display encoding, so the
// nine pow calls of the encode/decode go away. EDGE_ACCUM_GATE n (> 0) accumulates only where this frame's spatial colour
// and the previous spatial frame at the history position differ by more than n/255 in some channel (square-root
// encoding, as the difference band): there the two jitter phases disagree, as on a line one phase misses. Other
// selected pixels take T2x-R's blend with the previous spatial frame and skip the Catmull-Rom reads.
#ifndef EDGE_ACCUM_LINEAR
#define EDGE_ACCUM_LINEAR 0
#endif
#ifndef EDGE_ACCUM_GATE
#define EDGE_ACCUM_GATE 0
#endif
// experiment/aersp-ov-history-gate-sweep: variant 21 is 20 with the gate at 64 levels. Variant 22 (EDGE_REJECT_GATE 32) is
// the control without accumulation: a selected moving pixel whose phases differ by more than the gate keeps this frame's
// colour (weight 0) and the others take variant 4's T2x-R blend, so no accumulation texture is read or written.
#ifndef EDGE_REJECT_GATE
#define EDGE_REJECT_GATE 0
#endif
// experiment/aersp-ov-history-thin-chain (variants 23..25, on top of AVLG32): EDGE_ACCUM_CHAIN n keeps a selected pixel
// accumulating for n more moving frames after it starts a chain, so a line that the phase gate lets go of for a frame
// stays in the history. The count lives in the alpha of the accumulation texture (otherwise unread), read with one
// point fetch at the history position; still frames and the motion-start frame write 0, and a value above n (the first
// frame's fallback history) counts as 0. A pixel accumulates where the gate passes or the previous count is above 0.
// EDGE_ACCUM_THIN 0 starts the chain where the gate passes; 1 starts it on one-pixel-wide lines of this frame's edges
// (an edge on both sides of the pixel, left and right or top and bottom), so textures the gate passes do not keep
// accumulating; 2 also starts it on two-pixel-wide lines (the pixel is the first or the second of the two). Elsewhere
// the count drops by one per frame. EDGE_ACCUM_CHAIN_FOOTPRINT 1 reads the count as the largest of the four texels
// around the history position (the bilinear footprint) instead of the nearest one, so a line that moved by part of a
// pixel keeps its chain. Taken as the next count, that largest value spreads the chain by a pixel per frame, up to
// n pixels from the line, and the pixels around thin bars and pixel-art leaves accumulate too. EDGE_ACCUM_CHAIN_FOOTPRINT
// 2 still accumulates where the footprint holds a count, but writes the nearest texel's count less one, or the
// footprint's largest less four when that is more, so the chain reaches at most two pixels past the line.
// EDGE_ACCUM_THIN 4 starts the chain only on one-pixel-wide lines whose pixel above or below (left or right for a
// horizontal line) is one pixel wide too, so single one-pixel marks of pixel-art textures start none.
// experiment/aersp-ov-history-thin-cost splits the chain's cost. EDGE_ACCUM_CHAIN_READONLY 1 reads and writes the count
// as variant 25 does but accumulates only where the gate passes, so the screen output is AVLG32's and the extra time is
// the count's read and write. EDGE_ACCUM_THIN_NOW 1 keeps no count and accumulates where the gate passes or this
// frame's edges mark a one-pixel-wide line, so the extra time is that accumulation.
#ifndef EDGE_ACCUM_CHAIN_READONLY
#define EDGE_ACCUM_CHAIN_READONLY 0
#endif
#ifndef EDGE_ACCUM_THIN_NOW
#define EDGE_ACCUM_THIN_NOW 0
#endif
#ifndef EDGE_ACCUM_CHAIN_FOOTPRINT
#define EDGE_ACCUM_CHAIN_FOOTPRINT 0
#endif
#ifndef EDGE_ACCUM_CHAIN
#define EDGE_ACCUM_CHAIN 0
#endif
#ifndef EDGE_ACCUM_THIN
#define EDGE_ACCUM_THIN 0
#endif
#if EDGE_ACCUM_CHAIN
static float fusedAccumChain = 0.0;
#endif
#if EDGE_ACCUM == 1
#include "CatmullRomHistory5Tap.hlsli"
Texture2D fusedAccumPrevious : register(t14);
Texture2D fusedPreviousVelocity : register(t15);
float4 FusedAccumResolve(float2 texcoord, float2 velocity, float4 spatial, float previousAlpha) {
    const float2 historyUV = texcoord + velocity;
#if EDGE_ACCUM_ALPHA
    const float currentAlpha = FusedHistoryRoundTrip(float4(0.0, 0.0, 0.0, spatial.a)).a;
    const float delta = abs(currentAlpha * currentAlpha - previousAlpha * previousAlpha) / 5.0;
    const float weight = 0.8 * saturate(1.0 - sqrt(delta) * SMAA_REPROJECTION_WEIGHT_SCALE);
#elif EDGE_ACCUM_CROSS5
    const int2 n = int2(floor(historyUV * SMAA_RT_METRICS.zw)), last = int2(SMAA_RT_METRICS.zw) - 1;
    const int2 offsets[5] = { int2(0, 0), int2(-1, 0), int2(1, 0), int2(0, -1), int2(0, 1) };
    const float speed = length(velocity);
    float delta = 0.0;
    [unroll] for (int i = 0; i < 5; ++i)
        delta = max(delta, abs(speed - length(fusedPreviousVelocity.Load(int3(clamp(n + offsets[i], int2(0, 0), last), 0)).rg)));
    const float weight = 0.8 * saturate(1.0 - sqrt(delta) * SMAA_REPROJECTION_WEIGHT_SCALE);
#else
    const float weight = 0.8;
#endif
#if EDGE_ACCUM_LINEAR
    return float4(lerp(spatial.rgb, SampleHistoryCatmullRom5Tap(fusedAccumPrevious, LinearSampler, historyUV, SMAA_RT_METRICS.zw), weight), spatial.a);
#endif
    const float3 c = FusedLinearToSRGB(spatial.rgb);
#if EDGE_ACCUM_BILINEAR
    const float3 h = FusedLinearToSRGB(fusedAccumPrevious.SampleLevel(LinearSampler, historyUV, 0).rgb);
#else
    const float3 h = FusedLinearToSRGB(SampleHistoryCatmullRom5Tap(fusedAccumPrevious, LinearSampler, historyUV, SMAA_RT_METRICS.zw));
#endif
    return float4(FusedSRGBToLinear(sqrt(lerp(c * c, h * h, weight))), spatial.a);
}
#endif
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
#elif EDGE_SELECT_SIDES == 2 && EDGE_SELECT_GATHER
    // The 2x2 footprint whose top-left texel is p: w = p, z = p + (1, 0), x = p + (0, 1). The clamp sampler (s1) repeats
    // the last column and row as min() does below.
    const float2 uv = (float2(p) + 1.0) * SMAA_RT_METRICS.xy;
    const float4 r = edges.GatherRed(PointSampler, uv), g = edges.GatherGreen(PointSampler, uv);
    bool near = r.w > 0.0 || g.w > 0.0 || r.z > 0.0 || g.x > 0.0;
#else
    bool near = any(edges.Load(int3(p, 0)).rg > 0.0);
#if EDGE_SELECT_SIDES == 2
    near = near || edges.Load(int3(min(p + int2(1, 0), last), 0)).r > 0.0 || edges.Load(int3(min(p + int2(0, 1), last), 0)).g > 0.0;
#endif
#endif
    return near;
}
#endif

#if FUSED_VELOCITY_REUSE || EDGE_SELECT_BLEND
// SMAANeighborhoodBlendingPS (SMAA.hlsl, SMAA_REPROJECTION) with the same arithmetic, which also returns whether SMAA blends
// the pixel and the decoded centre velocity: with FUSED_VELOCITY_REUSE the texel SMAA reads to pack the velocity alpha
// (where it does not blend), else the point read the fused resolve always made.
float4 FusedNeighborhoodBlending(float2 texcoord, float4 offset, out float2 centerVelocity, out bool blended) {
    // Fetch the blending weights for current pixel:
    float4 a;
    a.x = SMAASample(blendTex, offset.xy).a; // Right
    a.y = SMAASample(blendTex, offset.zw).g; // Top
    a.wz = SMAASample(blendTex, texcoord).xz; // Bottom / Left

    float4 color;
    // Is there any blending weight with a value greater than 0.0?
    SMAA_BRANCH
    if (dot(a, float4(1.0, 1.0, 1.0, 1.0)) < 1e-5) {
        blended = false;
        color = SMAASampleLevelZero(colorTex, texcoord);

        float2 velocity = SMAA_DECODE_VELOCITY(SMAASampleLevelZero(velocityTex, texcoord));

        // Pack velocity into the alpha channel:
        color.a = sqrt(5.0 * length(velocity));
#if FUSED_VELOCITY_REUSE
        centerVelocity = velocity;
#endif
    } else {
        blended = true;
        bool h = max(a.x, a.z) > max(a.y, a.w); // max(horizontal) > max(vertical)

        // Calculate the blending offsets:
        float4 blendingOffset = float4(0.0, a.y, 0.0, a.w);
        float2 blendingWeight = a.yw;
        SMAAMovc(bool4(h, h, h, h), blendingOffset, float4(a.x, 0.0, a.z, 0.0));
        SMAAMovc(bool2(h, h), blendingWeight, a.xz);
        blendingWeight /= dot(blendingWeight, float2(1.0, 1.0));

        // Calculate the texture coordinates:
        float4 blendingCoord = mad(blendingOffset, float4(SMAA_RT_METRICS.xy, -SMAA_RT_METRICS.xy), texcoord.xyxy);

        // We exploit bilinear filtering to mix current pixel with the chosen
        // neighbor:
        color = blendingWeight.x * SMAASampleLevelZero(colorTex, blendingCoord.xy);
        color += blendingWeight.y * SMAASampleLevelZero(colorTex, blendingCoord.zw);

        // Antialias velocity for proper reprojection in a later stage:
        float2 velocity = blendingWeight.x * SMAA_DECODE_VELOCITY(SMAASampleLevelZero(velocityTex, blendingCoord.xy));
        velocity += blendingWeight.y * SMAA_DECODE_VELOCITY(SMAASampleLevelZero(velocityTex, blendingCoord.zw));

        // Pack velocity into the alpha channel:
        color.a = sqrt(5.0 * length(velocity));
#if FUSED_VELOCITY_REUSE
        centerVelocity = SMAA_DECODE_VELOCITY(SMAASamplePoint(velocityTex, texcoord).rg);
#endif
    }
#if !FUSED_VELOCITY_REUSE
    centerVelocity = SMAA_DECODE_VELOCITY(SMAASamplePoint(velocityTex, texcoord).rg);
#endif
    return color;
}
#endif

#define FUSED_WRITE_FLAG (FUSED_EDGE_SELECTIVE && EDGE_PREVIOUS_FLAG && !EDGE_ACCUM)
#if FUSED_EDGE_SELECTIVE && EDGE_ACCUM
void FusedT2xReprojectionNeighborhoodBody(float4 position, float2 texcoord, float4 offset, out float4 output, out float4 spatial) {
#else
void FusedT2xReprojectionNeighborhoodPS(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0, float4 offset : TEXCOORD1,
                                        out float4 output : SV_TARGET0, out float4 spatial : SV_TARGET1
#if FUSED_WRITE_FLAG
                                        , out float flag : SV_TARGET2
#endif
                                        ) {
#endif
#if FUSED_VELOCITY_REUSE || EDGE_SELECT_BLEND
    float2 centerVelocity;
    bool blended;
    spatial = FusedNeighborhoodBlending(texcoord, offset, centerVelocity, blended);
    float2 velocity = -centerVelocity;
#else
    spatial = DX10_SMAANeighborhoodBlendingPS(position, texcoord, offset);
    float2 velocity = -SMAA_DECODE_VELOCITY(SMAASamplePoint(velocityTex, texcoord).rg);
#endif
#if FUSED_EDGE_SELECTIVE
#if EDGE_SELECT_BLEND
    bool selected = blended;
#else
    bool selected = FusedNearEdge(edgesTex, int2(position.xy));
#endif
#if FUSED_WRITE_FLAG
    flag = selected ? 1.0 : 0.0;
#endif
#if EDGE_SELECT_DETAIL && EDGE_SELECT_ORDER
    float4 previous = SMAASamplePoint(colorTexPrev, texcoord + velocity);
    [branch] if (!selected) selected = FusedJitterDetail(int2(position.xy), spatial.rgb, previous.rgb);
#endif
#if EDGE_SELECT_PREVIOUS
    const float2 previousUV = texcoord + velocity;
#if EDGE_PREVIOUS_FLAG == 1
    // The previous frame's own test at this texel (R8 flag, t10).
    if (!selected && all(previousUV >= 0.0) && all(previousUV < 1.0))
        selected = fusedPreviousEdges.Load(int3(int2(floor(previousUV * SMAA_RT_METRICS.zw)), 0)).r > 0.5;
#else
    if (!selected && all(previousUV >= 0.0) && all(previousUV < 1.0))
        selected = FusedNearEdge(fusedPreviousEdges, int2(floor(previousUV * SMAA_RT_METRICS.zw)));
#endif
#endif
#if EDGE_SELECT_DETAIL && !EDGE_SELECT_ORDER
    float4 previous = SMAASamplePoint(colorTexPrev, texcoord + velocity);
    [branch] if (!selected) selected = FusedJitterDetail(int2(position.xy), spatial.rgb, previous.rgb);
#endif
    output = spatial;
#if EDGE_SELECT_ONLY
    // Selection mask for figures (validation/edge-t2xr-selection-mask-figure): white = selected, black = not. Only the
    // screen output changes; the history (SV_TARGET1) is still the spatial frame, so the pixels are those ERSP selects.
    output = selected ? float4(1.0, 1.0, 1.0, 1.0) : float4(0.0, 0.0, 0.0, 0.0);
    selected = false;
#endif
    [branch] if (selected) {
#endif
#if FUSED_EDGE_SELECTIVE && EDGE_ACCUM == 1 && EDGE_ACCUM_GATE
    const float3 gateDiff = abs(sqrt(saturate(spatial.rgb)) - sqrt(saturate(previous.rgb)));
    const bool gate = max(gateDiff.r, max(gateDiff.g, gateDiff.b)) > EDGE_ACCUM_GATE / 255.0;
#if EDGE_ACCUM_CHAIN
#if EDGE_ACCUM_CHAIN_FOOTPRINT == 2
    const float2 cpos = (texcoord + velocity) * SMAA_RT_METRICS.zw - 0.5;
    const int2 cp = int2(floor(cpos)), clast = int2(SMAA_RT_METRICS.zw) - 1;
    const int cnear = (frac(cpos.x) >= 0.5 ? 1 : 0) + (frac(cpos.y) >= 0.5 ? 2 : 0);
    float chain = 0.0, chainNear = 0.0;
    [unroll] for (int ci = 0; ci < 4; ++ci) {
        const float c = fusedAccumPrevious.Load(int3(clamp(cp + int2(ci & 1, ci >> 1), int2(0, 0), clast), 0)).a;
        chain = max(chain, c);
        chainNear = ci == cnear ? c : chainNear;
    }
    chain = round(chain * 255.0);
    chainNear = round(chainNear * 255.0);
    if (chainNear > EDGE_ACCUM_CHAIN) chainNear = 0.0;
#elif EDGE_ACCUM_CHAIN_FOOTPRINT
    const int2 cp = int2(floor((texcoord + velocity) * SMAA_RT_METRICS.zw - 0.5)), clast = int2(SMAA_RT_METRICS.zw) - 1;
    float chain = 0.0;
    [unroll] for (int ci = 0; ci < 4; ++ci)
        chain = max(chain, fusedAccumPrevious.Load(int3(clamp(cp + int2(ci & 1, ci >> 1), int2(0, 0), clast), 0)).a);
    chain = round(chain * 255.0);
#else
    float chain = round(fusedAccumPrevious.SampleLevel(PointSampler, texcoord + velocity, 0).a * 255.0);
#endif
    if (chain > EDGE_ACCUM_CHAIN) chain = 0.0;
#if EDGE_ACCUM_THIN == 2
    const int2 tp = int2(position.xy), tlast = int2(SMAA_RT_METRICS.zw) - 1;
    const float2 te = edgesTex.Load(int3(tp, 0)).rg;
    const bool r1 = edgesTex.Load(int3(min(tp + int2(1, 0), tlast), 0)).r > 0.0;
    const bool g1 = edgesTex.Load(int3(min(tp + int2(0, 1), tlast), 0)).g > 0.0;
    const bool start = (te.r > 0.0 && (r1 || edgesTex.Load(int3(min(tp + int2(2, 0), tlast), 0)).r > 0.0))
                    || (r1 && edgesTex.Load(int3(max(tp - int2(1, 0), int2(0, 0)), 0)).r > 0.0)
                    || (te.g > 0.0 && (g1 || edgesTex.Load(int3(min(tp + int2(0, 2), tlast), 0)).g > 0.0))
                    || (g1 && edgesTex.Load(int3(max(tp - int2(0, 1), int2(0, 0)), 0)).g > 0.0);
#elif EDGE_ACCUM_THIN == 4
    const int2 tp = int2(position.xy), tlast = int2(SMAA_RT_METRICS.zw) - 1;
    #define FUSED_THIN_V(o) (edgesTex.Load(int3(clamp(tp + (o), int2(0, 0), tlast), 0)).r > 0.0 && edgesTex.Load(int3(clamp(tp + (o) + int2(1, 0), int2(0, 0), tlast), 0)).r > 0.0)
    #define FUSED_THIN_H(o) (edgesTex.Load(int3(clamp(tp + (o), int2(0, 0), tlast), 0)).g > 0.0 && edgesTex.Load(int3(clamp(tp + (o) + int2(0, 1), int2(0, 0), tlast), 0)).g > 0.0)
    bool start = false;
    [branch] if (FUSED_THIN_V(int2(0, 0)))
        start = FUSED_THIN_V(int2(0, -1)) || FUSED_THIN_V(int2(0, 1));
    [branch] if (!start && FUSED_THIN_H(int2(0, 0)))
        start = FUSED_THIN_H(int2(-1, 0)) || FUSED_THIN_H(int2(1, 0));
    #undef FUSED_THIN_V
    #undef FUSED_THIN_H
#elif EDGE_ACCUM_THIN
    const int2 tp = int2(position.xy), tlast = int2(SMAA_RT_METRICS.zw) - 1;
    const float2 te = edgesTex.Load(int3(tp, 0)).rg;
    const bool start = (te.r > 0.0 && edgesTex.Load(int3(min(tp + int2(1, 0), tlast), 0)).r > 0.0)
                    || (te.g > 0.0 && edgesTex.Load(int3(min(tp + int2(0, 1), tlast), 0)).g > 0.0);
#else
    const bool start = gate;
#endif
#if EDGE_ACCUM_CHAIN_FOOTPRINT == 2
    fusedAccumChain = start ? EDGE_ACCUM_CHAIN : max(max(chainNear, chain - 3.0) - 1.0, 0.0);
#else
    fusedAccumChain = start ? EDGE_ACCUM_CHAIN : max(chain - 1.0, 0.0);
#endif
#if EDGE_ACCUM_CHAIN_READONLY
    [branch] if (gate) {
#else
    [branch] if (gate || chain > 0.0) {
#endif
#elif EDGE_ACCUM_THIN_NOW
    const int2 tp = int2(position.xy), tlast = int2(SMAA_RT_METRICS.zw) - 1;
    const float2 te = edgesTex.Load(int3(tp, 0)).rg;
    const bool thin = (te.r > 0.0 && edgesTex.Load(int3(min(tp + int2(1, 0), tlast), 0)).r > 0.0)
                   || (te.g > 0.0 && edgesTex.Load(int3(min(tp + int2(0, 1), tlast), 0)).g > 0.0);
    [branch] if (gate || thin) {
#else
    [branch] if (gate) {
#endif
        output = FusedAccumResolve(texcoord, velocity, spatial, previous.a);
    } else {
        const float4 current = FusedHistoryRoundTrip(spatial);
        const float delta = abs(current.a * current.a - previous.a * previous.a) / 5.0;
        output = lerp(current, previous, 0.5 * saturate(1.0 - sqrt(delta) * SMAA_REPROJECTION_WEIGHT_SCALE));
    }
#elif FUSED_EDGE_SELECTIVE && EDGE_ACCUM == 1
    output = FusedAccumResolve(texcoord, velocity, spatial, previous.a);
#else
    float4 current = FusedHistoryRoundTrip(spatial);
#if !(FUSED_EDGE_SELECTIVE && EDGE_SELECT_DETAIL)
    float4 previous = SMAASamplePoint(colorTexPrev, texcoord + velocity);
#endif
    float delta = abs(current.a * current.a - previous.a * previous.a) / 5.0;
    float weight = 0.5 * saturate(1.0 - sqrt(delta) * SMAA_REPROJECTION_WEIGHT_SCALE);
#if FUSED_EDGE_SELECTIVE && EDGE_REJECT_GATE
    const float3 rejectDiff = abs(sqrt(saturate(spatial.rgb)) - sqrt(saturate(previous.rgb)));
    if (max(rejectDiff.r, max(rejectDiff.g, rejectDiff.b)) > EDGE_REJECT_GATE / 255.0) weight = 0.0;
#endif
#if (FUSED_EDGE_SELECTIVE && EDGE_PHASE_CHECK == 1) || (FUSED_PHASE_CHECK && !FUSED_EDGE_SELECTIVE)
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
#endif
#if FUSED_EDGE_SELECTIVE
    }
#endif
}
#if FUSED_EDGE_SELECTIVE && EDGE_ACCUM
// Variants 10 and 11: the shown image is also the next frame's accumulated history (EDGE_ACCUM 3: the spatial colour).
void FusedT2xReprojectionNeighborhoodPS(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0, float4 offset : TEXCOORD1,
                                        out float4 output : SV_TARGET0, out float4 spatial : SV_TARGET1, out float4 accum : SV_TARGET2) {
    FusedT2xReprojectionNeighborhoodBody(position, texcoord, offset, output, spatial);
#if EDGE_ACCUM == 3
    accum = spatial;
#else
    accum = output;
#endif
#if EDGE_ACCUM_CHAIN
    accum.a = fusedAccumChain / 255.0;
#elif EDGE_ACCUM >= 2
    accum.a = 0.0;   // still frames and the motion-start frame start no chain (variants 23..25 read this alpha)
#endif
}
#endif
