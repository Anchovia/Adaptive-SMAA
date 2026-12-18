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
#include <functional>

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
             bool adaptiveSearch=false); // Adaptive SMAA: contrast-tiered search lengths (SMAA_ADAPTIVE_SEARCH).
        ~SMAA();

        // Outputs of go() on the selected temporal route of the improved SMAA.
        struct SelectedTemporalTargets {
            ID3D11RenderTargetView *nextHistory;    // Second neighborhood output.
            bool previousValid;                     // Previous raw edges belong to valid history.
            // Replaced still frame (drawn with the paired T2x jitter): the second neighborhood output is this frame
            // blended with the previous spatial frame where the pixel did not change. Null and 0 on other frames.
            ID3D11ShaderResourceView *stillPrevious = nullptr;  // The previous spatial frame.
            int stillVariant = 0;                               // 1: same-phase colour check; 2: depth test (first two replaced frames of a run).
            ID3D11ShaderResourceView *stillPrevious2 = nullptr; // Variant 1: the spatial frame t-2.
            ID3D11ShaderResourceView *stillDepth = nullptr, *stillPreviousDepth = nullptr; // Variant 2: scene depth of frames t and t-1.
        };

        // T2x-R with the resolve in the neighborhood pass (SMAA built with reprojection, MODE_SMAA_T2X): go() writes the
        // spatial frame to dstRTV as usual and the resolved colour to output.
        struct FusedResolveTargets {
            ID3D11RenderTargetView *output;         // Resolved colour (what reproject() would write).
            ID3D11ShaderResourceView *previous;     // The previous spatial frame (valid history).
            bool edgeSelective;                     // Edge T2x-R: only pixels next to a current or reprojected previous edge resolve.
            int edgeVariant;                        // ... 0 both sides of an edge, 1 the 3x3 neighbourhood of an edge pixel (EDGE_SELECT_SIDES 3),
                                                    // 2 both sides plus jitter-consistent detail (EDGE_SELECT_DETAIL 1), 3 the same with
                                                    // a cross-shaped range test, 4 with a difference band instead of a range test,
                                                    // 5 variant 4 with the same-phase colour check (EDGE_PHASE_CHECK 1) when previous2 is set,
                                                    // 6 variant 5 that also checks frames whose camera moved in t-2..t (phaseMotion,
                                                    // EDGE_PHASE_CHECK 2: frame t-2 reprojected by the camera), 7 variant 6
                                                    // with the reverse test (EDGE_PHASE_REVERSE 1), 8 variant 5 with a two-sided
                                                    // neighbourhood test against the history in the other frames (EDGE_PHASE_CHECK 3),
                                                    // 9 variant 5 that in the other frames rejects where both variant 7's and
                                                    // variant 8's tests fail (EDGE_PHASE_CHECK 4).
            ID3D11ShaderResourceView *previous2 = nullptr; // Variants 5 and 6: the spatial frame t-2 (variant 5 only while t, t-1 and t-2 share the camera).
            bool phaseMotion = false;               // Variants 6 and 7: the camera moved in t-2..t (reprojected check, needs depth and reprojectionConstants).
            ID3D11ShaderResourceView *depth = nullptr;          // Variant 6 with phaseMotion: this frame's depth (t13).
            ID3D11Buffer *reprojectionConstants = nullptr;      // Variant 6 with phaseMotion: SMAAReprojectionConstants (b1) with PreviousViewProj2.
            int edgeImpl = 0;                       // Variants 4 and 5 (experiment/edge-t2xr-selection-cost): 0 as is, 1 gathers
                                                    // (EDGE_SELECT_GATHER), 2 band before the previous edges (EDGE_SELECT_ORDER),
                                                    // 3 both; diagnostics with another output: 4 no previous edges
                                                    // (EDGE_SELECT_PREVIOUS 0), 5 selection without resolve (EDGE_SELECT_ONLY);
                                                    // 6 as 0 compiled as ps_5_0 (control for 1 and 3, which need ps_5_0).
                                                    // Fewer reads (experiment/ersp-fewer-reads): 7 reuses SMAA's velocity read
                                                    // (FUSED_VELOCITY_REUSE; also T2x-R Fast without edgeSelective), 8 selects by
                                                    // the blending weights (EDGE_SELECT_BLEND, another output), 9 reads the
                                                    // previous frame's test from an R8 flag (EDGE_PREVIOUS_FLAG), 10 = 7 + 9,
                                                    // 11 = 7 + 8 + 9.
            // Variants 10 and 11 (experiment/aersp-ov-thin-line-history): variant 5 whose selected pixels outside the
            // same-phase still check mix in the accumulated history (the previous output) with the selected route's
            // 5-tap Catmull-Rom filter and weight 0.8, scaled by Cross5 (variant 10) or fixed (variant 11).
            // Variants 13 and 14 (experiment/aersp-ov-history-cheap): the same with the weight from T2x-R's velocity alphas
            // (EDGE_ACCUM_ALPHA), 13 with the Catmull-Rom history, 14 with one bilinear read (EDGE_ACCUM_BILINEAR).
            // Variants 15 and 16: 13 and 14 whose first moving frame after a frame with an unmoved camera (accumRestart)
            // resolves as variant 4 and stores its spatial colour as the accumulated history (EDGE_ACCUM 3).
            // Variants 18..20 (experiment/aersp-ov-history-linear): 15 with the linear mix (EDGE_ACCUM_LINEAR), 19 and 20
            // accumulating only where the jitter phases differ by more than 16 or 32 levels (EDGE_ACCUM_GATE); 21 at 64 levels
            // and 22 (still frames as 5) keeping this frame's colour past 32 levels instead (experiment/aersp-ov-history-gate-sweep).
            // 23..31: AVLG32 whose accumulation carries on for 4 or 8 frames after a chain starts (experiment/aersp-ov-history-thin-chain).
            bool accumRestart = false;
            ID3D11RenderTargetView *accumOutput = nullptr;      // This frame's output again, the next frame's accumulated history.
            ID3D11ShaderResourceView *accumPrevious = nullptr;  // The accumulated history (t14).
            ID3D11ShaderResourceView *previousVelocity = nullptr; // Variant 10: the previous frame's velocity for Cross5 (t15).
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
                const SelectedTemporalTargets *selected=nullptr, // Selected temporal route; null is original SMAA.
                const FusedResolveTargets *fused=nullptr); // T2x-R with the resolve in the neighborhood pass.

        /**
         * Temporal resolve of the selected route, gated by the stencil written in the
         * first pass of go(). Writes only the next history. Without a seed it uses the
         * (c') Cross5 history weight, which reads the previous frame's velocity.
         */
        void resolveSelected(ID3D11DeviceContext *context, ID3D11ShaderResourceView *current,
            ID3D11ShaderResourceView *previous, ID3D11ShaderResourceView *velocity,
            ID3D11RenderTargetView *nextHistory, ID3D11DepthStencilView *dsv, bool seed,
            ID3D11ShaderResourceView *previousVelocity);

        /**
         * This function perform a temporal resolve of two buffers. They must
         * contain temporary jittered color subsamples.
         */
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
        // Stage timers (validation harness, vaSMAAWrapper::SetStageTimers): go() calls it with a stage name before the
        // edge (with the clears), weight and neighborhood passes and with nullptr after the last one.
        std::function<void(const char *)> stageHook;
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
        void neighborhoodBlendingPass(ID3D11DeviceContext * context, ID3D11RenderTargetView *dstRTV, ID3D11DepthStencilView *dsv, const SelectedTemporalTargets *selected=nullptr,
                                      const FusedResolveTargets *fused=nullptr);

        ID3D11Device *device;
        int width, height;
        Preset preset;
        //ID3D10Effect *effect;
        FullscreenTriangle *triangle;

        RenderTarget *edgesRT;
        RenderTarget *previousRawEdgesRT = nullptr;    // selected route: last frame's raw edges (ping-pong with edgesRT)
        RenderTarget *fusedFlagRT[2] = {};             // Edge T2x-R edgeImpl 9..11: this frame's and the previous frame's selection flag (R8)
        int fusedFlagCurrent = 0;                      // ... the one written this frame
        bool fusedFlagValid = false;                   // ... the other one holds the previous frame's flag
        RenderTarget *blendRT;

        ID3D11Texture2D *areaTex;
        ID3D11Buffer *fusedRoundingBuffer = nullptr;            // T2x-R Fast: the GPU's history rounding (FusedHistoryRounding.h)
        ID3D11ShaderResourceView *fusedRoundingSRV = nullptr;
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

        SMAATechniqueInterface *        edgeDetectionTechniques[3];
        SMAATechniqueInterface *        blendingWeightCalculationTechnique;
        SMAATechniqueInterface *        neighborhoodBlendingTechnique;
        SMAATechniqueInterface *        resolveTechnique;
        SMAATechniqueInterface *        separateTechnique;
        SMAATechniqueInterface *        selectedEdgeTechniques[4];  // [input]
        SMAATechniqueInterface *        selectedNeighborhoodTechnique, *selectedSeedResolveTechnique, *selectedCross5ResolveTechnique;
        SMAATechniqueInterface *        fusedReprojectionNeighborhoodTechnique;    // only with reprojection
        SMAATechniqueInterface *        fusedEdgeNeighborhoodTechniques[32];        // Edge T2x-R [edgeVariant], only with reprojection; 12 is the still
                                                                                    // frame of variants 10, 11 and 13..16 (variant 5 that also writes accumOutput),
                                                                                    // 17 the first moving frame of 15, 16 and 18..20 (EDGE_ACCUM 3)
        SMAATechniqueInterface *        fusedEdgeImplTechniques[12][2] = {};        // Edge T2x-R [edgeImpl][variant 4 or 5], edgeImpl 1..11
        SMAATechniqueInterface *        fusedEdgeFlagFirstTechniques[12][2] = {};   // edgeImpl 9..11 without a flag from the previous frame (EDGE_PREVIOUS_FLAG 2)
        SMAATechniqueInterface *        fusedVelocityReuseTechnique = nullptr;      // T2x-R Fast with edgeImpl 7 (FUSED_VELOCITY_REUSE)
        SMAATechniqueInterface *        fusedPhaseTechnique = nullptr;              // T2x-R Fast with the same-phase check when previous2 is set (FUSED_PHASE_CHECK)
        SMAATechniqueInterface *        selectedNeighborhoodStillTechniques[2]; // replaced still frames: [stillVariant - 1]

        SMAATechniqueInterface * msaaOrderRenderTechnique;
        SMAATechniqueInterface * msaaOrderLoadTechnique  ;

        float threshold, cornerRounding;
        int maxSearchSteps, maxSearchStepsDiag;

        int frameIndex;
        int msaaOrderMap[2];

        bool orderDetected = false;
};

#endif
