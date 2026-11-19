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


#ifndef SMAA_H
#define SMAA_H

#include "Rendering/DirectX/vaDirectXIncludes.h"
//#include <dxgi.h>
//#include <d3d10.h>
#include "RenderTarget.h"

/**
 * IMPORTANT NOTICE: please note that the documentation given in this file is
 * rather limited. We recommend first checking out SMAA.h in the root directory
 * of the source release (the shader header), then coming back here. This is
 * just a C++ interface to the shader.
 */

class SMAAShaderConstantsInterface
{
protected:
    virtual ~SMAAShaderConstantsInterface( ) { }

public:
    virtual void                        SetVariablesA( ID3D11DeviceContext * context, float thresholdVariable, float cornerRoundingVariable, float maxSearchStepsVariable, float maxSearchStepsDiagVariable, float blendFactorVariable ) = 0;
    virtual void                        SetVariablesB( ID3D11DeviceContext * context, float subsampleIndicesVariable[4] ) = 0;
};

class SMAATexturesInterface
{
protected:
    virtual ~SMAATexturesInterface( ) { }

public:
    virtual void                        SetResource_areaTex        ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) = 0;
    virtual void                        SetResource_searchTex      ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) = 0;
    virtual void                        SetResource_colorTex       ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) = 0;
    virtual void                        SetResource_colorTexGamma  ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) = 0;
    virtual void                        SetResource_colorTexPrev   ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) = 0;
    virtual void                        SetResource_colorTexMS     ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) = 0;
    virtual void                        SetResource_depthTex       ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) = 0;
    virtual void                        SetResource_velocityTex    ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) = 0;
    virtual void                        SetResource_edgesTex       ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) = 0;
    virtual void                        SetResource_blendTex       ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) = 0;
    virtual void                        SetResource_metaTex        ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) = 0;
};

class SMAATechniqueInterface
{
protected:
    virtual ~SMAATechniqueInterface( ) { }

public:
    // this should apply technique states, shaders and stuff but also input layout
    virtual void                        ApplyStates( ID3D11DeviceContext * context ) = 0;
};

class SMAATechniqueManagerInterface
{
protected:
    virtual ~SMAATechniqueManagerInterface( ) { }

public:
    virtual SMAATechniqueInterface *    CreateTechnique( const char * name, const std::vector<D3D_SHADER_MACRO> & defines ) = 0;
    virtual void                        DestroyAllTechniques( ) = 0;
};

// Adaptive tier research parameters (experiment/adaptive-tier-validation). The defaults are the
// shipped Adaptive SMAA values and add no shader macros. diag1 < 0 means SMAA_MAX_SEARCH_STEPS_DIAG / 2.
// maxSteps/maxDiag >= 0 replace the preset search length for Original (uniform, no tiers) and
// for the top Adaptive tier; countSearch adds the diagnostic iteration target. presetRelative
// derives the lower tiers from the preset (1/4 and 1/2 of its steps) and ignores steps0..diag1.
struct SMAAAdaptiveTierConfig {
    float t1 = 0.1f, t2 = 1.0f / 3.0f;
    int steps0 = 4, diag0 = 3, steps1 = 8, diag1 = -1;
    int maxSteps = -1, maxDiag = -1;
    bool countSearch = false;
    bool presetRelative = false;
    // Clear the R8 tier target every frame. Off by default: the weights pass reads the tier only at
    // its own pixel and only where the edge pass left stencil 1, and the edge pass writes the tier in
    // the same invocation that sets that stencil, so the clear does not change the output (240 frames
    // x 2 scenes pixel-identical) and skipping it saved 0.6-0.9 us per frame at 1920x1061 (2026-11-17).
    // Turn it on before dumping the whole target: off the edges it keeps values from earlier frames.
    bool clearMeta = false;
    // Research cost probe of the tier target (spatial 1X only): 0 = normal; 1 = the edge pass still
    // writes the tier, but the weights pass does not bind or read it and uses the top tier; 2 = no
    // tier target at all (not written, not bound), top tier everywhere. With the top tier at the
    // preset maximum all three give the preset's output.
    int metaProbe = 0;
    // Research: edge detection threshold for Adaptive search (SMAA_RESEARCH_THRESHOLD); < 0 keeps the preset value.
    float threshold = -1.0f;
    // With thresholdBinLo >= 0 the raised threshold applies only to pixels whose finalDelta, in luma levels,
    // lies in [thresholdBinLo, thresholdBinHi] (SMAA_RESEARCH_THRESHOLD_BIN_LO/HI).
    int thresholdBinLo = -1, thresholdBinHi = -1;
    bool operator==(const SMAAAdaptiveTierConfig &o) const { return t1 == o.t1 && t2 == o.t2 && steps0 == o.steps0 && diag0 == o.diag0 && steps1 == o.steps1 && diag1 == o.diag1
        && maxSteps == o.maxSteps && maxDiag == o.maxDiag && countSearch == o.countSearch && presetRelative == o.presetRelative && clearMeta == o.clearMeta && metaProbe == o.metaProbe && threshold == o.threshold
        && thresholdBinLo == o.thresholdBinLo && thresholdBinHi == o.thresholdBinHi; }
    bool operator!=(const SMAAAdaptiveTierConfig &o) const { return !(*this == o); }
};
// Edge render target format; Default keeps the original choice (RGBA8 only with an NVIDIA adapter desc).
// B5G6R5Tier (research, Adaptive only): B5G6R5 edges, same 16 bits per texel as RG8, with the search
// tier in the third channel instead of the separate R8 tier target (SMAA_ADAPTIVE_TIER_IN_EDGES).
// The per-frame clear of a B5G6R5 target cost about 12.4 us at 1920x1061 (no fast clear, 2026-11-18).
// RGBA8Tier: the same shaders with RGBA8 edges (alpha unused).
enum class SMAAEdgeFormat { Default, RG8, RGBA8, B5G6R5Tier, RGBA8Tier };
// Optional GPU timers around the three SMAA passes (tier-validation Profile phase only).
class SMAAPassTimerInterface {
public:
    virtual void beginPass(const char *name) = 0;
    virtual void endPass() = 0;
protected:
    virtual ~SMAAPassTimerInterface() { }
};

class SMAA {
    public:
        class ExternalStorage;

        enum Mode { MODE_SMAA_1X, MODE_SMAA_T2X, MODE_SMAA_S2X, MODE_SMAA_4X, MODE_SMAA_COUNT=MODE_SMAA_4X };
        enum Preset { PRESET_LOW, PRESET_MEDIUM, PRESET_HIGH, PRESET_ULTRA, PRESET_CUSTOM, PRESET_COUNT=PRESET_CUSTOM };
        enum Input { INPUT_LUMA, INPUT_LUMA_RAW, INPUT_COLOR, INPUT_DEPTH, INPUT_COUNT=INPUT_DEPTH };

        /**
         * By default, two render targets will be created for storing
         * intermediate calculations. If you have spare render targets,
         * search for @EXTERNAL_STORAGE.
         */
        SMAA(ID3D11Device *device, SMAAShaderConstantsInterface * shaderConstantsInterface, SMAATexturesInterface * texturesInterface, SMAATechniqueManagerInterface * techniqueManagerInterface, int width, int height, 
             Preset preset=PRESET_HIGH, bool predication=false, bool reprojection=false, const DXGI_ADAPTER_DESC *adapterDesc=NULL,
             const ExternalStorage &storage=ExternalStorage(),
             bool adaptiveSearch=false, // Adaptive SMAA: contrast-tiered search lengths (SMAA_ADAPTIVE_SEARCH).
             const SMAAAdaptiveTierConfig &tier=SMAAAdaptiveTierConfig(), SMAAEdgeFormat edgeFormat=SMAAEdgeFormat::Default);
        ~SMAA();

        // Outputs of go() on the edge-selective temporal route.
        struct SelectedTemporalTargets {
            ID3D11RenderTargetView *nextHistory;    // Second neighborhood output.
            bool previousValid;                     // Previous raw edges belong to valid history.
            ID3D11RenderTargetView *velocity;       // Case 19: the edge pass stores the camera velocity here (retained pixels only); depthSRV must be set. Null otherwise.
        };

        /**
         * Mandatory input textures varies depending on 'input':
         *    INPUT_LUMA:
         *    INPUT_COLOR:
         *        go(srcGammaSRV, srcSRV, nullptr,  depthSRV, dsv)
         *    INPUT_DEPTH:
         *        go(nullptr,     srcSRV, depthSRV, depthSRV, dsv)
         *
         * You can safely pass everything (do not use NULLs) if you want, the
         * extra paramters will be ignored accordingly. See descriptions below.
         *
         * Input texture 'depthSRV' will be used for predication if enabled. We
         * recommend using a light accumulation buffer or object ids, if
         * available; it'll probably yield better results.
         *
         * To ease implementation, everything is saved (blend state, viewport,
         * etc.), you may want to check Save*Scope in the implementation if you
         * don't need this.
         *
         * IMPORTANT: The stencil component of 'dsv' is used to mask zones to
         * be processed. It is assumed to be already cleared to zero when this
         * function is called. It is not done here because it is usually
         * cleared together with the depth.
         */
        void go(ID3D11DeviceContext * context,
                ID3D11ShaderResourceView *srcGammaSRV, // Non-SRGB version of the input color texture.
                ID3D11ShaderResourceView *srcSRV, // SRGB version of the input color texture.
                ID3D11ShaderResourceView *depthSRV, // Input depth texture.
                ID3D11ShaderResourceView *velocitySRV, // Input velocity texture, if reproject is going to be called later on, nullptr otherwise.
                ID3D11RenderTargetView *dstRTV, // Output render target.
                ID3D11DepthStencilView *dsv, // Depth-stencil buffer for optimizations.
                Input input, // Selects the input for edge detection.
                Mode mode=MODE_SMAA_1X, // Selects the SMAA mode.
                int pass=0, // Selects the S2x or 4x pass (either 0 or 1).
                const SelectedTemporalTargets *selected=nullptr); // Edge-selective temporal route; null is original SMAA.

        /**
         * Temporal resolve of the edge-selective route, gated by the stencil written
         * in the first pass of go(). Writes only the next history.
         */
        void resolveSelected(ID3D11DeviceContext *context, ID3D11ShaderResourceView *current,
            ID3D11ShaderResourceView *previous, ID3D11ShaderResourceView *velocity,
            ID3D11RenderTargetView *nextHistory, ID3D11DepthStencilView *dsv, bool seed);

        void reproject(ID3D11DeviceContext * context,
                       ID3D11ShaderResourceView *currentSRV,
                       ID3D11ShaderResourceView *previousSRV,
                       ID3D11ShaderResourceView *velocitySRV,
                       ID3D11RenderTargetView *dstRTV);

        /**
         * This function separates 2 subsamples in a 2x multisampled buffer
         * (srcSRV) into two different render targets.
         */
        void separate(ID3D11DeviceContext * context,
                      ID3D11ShaderResourceView *srcSRV,
                      ID3D11RenderTargetView *dst1RTV,
                      ID3D11RenderTargetView *dst2RTV);

        /**
         * Reorders the subsample indices to match the standard
         * D3D1*_STANDARD_MULTISAMPLE_PATTERN arrangement.
         * See related SMAA::detectMSAAOrder.
         */
        int msaaReorder(int sample) const { return msaaOrderMap[sample]; }

        /**
         * Gets the render target size the object operates on.
         */
        int getWidth() const { return width; }
        int getHeight() const { return height; }

        Preset getPreset() const { return preset; }

        /**
         * Threshold for the edge detection. Only has effect if PRESET_CUSTOM
         * is selected.
         */
        float getThreshold() const { return threshold; }
        void setThreshold(float _threshold) { this->threshold = _threshold; }

        /**
         * Maximum length to search for horizontal/vertical patterns. Each step
         * is two pixels wide. Only has effect if PRESET_CUSTOM is selected.
         */
        int getMaxSearchSteps() const { return maxSearchSteps; }
        void setMaxSearchSteps(int _maxSearchSteps) { this->maxSearchSteps = _maxSearchSteps; }

        /**
         * Maximum length to search for diagonal patterns. Only has effect if
         * PRESET_CUSTOM is selected.
         */
        int getMaxSearchStepsDiag() const { return maxSearchStepsDiag; }
        void setMaxSearchStepsDiag(int _maxSearchStepsDiag) { this->maxSearchStepsDiag = _maxSearchStepsDiag; }

        /**
         * Desired corner rounding, from 0.0 (no rounding) to 100.0 (full
         * rounding). Only has effect if PRESET_CUSTOM is selected.
         */
        float getCornerRounding() const { return cornerRounding; }
        void setCornerRounding(float _cornerRounding) { this->cornerRounding = _cornerRounding; }

        /**
         * These two are just for debugging purposes.
         */
        RenderTarget *getEdgesRenderTarget() { return edgesRT; }
        RenderTarget *getBlendRenderTarget() { return blendRT; }
        RenderTarget *getMetaRenderTarget() { return metaRT; }  // Adaptive only, else null.
        bool isMetaCleared() const { return clearMeta; }  // tier target cleared every frame (full dump valid)
        RenderTarget *getCountRenderTarget() { return countRT; }  // countSearch only, else null.
        DXGI_FORMAT getEdgeFormat() const { return edgeFormat; }
        void setPassTimers(SMAAPassTimerInterface *timers) { passTimers = timers; }

        // /**
        //  * Get the offset used to jitter the transformations matrix.
        //  */
        D3DXVECTOR2 getJitter(Mode mode) const;

        // // /**
        // //  * Jitters the transformations matrix.
        // //  */
        // D3DXMATRIX JitteredMatrix(const D3DXMATRIX &worldViewProjection, Mode mode) const;

        /**
         * Increases the subpixel counter.
         */
        void nextFrame();
        void resetFrame() { frameIndex = 0; }
        int getFrameIndex() const { return frameIndex; }

        /**
         * @EXTERNAL_STORAGE
         *
         * If you have one or two spare render targets of the same size as the
         * backbuffer, you may want to pass them to SMAA::SMAA() using a
         * ExternalStorage object. You may pass one or the two, depending on
         * what you have available.
         *
         * A non-sRGB RG buffer (at least) is expected for storing edges.
         * A non-sRGB RGBA buffer is expected for the blending weights.
         */
        class ExternalStorage {
            public:
                ExternalStorage(ID3D11ShaderResourceView *edgesSRV=nullptr,
                                ID3D11RenderTargetView *edgesRTV=nullptr,
                                ID3D11ShaderResourceView *weightsSRV=nullptr,
                                ID3D11RenderTargetView *weightsRTV=nullptr)
                    : edgesSRV(edgesSRV),
                      edgesRTV(edgesRTV), 
                      weightsSRV(weightsSRV),
                      weightsRTV(weightsRTV) {}

            ID3D11ShaderResourceView *edgesSRV, *weightsSRV;
            ID3D11RenderTargetView *edgesRTV, *weightsRTV;
        };

    private:
        /**
         * Detects the sample order of MSAA 2x by rendering a quad that fills
         * the left half of a 1x1 MSAA 2x buffer. The sample #0 of this buffer
         * is then loaded and stored into a temporal 1x1 buffer. We transfer
         * this value to the CPU, and check its value to determine the actual
         * sample order. See related SMAA::msaaReorder.
         */
        void detectMSAAOrder(ID3D11DeviceContext * context);

        int getSubsampleIndex(Mode mode, int pass) const;

        void loadAreaTex();
        void loadSearchTex();
        void edgesDetectionPass(ID3D11DeviceContext * context, ID3D11DepthStencilView *dsv, Input input, const SelectedTemporalTargets *selected=nullptr);
        void blendingWeightsCalculationPass(ID3D11DeviceContext * context, ID3D11DepthStencilView *dsv, Mode mode, int subsampleIndex);
        void neighborhoodBlendingPass(ID3D11DeviceContext * context, ID3D11RenderTargetView *dstRTV, ID3D11DepthStencilView *dsv, const SelectedTemporalTargets *selected=nullptr);

        ID3D11Device *device;
        int width, height;
        Preset preset;
        //ID3D10Effect *effect;
        FullscreenTriangle *triangle;

        RenderTarget *edgesRT;
        RenderTarget *previousRawEdgesRT = nullptr;
        RenderTarget *blendRT;
        RenderTarget *metaRT = nullptr;     // Adaptive search tier; null for Original SMAA.

        ID3D11Texture2D *areaTex;
        ID3D11ShaderResourceView *areaTexSRV;
        ID3D11Texture2D *searchTex;
        ID3D11ShaderResourceView *searchTexSRV;

        //ID3D10EffectScalarVariable *thresholdVariable, *cornerRoundingVariable,
        //                           *maxSearchStepsVariable, *maxSearchStepsDiagVariable,
        //                           *blendFactorVariable;
        //ID3D10EffectVectorVariable *subsampleIndicesVariable;
        //ID3D10EffectShaderResourceVariable *areaTexVariable, *searchTexVariable,
        //                                   *colorTexVariable, *colorTexGammaVariable, *colorTexPrevVariable, *colorTexMSVariable,
        //                                   *depthTexVariable, *velocityTexVariable,
        //                                   *edgesTexVariable, *blendTexVariable;
        //
        //ID3D10EffectTechnique *edgeDetectionTechniques[3],
        //                      *blendingWeightCalculationTechnique,
        //                      *neighborhoodBlendingTechnique,
        //                      *resolveTechnique,
        //                      *separateTechnique;

        SMAAShaderConstantsInterface *  shaderConstantsInterface;
        SMAATexturesInterface *         texturesInterface;
        SMAATechniqueManagerInterface * techniqueManagerInterface;

        SMAATechniqueInterface *        edgeDetectionTechniques[4];
        SMAATechniqueInterface *        blendingWeightCalculationTechnique;
        SMAATechniqueInterface *        neighborhoodBlendingTechnique;
        SMAATechniqueInterface *selectedEdgeTechniques[2][4]; // [velocity in the edge pass][input]
        SMAATechniqueInterface *selectedNeighborhoodTechnique, *selectedResolveTechnique, *selectedSeedResolveTechnique;
        SMAATechniqueInterface *        resolveTechnique;
        SMAATechniqueInterface *        separateTechnique;

        SMAATechniqueInterface * msaaOrderRenderTechnique;
        SMAATechniqueInterface * msaaOrderLoadTechnique  ;

        float threshold, cornerRounding;
        int maxSearchSteps, maxSearchStepsDiag;

        int frameIndex;
        int msaaOrderMap[2];

        bool orderDetected = false;
        bool adaptiveSearch = false;
        bool clearMeta = false;
        int metaProbe = 0;
        DXGI_FORMAT edgeFormat = DXGI_FORMAT_UNKNOWN;
        SMAAPassTimerInterface *passTimers = nullptr;
        RenderTarget *countRT = nullptr;
};

#endif
