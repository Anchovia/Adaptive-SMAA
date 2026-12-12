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
        bool                        m_selectedCross5                = false;  // (c') Cross5 history weight on the selected route
        // Still-phase replacement (needs Cross5): once the unjittered camera has equalled the previous frame's
        // for two frames, frames use the native paired T2x jitter and the neighborhood pass writes the blend of
        // this and the previous spatial frame as the next history (no selected resolve). Frames whose camera
        // equals the previous frame's skip the camera velocity pass. With the same-phase colour check (Strict)
        // a pixel blends only where frames t and t-2, and t-1 and t-3, match (same jitter phase).
        bool                        m_stillReplace                  = false;
        bool                        m_stillPhaseCheck               = false;
        bool                        m_stillJitter                   = false;    // set by PrepareStillJitter() for this frame
        int                         m_stillFrames                   = 0;        // consecutive frames with the previous frame's camera
        bool                        m_lastFrameStillReplaced        = false;
        bool                        m_lastFrameVelocitySkipped      = false;
        int                         m_lastFrameStillPhaseVariant    = 0;        // 0 none, 1 checked, 2 unchecked
        int                         m_stillDepthRescue              = 0;        // Strict: also blend where the depth did not move (1 first two replaced frames, 2 all)
        bool                        m_lastFrameStillDepth           = false;    // this frame's replaced pixels had the depth test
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
        vaVector2 GetLastTemporalProjectionOffset() const {return m_lastTemporalProjectionOffset;}
        // Adaptive SMAA (contrast-tiered search lengths) for SMAA 1X and every temporal route.
        void SetAdaptiveSearch(bool enabled) {m_adaptiveSearch=enabled;}
        bool GetAdaptiveSearch() const {return m_adaptiveSearch;}
        // (c') Cross5 history weight on the selected route (not defined for case 19).
        void SetSelectedCross5(bool enabled) {if(m_selectedCross5!=enabled){m_selectedCross5=enabled;ResetTemporalHistory();}}
        bool GetSelectedCross5() const {return m_selectedCross5;}
        void SetStillReplace(bool replace, bool phaseCheck) {
            if(m_stillReplace!=replace||m_stillPhaseCheck!=phaseCheck){m_stillReplace=replace;m_stillPhaseCheck=phaseCheck;ResetTemporalHistory();}
        }
        bool GetStillReplace() const {return m_stillReplace;}
        bool GetStillPhaseCheck() const {return m_stillPhaseCheck;}
        bool LastFrameStillReplaced() const {return m_lastFrameStillReplaced;}
        bool LastFrameVelocitySkipped() const {return m_lastFrameVelocitySkipped;}
        int LastFrameStillPhaseVariant() const {return m_lastFrameStillPhaseVariant;}
        void SetStillDepthRescue(int depth) {if(m_stillDepthRescue!=depth){m_stillDepthRescue=depth;ResetTemporalHistory();}}
        int GetStillDepthRescue() const {return m_stillDepthRescue;}
        bool LastFrameStillDepth() const {return m_lastFrameStillDepth;}
        // The app calls this with the frame's camera before it reads the jitter.
        virtual void                PrepareStillJitter( const vaCameraBase & ) { }
        // frame 0/S0 uses SMAA jitter (+0.25, -0.25), while frame 1/S1 uses
        // (-0.25, +0.25) in clip space. vaCameraBase::SetSubpixelOffset flips
        // Y while applying it to the projection matrix.
        vaVector2                   GetTemporalJitterOffset( ) const
        {
            if(m_selectedTemporal&&!m_stillJitter)return vaVector2(0,0);
            return (m_temporalFrameIndex == 0)? vaVector2( 0.25f, 0.25f ) : vaVector2( -0.25f, -0.25f );
        }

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
