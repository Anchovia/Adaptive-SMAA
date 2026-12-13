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
// nor the read follows the exact sRGB curve. Table FusedHistoryRounding.h, bound at t11 (512 float4): element k (colour)
// or 256 + k (alpha) holds the smallest float stored as k, the smallest stored as k+1 and the value read for k. Another
// GPU may need its own table. A buffer goes through the texture cache; an immediate constant buffer indexed per pixel
// was 0.08 ms slower in Bistro (divergent constant reads).
Buffer<float4> fusedHistoryRounding : register(t11);
float FusedRoundTripChannel(float x, float guess, uint base) {
    const int k = clamp(int(round(guess * 255.0)), 0, 255);   // first guess from the exact curve, corrected by one code
    float4 e = fusedHistoryRounding[base + k];
    [branch] if (x >= e.y) e = fusedHistoryRounding[base + min(k + 1, 255)];
    else if (x < e.x) e = fusedHistoryRounding[base + max(k - 1, 0)];
    return e.z;
}
// The value the history texture returns after this colour was written to it.
float4 FusedHistoryRoundTrip(float4 c) {
    c = saturate(c);
    const float3 guess = FusedLinearToSRGB(c.rgb);
    return float4(FusedRoundTripChannel(c.r, guess.r, 0), FusedRoundTripChannel(c.g, guess.g, 0), FusedRoundTripChannel(c.b, guess.b, 0),
                  FusedRoundTripChannel(c.a, c.a, 256));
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
