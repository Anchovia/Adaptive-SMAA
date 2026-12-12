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

// Velocity source (FUSED_VELOCITY): 0 the velocity texture (SMAA's code), 1 computed here from the depth as
// DX10_SMAAGenerateCameraVelocityPS does and rounded to float16 like the R16G16 texture (no velocity pass), 2 zero
// (a frame with the previous frame's camera: the velocity pass would write zeros), 3 as 1 but only at this pixel:
// the alpha of a blended pixel uses this pixel's velocity instead of the two blended neighbours' (one evaluation).
#ifndef FUSED_VELOCITY
#define FUSED_VELOCITY 0
#endif

#if FUSED_VELOCITY == 1 || FUSED_VELOCITY == 3
float2 FusedDepthVelocity(int2 pixel) {
    pixel = clamp(pixel, int2(0, 0), int2(SMAA_RT_METRICS.zw) - 1);
    float2 texcoord = (float2(pixel) + 0.5) * SMAA_RT_METRICS.xy;
    float depth = depthTex.Load(int3(pixel, 0)).r;
    float4 currentClip = float4(texcoord.x * 2.0 - 1.0, 1.0 - texcoord.y * 2.0, depth, 1.0);
    float4 worldPosition = mul(g_SMAAReprojection.CurrentViewProjInv, currentClip);
    worldPosition /= worldPosition.w;
    float4 currentUnjitteredClip = mul(g_SMAAReprojection.CurrentUnjitteredViewProj, worldPosition);
    float4 previousClip = mul(g_SMAAReprojection.PreviousViewProj, worldPosition);
    float2 currentUnjitteredNDC = currentUnjitteredClip.xy / currentUnjitteredClip.w;
    float2 previousNDC = previousClip.xy / previousClip.w;
    float2 currentUnjitteredUV = float2(currentUnjitteredNDC.x * 0.5 + 0.5, 0.5 - currentUnjitteredNDC.y * 0.5);
    float2 previousUV = float2(previousNDC.x * 0.5 + 0.5, 0.5 - previousNDC.y * 0.5);
    return f16tof32(f32tof16(currentUnjitteredUV - previousUV));
}
// What the linear sampler returns from the velocity texture at coord (8-bit filter weights).
float2 FusedDepthVelocityBilinear(float2 coord) {
    float2 p = round((coord * SMAA_RT_METRICS.zw - 0.5) * 256.0) / 256.0, f = floor(p), t = p - f;
    int2 i = int2(f);
    float2 v = FusedDepthVelocity(i);
    [branch] if (t.x > 0.0) v = lerp(v, FusedDepthVelocity(i + int2(1, 0)), t.x);
    [branch] if (t.y > 0.0) {
        float2 w = FusedDepthVelocity(i + int2(0, 1));
        [branch] if (t.x > 0.0) w = lerp(w, FusedDepthVelocity(i + int2(1, 1)), t.x);
        v = lerp(v, w, t.y);
    }
    return v;
}
#define FUSED_VELOCITY_AT_PIXEL(pixel, coord) FusedDepthVelocity(pixel)
#define FUSED_VELOCITY_AT(coord) FusedDepthVelocityBilinear(coord)
#endif
#if FUSED_VELOCITY == 1 || FUSED_VELOCITY == 3
#elif FUSED_VELOCITY == 2
#define FUSED_VELOCITY_AT_PIXEL(pixel, coord) float2(0.0, 0.0)
#define FUSED_VELOCITY_AT(coord) float2(0.0, 0.0)
#else
#define FUSED_VELOCITY_AT_PIXEL(pixel, coord) SMAA_DECODE_VELOCITY(SMAASampleLevelZero(velocityTex, coord))
#define FUSED_VELOCITY_AT(coord) SMAA_DECODE_VELOCITY(SMAASampleLevelZero(velocityTex, coord))
#endif

// SMAANeighborhoodBlendingPS with SMAA_REPROJECTION, its velocity reads replaced by FUSED_VELOCITY_AT; also returns
// the velocity at this pixel for the resolve.
float4 FusedNeighborhood(int2 pixel, float2 texcoord, float4 offset, out float2 pixelVelocity) {
    pixelVelocity = FUSED_VELOCITY_AT_PIXEL(pixel, texcoord);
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
#if FUSED_VELOCITY == 3
        float2 velocity = pixelVelocity;
#else
        float2 velocity = blendingWeight.x * FUSED_VELOCITY_AT(blendingCoord.xy);
        velocity += blendingWeight.y * FUSED_VELOCITY_AT(blendingCoord.zw);
#endif
        color.a = sqrt(5.0 * length(velocity));
        return color;
    }
}

void FusedT2xReprojectionNeighborhoodPS(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0, float4 offset : TEXCOORD1,
                                        out float4 output : SV_TARGET0, out float4 spatial : SV_TARGET1) {
#if FUSED_VELOCITY == 0
    spatial = DX10_SMAANeighborhoodBlendingPS(position, texcoord, offset);
    float2 velocity = -SMAA_DECODE_VELOCITY(SMAASamplePoint(velocityTex, texcoord).rg);
#else
    float2 pixelVelocity;
    spatial = FusedNeighborhood(int2(position.xy), texcoord, offset, pixelVelocity);
    float2 velocity = -pixelVelocity;
#endif
    float4 current = float4(FusedSRGBToLinear(round(FusedLinearToSRGB(spatial.rgb) * 255.0) / 255.0), round(saturate(spatial.a) * 255.0) / 255.0);
    float4 previous = SMAASamplePoint(colorTexPrev, texcoord + velocity);
    float delta = abs(current.a * current.a - previous.a * previous.a) / 5.0;
    float weight = 0.5 * saturate(1.0 - sqrt(delta) * SMAA_REPROJECTION_WEIGHT_SCALE);
    output = lerp(current, previous, weight);
}
