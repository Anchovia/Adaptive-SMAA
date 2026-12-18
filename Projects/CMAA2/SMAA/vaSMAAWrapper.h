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
    class vaRenderMeshDrawList;

    class vaSMAAWrapper : public VertexAsylum::vaRenderingModule, public vaUIPanel
    {
    public:
        // enum Mode { MODE_SMAA_1X, MODE_SMAA_T2X, MODE_SMAA_S2X, MODE_SMAA_4X, MODE_SMAA_COUNT = MODE_SMAA_4X };
        enum Preset { PRESET_LOW, PRESET_MEDIUM, PRESET_HIGH, PRESET_ULTRA, PRESET_CUSTOM, PRESET_COUNT = PRESET_CUSTOM };
        // Temporal part of SMAA 1x (original or Adaptive search); the panel shows them as T2x, T2x-R, Improved and T2x-R Fast:
        //  T2x             official SMAA T2x: the scene is drawn with the paired projection jitter and each frame is
        //                  mixed 1:1 with the previous spatial frame at the same pixel
        //  T2xReprojected  T2x with camera/depth reprojection and SMAA's velocity weight (SMAA_REPROJECTION)
        //  Selected        the selected route with (c') Cross5 and the still phase
        //  T2xReprojectedFast  T2x-R with the resolve inside the neighborhood blending pass and no velocity pass on
        //                  frames with the previous frame's camera (the velocity is zero there); same output as T2x-R
        //  EdgeT2xReprojected  T2x-R Fast with the resolve only at pixels next to a current or camera-reprojected
        //                  previous SMAA edge (both pixels of each edge); the jitter stays on in every frame
        enum class Temporal { T2x, T2xReprojected, Selected, T2xReprojectedFast, EdgeT2xReprojected };

        struct Settings
        {
            Preset                          Preset;
            bool                            TemporalEnabled;
            Temporal                        TemporalMethod;

            Settings( )
            {
                this->Preset            = PRESET_HIGH;
                this->TemporalEnabled   = false;
                this->TemporalMethod    = Temporal::Selected;
            }
        };

    protected:
        Settings                    m_settings;

        SMAAShaderConstants         m_constants;
        vaTypedConstantBufferWrapper<SMAAShaderConstants>
                                    m_constantsBuffer;

        bool                        m_adaptiveSearch                = false;  // Adaptive SMAA: 1% contrast-tiered search lengths
        // Temporal part in effect (see SetTemporalAvailable): at most one of m_nativeT2x and m_selectedTemporal.
        bool                        m_temporalAvailable             = false;  // SMAA 1x on a scene with a camera and depth
        bool                        m_nativeT2x                     = false;  // official SMAA T2x
        bool                        m_nativeReprojection            = false;  // ... with camera/depth reprojection (T2x-R)
        bool                        m_fusedResolve                  = false;  // ... with the resolve in the neighborhood pass (T2x-R Fast)
        bool                        m_fusedEdgeSelective            = false;  // ... only next to SMAA edges (Edge T2x-R)
        int                         m_fusedEdgeVariant              = 4;      // Edge T2x-R selection (SMAA::FusedResolveTargets::edgeVariant); the demo uses 4 (edges + difference band), the validation harness sets each mode's
        bool                        m_fusedStillSkipDisabled        = false;  // validation harness: T2x-R Fast with the velocity pass on every frame
        bool                        m_selectedTemporal              = false;  // selected temporal route with (c') Cross5
        // Still phase of the selected route (see PrepareStillJitter).
        int                         m_temporalFrameIndex            = 0;      // history and jitter phase of this frame (0 or 1)
        int                         m_stillFrames                   = 0;      // consecutive frames with the previous frame's camera
        bool                        m_stillJitter                   = false;  // this frame is drawn with the paired T2x jitter
        bool                        m_stillDepthSwapRequest         = false;  // see TakeStillDepthSwapRequest
        int                         m_lastFrameStillVariant         = 0;      // validation harness
        bool                        m_lastFrameVelocitySkipped      = false;  // validation harness
        bool                        m_lastFrameCameraJittered       = false;  // validation harness
        bool                        m_lastFramePhaseCheck           = false;  // validation harness: Edge T2x-R ran the same-phase check
        bool                        m_lastFramePhaseMotionCheck     = false;  // validation harness: Edge T2x-R ran the reprojected same-phase check (variant 6)
        bool                        m_objectMotionVectors           = false;  // object motion vectors over the camera velocity (experiment, not -R)
        int                         m_lastFrameMovingObjects        = 0;      // validation harness: moving rigid draws written to the velocity
        bool                        m_stageTimers                   = false;  // validation harness: profiler scopes per pass (SetStageTimers)
        int                         m_fusedEdgeImpl                 = 0;      // validation harness: SMAA::FusedResolveTargets::edgeImpl (SetFusedEdgeImpl)
        bool                        m_temporalPatternOff            = false;  // validation harness: native temporal modes without the paired jitter (SetTemporalPatternOff)

        //bool                        m_debugShowEdges;

    protected:
        vaSMAAWrapper( const vaRenderingModuleParams & params );
    public:
        ~vaSMAAWrapper( );

    public:
        // Validation harness: what the last Draw() did (0 no replaced frame, 1 colour check, 2 depth test).
        int                         LastFrameStillVariant( ) const      { return m_lastFrameStillVariant; }
        bool                        LastFrameVelocitySkipped( ) const   { return m_lastFrameVelocitySkipped; }
        bool                        LastFramePhaseCheck( ) const        { return m_lastFramePhaseCheck; }
        bool                        LastFramePhaseMotionCheck( ) const  { return m_lastFramePhaseMotionCheck; }
        int                         LastFrameMovingObjects( ) const     { return m_lastFrameMovingObjects; }
        // Object motion vectors (experiment/edge-t2xr-object-velocity): T2x-R and Edge T2x-R also write the velocity of
        // the rigid objects whose world transform changed since the previous frame (Draw()'s draw list). Off by default;
        // the camera/depth-only -R cases do not use it.
        void                        SetObjectMotionVectors( bool enabled )      { if( m_objectMotionVectors != enabled ) { m_objectMotionVectors = enabled; ResetTemporalHistory( ); } }
        bool                        GetObjectMotionVectors( ) const     { return m_objectMotionVectors; }
        // Stage timers (validation/edge-t2xr-stage-timing): T2x-R, T2x-R Fast and Edge T2x-R open a profiler scope per
        // pass inside the caller's SMAA scope, every frame: SMAAStageVelocity (camera velocity or its clear),
        // SMAAStageObjectVelocity, SMAAStageEdges (with the clears), SMAAStageWeights, SMAAStageNeighborhood (with the
        // fused resolve) and SMAAStageResolve (T2x-R's resolve pass; empty when fused). Off by default.
        void                        SetStageTimers( bool enabled )      { m_stageTimers = enabled; }
        // Edge T2x-R selection cost (experiment/edge-t2xr-selection-cost): SMAA::FusedResolveTargets::edgeImpl for edge
        // variants 4 and 5 (1 gathers, 2 band first, 3 both; 4 and 5 are diagnostics with another output; 6 is 0 compiled
        // as ps_5_0, the control for 1 and 3; experiment/ersp-fewer-reads: 7 velocity reuse, also for T2x-R Fast,
        // 8 blending-weight selection, 9 previous flag, 10 = 7 + 9, 11 = 7 + 8 + 9). 0 by default;
        // Draw() fails with another variant.
        void                        SetFusedEdgeImpl( int impl )        { m_fusedEdgeImpl = impl; }
        // Validation harness, jitter-off ablation: T2x, T2x-R, T2x-R Fast and Edge T2x-R draw the scene without the projection
        // jitter and run SMAA 1X's blending weights (subsample indices 0). History, velocity, resolve and edge selection stay.
        void                        SetTemporalPatternOff( bool off )   { if( m_temporalPatternOff != off ) { m_temporalPatternOff = off; ResetTemporalHistory( ); } }
        bool                        LastFrameCameraJittered( ) const    { return m_lastFrameCameraJittered; }
        // Adaptive SMAA (SMAA_ADAPTIVE_SEARCH): per-preset search tiers stored with the edges in an RGBA8 target.
        void                        SetAdaptiveSearch( bool enabled )   { m_adaptiveSearch = enabled; }
        bool                        GetAdaptiveSearch( ) const          { return m_adaptiveSearch; }

        Settings &                  GetSettings( )                      { return m_settings; }

        // The application calls this every frame: whether the temporal part chosen in the settings can run (SMAA 1x on
        // a scene with a camera and depth). A change of the temporal part in effect restarts it from a seed. While a
        // temporal part is active, Draw() needs the scene depth and the camera the scene was drawn with.
        // Selected route: SMAA 1X, then history (weight 0.8, Catmull-Rom 5-tap) at the current raw edges and the
        // camera-reprojected previous raw edges, with the (c') Cross5 velocity weight. Camera/depth reprojection only,
        // no jitter while the camera moves.
        void                        SetTemporalAvailable( bool available );
        bool                        GetTemporalActive( ) const          { return m_nativeT2x || m_selectedTemporal; }
        // Still phase. Once the camera has equalled the previous frame's for two frames, frames are drawn with SMAA
        // T2x's paired jitter and the output is this frame blended with the previous one where the pixel did not
        // change: a same-phase colour check against the frame two back, and a 3x3 depth range test on the first two
        // such frames. Frames with the previous frame's camera also skip the camera velocity pass.
        // Each frame with a temporal part active the application calls PrepareStillJitter() with its camera, draws the
        // scene with that camera offset by GetTemporalJitterOffset(), and passes the offset camera to Draw().
        virtual void                PrepareStillJitter( const vaCameraBase & ) { }
        // Frame 0 uses SMAA's jitter (+0.25, -0.25) and frame 1 (-0.25, +0.25) in clip space; vaCameraBase::SetSubpixelOffset
        // flips Y. T2x and T2x-R jitter every frame, the selected route only its still frames.
        void                        SetFusedStillSkipDisabled( bool disabled )  { m_fusedStillSkipDisabled = disabled; }   // validation harness
        void                        SetFusedEdgeVariant( int variant )          { m_fusedEdgeVariant = variant; }           // validation harness
        vaVector2                   GetTemporalJitterOffset( ) const    { return (!(m_nativeT2x || (m_selectedTemporal && m_stillJitter)) || (m_nativeT2x && m_temporalPatternOff)) ? vaVector2( 0.0f, 0.0f ) : (m_temporalFrameIndex == 0 ? vaVector2( 0.25f, 0.25f ) : vaVector2( -0.25f, -0.25f )); }
        // The depth test reads the previous frame's scene depth. Instead of copying it, Draw() keeps the depth buffer
        // it was given and asks the application to render the next frame into another one (true once per request).
        bool                        TakeStillDepthSwapRequest( )        { const bool request = m_stillDepthSwapRequest; m_stillDepthSwapRequest = false; return request; }
        // The next frame starts again from a seed (camera load, scene or image change; resize recreates everything).
        virtual void                ResetTemporalHistory( )             { m_temporalFrameIndex = 0; m_stillFrames = 0; m_stillJitter = false; m_stillDepthSwapRequest = false; }
        // Non-null only for a frame drawn on the selected route: its next history, which is the final colour.
        virtual shared_ptr<vaTexture> GetPresentedOutputOverride( ) const { return nullptr; }

        // Applies SMAA to currently selected render target using provided inputs
        virtual vaDrawResultFlags   Draw( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor, const shared_ptr<vaTexture> & optionalInLuma = nullptr,
                                            const shared_ptr<vaTexture> & optionalDepth = nullptr, const vaCameraBase * optionalCamera = nullptr,
                                            const vaRenderMeshDrawList * optionalObjectDrawList = nullptr )  = 0;

        // if SMAA is no longer used make sure it's not reserving any memory
        virtual void                CleanupTemporaryResources( )                                                            = 0;

    protected:
        // History, velocity and still-phase textures; the next temporal frame creates the ones its part needs.
        virtual void                ReleaseTemporalTextures( )                                                              { }

    protected:
        // virtual void                UpdateConstants( vaRenderDeviceContext & renderContext );

    private:
        virtual void                UIPanelDraw( ) override;
        virtual bool                UIPanelIsListed( ) const override          { return false; }
    };

}
