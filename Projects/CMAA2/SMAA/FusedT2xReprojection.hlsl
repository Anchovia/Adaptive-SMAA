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

void FusedT2xReprojectionNeighborhoodPS(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0, float4 offset : TEXCOORD1,
                                        out float4 output : SV_TARGET0, out float4 spatial : SV_TARGET1) {
    spatial = DX10_SMAANeighborhoodBlendingPS(position, texcoord, offset);
    float4 current = FusedHistoryRoundTrip(spatial);
    float2 velocity = -SMAA_DECODE_VELOCITY(SMAASamplePoint(velocityTex, texcoord).rg);
    float4 previous = SMAASamplePoint(colorTexPrev, texcoord + velocity);
    float delta = abs(current.a * current.a - previous.a * previous.a) / 5.0;
    float weight = 0.5 * saturate(1.0 - sqrt(delta) * SMAA_REPROJECTION_WEIGHT_SCALE);
    output = lerp(current, previous, weight);
}
