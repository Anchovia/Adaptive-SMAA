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
        // Still phase of the selected route (see PrepareStillJitter).
        int                         m_temporalFrameIndex            = 0;      // history and jitter phase of this frame (0 or 1)
        int                         m_stillFrames                   = 0;      // consecutive frames with the previous frame's camera
        bool                        m_stillJitter                   = false;  // this frame is drawn with the paired T2x jitter
        bool                        m_stillDepthSwapRequest         = false;  // see TakeStillDepthSwapRequest
        int                         m_lastFrameStillVariant         = 0;      // validation harness
        bool                        m_lastFrameVelocitySkipped      = false;  // validation harness
        bool                        m_lastFrameCameraJittered       = false;  // validation harness

        //bool                        m_debugShowEdges;

    protected:
        vaSMAAWrapper( const vaRenderingModuleParams & params );
    public:
        ~vaSMAAWrapper( );

    public:
        // Validation harness access to the preset edited by the UI.
        Settings &                  GetSettings( )                      { return m_settings; }
        // Validation harness: what the last Draw() did (0 no replaced frame, 1 colour check, 2 depth test).
        int                         LastFrameStillVariant( ) const      { return m_lastFrameStillVariant; }
        bool                        LastFrameVelocitySkipped( ) const   { return m_lastFrameVelocitySkipped; }
        bool                        LastFrameCameraJittered( ) const    { return m_lastFrameCameraJittered; }
        // Adaptive SMAA (SMAA_ADAPTIVE_SEARCH): per-preset search tiers stored with the edges in an RGBA8 target.
        void                        SetAdaptiveSearch( bool enabled )   { m_adaptiveSearch = enabled; }
        bool                        GetAdaptiveSearch( ) const          { return m_adaptiveSearch; }

        // Selected temporal route: SMAA 1X, then history (weight 0.8, Catmull-Rom 5-tap) at the current raw
        // edges and the camera-reprojected previous raw edges, with the (c') Cross5 velocity weight. Camera/depth
        // reprojection only, no jitter while the camera moves. Draw() then needs the scene depth and camera.
        void                        SetSelectedTemporal( bool enabled ) { if( m_selectedTemporal != enabled ) { m_selectedTemporal = enabled; ResetTemporalHistory( ); } }
        bool                        GetSelectedTemporal( ) const        { return m_selectedTemporal; }
        // Still phase. Once the camera has equalled the previous frame's for two frames, frames are drawn with SMAA
        // T2x's paired jitter and the output is this frame blended with the previous one where the pixel did not
        // change: a same-phase colour check against the frame two back, and a 3x3 depth range test on the first two
        // such frames. Frames with the previous frame's camera also skip the camera velocity pass.
        // Each frame the application calls PrepareStillJitter() with its camera, draws the scene with that camera
        // offset by GetTemporalJitterOffset(), and passes the offset camera to Draw().
        virtual void                PrepareStillJitter( const vaCameraBase & ) { }
        // Frame 0 uses SMAA's jitter (+0.25, -0.25) and frame 1 (-0.25, +0.25) in clip space; vaCameraBase::SetSubpixelOffset
        // flips Y. Zero unless this is a still frame.
        vaVector2                   GetTemporalJitterOffset( ) const    { return !(m_selectedTemporal && m_stillJitter) ? vaVector2( 0.0f, 0.0f ) : (m_temporalFrameIndex == 0 ? vaVector2( 0.25f, 0.25f ) : vaVector2( -0.25f, -0.25f )); }
        // The depth test reads the previous frame's scene depth. Instead of copying it, Draw() keeps the depth buffer
        // it was given and asks the application to render the next frame into another one (true once per request).
        bool                        TakeStillDepthSwapRequest( )        { const bool request = m_stillDepthSwapRequest; m_stillDepthSwapRequest = false; return request; }
        // The next frame starts again from a seed (camera load, scene or image change; resize recreates everything).
        virtual void                ResetTemporalHistory( )             { m_temporalFrameIndex = 0; m_stillFrames = 0; m_stillJitter = false; m_stillDepthSwapRequest = false; }
        // Non-null only for a frame drawn on the selected route: its next history, which is the final colour.
        virtual shared_ptr<vaTexture> GetPresentedOutputOverride( ) const { return nullptr; }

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
