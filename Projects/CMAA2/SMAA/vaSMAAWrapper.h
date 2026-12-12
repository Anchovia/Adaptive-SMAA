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
        // History rejection experiment on the selected route; each filter is used on its own.
        enum class SelectedHistoryFilter { None, NeighborhoodClamp, PreviousDepth, VelocityWeight, VelocityPingPong, VelocityPingPongKeep,
            VelocityPingPongCross5, VelocityPingPongFootprint12 };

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
        SelectedHistoryFilter       m_selectedHistoryFilter         = SelectedHistoryFilter::None;
        bool                        m_adaptiveSearch                = false;  // Adaptive SMAA spatial search
        // Still-phase T2x stage on the selected route (needs the (c') velocity ping-pong): once the
        // unjittered camera has stayed the same for m_stillFramesToJitter consecutive frames, the next
        // frames use the native paired T2x jitter and a full-screen two-frame blend that runs before
        // the edge-selective resolve. Moving frames are drawn as without the stage.
        bool                        m_stillT2XStage                 = false;
        bool                        m_stillJitter                   = false;    // paired jitter and T2x stage of the next frame
        bool                        m_lastFrameStillStage           = false;    // the last drawn frame used them
        int                         m_stillFrames                   = 0;
        int                         m_stillFramesToJitter           = 1;
        // Motion guard: the jitter of a frame is chosen before its camera is compared, so the first frame
        // after the camera starts moving is still jittered. With the guard, that frame skips the two-frame
        // blend (the selected resolve runs on its jittered spatial colour as on a moving frame).
        bool                        m_stillMotionGuard              = false;
        bool                        m_lastFrameStillBlendSkipped    = false;
        bool                        m_stillNeighborhoodClamp        = false;    // clamp the previous colour of the blend to the current 3x3
        // Immediate decision: the app calls PrepareStillJitter() with the frame's camera before it reads
        // the jitter, so the still count and the jitter follow this frame's camera (no frame of delay).
        // Draw() checks that its own camera comparison agrees.
        bool                        m_stillImmediate                = false;
        bool                        m_stillPrepared                 = false;    // PrepareStillJitter() ran for this frame
        bool                        m_stillDecisionMismatch         = false;    // the last Draw() disagreed with the decision
        // Still-phase replacement (needs the immediate decision): frames whose camera equals the previous
        // frame's skip the camera velocity pass (the velocity texture is cleared to zero once instead), and
        // still-stage frames write the two-frame blend from the neighborhood pass and skip both the
        // separate blend pass and the selected resolve.
        bool                        m_stillReplace                  = false;
        bool                        m_lastFrameStillReplaced        = false;    // the last drawn frame used the fused blend
        bool                        m_lastFrameVelocitySkipped      = false;    // the last drawn frame skipped the velocity pass
        // Same-phase colour check on replaced frames (0 off, 1 Strict, 2 Warm, 3 Guard): a pixel blends only
        // where this frame matches frame t-2 and the previous frame matched frame t-3 (both of the same jitter
        // phase). The first three replaced frames of a run cannot check both; Strict does not blend there,
        // Warm blends as the replacement without the check, Guard blends where the previous colour lies in
        // this frame's input 3x3 range (and, on the third, where this frame matches frame t-2).
        int                         m_stillPhaseColor               = 0;
        int                         m_lastFrameStillPhaseVariant    = 0;        // the shader variant of the last drawn frame (0 = none)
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
        void ApplyTemporalRoute(TemporalRoute route) {
            SetTemporalModeEnabled(true);SetTemporalReprojectionEnabled(true);
            m_selectedTemporal=route!=TemporalRoute::NativeT2XR;
            m_velocityInEdgePass=route==TemporalRoute::SelectedVelocityInEdge;
            ResetTemporalHistory();
        }
        bool IsTemporalRoute(TemporalRoute route) const {
            return GetTemporalModeEnabled()&&GetTemporalReprojectionEnabled()&&m_selectedTemporal==(route!=TemporalRoute::NativeT2XR)
                &&m_velocityInEdgePass==(route==TemporalRoute::SelectedVelocityInEdge);
        }
        // Valid on the selected route; with the velocity in the edge pass (case 19) only the ping-pong filters.
        void SetSelectedHistoryFilter(SelectedHistoryFilter filter) {
            if(m_selectedHistoryFilter!=filter){m_selectedHistoryFilter=filter;ResetTemporalHistory();}
        }
        SelectedHistoryFilter GetSelectedHistoryFilter() const {return m_selectedHistoryFilter;}
        vaVector2 GetLastTemporalProjectionOffset() const {return m_lastTemporalProjectionOffset;}
        // Adaptive SMAA (contrast-tiered search lengths) for SMAA 1X and every temporal route.
        void SetAdaptiveSearch(bool enabled) {m_adaptiveSearch=enabled;}
        bool GetAdaptiveSearch() const {return m_adaptiveSearch;}
        // framesToJitter 0 turns the still-phase T2x stage off.
        void SetStillT2XStage(int framesToJitter) {
            const bool enabled=framesToJitter>0;
            if(m_stillT2XStage!=enabled||(enabled&&m_stillFramesToJitter!=framesToJitter)){m_stillT2XStage=enabled;if(enabled)m_stillFramesToJitter=framesToJitter;ResetTemporalHistory();}
        }
        int GetStillT2XStage() const {return m_stillT2XStage?m_stillFramesToJitter:0;}
        void SetStillT2XMotionGuard(bool enabled) {if(m_stillMotionGuard!=enabled){m_stillMotionGuard=enabled;ResetTemporalHistory();}}
        bool GetStillT2XMotionGuard() const {return m_stillMotionGuard;}
        void SetStillT2XNeighborhoodClamp(bool enabled) {if(m_stillNeighborhoodClamp!=enabled){m_stillNeighborhoodClamp=enabled;ResetTemporalHistory();}}
        bool GetStillT2XNeighborhoodClamp() const {return m_stillNeighborhoodClamp;}
        bool LastFrameUsedStillT2XStage() const {return m_lastFrameStillStage;}
        bool LastFrameSkippedStillT2XBlend() const {return m_lastFrameStillBlendSkipped;}
        void SetStillT2XImmediate(bool enabled) {if(m_stillImmediate!=enabled){m_stillImmediate=enabled;ResetTemporalHistory();}}
        bool GetStillT2XImmediate() const {return m_stillImmediate;}
        bool LastFrameStillDecisionMismatch() const {return m_stillDecisionMismatch;}
        void SetStillT2XReplace(bool enabled) {if(m_stillReplace!=enabled){m_stillReplace=enabled;ResetTemporalHistory();}}
        bool GetStillT2XReplace() const {return m_stillReplace;}
        bool LastFrameStillReplaced() const {return m_lastFrameStillReplaced;}
        bool LastFrameVelocitySkipped() const {return m_lastFrameVelocitySkipped;}
        void SetStillT2XPhaseColor(int mode) {if(m_stillPhaseColor!=mode){m_stillPhaseColor=mode;ResetTemporalHistory();}}
        int GetStillT2XPhaseColor() const {return m_stillPhaseColor;}
        int LastFrameStillPhaseVariant() const {return m_lastFrameStillPhaseVariant;}
        // Immediate decision (see m_stillImmediate); a no-op otherwise.
        virtual void                PrepareStillJitter( const vaCameraBase & ) { }
        // frame 0/S0 uses SMAA jitter (+0.25, -0.25), while frame 1/S1 uses
        // (-0.25, +0.25) in clip space. vaCameraBase::SetSubpixelOffset flips
        // Y while applying it to the projection matrix.
        vaVector2                   GetTemporalJitterOffset( ) const
        {
            if(m_selectedTemporal&&!(m_stillT2XStage&&m_stillJitter))return vaVector2(0,0);
            return (m_temporalFrameIndex == 0)? vaVector2( 0.25f, 0.25f ) : vaVector2( -0.25f, -0.25f );
        }

        // An explicit reset (first frame, mode, scene, camera cut, resize) also restarts the still count.
        // It keeps m_stillPrepared: a reset inside Draw() (resources recreated) after PrepareStillJitter()
        // leaves the count at 0, which Draw()'s own comparison (no valid previous camera) agrees with.
        virtual void                ResetTemporalHistory( )             { m_temporalFrameIndex = 0; m_stillJitter = false; m_stillFrames = 0; }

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
