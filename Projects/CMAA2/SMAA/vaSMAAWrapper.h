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
        bool                        m_edgeTemporal                  = false;  // Edge T2x-R with the same-phase check and object motion vectors
        int                         m_temporalFrameIndex            = 0;      // history and jitter phase of this frame (0 or 1)
        bool                        m_lastFrameVelocitySkipped      = false;  // validation harness
        bool                        m_lastFrameCameraJittered       = false;  // validation harness
        bool                        m_lastFramePhaseCheck           = false;  // validation harness: frame t-2 bound
        bool                        m_lastFrameResolved             = false;  // validation harness: the fused resolve ran
        int                         m_lastFrameMovingObjects        = 0;      // validation harness

        //bool                        m_debugShowEdges;

    protected:
        vaSMAAWrapper( const vaRenderingModuleParams & params );
    public:
        ~vaSMAAWrapper( );

    public:
        // Validation harness access to the preset edited by the UI and what the last Draw() did.
        Settings &                  GetSettings( )                      { return m_settings; }
        bool                        LastFrameVelocitySkipped( ) const   { return m_lastFrameVelocitySkipped; }
        bool                        LastFrameCameraJittered( ) const    { return m_lastFrameCameraJittered; }
        bool                        LastFramePhaseCheck( ) const        { return m_lastFramePhaseCheck; }
        bool                        LastFrameResolved( ) const          { return m_lastFrameResolved; }
        int                         LastFrameMovingObjects( ) const     { return m_lastFrameMovingObjects; }
        // Adaptive SMAA (SMAA_ADAPTIVE_SEARCH): per-preset search tiers stored with the edges in an RGBA8 target.
        void                        SetAdaptiveSearch( bool enabled )   { m_adaptiveSearch = enabled; }
        bool                        GetAdaptiveSearch( ) const          { return m_adaptiveSearch; }

        // Edge T2x-R (A-ERSP-OV in the research), the temporal part of SMAA Adaptive + Temporal. SMAA 1x runs with SMAA
        // T2x's paired projection jitter and subsample indices on every frame, and its neighborhood pass resolves the
        // pixels next to a current or camera-reprojected previous SMAA edge (and jitter detail below the edge threshold)
        // against the previous spatial frame, as SMAA T2x-R does; every other pixel keeps this frame's spatial colour.
        // The velocity is the camera/depth velocity plus the velocity of the rigid objects that moved since the previous
        // frame (Draw()'s draw list). While frames t, t-1 and t-2 share the camera, a selected pixel whose colour differs
        // from frame t-2 (the same jitter phase) keeps this frame's colour. Frames with the previous frame's camera skip
        // the camera velocity pass. Draw() then needs the scene depth, the camera and the draw list.
        void                        SetEdgeTemporal( bool enabled )     { if( m_edgeTemporal != enabled ) { m_edgeTemporal = enabled; ResetTemporalHistory( ); } }
        bool                        GetEdgeTemporal( ) const            { return m_edgeTemporal; }
        // Each frame the application draws the scene with its camera offset by GetTemporalJitterOffset() and passes the
        // offset camera to Draw(). Frame 0 uses SMAA's jitter (+0.25, -0.25) and frame 1 (-0.25, +0.25) in clip space;
        // vaCameraBase::SetSubpixelOffset flips Y. Zero without the temporal part.
        vaVector2                   GetTemporalJitterOffset( ) const    { return !m_edgeTemporal ? vaVector2( 0.0f, 0.0f ) : (m_temporalFrameIndex == 0 ? vaVector2( 0.25f, 0.25f ) : vaVector2( -0.25f, -0.25f )); }
        // The next frame starts again from a seed (camera load, scene or image change; resize recreates everything).
        virtual void                ResetTemporalHistory( )             { m_temporalFrameIndex = 0; }

        // Applies SMAA to currently selected render target using provided inputs
        virtual vaDrawResultFlags   Draw( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor, const shared_ptr<vaTexture> & optionalInLuma = nullptr,
                                            const shared_ptr<vaTexture> & optionalDepth = nullptr, const vaCameraBase * optionalCamera = nullptr,
                                            const vaRenderMeshDrawList * optionalObjectDrawList = nullptr )  = 0;

        // if SMAA is no longer used make sure it's not reserving any memory
        virtual void                CleanupTemporaryResources( )                                                            = 0;

    protected:
        // virtual void                UpdateConstants( vaRenderDeviceContext & renderContext );

    private:
        virtual void                UIPanelDraw( ) override;
        virtual bool                UIPanelIsListed( ) const override          { return false; }
    };

}
