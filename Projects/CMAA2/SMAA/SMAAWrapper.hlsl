// DX11 proxy for using SMAA.hlsl shaders (since there's no DX10 effects/techniques)

#ifndef SMAA_WRAPPER__HLSL
#define SMAA_WRAPPER__HLSL

// only used if using dynamic constants or using MSAA
struct SMAAShaderConstants
{
    /**
     * This is only required for temporal modes (SMAA T2x).
     */
#ifndef INCLUDED_FROM_CPP
    float4 subsampleIndices;
#else
    float subsampleIndices[4];
#endif
    /**
     * This is required for blending the results of previous subsample with the
     * output render target; it's used in SMAA S2x and 4x, for other modes just use
     * 1.0 (no blending).
     */
    float blendFactor;
    /**
     * This can be ignored; its purpose is to support interactive custom parameter
     * tweaking.
     */
    float threshld;
    float maxSearchSteps;
    float maxSearchStepsDiag;
    float cornerRounding;

    float padding0;
    float padding1;
    float padding2;
};

struct SMAAReprojectionConstants
{
#ifndef INCLUDED_FROM_CPP
    float4x4 CurrentViewProjInv;
    float4x4 CurrentUnjitteredViewProj;
    float4x4 PreviousViewProj;
    float4x4 PreviousViewProj2;     // Edge T2x-R variant 6: unjittered view-projection of frame t-2
#else
    VertexAsylum::vaMatrix4x4 CurrentViewProjInv;
    VertexAsylum::vaMatrix4x4 CurrentUnjitteredViewProj;
    VertexAsylum::vaMatrix4x4 PreviousViewProj;
    VertexAsylum::vaMatrix4x4 PreviousViewProj2;
#endif
};

// Object motion vectors (experiment/edge-t2xr-object-velocity): per-draw matrices of a rigid object whose world
// transform changed since the previous frame. Separate from the camera/depth reprojection above: the -R cases stay
// camera-only, and the modes that add these are named differently.
struct SMAAObjectVelocityConstants
{
#ifndef INCLUDED_FROM_CPP
    float4x4 CurrentObjectToJitteredClip;
    float4x4 CurrentObjectToUnjitteredClip;
    float4x4 PreviousObjectToClip;
#else
    VertexAsylum::vaMatrix4x4 CurrentObjectToJitteredClip;
    VertexAsylum::vaMatrix4x4 CurrentObjectToUnjitteredClip;
    VertexAsylum::vaMatrix4x4 PreviousObjectToClip;
#endif
};

// the rest below is shader only code
#ifndef INCLUDED_FROM_CPP

// this line is VA framework specific (ignore when using outside of VA)
#ifdef VA_COMPILED_AS_SHADER_CODE
#include "MagicMacrosMagicFile.h"
#endif


cbuffer SMAAGlobals : register( b0 )
{
    SMAAShaderConstants g_SMAA;
}

cbuffer SMAAReprojectionGlobals : register( b1 )
{
    SMAAReprojectionConstants g_SMAAReprojection;
}

cbuffer SMAAObjectVelocityGlobals : register( b3 )
{
    SMAAObjectVelocityConstants g_SMAAObjectVelocity;
}


// Use a real macro here for maximum performance!
#ifndef SMAA_RT_METRICS // This is just for compilation-time syntax checking.
#define SMAA_RT_METRICS float4(1.0 / 1280.0, 1.0 / 720.0, 1280.0, 720.0)
#endif

// Set the HLSL version:
#ifndef SMAA_HLSL_4_1
#define SMAA_HLSL_4
#endif

// Set preset defines:
#ifdef SMAA_PRESET_CUSTOM
#define SMAA_THRESHOLD              g_SMAA.threshld
#define SMAA_MAX_SEARCH_STEPS       g_SMAA.maxSearchSteps
#define SMAA_MAX_SEARCH_STEPS_DIAG  g_SMAA.maxSearchStepsDiag
#define SMAA_CORNER_ROUNDING        g_SMAA.cornerRounding
#endif

SamplerState                        LinearSampler                       : register( s0 );
SamplerState                        PointSampler                        : register( s1 );

#include "SMAA.hlsl"

 /**                                                                    
  * Pre-computed area and search textures                               
  */                                                                    
 Texture2D                          areaTex                             : register( t0 );
 Texture2D                          searchTex                           : register( t1 );

/**
  * Input textures
  */
 Texture2D                          colorTex                            : register( t2 );
 Texture2D                          colorTexGamma                       : register( t3 );
 Texture2D                          colorTexPrev                        : register( t4 );
 Texture2DMS<float4, 2>             colorTexMS                          : register( t5 );
 Texture2D                          depthTex                            : register( t6 );
 Texture2D                          velocityTex                         : register( t7 );
                                                                        
 /**                                                                    
  * Temporal textures                                                   
  */                                                                    
 Texture2D                          edgesTex                            : register( t8 );
 Texture2D                          blendTex                            : register( t9 );
                                                                        
 /**
 * Function wrappers
 */
void DX10_SMAAEdgeDetectionVS(float4 position : POSITION,
                              out float4 svPosition : SV_POSITION,
                              inout float2 texcoord : TEXCOORD0,
                              out float4 offset[3] : TEXCOORD1) {
    svPosition = position;
    SMAAEdgeDetectionVS(texcoord, offset);
}

void DX10_SMAABlendingWeightCalculationVS(float4 position : POSITION,
                                          out float4 svPosition : SV_POSITION,
                                          inout float2 texcoord : TEXCOORD0,
                                          out float2 pixcoord : TEXCOORD1,
                                          out float4 offset[3] : TEXCOORD2) {
    svPosition = position;
    SMAABlendingWeightCalculationVS(texcoord, pixcoord, offset);
}

void DX10_SMAANeighborhoodBlendingVS(float4 position : POSITION,
                                     out float4 svPosition : SV_POSITION,
                                     inout float2 texcoord : TEXCOORD0,
                                     out float4 offset : TEXCOORD1) {
    svPosition = position;
    SMAANeighborhoodBlendingVS(texcoord, offset);
}

void DX10_SMAAResolveVS(float4 position : POSITION,
                        out float4 svPosition : SV_POSITION,
                        inout float2 texcoord : TEXCOORD0) {
    svPosition = position;
}

void DX10_SMAASeparateVS(float4 position : POSITION,
                         out float4 svPosition : SV_POSITION,
                         inout float2 texcoord : TEXCOORD0) {
    svPosition = position;
}

SMAA_EDGE_OUTPUT DX10_SMAALumaRawEdgeDetectionPS(float4 position : SV_POSITION,
                                    float2 texcoord : TEXCOORD0,
                                    float4 offset[3] : TEXCOORD1) : SV_TARGET {
    #if SMAA_PREDICATION
    return SMAALumaRawEdgeDetectionPS(texcoord, offset, colorTexGamma, depthTex);
    #else
    return SMAALumaRawEdgeDetectionPS(texcoord, offset, colorTexGamma);
    #endif
}

SMAA_EDGE_OUTPUT DX10_SMAALumaEdgeDetectionPS(float4 position : SV_POSITION,
                                    float2 texcoord : TEXCOORD0,
                                    float4 offset[3] : TEXCOORD1) : SV_TARGET {
    #if SMAA_PREDICATION
    return SMAALumaEdgeDetectionPS(texcoord, offset, colorTexGamma, depthTex);
    #else
    return SMAALumaEdgeDetectionPS(texcoord, offset, colorTexGamma);
    #endif
}

SMAA_EDGE_OUTPUT DX10_SMAAColorEdgeDetectionPS(float4 position : SV_POSITION,
                                     float2 texcoord : TEXCOORD0,
                                     float4 offset[3] : TEXCOORD1) : SV_TARGET {
    #if SMAA_PREDICATION
    return SMAAColorEdgeDetectionPS(texcoord, offset, colorTexGamma, depthTex);
    #else
    return SMAAColorEdgeDetectionPS(texcoord, offset, colorTexGamma);
    #endif
}

SMAA_EDGE_OUTPUT DX10_SMAADepthEdgeDetectionPS(float4 position : SV_POSITION,
                                     float2 texcoord : TEXCOORD0,
                                     float4 offset[3] : TEXCOORD1) : SV_TARGET {
    return SMAADepthEdgeDetectionPS(texcoord, offset, depthTex);
}

float4 DX10_SMAABlendingWeightCalculationPS(float4 position : SV_POSITION,
                                            float2 texcoord : TEXCOORD0,
                                            float2 pixcoord : TEXCOORD1,
                                            float4 offset[3] : TEXCOORD2) : SV_TARGET {
    return SMAABlendingWeightCalculationPS(texcoord, pixcoord, offset, edgesTex, areaTex, searchTex, g_SMAA.subsampleIndices);
}

float4 DX10_SMAANeighborhoodBlendingPS(float4 position : SV_POSITION,
                                       float2 texcoord : TEXCOORD0,
                                       float4 offset : TEXCOORD1) : SV_TARGET {
    #if SMAA_REPROJECTION
    return SMAANeighborhoodBlendingPS(texcoord, offset, colorTex, blendTex, velocityTex);
    #else
    return SMAANeighborhoodBlendingPS(texcoord, offset, colorTex, blendTex);
    #endif
}

float4 DX10_SMAAResolvePS(float4 position : SV_POSITION,
                          float2 texcoord : TEXCOORD0) : SV_TARGET {
    #if SMAA_REPROJECTION
    return SMAAResolvePS(texcoord, colorTex, colorTexPrev, velocityTex);
    #else
    return SMAAResolvePS(texcoord, colorTex, colorTexPrev);
    #endif
}

float2 DX10_SMAAGenerateCameraVelocityPS(float4 position : SV_POSITION,
                                         float2 texcoord : TEXCOORD0) : SV_TARGET {
    float depth = depthTex.Load(int3(int2(position.xy), 0)).r;
    float4 currentClip = float4(texcoord.x * 2.0 - 1.0,
                               1.0 - texcoord.y * 2.0,
                               depth,
                               1.0);
    float4 worldPosition = mul(g_SMAAReprojection.CurrentViewProjInv, currentClip);
    worldPosition /= worldPosition.w;

    float4 currentUnjitteredClip = mul(g_SMAAReprojection.CurrentUnjitteredViewProj, worldPosition);
    float4 previousClip = mul(g_SMAAReprojection.PreviousViewProj, worldPosition);
    float2 currentUnjitteredNDC = currentUnjitteredClip.xy / currentUnjitteredClip.w;
    float2 previousNDC = previousClip.xy / previousClip.w;
    float2 currentUnjitteredUV = float2(currentUnjitteredNDC.x * 0.5 + 0.5,
                                        0.5 - currentUnjitteredNDC.y * 0.5);
    float2 previousUV = float2(previousNDC.x * 0.5 + 0.5,
                               0.5 - previousNDC.y * 0.5);

    // Official SMAA resolve negates this value before adding it to the current
    // UV, so store currentUV - previousUV (the motion-blur convention).
    return currentUnjitteredUV - previousUV;
}

// Object motion vectors: the moving rigid objects are drawn again over the camera velocity with their current and
// previous world transforms (the same mesh vertex layout as the scene pass). Only the pixels where the object is the
// visible surface are written: the rasterised depth must equal the scene depth of this frame (the scene pass drew it
// with the same jittered matrix), which also leaves out alpha-tested holes and occluded parts.
struct SMAAObjectVelocityVertexInput
{
    float3 Position : SV_Position;
    float4 Color : COLOR;
    float4 Normal : NORMAL;
    float2 Texcoord0 : TEXCOORD0;
    float2 Texcoord1 : TEXCOORD1;
};

struct SMAAObjectVelocityVertexOutput
{
    float4 Position : SV_Position;
    float4 CurrentUnjitteredClip : TEXCOORD0;
    float4 PreviousClip : TEXCOORD1;
};

SMAAObjectVelocityVertexOutput DX10_SMAAGenerateObjectVelocityVS(const in SMAAObjectVelocityVertexInput input)
{
    SMAAObjectVelocityVertexOutput output;
    const float4 localPosition = float4(input.Position, 1.0);
    output.Position = mul(g_SMAAObjectVelocity.CurrentObjectToJitteredClip, localPosition);
    output.CurrentUnjitteredClip = mul(g_SMAAObjectVelocity.CurrentObjectToUnjitteredClip, localPosition);
    output.PreviousClip = mul(g_SMAAObjectVelocity.PreviousObjectToClip, localPosition);
    return output;
}

float2 DX10_SMAAGenerateObjectVelocityPS(const in SMAAObjectVelocityVertexOutput input) : SV_TARGET
{
    // clip() and not discard: SelectedTemporal.hlsl redefines discard while it includes this file.
    clip(1.0e-5 - abs(input.Position.z - depthTex.Load(int3(int2(input.Position.xy), 0)).r));
    const float2 currentNDC = input.CurrentUnjitteredClip.xy / input.CurrentUnjitteredClip.w;
    const float2 previousNDC = input.PreviousClip.xy / input.PreviousClip.w;
    return float2(currentNDC.x * 0.5 + 0.5, 0.5 - currentNDC.y * 0.5) - float2(previousNDC.x * 0.5 + 0.5, 0.5 - previousNDC.y * 0.5);
}

void DX10_SMAASeparatePS(float4 position : SV_POSITION,
                         float2 texcoord : TEXCOORD0,
                         out float4 target0 : SV_TARGET0,
                         out float4 target1 : SV_TARGET1) {
    SMAASeparatePS(position, texcoord, target0, target1, colorTexMS);
}

#endif // #ifndef INCLUDED_FROM_CPP

#endif // #ifndef SMAA_WRAPPER__HLSL