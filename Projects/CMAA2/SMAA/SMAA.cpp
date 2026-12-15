/**
 * Copyright (C) 2013 Jorge Jimenez (jorge@iryoku.com)
 * Copyright (C) 2013 Jose I. Echevarria (joseignacioechevarria@gmail.com)
 * Copyright (C) 2013 Belen Masia (bmasia@unizar.es)
 * Copyright (C) 2013 Fernando Navarro (fernandn@microsoft.com)
 * Copyright (C) 2013 Diego Gutierrez (diegog@unizar.es)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * this software and associated documentation files (the "Software"), to deal in
 * the Software without restriction, including without limitation the rights to
 * use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 * of the Software, and to permit persons to whom the Software is furnished to
 * do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software. As clarification, there
 * is no requirement that the copyright notice and permission be included in
 * binary distributions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <cassert>
#include <sstream>
#include <stdexcept>

//#include "Rendering/DirectX/vaDirectXIncludes.h"
// #include <d3d10_1.h>
// #include <d3d9.h>

#include "AreaTex.h"
#include "SearchTex.h"
#include "FusedHistoryRounding.h"
#include "SMAA.h"
using namespace std;

using namespace VertexAsylum;


// This define is for using the precomputed textures DDS files instead of the
// headers:
#define SMAA_USE_DDS_PRECOMPUTED_TEXTURES 0

// This define is for compressing the precomputed textures:
// (Non-perceptible quality decrease, marginal performance increase)
#if SMAA_USE_DDS_PRECOMPUTED_TEXTURES
#define SMAA_ENABLE_COMPRESSION 0
#endif

#pragma region Useful Macros from DXUT (copy-pasted here as we prefer this to be as self-contained as possible)
#if defined(DEBUG) || defined(_DEBUG)
#ifndef V
#define V(x) { hr = (x); if (FAILED(hr)) { DXTrace(__FILE__, (DWORD)__LINE__, hr, L#x, true); } }
#endif
#ifndef V_RETURN
#define V_RETURN(x) { hr = (x); if (FAILED(hr)) { return DXTrace(__FILE__, (DWORD)__LINE__, hr, L#x, true); } }
#endif
#else
#ifndef V
#define V(x) { hr = (x); }
#endif
#ifndef V_RETURN
#define V_RETURN(x) { hr = (x); if( FAILED(hr) ) { return hr; } }
#endif
#endif

#ifndef SAFE_DELETE
#define SAFE_DELETE(p) { if (p) { delete (p); (p) = nullptr; } }
#endif
#ifndef SAFE_DELETE_ARRAY
#define SAFE_DELETE_ARRAY(p) { if (p) { delete[] (p); (p) = nullptr; } }
#endif
#ifndef SAFE_RELEASE
#define SAFE_RELEASE(p) { if (p) { (p)->Release(); (p) = nullptr; } }
#endif
#pragma endregion

// #pragma region This stuff is for loading headers from resources
// class ID3D10IncludeResource : public ID3D10Include {
//     public:
//         STDMETHOD(Open)(THIS_ D3D_INCLUDE_TYPE, LPCSTR pFileName, LPCVOID, LPCVOID *ppData, UINT *pBytes)  {
//             wstringstream s;
//             s << pFileName;
//             HRSRC src = FindResource(GetModuleHandle(nullptr), s.str().c_str(), RT_RCDATA);
//             HGLOBAL res = LoadResource(GetModuleHandle(nullptr), src);
// 
//             *pBytes = SizeofResource(GetModuleHandle(nullptr), src);
//             *ppData = (LPCVOID) LockResource(res);
// 
//             return S_OK;
//         }
// 
//         STDMETHOD(Close)(THIS_ LPCVOID)  {
//             return S_OK;
//         }
// };
// #pragma endregion


SMAA::SMAA(ID3D11Device *device, SMAAShaderConstantsInterface * shaderConstantsInterface, SMAATexturesInterface * texturesInterface, SMAATechniqueManagerInterface * techniqueManagerInterface, int width, int height, Preset preset, bool predication, bool reprojection, const DXGI_ADAPTER_DESC *adapterDesc, const ExternalStorage &storage, bool adaptiveSearch)
        : device(device),
          shaderConstantsInterface(shaderConstantsInterface), texturesInterface(texturesInterface), techniqueManagerInterface(techniqueManagerInterface), 
          width(width),
          height(height),
          preset(preset),
          threshold(0.1f),
          cornerRounding(0.25f),
          maxSearchSteps(16),
          maxSearchStepsDiag(8),
          frameIndex(0) 
{
    //HRESULT hr;
    // // Check for DirectX 10.1 support:
    // ID3D10Device1 *device1;
    // bool dx10_1 = false;
    // if (D3DX10GetFeatureLevel1(device, &device1) != E_FAIL) {
    //     dx10_1 = device1->GetFeatureLevel() == D3D10_FEATURE_LEVEL_10_1;
    //     SAFE_RELEASE(device1);
    // }

    // Setup the defines for compiling the effect:
    std::vector<D3D_SHADER_MACRO> defines;
    stringstream s;
    
    // Setup pixel size macro:
    s << "float4(1.0 / " << width << ", 1.0 / " << height << ", " << width << ", " << height << ")";
    string pixelSizeText = s.str();
    D3D_SHADER_MACRO renderTargetMetricsMacro = { "SMAA_RT_METRICS", pixelSizeText.c_str() };
    defines.push_back(renderTargetMetricsMacro);

    // Setup the preset macro:
    D3D_SHADER_MACRO presetMacros[] = {
        { "SMAA_PRESET_LOW", nullptr },
        { "SMAA_PRESET_MEDIUM", nullptr },
        { "SMAA_PRESET_HIGH", nullptr },
        { "SMAA_PRESET_ULTRA", nullptr },
        { "SMAA_PRESET_CUSTOM", nullptr }
    };
    defines.push_back(presetMacros[int(preset)]);

    // Setup the predicated thresholding macro:
    if (predication) {
        D3D_SHADER_MACRO predicationMacro = { "SMAA_PREDICATION", "1" };
        defines.push_back(predicationMacro);
    }

    // Setup the reprojection macro:
    if (reprojection) {
        D3D_SHADER_MACRO reprojectionMacro = { "SMAA_REPROJECTION", "1" };
        defines.push_back(reprojectionMacro);
    }

    if (adaptiveSearch) {
        D3D_SHADER_MACRO adaptiveSearchMacro = { "SMAA_ADAPTIVE_SEARCH", "1" };
        defines.push_back(adaptiveSearchMacro);
    }

    // Setup the target macro:
    //if (dx10_1) {
        D3D_SHADER_MACRO dx101Macro = { "SMAA_HLSL_4_1", "1" };
    //    defines.push_back(dx101Macro);
    //}

    D3D_SHADER_MACRO null = { nullptr, nullptr };
    defines.push_back(null);

    // UINT flags = D3D10_SHADER_ENABLE_STRICTNESS;
    // #if defined(DEBUG) || defined(_DEBUG)
    // flags |= D3D10_SHADER_DEBUG;
    // flags |= D3D10_SHADER_SKIP_OPTIMIZATION;
    // #endif

    /**
     * If your debugger is breaking here is because you have not included the
     * shader as resource (other option is to load it FromFile).
     */
    // ID3D10IncludeResource includeResource;
    // string profile = dx10_1? "fx_4_1" : "fx_4_0";
    // V(D3DX10CreateEffectFromResource(GetModuleHandle(nullptr), L"SMAA.fx", nullptr, &defines.front(), &includeResource, profile.c_str(), flags, 0, device, nullptr, nullptr, &effect, nullptr, nullptr));

    // This is for rendering the typical fullscreen quad later on:
    // D3D10_PASS_DESC desc;
    // V(effect->GetTechniqueByName("NeighborhoodBlending")->GetPassByIndex(0)->GetDesc(&desc));
    triangle = new FullscreenTriangle(device);

    // In NVIDIA cards R8G8 is slower, avoid it:
    bool isNVIDIACard = adapterDesc? adapterDesc->VendorId == 0x10DE : false;
    // Adaptive SMAA keeps its search tier in the third channel of an RGBA8 edge target.
    DXGI_FORMAT format = (isNVIDIACard || adaptiveSearch)? DXGI_FORMAT_R8G8B8A8_UNORM : DXGI_FORMAT_R8G8_UNORM;

    // If storage for the edges is not specified we will create it:
    if (storage.edgesRTV != nullptr && storage.edgesSRV != nullptr)
        edgesRT = new RenderTarget(device, storage.edgesRTV, storage.edgesSRV);
    else
        edgesRT = new RenderTarget(device, width, height, format);

    // Same for blending weights:
    if (storage.weightsRTV != nullptr && storage.weightsSRV != nullptr)
        blendRT = new RenderTarget(device, storage.weightsRTV, storage.weightsSRV);
    else
        blendRT = new RenderTarget(device, width, height, DXGI_FORMAT_R8G8B8A8_UNORM);

    // Load the pre-computed textures:
    loadAreaTex();
    loadSearchTex();

    // T2x-R Fast reads this table in the neighborhood pass (t11).
    if (reprojection) {
        HRESULT hr;
        D3D11_BUFFER_DESC bd = {}; bd.ByteWidth = sizeof(c_fusedHistoryRounding); bd.Usage = D3D11_USAGE_IMMUTABLE; bd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA init = {}; init.pSysMem = c_fusedHistoryRounding;
        V(device->CreateBuffer(&bd, &init, &fusedRoundingBuffer));
        D3D11_SHADER_RESOURCE_VIEW_DESC sd = {}; sd.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; sd.ViewDimension = D3D11_SRV_DIMENSION_BUFFER; sd.Buffer.NumElements = 512;
        V(device->CreateShaderResourceView(fusedRoundingBuffer, &sd, &fusedRoundingSRV));
    }

    // // Create some handles for variables:
    // thresholdVariable = effect->GetVariableByName("threshld")->AsScalar();
    // cornerRoundingVariable = effect->GetVariableByName("cornerRounding")->AsScalar();
    // maxSearchStepsVariable = effect->GetVariableByName("maxSearchSteps")->AsScalar();
    // maxSearchStepsDiagVariable = effect->GetVariableByName("maxSearchStepsDiag")->AsScalar();
    // blendFactorVariable = effect->GetVariableByName("blendFactor")->AsScalar();
    // subsampleIndicesVariable = effect->GetVariableByName("subsampleIndices")->AsVector();
    // areaTexVariable = effect->GetVariableByName("areaTex")->AsShaderResource();
    // searchTexVariable = effect->GetVariableByName("searchTex")->AsShaderResource();
    // colorTexVariable = effect->GetVariableByName("colorTex")->AsShaderResource();
    // colorTexGammaVariable = effect->GetVariableByName("colorTexGamma")->AsShaderResource();
    // colorTexPrevVariable = effect->GetVariableByName("colorTexPrev")->AsShaderResource();
    // colorTexMSVariable = effect->GetVariableByName("colorTexMS")->AsShaderResource();
    // depthTexVariable = effect->GetVariableByName("depthTex")->AsShaderResource();
    // velocityTexVariable = effect->GetVariableByName("velocityTex")->AsShaderResource();
    // edgesTexVariable = effect->GetVariableByName("edgesTex")->AsShaderResource();
    // blendTexVariable = effect->GetVariableByName("blendTex")->AsShaderResource();

    // Create handles for techniques:
    //edgeDetectionTechniques[0] = effect->GetTechniqueByName("LumaEdgeDetection");
    //edgeDetectionTechniques[1] = effect->GetTechniqueByName("ColorEdgeDetection");
    //edgeDetectionTechniques[2] = effect->GetTechniqueByName("DepthEdgeDetection");
    //blendingWeightCalculationTechnique = effect->GetTechniqueByName("BlendingWeightCalculation");
    //neighborhoodBlendingTechnique = effect->GetTechniqueByName("NeighborhoodBlending");
    //resolveTechnique = effect->GetTechniqueByName("Resolve");
    //separateTechnique = effect->GetTechniqueByName("Separate");

    edgeDetectionTechniques[SMAA::INPUT_LUMA]       = techniqueManagerInterface->CreateTechnique("LumaEdgeDetection", defines);
    edgeDetectionTechniques[SMAA::INPUT_LUMA_RAW]   = techniqueManagerInterface->CreateTechnique("LumaRawEdgeDetection", defines);
    edgeDetectionTechniques[SMAA::INPUT_COLOR]      = techniqueManagerInterface->CreateTechnique("ColorEdgeDetection", defines);
    edgeDetectionTechniques[SMAA::INPUT_DEPTH]      = techniqueManagerInterface->CreateTechnique("DepthEdgeDetection", defines);
    blendingWeightCalculationTechnique = techniqueManagerInterface->CreateTechnique("BlendingWeightCalculation", defines);
    neighborhoodBlendingTechnique = techniqueManagerInterface->CreateTechnique("NeighborhoodBlending", defines);
    resolveTechnique = techniqueManagerInterface->CreateTechnique("Resolve", defines);
    separateTechnique = techniqueManagerInterface->CreateTechnique("Separate", defines);
    selectedEdgeTechniques[SMAA::INPUT_LUMA]        = techniqueManagerInterface->CreateTechnique("SelectedLumaEdgePS", defines);
    selectedEdgeTechniques[SMAA::INPUT_LUMA_RAW]    = techniqueManagerInterface->CreateTechnique("SelectedLumaRawEdgePS", defines);
    selectedEdgeTechniques[SMAA::INPUT_COLOR]       = techniqueManagerInterface->CreateTechnique("SelectedColorEdgePS", defines);
    selectedEdgeTechniques[SMAA::INPUT_DEPTH]       = techniqueManagerInterface->CreateTechnique("SelectedDepthEdgePS", defines);
    selectedNeighborhoodTechnique   = techniqueManagerInterface->CreateTechnique("SelectedNeighborhoodPS", defines);
    selectedSeedResolveTechnique    = techniqueManagerInterface->CreateTechnique("SelectedSeedResolvePS", defines);
    selectedCross5ResolveTechnique  = techniqueManagerInterface->CreateTechnique("SelectedResolveVelocityCross5PS", defines);
    fusedReprojectionNeighborhoodTechnique = reprojection ? techniqueManagerInterface->CreateTechnique("FusedT2xReprojectionNeighborhoodPS", defines) : nullptr;
    static const char * const detailRange[] = { "9", "9", "9", "5", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0" };
    static const char * const phaseCheck[] = { "0", "0", "0", "0", "0", "1", "2", "2", "3", "4", "0", "0", "1", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0" };
    static const char * const accumMode[] = { "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "1", "1", "2", "1", "1", "1", "1", "3", "1", "1", "1", "1", "0", "1", "1", "1", "1", "1", "1", "1", "1", "1" };
    static const char * const accumGate[] = { "0", "16", "32", "64", "", "32", "32", "32", "32", "32", "32", "32", "32", "32" };     // variants 18..21, 23..31
    static const char * const accumChain[] = { "4", "4", "8", "8", "8", "8", "8", "8" };           // variants 23..30
    static const char * const accumThin[] = { "0", "1", "1", "2", "1", "1", "4", "1" };            // variants 23..30
    for (int variant = 0; variant < 32; variant++) {
        std::vector<D3D_SHADER_MACRO> edgeDefines(defines.begin(), defines.end() - 1);
        edgeDefines.push_back({ "FUSED_EDGE_SELECTIVE", "1" });
        edgeDefines.push_back({ "EDGE_SELECT_SIDES", variant == 1 ? "3" : "2" });
        edgeDefines.push_back({ "EDGE_SELECT_DETAIL", variant >= 2 ? "1" : "0" });
        edgeDefines.push_back({ "EDGE_DETAIL_RANGE", detailRange[variant] });
        edgeDefines.push_back({ "EDGE_PHASE_CHECK", phaseCheck[variant] });
        edgeDefines.push_back({ "EDGE_PHASE_REVERSE", variant == 7 ? "1" : "0" });
        edgeDefines.push_back({ "EDGE_ACCUM", accumMode[variant] });
        edgeDefines.push_back({ "EDGE_ACCUM_CROSS5", variant == 11 || variant >= 13 ? "0" : "1" });
        if( variant == 22 )
            edgeDefines.push_back({ "EDGE_REJECT_GATE", "32" });   // experiment/aersp-ov-history-gate-sweep: no accumulation
        if( variant >= 23 && variant <= 30 )
        {   // experiment/aersp-ov-history-thin-chain: AVLG32 whose accumulation carries on for 4 or 8 frames after a chain
            // starts (23: where the gate passes; 24, 25: on one-pixel-wide lines of this frame's edges; 26: lines up to two
            // pixels wide; 27: as 25 with the count read over the history position's 2x2 footprint; 28: as 27 with the
            // spread limited to two pixels; 29: as 28 starting only on lines that go on to a neighbour along the line)
            edgeDefines.push_back({ "EDGE_ACCUM_CHAIN", accumChain[variant - 23] });
            edgeDefines.push_back({ "EDGE_ACCUM_THIN", accumThin[variant - 23] });
            edgeDefines.push_back({ "EDGE_ACCUM_CHAIN_FOOTPRINT", variant == 27 ? "1" : variant == 28 || variant == 29 ? "2" : "0" });
        }
        if( variant == 30 )   // experiment/aersp-ov-history-thin-cost: 25's count read and write, accumulating as AVLG32
            edgeDefines.push_back({ "EDGE_ACCUM_CHAIN_READONLY", "1" });
        if( variant == 31 )   // experiment/aersp-ov-history-thin-cost: AVLG32 also accumulating on this frame's 1-px lines
            edgeDefines.push_back({ "EDGE_ACCUM_THIN_NOW", "1" });
        if( (variant >= 18 && variant <= 21) || variant >= 23 )
        {   // experiment/aersp-ov-history-linear: variant 15 with the linear mix, 19..21 accumulating only past a gate
            edgeDefines.push_back({ "EDGE_ACCUM_ALPHA", "1" });
            edgeDefines.push_back({ "EDGE_ACCUM_LINEAR", "1" });
            edgeDefines.push_back({ "EDGE_ACCUM_GATE", accumGate[variant - 18] });
        }
        if( variant >= 13 && variant <= 16 )
        {   // experiment/aersp-ov-history-cheap: velocity-alpha weight, 13 and 15 with the Catmull-Rom history, 14 and 16
            // bilinear; 15 and 16 only run through FusedEdgeTechnique as 13 and 14 (17 is their first moving frame)
            edgeDefines.push_back({ "EDGE_ACCUM_ALPHA", "1" });
            edgeDefines.push_back({ "EDGE_ACCUM_BILINEAR", variant == 14 || variant == 16 ? "1" : "0" });
        }
        edgeDefines.push_back(defines.back());
        fusedEdgeNeighborhoodTechniques[variant] = reprojection ? techniqueManagerInterface->CreateTechnique("FusedT2xReprojectionNeighborhoodPS", edgeDefines) : nullptr;
        // Selection cost implementations of variants 4 and 5 (FusedResolveTargets::edgeImpl).
        for (int impl = 1; impl < 8 && (variant == 4 || variant == 5); impl++) {
            std::vector<D3D_SHADER_MACRO> implDefines(edgeDefines.begin(), edgeDefines.end() - 1);
            implDefines.push_back({ "EDGE_SELECT_GATHER", (impl == 1 || impl == 3) ? "1" : "0" });
            implDefines.push_back({ "EDGE_SELECT_ORDER", (impl == 2 || impl == 3) ? "1" : "0" });
            implDefines.push_back({ "EDGE_SELECT_PREVIOUS", impl == 4 ? "0" : "1" });
            implDefines.push_back({ "EDGE_SELECT_ONLY", impl == 5 ? "1" : "0" });
            implDefines.push_back({ "EDGE_SELECT_MASK", impl == 7 ? "1" : "0" });   // experiment/ersp-edge-pass-near-mask
            if (impl == 1 || impl == 3 || impl == 6)
                implDefines.push_back({ "FUSED_PS_5_0", "1" });   // GatherRed/GatherGreen need ps_5_0 (vaSMAAWrapperDX11::CreateTechnique)
            implDefines.push_back(edgeDefines.back());
            fusedEdgeImplTechniques[impl][variant - 4] = reprojection ? techniqueManagerInterface->CreateTechnique("FusedT2xReprojectionNeighborhoodPS", implDefines) : nullptr;
        }
    }
    // edgeImpl 7: SMAA's edge pass that also writes the near-edge mask (FusedT2xReprojection.hlsl, FUSED_NEAR_MASK_EDGE).
    if (reprojection) {
        std::vector<D3D_SHADER_MACRO> maskDefines(defines.begin(), defines.end() - 1);
        maskDefines.push_back({ "FUSED_NEAR_MASK_EDGE", "1" });
        maskDefines.push_back(defines.back());
        nearMaskEdgeTechniques[SMAA::INPUT_LUMA]     = techniqueManagerInterface->CreateTechnique("FusedNearMaskLumaEdgePS", maskDefines);
        nearMaskEdgeTechniques[SMAA::INPUT_LUMA_RAW] = techniqueManagerInterface->CreateTechnique("FusedNearMaskLumaRawEdgePS", maskDefines);
        nearMaskEdgeTechniques[SMAA::INPUT_COLOR]    = techniqueManagerInterface->CreateTechnique("FusedNearMaskColorEdgePS", maskDefines);
        nearMaskEdgeTechniques[SMAA::INPUT_DEPTH]    = techniqueManagerInterface->CreateTechnique("FusedNearMaskDepthEdgePS", maskDefines);
    }
    selectedNeighborhoodStillTechniques[0] = techniqueManagerInterface->CreateTechnique("SelectedNeighborhoodStillPhasePS", defines);
    selectedNeighborhoodStillTechniques[1] = techniqueManagerInterface->CreateTechnique("SelectedNeighborhoodStillPhaseDepthUncheckedPS", defines);

    // ACTUAL SHADER CODE IS IN vaSMAAWrapperDX11::CreateTechnique(...)
    msaaOrderRenderTechnique   = techniqueManagerInterface->CreateTechnique( "detectMSAAOrder_Render", defines );
    msaaOrderLoadTechnique     = techniqueManagerInterface->CreateTechnique( "detectMSAAOrder_Load", defines );
}


SMAA::~SMAA() {
    //SAFE_RELEASE(effect);
    SAFE_DELETE(triangle);
    SAFE_DELETE(edgesRT);
    SAFE_DELETE(previousRawEdgesRT);
    for (int i = 0; i < 2; i++) { SAFE_RELEASE(nearMaskUAV[i]); SAFE_RELEASE(nearMaskSRV[i]); SAFE_RELEASE(nearMaskTex[i]); }
    SAFE_DELETE(blendRT);
    SAFE_RELEASE(areaTex);
    SAFE_RELEASE(areaTexSRV);
    SAFE_RELEASE(searchTex);
    SAFE_RELEASE(searchTexSRV);
    SAFE_RELEASE(fusedRoundingSRV);
    SAFE_RELEASE(fusedRoundingBuffer);
    techniqueManagerInterface->DestroyAllTechniques( );
}


void SMAA::go(ID3D11DeviceContext * context,
              ID3D11ShaderResourceView *srcGammaSRV,
              ID3D11ShaderResourceView *srcSRV,
              ID3D11ShaderResourceView *depthSRV,
              ID3D11ShaderResourceView *velocitySRV,
              ID3D11RenderTargetView *dstRTV,
              ID3D11DepthStencilView *dsv,
              Input input,
              Mode mode,
              int pass, const SelectedTemporalTargets *selected, const FusedResolveTargets *fused) {
//    HRESULT hr;

    if( !orderDetected )
    {
        // Detect MSAA 2x subsample order:
        detectMSAAOrder( context );
        orderDetected = true;
    }

    // PerfEventScope perfEvent(L"SMAA: Morphological Antialiasing");

    assert(((mode == MODE_SMAA_1X  || mode == MODE_SMAA_T2X) &&  pass == 0) ||
           ((mode == MODE_SMAA_S2X || mode == MODE_SMAA_4X)  && (pass == 0  || pass == 1)));
    assert(fused == nullptr || (selected == nullptr && mode == MODE_SMAA_T2X && fusedReprojectionNeighborhoodTechnique != nullptr));
    const bool edgeSelective = fused != nullptr && fused->edgeSelective;

    // Save the state:
    SaveViewportsScope saveViewport(context);
    SaveRenderTargetsScope saveRenderTargets(context);
    SaveInputLayoutScope saveInputLayout(context);
    SaveBlendStateScope saveBlendState(context);
    SaveDepthStencilScope saveDepthStencil(context);

    // Reset the render target:
    context->OMSetRenderTargets(0, nullptr, nullptr);

    if(stageHook) stageHook("SMAAStageEdges");

    // Selected route and Edge T2x-R: ping-pong the raw RG edges; the temporal selection itself is never fed back.
    if(selected || edgeSelective) {
        if(!previousRawEdgesRT) {
            ID3D11RenderTargetView *view=*edgesRT; D3D11_RENDER_TARGET_VIEW_DESC desc;view->GetDesc(&desc);
            previousRawEdgesRT=new RenderTarget(device,width,height,desc.Format);
        }
        std::swap(edgesRT,previousRawEdgesRT);
    }

    // Setup the viewport and the vertex layout:
    edgesRT->setViewport(context);
    
    //triangle->setInputLayout();
    // assert( false ); // check if you're setting the input layout correctly!

    // Clear render targets:
    float clearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    context->ClearRenderTargetView(*edgesRT, clearColor);
    context->ClearRenderTargetView(*blendRT, clearColor);

    // Edge T2x-R edgeImpl 7: the edge pass marks this frame's near-edge mask (cleared here); the selection also reads the
    // previous frame's mask, or the previous raw edges when the previous go() did not write one.
    const bool nearMask = edgeSelective && fused->edgeImpl == 7;
    nearMaskPreviousValid = nearMask && nearMaskWrittenLastFrame;
    nearMaskWrittenLastFrame = nearMask;
    if(nearMask) {
        if(!nearMaskTex[0]) {
            HRESULT hr;
            D3D11_TEXTURE2D_DESC desc = {};
            desc.Width = width; desc.Height = height; desc.MipLevels = 1; desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_R8_UNORM; desc.SampleDesc.Count = 1; desc.Usage = D3D11_USAGE_DEFAULT;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
            for(int i = 0; i < 2; i++) {
                V(device->CreateTexture2D(&desc, nullptr, &nearMaskTex[i]));
                V(device->CreateShaderResourceView(nearMaskTex[i], nullptr, &nearMaskSRV[i]));
                V(device->CreateUnorderedAccessView(nearMaskTex[i], nullptr, &nearMaskUAV[i]));
            }
        }
        nearMaskCurrent = 1 - nearMaskCurrent;
        context->ClearUnorderedAccessViewFloat(nearMaskUAV[nearMaskCurrent], clearColor);
    }

    // Get the subsample index:
    int subsampleIndex = getSubsampleIndex(mode, pass);

    // Setup variables:
    // if (preset == PRESET_CUSTOM) {
    //     V(thresholdVariable->SetFloat(threshold));
    //     V(cornerRoundingVariable->SetFloat(cornerRounding));
    //     V(maxSearchStepsVariable->SetFloat(float(maxSearchSteps)));
    //     V(maxSearchStepsDiagVariable->SetFloat(float(maxSearchStepsDiag)));
    // }
    // V(blendFactorVariable->SetFloat(pass == 0? 1.0f : 0.5f));
    if (preset == PRESET_CUSTOM)
        shaderConstantsInterface->SetVariablesA( context, threshold, cornerRounding, (float)maxSearchSteps, (float)maxSearchStepsDiag, pass == 0? 1.0f : 0.5f );
    else
        shaderConstantsInterface->SetVariablesA( context, 0.0f, 0.0f, 0.0f, 0.0f, pass == 0? 1.0f : 0.5f );

    // V(edgesTexVariable->SetResource(*edgesRT));
    // V(blendTexVariable->SetResource(*blendRT));
    // V(areaTexVariable->SetResource(areaTexSRV));
    // V(searchTexVariable->SetResource(searchTexSRV));
    // 
    // V(colorTexGammaVariable->SetResource(srcGammaSRV));
    // V(colorTexVariable->SetResource(srcSRV));
    // V(depthTexVariable->SetResource(depthSRV));
    // V(velocityTexVariable->SetResource(velocitySRV));

    texturesInterface->SetResource_areaTex(context, areaTexSRV);
    texturesInterface->SetResource_searchTex(context, searchTexSRV);
    texturesInterface->SetResource_colorTexGamma(context, srcGammaSRV);
    texturesInterface->SetResource_colorTex(context, srcSRV);
    texturesInterface->SetResource_depthTex(context, depthSRV);
    texturesInterface->SetResource_velocityTex(context, velocitySRV);

    // And here we go!
    // The dedicated stencil must describe this frame only. The original wrapper never cleared it, so the weight
    // pass also ran on every pixel that had been an edge in an earlier frame (same output, more work).
    if(dsv) context->ClearDepthStencilView(dsv, D3D11_CLEAR_STENCIL, 1.0f, 0);
    if(selected) {
        ID3D11ShaderResourceView *oldRaw=selected->previousValid ? (ID3D11ShaderResourceView*)*previousRawEdgesRT : nullptr;
        context->PSSetShaderResources(10,1,&oldRaw);
    }
    edgesDetectionPass(context, dsv, input, selected, nearMask);
    if(selected) {ID3D11ShaderResourceView *none=nullptr;context->PSSetShaderResources(10,1,&none);}
    texturesInterface->SetResource_edgesTex(context, *edgesRT);
    if(stageHook) stageHook("SMAAStageWeights");
    blendingWeightsCalculationPass(context, dsv, mode, subsampleIndex);
    texturesInterface->SetResource_blendTex(context, *blendRT);
    if(stageHook) stageHook("SMAAStageNeighborhood");
    neighborhoodBlendingPass(context, dstRTV, dsv, selected, fused);
    if(stageHook) stageHook(nullptr);

    // Reset external inputs, to avoid warnings:
    // V(colorTexGammaVariable->SetResource(nullptr));
    // V(colorTexVariable->SetResource(nullptr));
    // V(depthTexVariable->SetResource(nullptr));
    // V(velocityTexVariable->SetResource(nullptr));
    texturesInterface->SetResource_colorTexGamma( context, nullptr );
    texturesInterface->SetResource_colorTex( context, nullptr );
    texturesInterface->SetResource_depthTex( context, nullptr );
    texturesInterface->SetResource_velocityTex( context, nullptr );
    texturesInterface->SetResource_edgesTex( context, nullptr );
    texturesInterface->SetResource_blendTex( context, nullptr );

    // V(resolveTechnique->GetPassByIndex(0)->Apply(0));
    resolveTechnique->ApplyStates(context);
}


void SMAA::resolveSelected(ID3D11DeviceContext *context, ID3D11ShaderResourceView *current,
    ID3D11ShaderResourceView *previous, ID3D11ShaderResourceView *velocity,
    ID3D11RenderTargetView *nextHistory, ID3D11DepthStencilView *dsv, bool seed,
    ID3D11ShaderResourceView *previousVelocity) {
    SaveViewportsScope saveViewport(context);
    SaveRenderTargetsScope saveRenderTargets(context);
    SaveInputLayoutScope saveInputLayout(context);
    SaveBlendStateScope saveBlendState(context);
    SaveDepthStencilScope saveDepthStencil(context);
    context->OMSetRenderTargets(0, nullptr, nullptr);
    edgesRT->setViewport(context);
    texturesInterface->SetResource_colorTex(context, current);
    texturesInterface->SetResource_colorTexPrev(context, previous);
    texturesInterface->SetResource_velocityTex(context, velocity);
    if(!seed) context->PSSetShaderResources(12, 1, &previousVelocity);
    (seed ? selectedSeedResolveTechnique : selectedCross5ResolveTechnique)->ApplyStates(context);
    context->OMSetRenderTargets(1, &nextHistory, dsv);
    triangle->draw(context);
    context->OMSetRenderTargets(0, nullptr, nullptr);
    texturesInterface->SetResource_colorTex(context, nullptr);
    texturesInterface->SetResource_colorTexPrev(context, nullptr);
    texturesInterface->SetResource_velocityTex(context, nullptr);
    if(!seed) {ID3D11ShaderResourceView *none = nullptr; context->PSSetShaderResources(12, 1, &none);}
}

void SMAA::reproject(ID3D11DeviceContext * context,
                     ID3D11ShaderResourceView *currentSRV,
                     ID3D11ShaderResourceView *previousSRV,
                     ID3D11ShaderResourceView *velocitySRV,
                     ID3D11RenderTargetView *dstRTV) {
    // Save the state:
    SaveViewportsScope saveViewport(context);
    SaveRenderTargetsScope saveRenderTargets(context);
    SaveInputLayoutScope saveInputLayout(context);
    SaveBlendStateScope saveBlendState(context);
    SaveDepthStencilScope saveDepthStencil(context);

    context->OMSetRenderTargets(0, nullptr, nullptr);
    edgesRT->setViewport(context);

    // Setup variables:
    texturesInterface->SetResource_colorTex(context, currentSRV);
    texturesInterface->SetResource_colorTexPrev(context, previousSRV);
    texturesInterface->SetResource_velocityTex(context, velocitySRV);

    resolveTechnique->ApplyStates(context);

    // Do it!
    context->OMSetRenderTargets(1, &dstRTV, nullptr);
    triangle->draw(context);
    context->OMSetRenderTargets(0, nullptr, nullptr);

    // Reset external inputs, to avoid warnings:
    texturesInterface->SetResource_colorTex(context, nullptr);
    texturesInterface->SetResource_colorTexPrev(context, nullptr);
    texturesInterface->SetResource_velocityTex(context, nullptr);
}


void SMAA::separate(ID3D11DeviceContext * context,
                    ID3D11ShaderResourceView *srcSRV,
                    ID3D11RenderTargetView *dst1RTV,
                    ID3D11RenderTargetView *dst2RTV) {
    assert( false ); // not ported yet
    context; srcSRV; dst1RTV; dst2RTV;
#if 0
    HRESULT hr;

    PerfEventScope perfEvent(L"SMAA: Separate MSAA Samples Pass");

    // Save the state:
    SaveViewportsScope saveViewport(device);
    SaveRenderTargetsScope saveRenderTargets(device);
    SaveInputLayoutScope saveInputLayout(device);
    SaveBlendStateScope saveBlendState(device);
    SaveDepthStencilScope saveDepthStencil(device);

    // Setup the viewport and the vertex layout:
    edgesRT->setViewport();
    triangle->setInputLayout();

    // Setup variables:
    V(colorTexMSVariable->SetResource(srcSRV));

    // Select the technique accordingly:
    V(separateTechnique->GetPassByIndex(0)->Apply(0));

    // Do it!
    ID3D11RenderTargetView *dst[] = { dst1RTV, dst2RTV };
    device->OMSetRenderTargets(2, dst, nullptr);
    triangle->draw();
    device->OMSetRenderTargets(0, nullptr, nullptr);
#endif
}


void SMAA::loadAreaTex() {
    #if SMAA_USE_DDS_PRECOMPUTED_TEXTURES
    areaTex = nullptr;
    HRESULT hr;
    D3DX10_IMAGE_LOAD_INFO info = D3DX10_IMAGE_LOAD_INFO();
    info.MipLevels = 1;
    #if SMAA_ENABLE_COMPRESSION
    info.Format = DXGI_FORMAT_BC5_UNORM;
    #else
    info.Format = DXGI_FORMAT_R8G8_UNORM;
    #endif
    V(D3DX10CreateShaderResourceViewFromResource(device, GetModuleHandle(nullptr), L"AreaTexDX10.dds", &info, nullptr, &areaTexSRV, nullptr));
    #else
    HRESULT hr;

    D3D11_SUBRESOURCE_DATA data;
    data.pSysMem = areaTexBytes;
    data.SysMemPitch = AREATEX_PITCH;
    data.SysMemSlicePitch = 0;

    D3D11_TEXTURE2D_DESC descTex;
    descTex.Width = AREATEX_WIDTH;
    descTex.Height = AREATEX_HEIGHT;
    descTex.MipLevels = descTex.ArraySize = 1;
    descTex.Format = DXGI_FORMAT_R8G8_UNORM;
    descTex.SampleDesc.Count = 1;
    descTex.SampleDesc.Quality = 0;
    descTex.Usage = D3D11_USAGE_DEFAULT;
    descTex.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    descTex.CPUAccessFlags = 0;
    descTex.MiscFlags = 0;
    V(device->CreateTexture2D(&descTex, &data, &areaTex));

    D3D11_SHADER_RESOURCE_VIEW_DESC descSRV;
    descSRV.Format = descTex.Format;
    descSRV.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    descSRV.Texture2D.MostDetailedMip = 0;
    descSRV.Texture2D.MipLevels = 1;
    V(device->CreateShaderResourceView(areaTex, &descSRV, &areaTexSRV));
    #endif
}


void SMAA::loadSearchTex() {
    #if SMAA_USE_DDS_PRECOMPUTED_TEXTURES
    searchTex = nullptr;
    HRESULT hr;
    D3DX10_IMAGE_LOAD_INFO info = D3DX10_IMAGE_LOAD_INFO();
    info.MipLevels = 1;
    #if SMAA_ENABLE_COMPRESSION
    info.Format = DXGI_FORMAT_BC4_UNORM;
    #else
    info.Format = DXGI_FORMAT_R8_UNORM;
    #endif
    V(D3DX10CreateShaderResourceViewFromResource(device, GetModuleHandle(nullptr), L"SearchTex.dds", &info, nullptr, &searchTexSRV, nullptr));
    #else
    HRESULT hr;

    D3D11_SUBRESOURCE_DATA data;
    data.pSysMem = searchTexBytes;
    data.SysMemPitch = SEARCHTEX_PITCH;
    data.SysMemSlicePitch = 0;

    D3D11_TEXTURE2D_DESC descTex;
    descTex.Width = SEARCHTEX_WIDTH;
    descTex.Height = SEARCHTEX_HEIGHT;
    descTex.MipLevels = descTex.ArraySize = 1;
    descTex.Format = DXGI_FORMAT_R8_UNORM;
    descTex.SampleDesc.Count = 1;
    descTex.SampleDesc.Quality = 0;
    descTex.Usage = D3D11_USAGE_DEFAULT;
    descTex.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    descTex.CPUAccessFlags = 0;
    descTex.MiscFlags = 0;
    V(device->CreateTexture2D(&descTex, &data, &searchTex));

    D3D11_SHADER_RESOURCE_VIEW_DESC descSRV;
    descSRV.Format = descTex.Format;
    descSRV.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    descSRV.Texture2D.MostDetailedMip = 0;
    descSRV.Texture2D.MipLevels = 1;
    V(device->CreateShaderResourceView(searchTex, &descSRV, &searchTexSRV));
    #endif
}


void SMAA::edgesDetectionPass(ID3D11DeviceContext * context, ID3D11DepthStencilView *dsv, Input input, const SelectedTemporalTargets *selected,
                              bool nearMask) {
    //HRESULT hr;

    //PerfEventScope perfEvent(L"SMAA: Edge Detection Pass");

    // Select the technique accordingly:
    //V(edgeDetectionTechniques[int(input)]->GetPassByIndex(0)->Apply(0));
    (nearMask ? nearMaskEdgeTechniques[int(input)] : selected ? selectedEdgeTechniques[int(input)] : edgeDetectionTechniques[int(input)])->ApplyStates(context);

    // Do it! (edgeImpl 7: the near-edge mask is the UAV in slot 1)
    if(nearMask) {
        context->OMSetRenderTargetsAndUnorderedAccessViews(1, *edgesRT, dsv, 1, 1, &nearMaskUAV[nearMaskCurrent], nullptr);
        triangle->draw(context);
        ID3D11UnorderedAccessView *noUAV = nullptr;
        context->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 1, 1, &noUAV, nullptr);
        return;
    }
    context->OMSetRenderTargets(1, *edgesRT, dsv);
    triangle->draw(context);
    context->OMSetRenderTargets(0, nullptr, nullptr);
}


void SMAA::blendingWeightsCalculationPass(ID3D11DeviceContext * context, ID3D11DepthStencilView *dsv, Mode mode, int subsampleIndex) {
    //HRESULT hr;

    //PerfEventScope perfEvent(L"SMAA: Blending Weights Calculation Pass");

    /**
     * Orthogonal indices:
     *     [0]:  0.0
     *     [1]: -0.25
     *     [2]:  0.25
     *     [3]: -0.125
     *     [4]:  0.125
     *     [5]: -0.375
     *     [6]:  0.375
     *
     * Diagonal indices:
     *     [0]:  0.00,   0.00
     *     [1]:  0.25,  -0.25
     *     [2]: -0.25,   0.25
     *     [3]:  0.125, -0.125
     *     [4]: -0.125,  0.125
     *
     * Indices layout: indices[4] = { |, --,  /, \ }
     */

    switch (mode) {
        case MODE_SMAA_1X: {
            float indices[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            //V(subsampleIndicesVariable->SetFloatVector(indices));
            shaderConstantsInterface->SetVariablesB( context, indices );
            break;
        }
        case MODE_SMAA_T2X:
        case MODE_SMAA_S2X: {
            /***
             * Sample positions (bottom-to-top y axis):
             *   _______
             *  | S1    |  S0:  0.25    -0.25
             *  |       |  S1: -0.25     0.25
             *  |____S0_|
             */
              float indices[][4] = {
                { 1.0f, 1.0f, 1.0f, 0.0f }, // S0
                { 2.0f, 2.0f, 2.0f, 0.0f }  // S1
                // (it's 1 for the horizontal slot of S0 because horizontal
                //  blending is reversed: positive numbers point to the right)
            };
            //V(subsampleIndicesVariable->SetFloatVector(indices[subsampleIndex]));
            shaderConstantsInterface->SetVariablesB( context, indices[subsampleIndex] );
            break;
        }
        case MODE_SMAA_4X: {
            /***
             * Sample positions (bottom-to-top y axis):
             *   ________
             *  |  S1    |  S0:  0.3750   -0.1250
             *  |      S0|  S1: -0.1250    0.3750
             *  |S3      |  S2:  0.1250   -0.3750
             *  |____S2__|  S3: -0.3750    0.1250
             */
            float indices[][4] = {
                { 5.0f, 3.0f, 1.0f, 3.0f }, // S0
                { 4.0f, 6.0f, 2.0f, 3.0f }, // S1
                { 3.0f, 5.0f, 1.0f, 4.0f }, // S2
                { 6.0f, 4.0f, 2.0f, 4.0f }  // S3
            };
            //V(subsampleIndicesVariable->SetFloatVector(indices[subsampleIndex]));
            shaderConstantsInterface->SetVariablesB( context, indices[subsampleIndex] );
            break;
        }
    }

    // Setup the technique (again):
    // V(blendingWeightCalculationTechnique->GetPassByIndex(0)->Apply(0));
    blendingWeightCalculationTechnique->ApplyStates( context );

    // And here we go!
    context->OMSetRenderTargets(1, *blendRT, dsv);
    triangle->draw( context );
    context->OMSetRenderTargets(0, nullptr, nullptr);
}


// Edge T2x-R technique: variants 5..7 without a frame t-2 run variant 4; variants 6 and 7 run variant 5's still check
// while t, t-1 and t-2 share the camera and their own reprojected check otherwise.
// Variant 8 runs variant 5's still check while t, t-1 and t-2 share the camera and its own history test otherwise.
static int FusedEdgeTechnique( const SMAA::FusedResolveTargets & fused ) {
    if( fused.edgeVariant == 10 || fused.edgeVariant == 11 || fused.edgeVariant == 13 || fused.edgeVariant == 14 )
        return fused.previous2 != nullptr ? 12 : fused.edgeVariant;
    if( fused.edgeVariant == 15 || fused.edgeVariant == 16 )
        return fused.previous2 != nullptr ? 12 : fused.accumRestart ? 17 : fused.edgeVariant - 2;
    if( (fused.edgeVariant >= 18 && fused.edgeVariant <= 21) || (fused.edgeVariant >= 23 && fused.edgeVariant <= 31) )
        return fused.previous2 != nullptr ? 12 : fused.accumRestart ? 17 : fused.edgeVariant;
    if( fused.edgeVariant == 22 )
        return fused.previous2 != nullptr ? 5 : 22;
    if( fused.edgeVariant == 8 )
        return fused.previous2 != nullptr ? 5 : 8;
    if( fused.edgeVariant >= 5 && fused.previous2 == nullptr )
        return 4;
    if( (fused.edgeVariant == 6 || fused.edgeVariant == 7 || fused.edgeVariant == 9) && !fused.phaseMotion )
        return 5;
    return fused.edgeVariant;
}

void SMAA::neighborhoodBlendingPass(ID3D11DeviceContext * context, ID3D11RenderTargetView *dstRTV, ID3D11DepthStencilView *dsv, const SelectedTemporalTargets *selected,
                                    const FusedResolveTargets *fused) {
    //HRESULT hr;

    // PerfEventScope perfEvent(L"SMAA: Neighborhood Blending Pass");

    // Setup the technique (once again):
    // V(neighborhoodBlendingTechnique->GetPassByIndex(0)->Apply(0));
    const int still = (selected && selected->stillPrevious) ? selected->stillVariant : 0;
    assert( (selected == nullptr || (selected->stillPrevious != nullptr) == (selected->stillVariant != 0)) && still >= 0 && still <= 2 );
    assert( (still == 1) == (selected && selected->stillPrevious2 != nullptr) && (still == 2) == (selected && selected->stillDepth != nullptr && selected->stillPreviousDepth != nullptr) );
    SMAATechniqueInterface *fusedTechnique = fused ? fusedReprojectionNeighborhoodTechnique : nullptr;
    if( fused && fused->edgeSelective )
    {
        const int variant = FusedEdgeTechnique( *fused );
        // The selection cost implementations exist for variants 4 and 5 only (variant 5 runs 4 without frame t-2).
        assert( fused->edgeImpl >= 0 && fused->edgeImpl < 8 && (fused->edgeImpl == 0 || variant == 4 || variant == 5) );
        // edgeImpl 7 without the previous frame's mask selects from the raw edges (edgeImpl 0) for this frame.
        const int impl = (fused->edgeImpl == 7 && !nearMaskPreviousValid) ? 0 : fused->edgeImpl;
        fusedTechnique = impl != 0 ? fusedEdgeImplTechniques[impl][variant - 4] : fusedEdgeNeighborhoodTechniques[variant];
    }
    (still ? selectedNeighborhoodStillTechniques[still - 1] : selected ? selectedNeighborhoodTechnique : fused ? fusedTechnique : neighborhoodBlendingTechnique)->ApplyStates( context );
    // Replaced still frame: the previous spatial frame (t4), then the spatial frame t-2 (t13) or the two depths (t14, t15).
    ID3D11ShaderResourceView *stillViews[3] = { still ? selected->stillPrevious2 : nullptr, still ? selected->stillDepth : nullptr, still ? selected->stillPreviousDepth : nullptr };
    if( still )
    {
        texturesInterface->SetResource_colorTexPrev( context, selected->stillPrevious );
        context->PSSetShaderResources( 13, 3, stillViews );
    }

    // Fused T2x-R: the previous spatial frame for the resolve; the resolved colour is the first output, the spatial frame the second.
    if( fused )
    {
        texturesInterface->SetResource_colorTexPrev( context, fused->previous );
        context->PSSetShaderResources( 11, 1, &fusedRoundingSRV );
        // Edge T2x-R: the previous frame's raw edges (t10); this frame's edges are still bound as edgesTex.
        // edgeImpl 7 with the previous frame's mask: that mask (t10) and this frame's (t16) instead.
        const bool maskFrame = fused->edgeSelective && fused->edgeImpl == 7 && nearMaskPreviousValid;
        ID3D11ShaderResourceView *previousEdges = fused->edgeSelective ? (maskFrame ? nearMaskSRV[1 - nearMaskCurrent] : (ID3D11ShaderResourceView*)*previousRawEdgesRT) : nullptr;
        context->PSSetShaderResources( 10, 1, &previousEdges );
        ID3D11ShaderResourceView *currentMask = maskFrame ? nearMaskSRV[nearMaskCurrent] : nullptr;
        context->PSSetShaderResources( 16, 1, &currentMask );
        // Edge T2x-R with the same-phase check: the spatial frame t-2 (t12).
        ID3D11ShaderResourceView *previous2 = fused->edgeSelective ? fused->previous2 : nullptr;
        context->PSSetShaderResources( 12, 1, &previous2 );
        // Variant 6 in a frame whose camera moved in t-2..t: this frame's depth (t13) and the reprojection constants (b1).
        const int technique = fused->edgeSelective ? FusedEdgeTechnique( *fused ) : 0;
        if( technique == 6 || technique == 7 || technique == 9 )
        {
            assert( fused->depth != nullptr && fused->reprojectionConstants != nullptr );
            context->PSSetShaderResources( 13, 1, &fused->depth );
            context->PSSetConstantBuffers( 1, 1, &fused->reprojectionConstants );
        }
        // Variants 10 and 11: the accumulated history (t14) and the previous frame's velocity (t15).
        if( technique >= 10 )
        {
            assert( fused->accumOutput != nullptr && fused->accumPrevious != nullptr && (technique != 10 || fused->previousVelocity != nullptr) );
            ID3D11ShaderResourceView *accumViews[2] = { fused->accumPrevious, fused->previousVelocity };
            context->PSSetShaderResources( 14, 2, accumViews );
        }
    }

    // Do the final pass! (selected route: also to the next history)
    const bool accum = fused && fused->edgeSelective && FusedEdgeTechnique( *fused ) >= 10;
    ID3D11RenderTargetView *targets[3] = {fused ? fused->output : dstRTV, selected ? selected->nextHistory : fused ? dstRTV : nullptr, accum ? fused->accumOutput : nullptr};
    context->OMSetRenderTargets(accum ? 3 : (selected || fused) ? 2 : 1, targets, dsv);
    triangle->draw( context );
    context->OMSetRenderTargets(0, nullptr, nullptr);
    if( fused )
    {
        ID3D11ShaderResourceView *none = nullptr;
        texturesInterface->SetResource_colorTexPrev( context, nullptr );
        context->PSSetShaderResources( 11, 1, &none );
        context->PSSetShaderResources( 10, 1, &none );
        context->PSSetShaderResources( 16, 1, &none );
        context->PSSetShaderResources( 12, 1, &none );
        context->PSSetShaderResources( 13, 1, &none );
        ID3D11ShaderResourceView *noViews[2] = { nullptr, nullptr };
        context->PSSetShaderResources( 14, 2, noViews );
        ID3D11Buffer *noBuffer = nullptr;
        context->PSSetConstantBuffers( 1, 1, &noBuffer );
    }
    if( still )
    {
        stillViews[0] = stillViews[1] = stillViews[2] = nullptr;
        texturesInterface->SetResource_colorTexPrev( context, nullptr );
        context->PSSetShaderResources( 13, 3, stillViews );
    }
}


// D3DXMATRIX SMAA::JitteredMatrix(const D3DXMATRIX &worldViewProjection, Mode mode) const {
//     D3DXVECTOR2 jitter = getJitter(mode);
//     D3DXMATRIX translationMatrix;
//     D3DXMatrixTranslation(&translationMatrix, 2.0f * jitter.x / float(width), 2.0f * jitter.y / float(height), 0.0f);
//     return worldViewProjection * translationMatrix;
// }


void SMAA::nextFrame() {
    frameIndex = (frameIndex + 1) % 2;
}


void SMAA::detectMSAAOrder( ID3D11DeviceContext * context ) {
    // not sure this is needed as we could just use D3D11_STANDARD_MULTISAMPLE_PATTERN but let's leave it in here for now
#if 0
    BYTE value = 0;
    msaaOrderMap[0] = int(value == 255);
    msaaOrderMap[1] = int(value != 255);
#else
    HRESULT hr;

    // // Create the effect:
    // string s = "float4 RenderVS(float4 pos : POSITION,    inout float2 coord : TEXCOORD0) : SV_POSITION { pos.x = -0.5 + 0.5 * pos.x; return pos; }"
    //            "float4 RenderPS(float4 pos : SV_POSITION,       float2 coord : TEXCOORD0) : SV_TARGET   { return 1.0; }"
    //            "DepthStencilState DisableDepthStencil { DepthEnable = FALSE; StencilEnable = FALSE; };"
    //            "BlendState NoBlending { AlphaToCoverageEnable = FALSE; BlendEnable[0] = FALSE; };"
    //            "technique10 Render { pass Render {"
    //            "SetVertexShader(CompileShader(vs_4_0, RenderVS())); SetGeometryShader(NULL); SetPixelShader(CompileShader(ps_4_0, RenderPS()));"
    //            "SetDepthStencilState(DisableDepthStencil, 0);"
    //            "SetBlendState(NoBlending, float4(0.0f, 0.0f, 0.0f, 0.0f), 0xFFFFFFFF);"
    //            "}}"
    //            "Texture2DMS<float4, 2> texMS;"
    //            "float4 LoadVS(float4 pos : POSITION,    inout float2 coord : TEXCOORD0) : SV_POSITION { return pos; }"
    //            "float4 LoadPS(float4 pos : SV_POSITION,       float2 coord : TEXCOORD0) : SV_TARGET   { int2 ipos = int2(pos.xy); return texMS.Load(ipos, 0); }"
    //            "technique10 Load { pass Load {"
    //            "SetVertexShader(CompileShader(vs_4_0, LoadVS())); SetGeometryShader(NULL); SetPixelShader(CompileShader(ps_4_0, LoadPS()));"
    //            "SetDepthStencilState(DisableDepthStencil, 0);"
    //            "SetBlendState(NoBlending, float4(0.0f, 0.0f, 0.0f, 0.0f), 0xFFFFFFFF);"
    //            "}}";

    std::vector<D3D_SHADER_MACRO> defines;    defines.push_back( { nullptr, nullptr } );

    // Create the buffers:
    DXGI_SAMPLE_DESC sampleDesc = { 2, 0 };
    RenderTarget *renderTargetMS = new RenderTarget(device, 1, 1, DXGI_FORMAT_R8_UNORM, sampleDesc);
    RenderTarget *renderTarget = new RenderTarget(device, 1, 1, DXGI_FORMAT_R8_UNORM);
    ID3D11Texture2D *stagingTexture = Utils::createStagingTexture(device, *renderTarget);

    // Create a quad:
    //D3D10_PASS_DESC desc;
    //V(effect->GetTechniqueByName("Render")->GetPassByIndex(0)->GetDesc(&desc));
    Quad *quad = new Quad(device);

    // Save DX state:
    SaveViewportsScope saveViewport(context);
    SaveRenderTargetsScope saveRenderTargets(context);
    SaveInputLayoutScope saveInputLayout(context);

    // Set viewport and input layout:
    renderTargetMS->setViewport(context);
    //quad->setInputLayout();

    // Render a quad that fills the left half of a 1x1 buffer:
    //V(effect->GetTechniqueByName("Render")->GetPassByIndex(0)->Apply(0));
    msaaOrderRenderTechnique->ApplyStates(context);
    context->OMSetRenderTargets(1, *renderTargetMS, nullptr);
    quad->draw(context);
    context->OMSetRenderTargets(0, nullptr, nullptr);

    // Load the sample 0 from previous 1x1 buffer:
    //V(effect->GetVariableByName("texMS")->AsShaderResource()->SetResource(*renderTargetMS));
    texturesInterface->SetResource_colorTexMS( context, *renderTargetMS );
    //V(effect->GetTechniqueByName("Load")->GetPassByIndex(0)->Apply(0));
    msaaOrderLoadTechnique->ApplyStates(context);
    context->OMSetRenderTargets(1, *renderTarget, nullptr);
    quad->draw(context);
    context->OMSetRenderTargets(0, nullptr, nullptr);
    texturesInterface->SetResource_colorTexMS( context, nullptr );
    
    // Copy the sample #0 into CPU memory:
    context->CopyResource(stagingTexture, *renderTarget);
    D3D11_MAPPED_SUBRESOURCE map;
    V( context->Map( stagingTexture, 0, D3D11_MAP_READ, 0, &map) );
    BYTE value = ((char *) map.pData)[0];
    context->Unmap( stagingTexture, 0 );

    // Set the map indices:
    msaaOrderMap[0] = int(value == 255);
    msaaOrderMap[1] = int(value != 255);

    // Release memory
    //SAFE_RELEASE(effect);
    SAFE_DELETE(renderTargetMS);
    SAFE_DELETE(renderTarget);
    SAFE_RELEASE(stagingTexture);
    SAFE_DELETE(quad);
#endif
}


D3DXVECTOR2 SMAA::getJitter(Mode mode) const {
    switch (mode) {
        case SMAA::MODE_SMAA_1X:
        case SMAA::MODE_SMAA_S2X:
            return D3DXVECTOR2(0.0f, 0.0f);
        case SMAA::MODE_SMAA_T2X: {
            D3DXVECTOR2 jitters[] = {
                D3DXVECTOR2(-0.25f,  0.25f),
                D3DXVECTOR2( 0.25f, -0.25f)
            };
            return jitters[frameIndex];
        }
        case SMAA::MODE_SMAA_4X: {
            D3DXVECTOR2 jitters[] = {
                D3DXVECTOR2(-0.125f, -0.125f),
                D3DXVECTOR2( 0.125f,  0.125f)
            };
            return jitters[frameIndex];
        }
        default:
            throw logic_error("unexpected problem");
    }
}


int SMAA::getSubsampleIndex(Mode mode, int pass) const {
    switch (mode) {
        case SMAA::MODE_SMAA_1X:
            return 0;
        case SMAA::MODE_SMAA_T2X:
            return frameIndex;
        case SMAA::MODE_SMAA_S2X:
            return msaaReorder(pass);
        case SMAA::MODE_SMAA_4X:
            return 2 * frameIndex + msaaReorder(pass);
        default:
            throw logic_error("unexpected problem");
    }
}

