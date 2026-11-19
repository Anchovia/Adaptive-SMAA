///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Copyright (c) 2017, Intel Corporation
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated 
// documentation files (the "Software"), to deal in the Software without restriction, including without limitation 
// the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to the following conditions:
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of 
// the Software.
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
// THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE 
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, 
// TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE 
// SOFTWARE.
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// Author(s):  Filip Strugar (filip.strugar@intel.com)
//
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Core/vaCoreIncludes.h"
#include "Core/vaUI.h"

#include "Rendering/vaRenderingIncludes.h"

#define INCLUDED_FROM_CPP
#include "SMAAWrapper.hlsl"

namespace VertexAsylum
{
    class vaCameraBase;

    class vaSMAAWrapper : public VertexAsylum::vaRenderingModule, public vaUIPanel
    {
    public:
        // enum Mode { MODE_SMAA_1X, MODE_SMAA_T2X, MODE_SMAA_S2X, MODE_SMAA_4X, MODE_SMAA_COUNT = MODE_SMAA_4X };
        enum Preset { PRESET_LOW, PRESET_MEDIUM, PRESET_HIGH, PRESET_ULTRA, PRESET_CUSTOM, PRESET_COUNT = PRESET_CUSTOM };

        struct Settings
        {
            Preset                          Preset;

            Settings( )
            {
                this->Preset        = PRESET_HIGH;
            }
        };

    protected:
        Settings                    m_settings;

        SMAAShaderConstants         m_constants;
        vaTypedConstantBufferWrapper<SMAAShaderConstants>
                                    m_constantsBuffer;

        bool                        m_temporalModeEnabled               = false;
        bool                        m_temporalReprojectionEnabled       = false;
        int                         m_temporalFrameIndex                = 0;

        // Edge-selective temporal route; Off is the native T2X(-R) path. It uses no sample pattern,
        // camera/depth reprojection only. The optional step computes the velocity in the edge pass.
        bool                        m_selectedTemporal              = false;
        bool                        m_velocityInEdgePass            = false;
        bool                        m_adaptiveSearch                = false;  // Adaptive SMAA spatial search
    public:
        // Adaptive tier research parameters (experiment/adaptive-tier-validation). The defaults are
        // the shipped tiers (finalDelta < T1: 4/3 steps, < T2: 8/half, else Ultra); Diag1 < 0 means
        // SMAA_MAX_SEARCH_STEPS_DIAG / 2. EdgeFormat 0 keeps the original choice, 1 = RG8, 2 = RGBA8
        // (applies to Original and Adaptive), 3 = B5G6R5 / 4 = RGBA8 with the tier in the third channel (Adaptive only). Tier values only matter with Adaptive search.
        struct AdaptiveResearch
        {
            float T1 = 0.1f, T2 = 1.0f / 3.0f;
            int Steps0 = 4, Diag0 = 3, Steps1 = 8, Diag1 = -1;
            int EdgeFormat = 0;
            int MaxSteps = -1, MaxDiag = -1;    // >= 0: uniform Original search / top Adaptive tier
            bool CountSearch = false;           // diagnostic search-iteration target (research runs)
            int TierRule = 0;                   // 0 = fixed Steps0..Diag1; 1 = preset-relative (1/4, 1/2, preset)
            bool ClearMeta = false;             // true clears the tier target every frame (full-target dumps; SMAAAdaptiveTierConfig::clearMeta)
            int MetaProbe = 0;                  // research cost probe of the tier target (SMAAAdaptiveTierConfig::metaProbe)
            float EdgeThreshold = -1.0f;        // Adaptive edge detection threshold, < 0 = preset (SMAAAdaptiveTierConfig::threshold)
            int ThresholdBinLo = -1, ThresholdBinHi = -1;   // finalDelta bin (luma levels) the threshold applies to, -1 = all
            bool operator==( const AdaptiveResearch & o ) const { return T1 == o.T1 && T2 == o.T2 && Steps0 == o.Steps0 && Diag0 == o.Diag0 && Steps1 == o.Steps1 && Diag1 == o.Diag1 && EdgeFormat == o.EdgeFormat
                && MaxSteps == o.MaxSteps && MaxDiag == o.MaxDiag && CountSearch == o.CountSearch && TierRule == o.TierRule && ClearMeta == o.ClearMeta && MetaProbe == o.MetaProbe && EdgeThreshold == o.EdgeThreshold
                && ThresholdBinLo == o.ThresholdBinLo && ThresholdBinHi == o.ThresholdBinHi; }
            bool operator!=( const AdaptiveResearch & o ) const { return !( *this == o ); }
        };
    protected:
        AdaptiveResearch            m_adaptiveResearch;
        bool                        m_passTimersEnabled             = false;
        vaVector2                   m_lastTemporalProjectionOffset  = vaVector2(0,0);

        //bool                        m_debugShowEdges;

    protected:
        vaSMAAWrapper( const vaRenderingModuleParams & params );
    public:
        ~vaSMAAWrapper( );

    public:
        // Harness access to the same preset edited by the existing UI.
        Settings &                  GetSettings( ) { return m_settings; }
        void                        SetTemporalModeEnabled( bool enabled )
        {
            if( m_temporalModeEnabled != enabled )
            {
                m_temporalModeEnabled = enabled;
                ResetTemporalHistory( );
            }
        }
        bool                        GetTemporalModeEnabled( ) const      { return m_temporalModeEnabled; }
        void                        SetTemporalReprojectionEnabled( bool enabled )
        {
            if( m_temporalReprojectionEnabled != enabled )
            {
                m_temporalReprojectionEnabled = enabled;
                ResetTemporalHistory( );
            }
        }
        bool                        GetTemporalReprojectionEnabled( ) const { return m_temporalReprojectionEnabled; }

        // The app presents this texture instead of the render target bound for Draw(); non-null
        // only for a frame drawn on the selected route, whose next history is the final colour.
        virtual shared_ptr<vaTexture> GetPresentedOutputOverride() const {return nullptr;}
        enum class TemporalRoute {NativeT2XR,Selected,SelectedVelocityInEdge};
        // reprojection=false gives the no-reprojection ablations (O/A-T2X, O/A-ET2X); the
        // application must then select AAType::SMAA_T2x. Case 19 needs reprojection.
        void ApplyTemporalRoute(TemporalRoute route, bool adaptiveSearch=false, bool reprojection=true) {
            assert(reprojection||route!=TemporalRoute::SelectedVelocityInEdge);
            SetTemporalModeEnabled(true);SetTemporalReprojectionEnabled(reprojection);
            m_adaptiveSearch=adaptiveSearch;
            m_selectedTemporal=route!=TemporalRoute::NativeT2XR;
            m_velocityInEdgePass=route==TemporalRoute::SelectedVelocityInEdge;
            ResetTemporalHistory();
        }
        bool IsTemporalRoute(TemporalRoute route, bool adaptiveSearch=false, bool reprojection=true) const {
            return m_adaptiveSearch==adaptiveSearch&&GetTemporalModeEnabled()&&GetTemporalReprojectionEnabled()==reprojection&&m_selectedTemporal==(route!=TemporalRoute::NativeT2XR)
                &&m_velocityInEdgePass==(route==TemporalRoute::SelectedVelocityInEdge);
        }
        vaVector2 GetLastTemporalProjectionOffset() const {return m_lastTemporalProjectionOffset;}
        // SMAA 1X without jitter or history (the application must select AAType::SMAA).
        void ApplySpatialOnly(bool adaptiveSearch) {
            SetTemporalModeEnabled(false);SetTemporalReprojectionEnabled(false);
            m_adaptiveSearch=adaptiveSearch;m_selectedTemporal=false;m_velocityInEdgePass=false;
        }
        bool IsSpatialOnly(bool adaptiveSearch) const {
            return !GetTemporalModeEnabled()&&!GetTemporalReprojectionEnabled()&&m_adaptiveSearch==adaptiveSearch&&!m_selectedTemporal&&!m_velocityInEdgePass;
        }
        void SetAdaptiveResearch(const AdaptiveResearch & r) {m_adaptiveResearch=r;}
        const AdaptiveResearch & GetAdaptiveResearch() const {return m_adaptiveResearch;}
        // GPU timers SP_Edge/SP_Weights/SP_Blend around the three passes (Profile runs only).
        void SetPassTimersEnabled(bool enabled) {m_passTimersEnabled=enabled;}
        // Research diagnostics: the research settings the current SMAA object was built with, its
        // edge format (DXGI value, 0 before the first draw), and a staging readback of the edge,
        // tier, weight and input-luma targets of the last draw to <prefix>_{edges,meta,weights,luma}.bin.
        virtual bool IsAdaptiveResearchApplied() const {return false;}
        virtual int GetEdgeFormatInUse() const {return 0;}
        virtual int GetPresetInUse() const {return -1;}     // preset the live SMAA was built with
        // parts: DumpWeights | DumpCount (iteration count, if built) | DumpInputs (edges, tier, luma).
        enum DumpParts {DumpWeights=1,DumpCount=2,DumpInputs=4,DumpAll=7};
        virtual bool DumpDiagnostics(vaRenderDeviceContext &, const wstring &, int parts=DumpAll) {return false;}
        // frame 0/S0 uses SMAA jitter (+0.25, -0.25), while frame 1/S1 uses
        // (-0.25, +0.25) in clip space. vaCameraBase::SetSubpixelOffset flips
        // Y while applying it to the projection matrix.
        vaVector2                   GetTemporalJitterOffset( ) const
        {
            if(m_selectedTemporal)return vaVector2(0,0);
            return (m_temporalFrameIndex == 0)? vaVector2( 0.25f, 0.25f ) : vaVector2( -0.25f, -0.25f );
        }

        virtual void                ResetTemporalHistory( )             { m_temporalFrameIndex = 0; }

        // Applies SMAA to currently selected render target using provided inputs
        virtual vaDrawResultFlags   Draw( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor, const shared_ptr<vaTexture> & optionalInLuma = nullptr,
                                            const shared_ptr<vaTexture> & optionalDepth = nullptr, const vaCameraBase * optionalCamera = nullptr )  = 0;

        // if SMAA is no longer used make sure it's not reserving any memory
        virtual void                CleanupTemporaryResources( )                                                            = 0;

    protected:
        int                         GetTemporalFrameIndex( ) const       { return m_temporalFrameIndex; }
        void                        AdvanceTemporalFrame( )              { m_temporalFrameIndex = (m_temporalFrameIndex + 1) % 2; }

        // virtual void                UpdateConstants( vaRenderDeviceContext & renderContext );

    private:
        virtual void                UIPanelDraw( ) override;
        virtual bool                UIPanelIsListed( ) const override          { return false; }
    };

}
