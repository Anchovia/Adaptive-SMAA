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

        bool                        m_adaptiveSearch                = false;  // Adaptive SMAA: 1% contrast-tiered search lengths
        bool                        m_selectedTemporal              = false;  // selected temporal route with (c') Cross5
        bool                        m_temporalEnabled               = true;   // Temporal checkbox of SMAA Adaptive + Temporal (key Y)
        int                         m_resolveVariant                = 0;      // validation only, 0 = the demo's Cross5
        bool                        m_nativeT2xR                    = false;  // official SMAA T2x with camera/depth reprojection
        int                         m_temporalFrameIndex            = 0;      // T2x-R: jitter and subsample pair of this frame (0 or 1)

        //bool                        m_debugShowEdges;

    protected:
        vaSMAAWrapper( const vaRenderingModuleParams & params );
    public:
        ~vaSMAAWrapper( );

    public:
        // Validation harness access to the preset edited by the UI.
        Settings &                  GetSettings( )                      { return m_settings; }
        // Adaptive SMAA (SMAA_ADAPTIVE_SEARCH): per-preset search tiers stored with the edges in an RGBA8 target.
        void                        SetAdaptiveSearch( bool enabled )   { m_adaptiveSearch = enabled; }
        bool                        GetAdaptiveSearch( ) const          { return m_adaptiveSearch; }

        // Selected temporal route: SMAA 1X, then history (weight 0.8, Catmull-Rom 5-tap) at the current raw
        // edges and the camera-reprojected previous raw edges, with the (c') Cross5 velocity weight. Camera/depth
        // reprojection only, no jitter. Draw() then needs the scene depth and camera.
        void                        SetSelectedTemporal( bool enabled ) { if( m_selectedTemporal != enabled ) { m_selectedTemporal = enabled; ResetTemporalHistory( ); } }
        bool                        GetSelectedTemporal( ) const        { return m_selectedTemporal; }
        // Temporal checkbox of SMAA Adaptive + Temporal (key Y). Off leaves Adaptive SMAA 1X of the same preset. The
        // sample passes it on through SetSelectedTemporal, so each switch restarts the history from a seed.
        void                        SetTemporalEnabled( bool enabled )  { m_temporalEnabled = enabled; }
        bool                        GetTemporalEnabled( ) const         { return m_temporalEnabled; }
        // SMAA T2x-R, the official T2x with camera/depth reprojection on the original spatial search: the scene is drawn
        // with GetTemporalJitterOffset(), go() uses the matching T2x subsample indices and reproject() mixes in the previous
        // spatial frame with the velocity weight. Draw() then needs the scene depth and the jittered camera.
        void                        SetNativeT2xR( bool enabled )       { if( m_nativeT2xR != enabled ) { m_nativeT2xR = enabled; ResetTemporalHistory( ); } }
        bool                        GetNativeT2xR( ) const              { return m_nativeT2xR; }
        // Frame 0 uses SMAA's jitter (+0.25, -0.25) and frame 1 (-0.25, +0.25) in clip space; vaCameraBase::SetSubpixelOffset
        // flips Y. Zero unless T2x-R is on.
        vaVector2                   GetTemporalJitterOffset( ) const    { return !m_nativeT2xR ? vaVector2( 0.0f, 0.0f ) : (m_temporalFrameIndex == 0 ? vaVector2( 0.25f, 0.25f ) : vaVector2( -0.25f, -0.25f )); }
        // The next frame starts again from a seed (camera load, scene or image change; resize recreates everything).
        virtual void                ResetTemporalHistory( )             { }
        // Non-null only for a frame drawn on the selected route: its next history, which is the final colour.
        virtual shared_ptr<vaTexture> GetPresentedOutputOverride( ) const { return nullptr; }
        // Validation harness: resolve variant of the selected route (see SMAA::resolveVariant); restarts the history.
        void                        SetResolveVariant( int variant )    { if( m_resolveVariant != variant ) { m_resolveVariant = variant; ResetTemporalHistory( ); } }
        int                         GetResolveVariant( ) const          { return m_resolveVariant; }
        // Validation harness: saves this frame's camera velocity (R16G16_FLOAT, currentUV - previousUV) as DDS.
        virtual bool                SaveVelocityForValidation( vaRenderDeviceContext &, const wstring & ) { return false; }
        // Validation harness: whether any temporal texture (history, spatial copy, velocity) is allocated.
        virtual bool                HasTemporalResources( ) const       { return false; }

        // Applies SMAA to currently selected render target using provided inputs
        virtual vaDrawResultFlags   Draw( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor, const shared_ptr<vaTexture> & optionalInLuma = nullptr,
                                            const shared_ptr<vaTexture> & optionalDepth = nullptr, const vaCameraBase * optionalCamera = nullptr )  = 0;

        // if SMAA is no longer used make sure it's not reserving any memory
        virtual void                CleanupTemporaryResources( )                                                            = 0;

    protected:
        // virtual void                UpdateConstants( vaRenderDeviceContext & renderContext );

    private:
        virtual void                UIPanelDraw( ) override;
        virtual bool                UIPanelIsListed( ) const override          { return false; }
    };

}
