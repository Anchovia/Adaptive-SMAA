// Edge-selective temporal route on top of unmodified SMAA (camera/depth reprojection only).
// Selected pixels are the current raw edges plus camera-reprojected previous raw edges,
// marked in the first-pass stencil. The raw RG output keeps current edges only.

// Same edge equations as SMAA.hlsl, except that a pixel without a current edge returns
// zero instead of discarding, so the entry points below decide whether to keep it.
#define discard return (SMAA_EDGE_OUTPUT)0
#include "SMAAWrapper.hlsl"
#undef discard
#include "CatmullRomHistory5Tap.hlsli"

Texture2D previousRawEdges : register(t10);

bool PreviousRawEdgeFrom(float2 uv, float2 velocity) {
    float2 previousUV = uv - velocity;
    bool inBounds = all(previousUV >= 0.0) && all(previousUV < 1.0);
    int2 previousPixel = int2(floor(previousUV * SMAA_RT_METRICS.zw));
    bool previousEdge = any(previousRawEdges.Load(int3(previousPixel, 0)).rg > 0.0);
    return inBounds && previousEdge;
}

#define SELECTED_EDGE_PS(kind)                                                            \
SMAA_EDGE_OUTPUT Selected##kind##EdgePS(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0, \
                              float4 offset[3] : TEXCOORD1) : SV_TARGET {                 \
    float2 velocity = velocityTex.SampleLevel(PointSampler, texcoord, 0).rg;              \
    bool oldEdge = PreviousRawEdgeFrom(texcoord, velocity);                               \
    SMAA_EDGE_OUTPUT edge = DX10_SMAA##kind##EdgeDetectionPS(position, texcoord, offset); \
    if (!(any(edge.rg > 0.0) || oldEdge)) discard;                                        \
    return edge;                                                                          \
}

// Case 19: this draw computes the camera velocity instead of a separate full-screen pass.
// Only retained pixels store it, and the resolve reads no others. The lookup uses the
// float16 value that a separate velocity texture would have returned.
#define SELECTED_VELOCITY_EDGE_PS(kind)                                                           \
void Selected##kind##VelocityEdgePS(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0,   \
                                    float4 offset[3] : TEXCOORD1,                                 \
                                    out SMAA_EDGE_OUTPUT edge : SV_TARGET0, out float2 velocity : SV_TARGET1) { \
    velocity = DX10_SMAAGenerateCameraVelocityPS(position, texcoord);                             \
    bool oldEdge = PreviousRawEdgeFrom(texcoord, f16tof32(f32tof16(velocity)));                   \
    edge = DX10_SMAA##kind##EdgeDetectionPS(position, texcoord, offset);                          \
    if (!(any(edge.rg > 0.0) || oldEdge)) discard;                                                \
}

SELECTED_EDGE_PS(Luma)
SELECTED_EDGE_PS(LumaRaw)
SELECTED_EDGE_PS(Color)
SELECTED_EDGE_PS(Depth)
SELECTED_VELOCITY_EDGE_PS(Luma)
SELECTED_VELOCITY_EDGE_PS(LumaRaw)
SELECTED_VELOCITY_EDGE_PS(Color)
SELECTED_VELOCITY_EDGE_PS(Depth)

// Compiled without SMAA_REPROJECTION: the packed velocity alpha has no reader on this route.
void SelectedNeighborhoodPS(float4 p : SV_POSITION, float2 uv : TEXCOORD0, float4 offset : TEXCOORD1,
                            out float4 spatial : SV_TARGET0, out float4 history : SV_TARGET1) {
    spatial = DX10_SMAANeighborhoodBlendingPS(p, uv, offset);
    history = spatial;
}

// Still replacement. On a stage frame the camera equals the previous frame's, so this pass also writes the
// two-frame blend of this and the previous spatial frame (same pixel, weight 0.5 as the native resolve
// with zero velocity) as the next history, and the selected resolve does not run.
// Compiled without SMAA_REPROJECTION like SelectedNeighborhoodPS, so the spatial output is the same.
void SelectedNeighborhoodStillT2XPS(float4 p : SV_POSITION, float2 uv : TEXCOORD0, float4 offset : TEXCOORD1,
                                    out float4 spatial : SV_TARGET0, out float4 history : SV_TARGET1) {
    spatial = DX10_SMAANeighborhoodBlendingPS(p, uv, offset);
    float4 previous = colorTexPrev.Load(int3(int2(p.xy), 0));
    history = float4(lerp(spatial.rgb, previous.rgb, 0.5), spatial.a);
}

// Same-phase colour check (Strict). The paired jitter alternates two phases, so frames t and t-2 of a stage
// share the jitter and the subsample index, and their spatial colours are equal where nothing moved. A pixel
// blends only if this frame matches frame t-2 and the previous frame matched frame t-3: the flag the previous
// frame stored in its spatial alpha (1 = changed or not checked). The stored frames are 8-bit sRGB and this
// frame's colour is not rounded yet, so the check compares sRGB-encoded values with a tolerance.
// TEST: frame t-2 is a stage frame of the same phase (third replaced frame in a row or later).
Texture2D stillPrevious2Tex : register(t13);
#define SELECTED_STILL_PHASE_TOLERANCE (1.5 / 255.0)
float3 SelectedEncodeSRGB(float3 c) {
    c = saturate(c);
    return lerp(1.055 * pow(c, 1.0 / 2.4) - 0.055, 12.92 * c, step(c, 0.0031308));
}
// Depth rescue (DEPTH): the pixel also blends where the depth did not move between frames t-1 and t, i.e. each
// frame's centre depth lies in the other's 3x3 depth range. Depth is a point sample without AA, so a static thin line
// moved by the jitter stays in range; it cannot see colour-only changes (shadows) or a flat surface moving in its own
// plane. Unchecked frames store the depth result as their flag.
Texture2D stillDepthTex : register(t14);
Texture2D stillPreviousDepthTex : register(t15);
void SelectedDepthRange3x3(Texture2D t, int2 pixel, out float centre, out float lo, out float hi) {
    int2 last = int2(SMAA_RT_METRICS.zw) - 1;
    centre = t.Load(int3(pixel, 0)).r;
    lo = centre; hi = centre;
    [unroll] for (int y = -1; y <= 1; ++y)
        [unroll] for (int x = -1; x <= 1; ++x) {
            float d = t.Load(int3(clamp(pixel + int2(x, y), int2(0, 0), last), 0)).r;
            lo = min(lo, d); hi = max(hi, d);
        }
}
bool SelectedDepthStill(int2 pixel) {
    float c, cLo, cHi, q, qLo, qHi;
    SelectedDepthRange3x3(stillDepthTex, pixel, c, cLo, cHi);
    SelectedDepthRange3x3(stillPreviousDepthTex, pixel, q, qLo, qHi);
    return q >= cLo && q <= cHi && c >= qLo && c <= qHi;
}
#define SELECTED_NEIGHBORHOOD_STILL_PHASE(NAME, TEST, DEPTH)                                              \
void NAME(float4 p : SV_POSITION, float2 uv : TEXCOORD0, float4 offset : TEXCOORD1,                      \
          out float4 spatial : SV_TARGET0, out float4 history : SV_TARGET1) {                             \
    float4 colour = DX10_SMAANeighborhoodBlendingPS(p, uv, offset);                                      \
    int3 pixel = int3(int2(p.xy), 0);                                                                    \
    float4 previous = colorTexPrev.Load(pixel);                                                          \
    bool changed = true;                                                                                 \
    if (TEST) {                                                                                          \
        float3 d = abs(SelectedEncodeSRGB(colour.rgb) - SelectedEncodeSRGB(stillPrevious2Tex.Load(pixel).rgb)); \
        changed = any(d > SELECTED_STILL_PHASE_TOLERANCE);                                                \
    }                                                                                                    \
    bool depthStill = DEPTH ? SelectedDepthStill(pixel.xy) : false;                                      \
    bool blend = (!changed && previous.a < 0.5) || depthStill;                                           \
    spatial = float4(colour.rgb, (TEST ? changed : !depthStill) ? 1.0 : 0.0);                            \
    history = float4(blend ? lerp(colour.rgb, previous.rgb, 0.5) : colour.rgb, colour.a);                \
}
SELECTED_NEIGHBORHOOD_STILL_PHASE(SelectedNeighborhoodStillPhasePS, true, false)
SELECTED_NEIGHBORHOOD_STILL_PHASE(SelectedNeighborhoodStillPhaseUncheckedPS, false, false)
SELECTED_NEIGHBORHOOD_STILL_PHASE(SelectedNeighborhoodStillPhaseDepthPS, true, true)
SELECTED_NEIGHBORHOOD_STILL_PHASE(SelectedNeighborhoodStillPhaseDepthUncheckedPS, false, true)

float3 SelectedHistoryRGB(float2 uv) {
    float2 historyUV = uv - velocityTex.SampleLevel(PointSampler, uv, 0).rg;
    return SampleHistoryCatmullRom5Tap(colorTexPrev, LinearSampler, historyUV, SMAA_RT_METRICS.zw);
}

// The SRVs and RTVs use the hardware sRGB transfer; the blend squares encoded values.
float3 LinearToEncoded(float3 v) {
    v = saturate(v);
    float3 hi = 1.055 * pow(v, 1.0 / 2.4) - 0.055;
    return float3(v.r <= .0031308 ? 12.92 * v.r : hi.r, v.g <= .0031308 ? 12.92 * v.g : hi.g, v.b <= .0031308 ? 12.92 * v.b : hi.b);
}
float3 EncodedToLinear(float3 v) {
    float3 hi = pow((v + 0.055) / 1.055, 2.4);
    return float3(v.r <= .04045 ? v.r / 12.92 : hi.r, v.g <= .04045 ? v.g / 12.92 : hi.g, v.b <= .04045 ? v.b / 12.92 : hi.b);
}

[earlydepthstencil]
float4 SelectedResolvePS(float4 p : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET {
    float4 current = SMAASamplePoint(colorTex, uv);
    float3 c = LinearToEncoded(current.rgb), h = LinearToEncoded(SelectedHistoryRGB(uv));
    return float4(EncodedToLinear(sqrt(lerp(c * c, h * h, 0.8))), current.a);
}

// (c') Cross5 (experiment/selected-history-velocity-footprint): the weight of the official SMAA
// reprojection, 0.8 * saturate(1 - sqrt(| |v| - |v_prev| |) * SMAA_REPROJECTION_WEIGHT_SCALE), where v_prev
// is the previous-frame velocity that differs most in speed among the texel under the history position
// and its four neighbours (the previous output mixed its colour there from at most one of them). The
// previous velocity is the other of two velocity textures swapped every frame (clamped like the history).
Texture2D previousVelocityTex : register(t12);

[earlydepthstencil]
float4 SelectedResolveVelocityCross5PS(float4 p : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET {
    float4 current = SMAASamplePoint(colorTex, uv);
    float2 v = velocityTex.SampleLevel(PointSampler, uv, 0).rg;
    int2 n = int2(floor((uv - v) * SMAA_RT_METRICS.zw)), last = int2(SMAA_RT_METRICS.zw) - 1;
    const int2 offsets[5] = { int2(0, 0), int2(-1, 0), int2(1, 0), int2(0, -1), int2(0, 1) };
    float delta = 0.0;
    [unroll] for (int i = 0; i < 5; ++i)
        delta = max(delta, abs(length(v) - length(previousVelocityTex.Load(int3(clamp(n + offsets[i], int2(0, 0), last), 0)).rg)));
    float weight = 0.8 * saturate(1.0 - sqrt(delta) * SMAA_REPROJECTION_WEIGHT_SCALE);
    float3 c = LinearToEncoded(current.rgb), h = LinearToEncoded(SelectedHistoryRGB(uv));
    return float4(EncodedToLinear(sqrt(lerp(c * c, h * h, weight))), current.a);
}

// First frame and resets: the history is the current spatial colour.
[earlydepthstencil]
float4 SelectedSeedResolvePS(float4 p : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET {
    float4 current = SMAASamplePoint(colorTex, uv);
    return float4(lerp(current.rgb, SelectedHistoryRGB(uv), 0.8), current.a);
}
