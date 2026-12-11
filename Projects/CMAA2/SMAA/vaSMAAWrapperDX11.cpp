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

#include "Core/vaCoreIncludes.h"

#include "Rendering/DirectX/vaDirectXIncludes.h"

#include "Rendering/DirectX/vaDirectXTools.h"

#include "Scene/vaSceneIncludes.h"

#include "Rendering/vaRenderingIncludes.h"

#include "Rendering/DirectX/vaRenderDeviceContextDX11.h"

#include "Rendering/Shaders/vaSharedTypes.h"

#include "Rendering/DirectX/vaTextureDX11.h"

#include "Rendering/DirectX/vaRenderBuffersDX11.h"

#include "vaSMAAWrapper.h"

#include "SMAA.h"
#include "Core/Misc/vaProfiler.h"

#include "Rendering/DirectX/vaRenderDeviceContextDX12.h" // only so the dx12 stub compiles - will be removed once ported to dx12 file

namespace VertexAsylum
{

    struct TechniqueThingieDX11 : public SMAATechniqueInterface
    {
        // TechniqueThingieDX11( ) { }
        // virtual ~TechniqueThingieDX11( ) { }

        FLOAT                           BlendFactor[ 4 ];
        FLOAT *                         BlendFactorAltSource = nullptr;     // when BlendFactorAltSource is non-null, update BlendFactor values from it each time! warning - it's a ptr to single float, not an array
        UINT                            SampleMask;
        UINT                            StencilRef;

        ID3D11DepthStencilState *       DSS;
        ID3D11BlendState *              BS;

        vaAutoRMI<vaVertexShader>       VS;
        vaAutoRMI<vaPixelShader>        PS;

        TechniqueThingieDX11( const vaRenderingModuleParams & params ) : VS( params ), PS( params ) { }

        // SMAATechniqueInterface impl
        virtual void                    ApplyStates( ID3D11DeviceContext * context ) override;
    };

    

    class vaSMAAWrapperDX11 : public vaSMAAWrapper, public SMAAShaderConstantsInterface, public SMAATexturesInterface, public SMAATechniqueManagerInterface
    {
        VA_RENDERING_MODULE_MAKE_FRIENDS( );
    private:

        // States used by the effect passes
        ID3D11DepthStencilState *   m_DisableDepthStencil           = nullptr;
        ID3D11DepthStencilState *   m_DisableDepthReplaceStencil    = nullptr;
        ID3D11DepthStencilState *   m_DisableDepthUseStencil        = nullptr;
        ID3D11DepthStencilState *   m_DisableDepthNoStencil         = nullptr;   // depth and stencil Off: no depth writes
        ID3D11BlendState *          m_Blend                         = nullptr;
        ID3D11BlendState *          m_NoBlending                    = nullptr;

        ID3D11SamplerState *        m_LinearSampler                 = nullptr;
        ID3D11SamplerState *        m_PointSampler                  = nullptr;

        vector<shared_ptr<TechniqueThingieDX11>>
                                    m_techniques;

        SMAA *                      m_smaa                          = nullptr;
        int                         m_sampleCount                   = -1;       // need to re-create views if sample count changed

        shared_ptr<vaTexture>       m_texDepthStencil               = nullptr;

        shared_ptr<vaTexture>       m_externalInputColor            = nullptr;

        shared_ptr<vaTexture>       m_viewColor0                    = nullptr;
        shared_ptr<vaTexture>       m_viewColor1                    = nullptr;
        shared_ptr<vaTexture>       m_viewColorIgnoreSRGB0          = nullptr;
        shared_ptr<vaTexture>       m_viewColorIgnoreSRGB1          = nullptr;

        shared_ptr<vaTexture>       m_temporalHistory[2]            = { nullptr, nullptr };
        shared_ptr<vaTexture>       m_feedbackCurrentSpatial;
        shared_ptr<vaTexture>       m_temporalVelocity              = nullptr;
        shared_ptr<vaTexture>       m_presentedOutput;              // selected route: this frame's next history
        shared_ptr<vaTexture>       m_previousDepth;                // history rejection (b): the previous frame's raw depth
        bool                        m_previousDepthValid            = false;    // it holds the last drawn frame's depth
        // Same-phase depth gate: the depths of the last three drawn frames; the next copy goes to
        // m_stillDepthRing[m_stillDepthRingNext], frame t-k is at (next + 3 - k) % 3.
        shared_ptr<vaTexture>       m_stillDepthRing[3];
        int                         m_stillDepthRingNext            = 0;
        int                         m_stillDepthRingCount           = 0;        // frames held (0..3)
        shared_ptr<vaTexture>       m_previousVelocity;             // history rejection (c'): the previous frame's velocity (ping-pong with m_temporalVelocity)
        shared_ptr<vaTexture>       m_stillPreviousSpatial;         // still-phase T2x stage: the previous frame's spatial colour (ping-pong with m_feedbackCurrentSpatial)
        shared_ptr<vaTexture>       m_stillStabilized;              // still-phase T2x stage: two-frame blend, input of the selected resolve
        bool                        m_stillPreviousSpatialValid      = false;
        bool                        m_temporalHistoryValid           = false;
        bool                        m_previousViewProjValid          = false;
        bool                        m_smaaReprojectionEnabled        = false;
        bool                        m_smaaAdaptiveSearch             = false;
        vaMatrix4x4                 m_previousViewProj               = vaMatrix4x4::Identity;
        vaVector4                   m_previousDepthUnpack            = vaVector4(0,0,0,0);

        SMAAReprojectionConstants   m_reprojectionConstants;
        vaTypedConstantBufferWrapper<SMAAReprojectionConstants>
                                    m_reprojectionConstantsBuffer;
        vaAutoRMI<vaPixelShader>    m_generateCameraVelocityPS;


        // m_scratchPostProcessColorIgnoreSRGBConvView = vaTexture::CreateView( *m_scratchPostProcessColor, m_scratchPostProcessColor->GetBindSupportFlags(), 
        //     vaResourceFormatHelpers::StripSRGB( m_scratchPostProcessColor->GetSRVFormat() ), vaResourceFormatHelpers::StripSRGB( m_scratchPostProcessColor->GetRTVFormat() ), vaResourceFormatHelpers::StripSRGB( m_scratchPostProcessColor->GetDSVFormat() ), vaResourceFormatHelpers::StripSRGB( m_scratchPostProcessColor->GetUAVFormat() ) );


    protected:
        explicit vaSMAAWrapperDX11( const vaRenderingModuleParams & params );
        ~vaSMAAWrapperDX11( );

    private:
        virtual vaDrawResultFlags       Draw( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor, const shared_ptr<vaTexture> & optionalInLuma = nullptr,
                                                const shared_ptr<vaTexture> & optionalDepth = nullptr, const vaCameraBase * optionalCamera = nullptr ) override;
        virtual void                    CleanupTemporaryResources( ) override;
        virtual void                    ResetTemporalHistory( ) override;
        virtual void                    PrepareStillJitter( const vaCameraBase & camera ) override;
        bool                            SameAsPreviousViewProj( const vaMatrix4x4 & viewProj ) const;
        virtual shared_ptr<vaTexture>   GetPresentedOutputOverride( ) const override { return m_presentedOutput; }

    private:
        bool                            UpdateResources( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor );
        bool                            TemporalResourcesMissing( bool smaaProjection ) const;
        //void                            Reset( );

        void                            SetGlobalStates( vaRenderDeviceContext & deviceContext );
        void                            UnsetGlobalStates( vaRenderDeviceContext & deviceContext );

    private:
        // SMAAShaderConstantsInterface impl
        virtual void                    SetVariablesA( ID3D11DeviceContext * context, float thresholdVariable, float cornerRoundingVariable, float maxSearchStepsVariable, float maxSearchStepsDiagVariable, float blendFactorVariable ) override;
        virtual void                    SetVariablesB( ID3D11DeviceContext * context, float subsampleIndicesVariable[4] ) override;
        // SMAATexturesInterface impl
        virtual void                    SetResource_areaTex        ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) override;
        virtual void                    SetResource_searchTex      ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) override;
        virtual void                    SetResource_colorTex       ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) override;
        virtual void                    SetResource_colorTexGamma  ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) override;
        virtual void                    SetResource_colorTexPrev   ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) override;
        virtual void                    SetResource_colorTexMS     ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) override;
        virtual void                    SetResource_depthTex       ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) override;
        virtual void                    SetResource_velocityTex    ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) override;
        virtual void                    SetResource_edgesTex       ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) override;
        virtual void                    SetResource_blendTex       ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) override;
        // SMAATechniqueManagerInterface impl
        virtual SMAATechniqueInterface* CreateTechnique( const char * name, const std::vector<D3D_SHADER_MACRO> & defines ) override;
        virtual void                    DestroyAllTechniques( ) override;
    };

    // there is no DX12 port yet so just stub it out here
    class vaSMAAWrapperDX12 : public vaSMAAWrapper
    {
        VA_RENDERING_MODULE_MAKE_FRIENDS( );

    public:
        explicit vaSMAAWrapperDX12( const vaRenderingModuleParams & params ) : vaSMAAWrapper( params ) { }
        ~vaSMAAWrapperDX12( ) { }

        // Applies SMAA to currently selected render target using provided inputs
        virtual vaDrawResultFlags   Draw( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor, const shared_ptr<vaTexture> & optionalInLuma = nullptr,
                                            const shared_ptr<vaTexture> & optionalDepth = nullptr, const vaCameraBase * optionalCamera = nullptr ) override
        { 
            // NOT IMPLEMENTED IN DX12
            deviceContext; inputColor, optionalInLuma, optionalDepth, optionalCamera;
            deviceContext.GetRenderTarget()->ClearRTV( deviceContext, vaVector4( 1.0f, 0.0f, 1.0f, 0.0f ) );
            return vaDrawResultFlags::None;  
        }

        // if SMAA is no longer used make sure it's not reserving any memory
        virtual void                CleanupTemporaryResources( ) override { }
    };


}

using namespace VertexAsylum;

static const bool c_useTypedUAVStores = false;

vaSMAAWrapperDX11::vaSMAAWrapperDX11( const vaRenderingModuleParams & params ) : vaSMAAWrapper( params ),
    m_reprojectionConstantsBuffer( params ), m_generateCameraVelocityPS( params.RenderDevice )
{
    params; // unreferenced

    ID3D11Device * device = params.RenderDevice.SafeCast<vaRenderDeviceDX11*>( )->GetPlatformDevice();
    m_generateCameraVelocityPS->CreateShaderFromFile( L"SMAA/SMAAWrapper.hlsl", "ps_5_0", "DX10_SMAAGenerateCameraVelocityPS", {}, true );
    HRESULT hr;
    {
        CD3D11_DEPTH_STENCIL_DESC desc = CD3D11_DEPTH_STENCIL_DESC( CD3D11_DEFAULT( ) );
        desc.DepthEnable                = TRUE;
        desc.DepthFunc                  = D3D11_COMPARISON_ALWAYS;
        V( device->CreateDepthStencilState( &desc, &m_DisableDepthStencil ) );
    }
    {
        CD3D11_DEPTH_STENCIL_DESC desc = CD3D11_DEPTH_STENCIL_DESC( CD3D11_DEFAULT( ) );
        desc.DepthEnable                = FALSE;
        desc.StencilEnable              = TRUE;
        desc.FrontFace.StencilPassOp    = D3D11_STENCIL_OP_REPLACE;
        V( device->CreateDepthStencilState( &desc, &m_DisableDepthReplaceStencil ) );
    }
    {
        CD3D11_DEPTH_STENCIL_DESC desc = CD3D11_DEPTH_STENCIL_DESC( CD3D11_DEFAULT( ) );
        desc.DepthEnable                = FALSE;
        desc.StencilEnable              = TRUE;
        desc.FrontFace.StencilFunc      = D3D11_COMPARISON_EQUAL;
        V( device->CreateDepthStencilState( &desc, &m_DisableDepthUseStencil ) );
    }
    {
        CD3D11_DEPTH_STENCIL_DESC desc = CD3D11_DEPTH_STENCIL_DESC( CD3D11_DEFAULT( ) );
        desc.DepthEnable                = FALSE;
        desc.StencilEnable              = FALSE;
        V( device->CreateDepthStencilState( &desc, &m_DisableDepthNoStencil ) );
    }
    {
        CD3D11_BLEND_DESC desc = CD3D11_BLEND_DESC( CD3D11_DEFAULT( ) );
        desc.AlphaToCoverageEnable      = FALSE;
        desc.RenderTarget[0].BlendEnable= TRUE;
        desc.RenderTarget[0].SrcBlend   = D3D11_BLEND_BLEND_FACTOR;
        desc.RenderTarget[0].DestBlend  = D3D11_BLEND_INV_BLEND_FACTOR;
        desc.RenderTarget[0].BlendOp    = D3D11_BLEND_OP_ADD;

        V( device->CreateBlendState( &desc, &m_Blend ) );
    }
    {
        CD3D11_BLEND_DESC desc = CD3D11_BLEND_DESC( CD3D11_DEFAULT( ) );
        desc.AlphaToCoverageEnable      = FALSE;
        desc.RenderTarget[0].BlendEnable= FALSE;

        V( device->CreateBlendState( &desc, &m_NoBlending ) );
    }
    {
        CD3D11_SAMPLER_DESC desc = CD3D11_SAMPLER_DESC( CD3D11_DEFAULT() );

        desc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        desc.AddressU = desc.AddressV = desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        device->CreateSamplerState( &desc, &m_PointSampler );

        desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        desc.AddressU = desc.AddressV = desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        device->CreateSamplerState( &desc, &m_LinearSampler );
     }
}

vaSMAAWrapperDX11::~vaSMAAWrapperDX11( )
{
    CleanupTemporaryResources();
    // Reset( );

    SAFE_RELEASE( m_DisableDepthStencil        );
    SAFE_RELEASE( m_DisableDepthReplaceStencil );
    SAFE_RELEASE( m_DisableDepthUseStencil     );
    SAFE_RELEASE( m_DisableDepthNoStencil      );
    SAFE_RELEASE( m_Blend                      );
    SAFE_RELEASE( m_NoBlending                 );
    SAFE_RELEASE( m_PointSampler    );
    SAFE_RELEASE( m_LinearSampler   );

    SAFE_DELETE( m_smaa );

    SAFE_DELETE( m_smaa );
}

void vaSMAAWrapperDX11::CleanupTemporaryResources( )
{
    SAFE_DELETE( m_smaa );
    m_externalInputColor = nullptr;
    m_texDepthStencil = nullptr;
    m_viewColor0 = nullptr;
    m_viewColor1 = nullptr;
    m_viewColorIgnoreSRGB0 = nullptr;
    m_viewColorIgnoreSRGB1 = nullptr;
    m_temporalHistory[0] = nullptr;
    m_temporalHistory[1] = nullptr;
    m_feedbackCurrentSpatial = nullptr;
    m_temporalVelocity = nullptr;
    m_previousDepth = nullptr;
    m_previousVelocity = nullptr;
    m_stillPreviousSpatial = nullptr;
    m_stillStabilized = nullptr;
    m_presentedOutput = nullptr;
    m_smaaReprojectionEnabled = false;
    m_smaaAdaptiveSearch = false;
    ResetTemporalHistory( );
}

// Still-phase stage: element-wise comparison with the last drawn frame's unjittered view-projection
// (relative 1e-6), the test of the still count.
bool vaSMAAWrapperDX11::SameAsPreviousViewProj( const vaMatrix4x4 & viewProj ) const
{
    bool same = m_previousViewProjValid;
    for( int r = 0; r < 4 && same; r++ )
        for( int c = 0; c < 4 && same; c++ )
            same = fabsf( viewProj.m[r][c] - m_previousViewProj.m[r][c] ) <= 1e-6f * (std::max)( 1.0f, fabsf( m_previousViewProj.m[r][c] ) );
    return same;
}

// Immediate decision: the unjittered view-projection is built as Draw() builds it from its camera.
void vaSMAAWrapperDX11::PrepareStillJitter( const vaCameraBase & camera )
{
    if( !(m_selectedTemporal && m_stillT2XStage && m_stillImmediate) )
        return;
    vaCameraBase unjitteredCamera = camera;
    vaVector2 zeroJitter( 0.0f, 0.0f );
    unjitteredCamera.SetSubpixelOffset( zeroJitter );
    unjitteredCamera.Tick( 0.0f, false );
    const vaMatrix4x4 viewProj = unjitteredCamera.GetViewMatrix( ) * unjitteredCamera.GetProjMatrix( );
    m_stillFrames = SameAsPreviousViewProj( viewProj ) ? m_stillFrames + 1 : 0;
    m_stillJitter = m_stillFrames >= (std::max)( 1, m_stillFramesToJitter );
    m_stillPrepared = true;
}

void vaSMAAWrapperDX11::ResetTemporalHistory( )
{
    vaSMAAWrapper::ResetTemporalHistory( );
    m_temporalHistoryValid = false;
    m_previousViewProjValid = false;
    m_stillPreviousSpatialValid = false;
    m_previousDepthValid = false;
    m_stillDepthRingCount = 0;
    if( m_smaa != nullptr )
        m_smaa->resetFrame( );

    if( !GetTemporalModeEnabled( ) )
    {
        m_temporalHistory[0] = nullptr;
        m_temporalHistory[1] = nullptr;
        m_feedbackCurrentSpatial = nullptr;
        m_stillPreviousSpatial = nullptr;
        m_stillStabilized = nullptr;
    }
}

bool vaSMAAWrapperDX11::UpdateResources( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor )
{
    // this should go to UpdateResources
    bool smaaPredication = false;   // search for SMAA_PREDICATION - this is for additional edge detection (depth-based, or etc.)
    bool smaaProjection = GetTemporalReprojectionEnabled( );
    assert( inputColor->GetSampleCount() == 1 ); // if MSAA we expect inputs in a resolved array
    assert( inputColor->GetArrayCount() == 1 || inputColor->GetArrayCount() == 2 ); // only 1 or 2 samples supported
    if( m_smaa == nullptr || m_smaa->getPreset( ) != m_settings.Preset || m_smaa->getWidth( ) != inputColor->GetSizeX( ) || m_smaa->getHeight( ) != inputColor->GetSizeY( ) || inputColor->GetArrayCount() != m_sampleCount || m_externalInputColor != inputColor
        || m_smaaReprojectionEnabled != smaaProjection || m_smaaAdaptiveSearch != m_adaptiveSearch
        || (GetTemporalModeEnabled( ) && TemporalResourcesMissing( smaaProjection )) )
    {
        SAFE_DELETE( m_smaa );
        CleanupTemporaryResources( );
        SetGlobalStates( deviceContext );
        m_smaa = new SMAA( GetRenderDevice().SafeCast<vaRenderDeviceDX11*>( )->GetPlatformDevice(), (SMAAShaderConstantsInterface*)this, (SMAATexturesInterface*)this, (SMAATechniqueManagerInterface*)this, inputColor->GetSizeX( ), inputColor->GetSizeY( ),
            ( SMAA::Preset )m_settings.Preset, smaaPredication, smaaProjection, nullptr, SMAA::ExternalStorage( ), m_adaptiveSearch );
        m_smaaReprojectionEnabled = smaaProjection;
        m_smaaAdaptiveSearch = m_adaptiveSearch;
        UnsetGlobalStates( deviceContext );
        m_texDepthStencil = vaTexture::Create2D( GetRenderDevice(), vaResourceFormat::D24_UNORM_S8_UINT, m_smaa->getWidth( ), m_smaa->getHeight( ), 1, 1, 1, vaResourceBindSupportFlags::DepthStencil );
        m_externalInputColor = inputColor;

        m_sampleCount = inputColor->GetArrayCount();
        if( m_sampleCount == 1 )
        {
            m_viewColor0 = vaTexture::CreateView( inputColor, /*inputColor->GetBindSupportFlags()*/vaResourceBindSupportFlags::ShaderResource, inputColor->GetSRVFormat(),
                vaResourceFormat::Automatic, vaResourceFormat::Automatic, vaResourceFormat::Automatic, vaTextureFlags::None, 0, 1, 0, 1 );
            m_viewColorIgnoreSRGB0 = vaTexture::CreateView( inputColor, /*inputColor->GetBindSupportFlags()*/vaResourceBindSupportFlags::ShaderResource, vaResourceFormatHelpers::StripSRGB( inputColor->GetSRVFormat( ) ),
                vaResourceFormat::Automatic, vaResourceFormat::Automatic, vaResourceFormat::Automatic, vaTextureFlags::None, 0, 1, 0, 1 );
        }
        else
        {
            assert( m_sampleCount == 2 );
            m_viewColor0 = vaTexture::CreateView( inputColor, /*inputColor->GetBindSupportFlags()*/vaResourceBindSupportFlags::ShaderResource, inputColor->GetSRVFormat( ),
                vaResourceFormat::Automatic, vaResourceFormat::Automatic, vaResourceFormat::Automatic, vaTextureFlags::None, 0, 1, 0, 1 );
            m_viewColorIgnoreSRGB0 = vaTexture::CreateView( inputColor, /*inputColor->GetBindSupportFlags()*/vaResourceBindSupportFlags::ShaderResource, vaResourceFormatHelpers::StripSRGB( inputColor->GetSRVFormat( ) ),
                vaResourceFormat::Automatic, vaResourceFormat::Automatic, vaResourceFormat::Automatic, vaTextureFlags::None, 0, 1, 0, 1 );
            m_viewColor1 = vaTexture::CreateView( inputColor, /*inputColor->GetBindSupportFlags()*/vaResourceBindSupportFlags::ShaderResource, inputColor->GetSRVFormat( ),
                vaResourceFormat::Automatic, vaResourceFormat::Automatic, vaResourceFormat::Automatic, vaTextureFlags::None, 0, 1, 1, 1 );
            m_viewColorIgnoreSRGB1 = vaTexture::CreateView( inputColor, /*inputColor->GetBindSupportFlags()*/vaResourceBindSupportFlags::ShaderResource, vaResourceFormatHelpers::StripSRGB( inputColor->GetSRVFormat( ) ),
                vaResourceFormat::Automatic, vaResourceFormat::Automatic, vaResourceFormat::Automatic, vaTextureFlags::None, 0, 1, 1, 1 );
        }

        if( GetTemporalModeEnabled( ) )
        {
            assert( m_sampleCount == 1 );
            const vaResourceBindSupportFlags historyBindFlags = vaResourceBindSupportFlags::RenderTarget | vaResourceBindSupportFlags::ShaderResource;
            for( int i = 0; i < 2; i++ )
            {
                m_temporalHistory[i] = vaTexture::Create2D( inputColor->GetRenderDevice(), inputColor->GetResourceFormat(), inputColor->GetSizeX(), inputColor->GetSizeY(), 1, 1, 1,
                    historyBindFlags, vaResourceAccessFlags::Default, inputColor->GetSRVFormat(), inputColor->GetRTVFormat(), vaResourceFormat::Unknown, vaResourceFormat::Unknown,
                    vaTextureFlags::None, inputColor->GetContentsType() );
            }
            if(m_selectedTemporal)
                m_feedbackCurrentSpatial = vaTexture::Create2D( inputColor->GetRenderDevice(), inputColor->GetResourceFormat(), inputColor->GetSizeX(), inputColor->GetSizeY(), 1, 1, 1,
                    historyBindFlags, vaResourceAccessFlags::Default, inputColor->GetSRVFormat(), inputColor->GetRTVFormat(), vaResourceFormat::Unknown, vaResourceFormat::Unknown,
                    vaTextureFlags::None, inputColor->GetContentsType() );
            if( smaaProjection )
                m_temporalVelocity = vaTexture::Create2D( inputColor->GetRenderDevice(), vaResourceFormat::R16G16_FLOAT, inputColor->GetSizeX(), inputColor->GetSizeY(), 1, 1, 1,
                    historyBindFlags, vaResourceAccessFlags::Default );
            if( TemporalResourcesMissing( smaaProjection ) )
                return false;
        }
    }
    
    return true;
}

// History ping-pong, camera velocity and (selected route) the current spatial
// copy that the stencil-gated resolve reads while it writes history.
bool vaSMAAWrapperDX11::TemporalResourcesMissing( bool smaaProjection ) const
{
    return m_temporalHistory[0] == nullptr || m_temporalHistory[1] == nullptr || (smaaProjection && m_temporalVelocity == nullptr)
        || (m_selectedTemporal && m_feedbackCurrentSpatial == nullptr);
}

vaDrawResultFlags vaSMAAWrapperDX11::Draw( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor, const shared_ptr<vaTexture> & optionalInLuma,
    const shared_ptr<vaTexture> & optionalDepth, const vaCameraBase * optionalCamera )
{
    vaRenderDeviceContext::RenderOutputsState rtState = deviceContext.GetOutputs( );

    assert( rtState.RenderTargetCount == 1 );
    assert( rtState.RenderTargets[0] != nullptr );
    const shared_ptr<vaTexture> & dstRT = rtState.RenderTargets[0];

    deviceContext.SetRenderTarget( nullptr, nullptr, false );

    ID3D11DeviceContext * dx11Context = vaSaferStaticCast< vaRenderDeviceContextDX11 * >( &deviceContext )->GetDXContext( );
    m_presentedOutput = nullptr;

    if( !UpdateResources( deviceContext, inputColor ) )
    { assert( false ); return vaDrawResultFlags::UnspecifiedError; }

    for( const shared_ptr<TechniqueThingieDX11> technique : m_techniques )
    {
        if( !technique->PS->IsCreated( ) || !technique->VS->IsCreated( ) )
            { /*VA_WARN( "SMAA: Not all shaders compiled, can't run" );*/ return vaDrawResultFlags::ShadersStillCompiling; }
    }

    if( GetTemporalReprojectionEnabled( ) )
    {
        vaScopeTimer cameraTimer("SR_CameraVelocity", &deviceContext);
        if( optionalDepth == nullptr || optionalCamera == nullptr || !m_generateCameraVelocityPS->IsCreated( ) )
            return vaDrawResultFlags::ShadersStillCompiling;

        m_lastTemporalProjectionOffset = const_cast<vaCameraBase*>(optionalCamera)->GetSubpixelOffset();
        const vaMatrix4x4 currentJitteredViewProj = optionalCamera->GetViewMatrix( ) * optionalCamera->GetProjMatrix( );
        vaCameraBase unjitteredCamera = *optionalCamera;
        vaVector2 zeroJitter( 0.0f, 0.0f );
        unjitteredCamera.SetSubpixelOffset( zeroJitter );
        unjitteredCamera.Tick( 0.0f, false );
        const vaMatrix4x4 currentUnjitteredViewProj = unjitteredCamera.GetViewMatrix( ) * unjitteredCamera.GetProjMatrix( );
        // Depth unpack of this projection (322ad90): viewDepth = x / (y - deviceDepth).
        const vaMatrix4x4 currentProjection = unjitteredCamera.GetProjMatrix( );
        vaVector4 currentDepthUnpack( -currentProjection.m[3][2], currentProjection.m[2][2], 0.0f, 0.0f );
        if( currentDepthUnpack.x * currentDepthUnpack.y < 0.0f )
            currentDepthUnpack.y = -currentDepthUnpack.y;

        m_reprojectionConstants.CurrentViewProjInv = currentJitteredViewProj.Inverse( );
        m_reprojectionConstants.CurrentUnjitteredViewProj = currentUnjitteredViewProj;
        m_reprojectionConstants.PreviousViewProj = m_previousViewProjValid? m_previousViewProj : currentUnjitteredViewProj;
        m_reprojectionConstants.PreviousDepthUnpack = m_previousViewProjValid? m_previousDepthUnpack : currentDepthUnpack;
        m_reprojectionConstantsBuffer.Update( deviceContext, m_reprojectionConstants );

        // Case 19: the first SMAA pass computes and stores the velocity instead.
        if( !m_velocityInEdgePass )
        {
            deviceContext.SetRenderTarget( m_temporalVelocity, nullptr, true );
            vaGraphicsItem velocityRenderItem;
            deviceContext.FillFullscreenPassRenderItem( velocityRenderItem );
            velocityRenderItem.ConstantBuffers[1] = m_reprojectionConstantsBuffer;
            velocityRenderItem.ShaderResourceViews[6] = optionalDepth;
            velocityRenderItem.PixelShader = m_generateCameraVelocityPS;
            const vaDrawResultFlags velocityResult = deviceContext.ExecuteSingleItem( velocityRenderItem );
            deviceContext.SetRenderTarget( nullptr, nullptr, false );
            if( velocityResult != vaDrawResultFlags::None )
                return velocityResult;
        }

        // Still-phase T2x stage: count consecutive frames whose unjittered camera equals the previous frame's.
        // With the immediate decision PrepareStillJitter() has counted this frame already; check it.
        if( m_selectedTemporal && m_stillT2XStage )
        {
            const bool same = SameAsPreviousViewProj( currentUnjitteredViewProj );
            if( m_stillImmediate )
                m_stillDecisionMismatch = !m_stillPrepared || same != (m_stillFrames > 0);
            else
                m_stillFrames = same ? m_stillFrames + 1 : 0;
        }

        m_previousViewProj = currentUnjitteredViewProj;
        m_previousDepthUnpack = currentDepthUnpack;
        m_previousViewProjValid = true;
    }

    SetGlobalStates( deviceContext );

    if( inputColor->GetArrayCount() == 1 )
    {
        ID3D11ShaderResourceView * colorGammaSRV = (optionalInLuma == nullptr)? m_viewColorIgnoreSRGB0->SafeCast<vaTextureDX11*>( )->GetSRV( ) : optionalInLuma->SafeCast<vaTextureDX11*>( )->GetSRV( );
        SMAA::Input inputMode = (optionalInLuma == nullptr)? SMAA::INPUT_LUMA : SMAA::INPUT_LUMA_RAW;

        if( GetTemporalModeEnabled( ) )
        {
            // Native T2X(-R) uses the original passes. The selected route is:
            //  1. go(): the first-pass edge stencil marks the temporal pixels (current raw edge OR
            //     camera-reprojected previous raw edge), weights run on that stencil, and neighborhood
            //     blending writes the spatial result to the current spatial copy and the next history.
            //  2. resolveSelected(): stencil-selected pixels overwrite the next history, which the
            //     application then presents.
            if( m_selectedTemporal && !GetTemporalReprojectionEnabled( ) )
            { VA_LOG_ERROR("The selected temporal route requires camera/depth reprojection"); return vaDrawResultFlags::UnspecifiedError; }
            // History rejection experiment: (a)(b)(c) on the selected route only (case 19 has no velocity
            // input in the neighborhood pass); (c') on both. (b) keeps a copy of the raw depth for the
            // next frame and (c') swaps two velocity textures at the end of the frame.
            const SelectedHistoryFilter historyFilter = m_selectedTemporal? m_selectedHistoryFilter : SelectedHistoryFilter::None;
            const bool velocityPingPong = historyFilter == SelectedHistoryFilter::VelocityPingPong || historyFilter == SelectedHistoryFilter::VelocityPingPongKeep
                || historyFilter == SelectedHistoryFilter::VelocityPingPongCross5 || historyFilter == SelectedHistoryFilter::VelocityPingPongFootprint12;
            if( historyFilter != SelectedHistoryFilter::None && !velocityPingPong && m_velocityInEdgePass )
            { VA_LOG_ERROR("History rejection (a)(b)(c) is defined for the selected route only"); return vaDrawResultFlags::UnspecifiedError; }
            if( velocityPingPong && (m_previousVelocity == nullptr || m_previousVelocity->GetSizeX( ) != m_temporalVelocity->GetSizeX( ) || m_previousVelocity->GetSizeY( ) != m_temporalVelocity->GetSizeY( )) )
            {
                m_previousVelocity = vaTexture::Create2D( inputColor->GetRenderDevice(), vaResourceFormat::R16G16_FLOAT, inputColor->GetSizeX(), inputColor->GetSizeY(), 1, 1, 1,
                    vaResourceBindSupportFlags::RenderTarget | vaResourceBindSupportFlags::ShaderResource, vaResourceAccessFlags::Default );
                m_temporalHistoryValid = false;     // no previous velocity yet
            }
            // Case 19 writes the velocity on retained pixels only: every other pixel of this frame's
            // target holds the sentinel that the (c') resolve of the next frame reads as unknown.
            if( velocityPingPong && m_velocityInEdgePass )
            {
                const float unknown[4] = { 1024.0f, 1024.0f, 0.0f, 0.0f };
                dx11Context->ClearRenderTargetView( m_temporalVelocity->SafeCast<vaTextureDX11*>( )->GetRTV( ), unknown );
            }
            const bool depthFilter = historyFilter == SelectedHistoryFilter::PreviousDepth;
            // The still-stage depth gate keeps the previous depth the same way.
            const bool stillDepthGate = m_selectedTemporal && m_stillT2XStage && m_stillDepthGate;
            if( stillDepthGate && !m_stillImmediate )
            { VA_LOG_ERROR("The still-stage depth gate needs the immediate decision"); return vaDrawResultFlags::UnspecifiedError; }
            if( depthFilter || stillDepthGate )
            {
                if( optionalDepth == nullptr || optionalDepth->GetSRVFormat( ) != vaResourceFormat::R32_FLOAT
                    || optionalDepth->GetSizeX( ) != inputColor->GetSizeX( ) || optionalDepth->GetSizeY( ) != inputColor->GetSizeY( ) )
                { VA_LOG_ERROR("History rejection (b) needs an R32_FLOAT depth of the output size"); return vaDrawResultFlags::UnspecifiedError; }
                if( m_previousDepth == nullptr || m_previousDepth->GetSizeX( ) != optionalDepth->GetSizeX( ) || m_previousDepth->GetSizeY( ) != optionalDepth->GetSizeY( ) )
                {
                    m_previousDepth = vaTexture::Create2D( optionalDepth->GetRenderDevice( ), optionalDepth->GetResourceFormat( ), optionalDepth->GetSizeX( ), optionalDepth->GetSizeY( ),
                        1, 1, 1, vaResourceBindSupportFlags::ShaderResource, vaResourceAccessFlags::Default, optionalDepth->GetSRVFormat( ),
                        vaResourceFormat::Unknown, vaResourceFormat::Unknown, vaResourceFormat::Unknown, vaTextureFlags::None, optionalDepth->GetContentsType( ) );
                    m_temporalHistoryValid = false;     // the new copy holds no previous frame yet
                    m_previousDepthValid = false;
                }
            }
            // Same-phase depth gate: keeps the depths of the last three frames.
            const bool stillPhaseGate = m_selectedTemporal && m_stillT2XStage && m_stillPhaseDepthGate;
            if( stillPhaseGate && (!m_stillImmediate || m_stillDepthGate) )
            { VA_LOG_ERROR("The same-phase depth gate needs the immediate decision and no 3x3 depth gate"); return vaDrawResultFlags::UnspecifiedError; }
            if( m_selectedTemporal && m_stillT2XStage && m_stillPhaseFallback && !stillPhaseGate )
            { VA_LOG_ERROR("The 3x3 fallback needs the same-phase depth gate"); return vaDrawResultFlags::UnspecifiedError; }
            if( stillPhaseGate )
            {
                if( optionalDepth == nullptr || optionalDepth->GetSRVFormat( ) != vaResourceFormat::R32_FLOAT
                    || optionalDepth->GetSizeX( ) != inputColor->GetSizeX( ) || optionalDepth->GetSizeY( ) != inputColor->GetSizeY( ) )
                { VA_LOG_ERROR("The same-phase depth gate needs an R32_FLOAT depth of the output size"); return vaDrawResultFlags::UnspecifiedError; }
                for( shared_ptr<vaTexture> & texture : m_stillDepthRing )
                    if( texture == nullptr || texture->GetSizeX( ) != optionalDepth->GetSizeX( ) || texture->GetSizeY( ) != optionalDepth->GetSizeY( ) )
                    {
                        texture = vaTexture::Create2D( optionalDepth->GetRenderDevice( ), optionalDepth->GetResourceFormat( ), optionalDepth->GetSizeX( ), optionalDepth->GetSizeY( ),
                            1, 1, 1, vaResourceBindSupportFlags::ShaderResource, vaResourceAccessFlags::Default, optionalDepth->GetSRVFormat( ),
                            vaResourceFormat::Unknown, vaResourceFormat::Unknown, vaResourceFormat::Unknown, vaTextureFlags::None, optionalDepth->GetContentsType( ) );
                        m_stillDepthRingCount = 0;
                    }
            }
            // Still-phase T2x stage: this frame was rendered with the paired jitter when the end of the
            // last frame decided so (m_stillJitter); it then keeps the previous spatial frame for the blend.
            const bool stillStage = m_selectedTemporal && m_stillT2XStage;
            if( stillStage && !velocityPingPong )
            { VA_LOG_ERROR("The still-phase T2x stage needs the (c') velocity ping-pong"); return vaDrawResultFlags::UnspecifiedError; }
            const bool stillStageFrame = stillStage && m_stillJitter;
            bool stillBlendSkipped = false;
            bool stillDepthGateRan = false;
            int stillPhaseTests = -1;
            bool stillPhaseFallbackRan = false;
            if( stillStage )
            {
                for( shared_ptr<vaTexture> * texture : { &m_stillPreviousSpatial, &m_stillStabilized } )
                    if( *texture == nullptr || (*texture)->GetSizeX( ) != inputColor->GetSizeX( ) || (*texture)->GetSizeY( ) != inputColor->GetSizeY( ) )
                    {
                        *texture = vaTexture::Create2D( inputColor->GetRenderDevice(), inputColor->GetResourceFormat(), inputColor->GetSizeX(), inputColor->GetSizeY(), 1, 1, 1,
                            vaResourceBindSupportFlags::RenderTarget | vaResourceBindSupportFlags::ShaderResource, vaResourceAccessFlags::Default, inputColor->GetSRVFormat(),
                            inputColor->GetRTVFormat(), vaResourceFormat::Unknown, vaResourceFormat::Unknown, vaTextureFlags::None, inputColor->GetContentsType() );
                        m_stillPreviousSpatialValid = false;
                    }
            }
            assert( m_temporalHistory[0] != nullptr && m_temporalHistory[1] != nullptr );
            assert( m_smaa->getFrameIndex( ) == GetTemporalFrameIndex( ) );

            const int currentIndex = GetTemporalFrameIndex( );
            const int previousIndex = 1 - currentIndex;
            shared_ptr<vaTexture> & currentHistory = m_temporalHistory[currentIndex];
            shared_ptr<vaTexture> & previousHistory = m_temporalHistory[previousIndex];

            // Selected route: the resolve reads this frame's spatial colour from a separate
            // texture because it writes the next history at the same pixels.
            const auto currentSpatial=m_selectedTemporal?m_feedbackCurrentSpatial:currentHistory;
            ID3D11RenderTargetView * currentSpatialRTV = currentSpatial->SafeCast<vaTextureDX11*>( )->GetRTV( );
            ID3D11RenderTargetView * nextHistoryRTV = currentHistory->SafeCast<vaTextureDX11*>()->GetRTV();
            ID3D11ShaderResourceView * spatialColorSRV = m_viewColor0->SafeCast<vaTextureDX11*>( )->GetSRV( );
            ID3D11DepthStencilView * depthDSV = m_texDepthStencil->SafeCast<vaTextureDX11*>( )->GetDSV( );

            ID3D11ShaderResourceView * velocitySRV = GetTemporalReprojectionEnabled( )? m_temporalVelocity->SafeCast<vaTextureDX11*>( )->GetSRV( ) : nullptr;
            {
                vaScopeTimer spatialTimer("SF_Spatial", &deviceContext);
                const SMAA::SelectedTemporalTargets selected = { nextHistoryRTV, m_temporalHistoryValid, m_velocityInEdgePass ? m_temporalVelocity->SafeCast<vaTextureDX11*>( )->GetRTV( ) : nullptr,
                    historyFilter == SelectedHistoryFilter::VelocityWeight };
                if( m_velocityInEdgePass )
                    m_reprojectionConstantsBuffer.GetBuffer()->SafeCast<vaConstantBufferDX11*>()->SetToAPISlot( deviceContext, 1 );
                m_smaa->go( dx11Context, colorGammaSRV, spatialColorSRV, m_velocityInEdgePass ? optionalDepth->SafeCast<vaTextureDX11*>( )->GetSRV( ) : nullptr, velocitySRV, currentSpatialRTV, depthDSV, inputMode,
                    (m_selectedTemporal && !stillStageFrame) ? SMAA::MODE_SMAA_1X : SMAA::MODE_SMAA_T2X, 0, m_selectedTemporal ? &selected : nullptr );
                if( m_velocityInEdgePass )
                    m_reprojectionConstantsBuffer.GetBuffer()->SafeCast<vaConstantBufferDX11*>()->UnsetFromAPISlot( deviceContext, 1 );
            }

            // Without valid history the previous SRV is the current spatial colour (seed/reset).
            ID3D11ShaderResourceView * currentSpatialSRV = currentSpatial->SafeCast<vaTextureDX11*>( )->GetSRV( );
            ID3D11ShaderResourceView * previousHistorySRV = m_temporalHistoryValid? previousHistory->SafeCast<vaTextureDX11*>( )->GetSRV( ) : currentSpatialSRV;
            {
                vaScopeTimer resolveTimer("SR_Resolve", &deviceContext);
                if( depthFilter )
                    m_reprojectionConstantsBuffer.GetBuffer()->SafeCast<vaConstantBufferDX11*>()->SetToAPISlot( deviceContext, 1 );
                // Still-phase T2x stage: the two-frame blend replaces the spatial colour as the resolve
                // input and as the next history outside the selection.
                ID3D11ShaderResourceView * resolveCurrentSRV = currentSpatialSRV;
                // Motion guard: the camera moved since the last frame (still count 0), so skip the blend.
                stillBlendSkipped = stillStageFrame && m_stillMotionGuard && m_stillFrames == 0;
                if( stillStageFrame && !stillBlendSkipped )
                {
                    vaScopeTimer stageTimer("SR_StillT2XStage", &deviceContext);
                    ID3D11ShaderResourceView * previousSpatialSRV = m_stillPreviousSpatialValid ? m_stillPreviousSpatial->SafeCast<vaTextureDX11*>( )->GetSRV( ) : currentSpatialSRV;
                    // Depth gate: needs this frame's depth and a previous depth from the last drawn frame.
                    stillDepthGateRan = stillDepthGate && m_previousDepthValid;
                    // Same-phase gate: frame t-k has the jitter and camera of this frame's pair when it was a
                    // stage frame of this still run (its still count m_stillFrames - k reached N). A test
                    // whose frames are not such gets this frame's depth on both sides and passes.
                    ID3D11ShaderResourceView * depthSRV = optionalDepth != nullptr ? optionalDepth->SafeCast<vaTextureDX11*>( )->GetSRV( ) : nullptr;
                    ID3D11ShaderResourceView * phaseDepth[3] = { depthSRV, depthSRV, depthSRV };    // t-1, t-2, t-3
                    ID3D11ShaderResourceView * lastDepth = nullptr;                                  // 3x3 fallback
                    if( stillPhaseGate )
                    {
                        const int n = (std::max)( 1, m_stillFramesToJitter );
                        auto ring = [&]( int k ) { return m_stillDepthRing[(m_stillDepthRingNext + 3 - k) % 3]->SafeCast<vaTextureDX11*>( )->GetSRV( ); };
                        const bool sameParityPair = m_stillDepthRingCount >= 2 && m_stillFrames - 2 >= n;      // t vs t-2
                        const bool previousPair = m_stillDepthRingCount >= 3 && m_stillFrames - 3 >= n;        // t-1 vs t-3
                        if( sameParityPair ) phaseDepth[1] = ring( 2 );
                        if( previousPair ) { phaseDepth[0] = ring( 1 ); phaseDepth[2] = ring( 3 ); }
                        stillPhaseTests = int( sameParityPair ) + int( previousPair );
                        // 3x3 fallback: while a same-phase test is missing, test against the last frame.
                        if( m_stillPhaseFallback && stillPhaseTests < 2 && m_stillDepthRingCount >= 1 )
                        { lastDepth = ring( 1 ); stillPhaseFallbackRan = true; }
                        stillDepthGateRan = true;
                    }
                    if( stillDepthGateRan && !depthFilter )
                        m_reprojectionConstantsBuffer.GetBuffer()->SafeCast<vaConstantBufferDX11*>()->SetToAPISlot( deviceContext, 1 );
                    m_smaa->stillT2XStage( dx11Context, currentSpatialSRV, previousSpatialSRV, velocitySRV, m_previousVelocity->SafeCast<vaTextureDX11*>( )->GetSRV( ),
                        nextHistoryRTV, m_stillStabilized->SafeCast<vaTextureDX11*>( )->GetRTV( ), m_stillNeighborhoodClamp,
                        stillDepthGateRan ? depthSRV : nullptr,
                        stillPhaseGate ? phaseDepth[1] : stillDepthGateRan ? m_previousDepth->SafeCast<vaTextureDX11*>( )->GetSRV( ) : nullptr,
                        stillPhaseGate ? phaseDepth[0] : nullptr, stillPhaseGate ? phaseDepth[2] : nullptr, lastDepth );
                    if( stillDepthGateRan && !depthFilter )
                        m_reprojectionConstantsBuffer.GetBuffer()->SafeCast<vaConstantBufferDX11*>()->UnsetFromAPISlot( deviceContext, 1 );
                    resolveCurrentSRV = m_stillStabilized->SafeCast<vaTextureDX11*>( )->GetSRV( );
                }
                if( m_selectedTemporal )
                    m_smaa->resolveSelected( dx11Context, resolveCurrentSRV, previousHistorySRV, velocitySRV, nextHistoryRTV, depthDSV, !m_temporalHistoryValid,
                        int(historyFilter), depthFilter ? optionalDepth->SafeCast<vaTextureDX11*>( )->GetSRV( ) : nullptr,
                        depthFilter ? m_previousDepth->SafeCast<vaTextureDX11*>( )->GetSRV( ) : nullptr,
                        velocityPingPong ? m_previousVelocity->SafeCast<vaTextureDX11*>( )->GetSRV( ) : nullptr );
                else
                    m_smaa->reproject( dx11Context, currentSpatialSRV, previousHistorySRV, velocitySRV, dstRT->SafeCast<vaTextureDX11*>()->GetRTV() );
                if( depthFilter )
                    m_reprojectionConstantsBuffer.GetBuffer()->SafeCast<vaConstantBufferDX11*>()->UnsetFromAPISlot( deviceContext, 1 );
            }
            // (b): this frame's raw depth is the next frame's previous depth (resolveSelected has
            // already unbound it from t6).
            if( depthFilter || stillDepthGate )
            {
                vaScopeTimer depthCopyTimer("SR_PreviousDepthCopy", &deviceContext);
                dx11Context->CopyResource( m_previousDepth->SafeCast<vaTextureDX11*>( )->GetResource( ), optionalDepth->SafeCast<vaTextureDX11*>( )->GetResource( ) );
                m_previousDepthValid = true;
            }
            // The tests read only depths of stage frames of the current still run (and the frame before
            // the first one), all copied in a row, so frames earlier in a still run or moving are not copied.
            if( stillPhaseGate && m_stillFrames >= (std::max)( 1, m_stillFramesToJitter ) - 1 )
            {
                vaScopeTimer depthCopyTimer("SR_PreviousDepthCopy", &deviceContext);
                dx11Context->CopyResource( m_stillDepthRing[m_stillDepthRingNext]->SafeCast<vaTextureDX11*>( )->GetResource( ), optionalDepth->SafeCast<vaTextureDX11*>( )->GetResource( ) );
                m_stillDepthRingNext = (m_stillDepthRingNext + 1) % 3;
                m_stillDepthRingCount = (std::min)( m_stillDepthRingCount + 1, 3 );
            }
            // (c'): this frame's velocity becomes the previous one; the next frame writes the other texture.
            if( velocityPingPong )
                std::swap( m_temporalVelocity, m_previousVelocity );
            if( m_selectedTemporal )
                m_presentedOutput = currentHistory;
            // Still-phase T2x stage: this frame's spatial colour is the next frame's previous spatial
            // frame, and the paired jitter of the next frame follows the still-frame count.
            if( stillStage )
            {
                std::swap( m_feedbackCurrentSpatial, m_stillPreviousSpatial );
                m_stillPreviousSpatialValid = true;
                // The immediate decision sets the jitter again before the next frame is drawn.
                m_stillJitter = !m_stillImmediate && m_stillFrames >= (std::max)( 1, m_stillFramesToJitter );
                m_stillPrepared = false;
            }
            m_lastFrameStillStage = stillStageFrame;
            m_lastFrameStillBlendSkipped = stillBlendSkipped;
            m_lastFrameStillDepthGate = stillDepthGateRan;
            m_lastFrameStillPhaseTests = stillPhaseTests;
            m_lastFrameStillPhaseFallback = stillPhaseFallbackRan;
            m_temporalHistoryValid = true;
            m_smaa->nextFrame( );
            AdvanceTemporalFrame( );
        }
        else
        {
            m_smaa->go( dx11Context, colorGammaSRV, m_viewColor0->SafeCast<vaTextureDX11*>( )->GetSRV( ), nullptr, nullptr,
                dstRT->SafeCast<vaTextureDX11*>( )->GetRTV( ), m_texDepthStencil->SafeCast<vaTextureDX11*>( )->GetDSV(), inputMode, SMAA::MODE_SMAA_1X );
        }
    }
    else
    {
        m_smaa->go( dx11Context, m_viewColorIgnoreSRGB0->SafeCast<vaTextureDX11*>( )->GetSRV( ), m_viewColor0->SafeCast<vaTextureDX11*>( )->GetSRV( ), nullptr, nullptr, dstRT->SafeCast<vaTextureDX11*>( )->GetRTV( ), m_texDepthStencil->SafeCast<vaTextureDX11*>( )->GetDSV( ),
            SMAA::INPUT_LUMA, SMAA::MODE_SMAA_S2X, 0 );
        m_smaa->go( dx11Context, m_viewColorIgnoreSRGB1->SafeCast<vaTextureDX11*>( )->GetSRV( ), m_viewColor1->SafeCast<vaTextureDX11*>( )->GetSRV( ), nullptr, nullptr, dstRT->SafeCast<vaTextureDX11*>( )->GetRTV( ), m_texDepthStencil->SafeCast<vaTextureDX11*>( )->GetDSV( ),
            SMAA::INPUT_LUMA, SMAA::MODE_SMAA_S2X, 1 );
    }

    UnsetGlobalStates( deviceContext );

    // restore previous RTs
    deviceContext.SetOutputs( rtState );

    return vaDrawResultFlags::None;
}

void vaSMAAWrapperDX11::SetGlobalStates( vaRenderDeviceContext & deviceContext )
{
    ID3D11DeviceContext * dx11Context = deviceContext.SafeCast<vaRenderDeviceContextDX11*>( )->GetDXContext();
    ID3D11SamplerState * samplerState[2] = { m_LinearSampler, m_PointSampler };
    dx11Context->PSSetSamplers( 0, 2, samplerState );
    m_constantsBuffer.GetBuffer()->SafeCast<vaConstantBufferDX11*>()->SetToAPISlot( deviceContext, 0 );
}
void vaSMAAWrapperDX11::UnsetGlobalStates( vaRenderDeviceContext & deviceContext )
{
    ID3D11DeviceContext * dx11Context = deviceContext.SafeCast<vaRenderDeviceContextDX11*>( )->GetDXContext();
    ID3D11SamplerState * samplerState[2] = { nullptr, nullptr };
    dx11Context->PSSetSamplers( 0, 2, samplerState );
    m_constantsBuffer.GetBuffer()->SafeCast<vaConstantBufferDX11*>()->UnsetFromAPISlot( deviceContext, 0 );
    ID3D11ShaderResourceView * nullSRVs[10] = { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };
    dx11Context->PSSetShaderResources( 0, 10, nullSRVs );
    dx11Context->OMSetBlendState( nullptr, nullptr, 0 );
    dx11Context->OMSetDepthStencilState( nullptr, 0 );
    dx11Context->IASetInputLayout( nullptr );
    dx11Context->VSSetShader( nullptr, nullptr, 0 );
    dx11Context->PSSetShader( nullptr, nullptr, 0 );
}

// SMAAShaderConstantsInterface impl
void vaSMAAWrapperDX11::SetVariablesA( ID3D11DeviceContext * context, float thresholdVariable, float cornerRoundingVariable, float maxSearchStepsVariable, float maxSearchStepsDiagVariable, float blendFactorVariable )
{
    m_constants.threshld            = thresholdVariable;
    m_constants.cornerRounding      = cornerRoundingVariable;
    m_constants.maxSearchSteps      = maxSearchStepsVariable;
    m_constants.maxSearchStepsDiag  = maxSearchStepsDiagVariable;
    m_constants.blendFactor         = blendFactorVariable;
    m_constantsBuffer.GetBuffer()->SafeCast<vaConstantBufferDX11*>()->Update( context, &m_constants, sizeof(m_constants) );
}
void vaSMAAWrapperDX11::SetVariablesB( ID3D11DeviceContext * context, float subsampleIndicesVariable[4] )
{
    memcpy( m_constants.subsampleIndices, subsampleIndicesVariable, sizeof(float)*4 );
    m_constantsBuffer.GetBuffer()->SafeCast<vaConstantBufferDX11*>()->Update( context, &m_constants, sizeof(m_constants) );
}

// SMAATexturesInterface impl
void vaSMAAWrapperDX11::SetResource_areaTex( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource )
{
    context->PSSetShaderResources( 0, 1, &pResource );
}
void vaSMAAWrapperDX11::SetResource_searchTex      ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) 
{
    context->PSSetShaderResources( 1, 1, &pResource );
}
void vaSMAAWrapperDX11::SetResource_colorTex       ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) 
{
    context->PSSetShaderResources( 2, 1, &pResource );
}
void vaSMAAWrapperDX11::SetResource_colorTexGamma  ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) 
{
    context->PSSetShaderResources( 3, 1, &pResource );
}
void vaSMAAWrapperDX11::SetResource_colorTexPrev   ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) 
{
    context->PSSetShaderResources( 4, 1, &pResource );
}
void vaSMAAWrapperDX11::SetResource_colorTexMS     ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) 
{
    context->PSSetShaderResources( 5, 1, &pResource );
}
void vaSMAAWrapperDX11::SetResource_depthTex       ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) 
{
    context->PSSetShaderResources( 6, 1, &pResource );
}
void vaSMAAWrapperDX11::SetResource_velocityTex    ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) 
{
    context->PSSetShaderResources( 7, 1, &pResource );
}
void vaSMAAWrapperDX11::SetResource_edgesTex       ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) 
{
    context->PSSetShaderResources( 8, 1, &pResource );
}
void vaSMAAWrapperDX11::SetResource_blendTex       ( ID3D11DeviceContext * context, ID3D11ShaderResourceView * pResource ) 
{
    context->PSSetShaderResources( 9, 1, &pResource );
}

// SMAATechniqueManagerInterface impl
SMAATechniqueInterface* vaSMAAWrapperDX11::CreateTechnique( const char * _name, const std::vector<D3D_SHADER_MACRO> & defines )
{
    string name = _name;
    defines;
    shared_ptr<TechniqueThingieDX11> tech = std::make_shared<TechniqueThingieDX11>( vaRenderingModuleParams(GetRenderDevice()) );

    std::vector<vaVertexInputElementDesc> inputElements;
    inputElements.push_back( { "POSITION",  0, vaResourceFormat::R32G32B32_FLOAT,    0, vaVertexInputElementDesc::AppendAlignedElement, vaVertexInputElementDesc::InputClassification::PerVertexData, 0 } );
    inputElements.push_back( { "TEXCOORD",  0, vaResourceFormat::R32G32_FLOAT,       0, vaVertexInputElementDesc::AppendAlignedElement, vaVertexInputElementDesc::InputClassification::PerVertexData, 0 } );

    vector< pair< string, string > > shaderMacros;
    for( const D3D_SHADER_MACRO & sm : defines )
        if( sm.Name != nullptr ) 
            shaderMacros.push_back( { (string)sm.Name, (string)((sm.Definition!=nullptr)?(sm.Definition):("")) } );

    wstring shaderFileName = L"SMAA/SMAAWrapper.hlsl";
    string vsVersion = "vs_4_0";
    string psVersion = "ps_4_1";

    // Edge-selective temporal route: the edge pass marks the stencil, the neighborhood pass
    // ignores it and writes no depth, and the resolve runs on the marked pixels.
    if(name.substr(0,8)=="Selected") {
        const bool edge=name.find("EdgePS")!=string::npos, neighborhood=name.find("Neighborhood")!=string::npos;
        // The velocity-alpha variant (history rejection c) keeps SMAA_REPROJECTION.
        if(name=="SelectedNeighborhoodPS")
            shaderMacros.erase(std::remove_if(shaderMacros.begin(),shaderMacros.end(),[](const pair<string,string>&m){return m.first=="SMAA_REPROJECTION";}),shaderMacros.end());
        tech->VS->CreateShaderAndILFromFile(shaderFileName,vsVersion,edge?"DX10_SMAAEdgeDetectionVS":neighborhood?"DX10_SMAANeighborhoodBlendingVS":"DX10_SMAAResolveVS",inputElements,shaderMacros,true);
        tech->PS->CreateShaderFromFile(L"SMAA/SelectedTemporal.hlsl","ps_5_0",name,shaderMacros,true);
        // The still-phase T2x stage covers the whole screen and ignores the stencil.
        const bool fullScreen=name=="SelectedStillT2XStagePS"||name=="SelectedStillT2XStageClampPS"||name=="SelectedStillT2XStageDepthPS"
            ||name=="SelectedStillT2XStagePhaseDepthPS"||name=="SelectedStillT2XStagePhaseHybridPS";
        tech->DSS=edge?m_DisableDepthReplaceStencil:(neighborhood||fullScreen)?m_DisableDepthNoStencil:m_DisableDepthUseStencil;
        tech->BS=m_NoBlending;
        for(int i=0;i<4;++i)tech->BlendFactor[i]=0;
        tech->SampleMask=0xFFFFFFFF;tech->StencilRef=neighborhood?0:1;
    }
    else if( name == "LumaEdgeDetection" )
    {
        //technique10 LumaEdgeDetection {
        tech->VS->CreateShaderAndILFromFile( shaderFileName, vsVersion, "DX10_SMAAEdgeDetectionVS", inputElements, shaderMacros, true );
        tech->PS->CreateShaderFromFile( shaderFileName, psVersion, "DX10_SMAALumaEdgeDetectionPS", shaderMacros, true );
        tech->DSS = m_DisableDepthReplaceStencil;
        tech->BS  = m_NoBlending;
        tech->BlendFactor[0] = 0.0f; tech->BlendFactor[1] = 0.0f; tech->BlendFactor[2] = 0.0f; tech->BlendFactor[3] = 0.0f;
        tech->SampleMask = 0xFFFFFFFF;
        tech->StencilRef = 1;
    }
    else if( name == "LumaRawEdgeDetection" )
    {
        tech->VS->CreateShaderAndILFromFile( shaderFileName, vsVersion, "DX10_SMAAEdgeDetectionVS", inputElements, shaderMacros, true );
        tech->PS->CreateShaderFromFile( shaderFileName, psVersion, "DX10_SMAALumaRawEdgeDetectionPS", shaderMacros, true );
        tech->DSS = m_DisableDepthReplaceStencil;
        tech->BS  = m_NoBlending;
        tech->BlendFactor[0] = 0.0f; tech->BlendFactor[1] = 0.0f; tech->BlendFactor[2] = 0.0f; tech->BlendFactor[3] = 0.0f;
        tech->SampleMask = 0xFFFFFFFF;
        tech->StencilRef = 1;
    }
    else if( name == "ColorEdgeDetection" )
    {
        //technique10 ColorEdgeDetection {
        tech->VS->CreateShaderAndILFromFile( shaderFileName, vsVersion, "DX10_SMAAEdgeDetectionVS", inputElements, shaderMacros, true );
        tech->PS->CreateShaderFromFile( shaderFileName, psVersion, "DX10_SMAAColorEdgeDetectionPS", shaderMacros, true );
        tech->DSS = m_DisableDepthReplaceStencil;
        tech->BS  = m_NoBlending;
        tech->BlendFactor[0] = 0.0f; tech->BlendFactor[1] = 0.0f; tech->BlendFactor[2] = 0.0f; tech->BlendFactor[3] = 0.0f;
        tech->SampleMask = 0xFFFFFFFF;
        tech->StencilRef = 1;
    }
    else if( name == "DepthEdgeDetection" )
    {
        //technique10 DepthEdgeDetection {
        tech->VS->CreateShaderAndILFromFile( shaderFileName, vsVersion, "DX10_SMAAEdgeDetectionVS", inputElements, shaderMacros, true );
        tech->PS->CreateShaderFromFile( shaderFileName, psVersion, "DX10_SMAADepthEdgeDetectionPS", shaderMacros, true );
        tech->DSS = m_DisableDepthReplaceStencil;
        tech->BS  = m_NoBlending;
        tech->BlendFactor[0] = 0.0f; tech->BlendFactor[1] = 0.0f; tech->BlendFactor[2] = 0.0f; tech->BlendFactor[3] = 0.0f;
        tech->SampleMask = 0xFFFFFFFF;
        tech->StencilRef = 1;
    }
    else if( name == "BlendingWeightCalculation" )
    {
        //technique10 BlendingWeightCalculation {
        tech->VS->CreateShaderAndILFromFile( shaderFileName, vsVersion, "DX10_SMAABlendingWeightCalculationVS", inputElements, shaderMacros, true );
        tech->PS->CreateShaderFromFile( shaderFileName, psVersion, "DX10_SMAABlendingWeightCalculationPS", shaderMacros, true );
        tech->DSS = m_DisableDepthUseStencil;
        tech->BS  = m_NoBlending;
        tech->BlendFactor[0] = 0.0f; tech->BlendFactor[1] = 0.0f; tech->BlendFactor[2] = 0.0f; tech->BlendFactor[3] = 0.0f;
        tech->SampleMask = 0xFFFFFFFF;
        tech->StencilRef = 1;
    }
    else if( name == "NeighborhoodBlending" )
    {
        //technique10 NeighborhoodBlending {

        tech->VS->CreateShaderAndILFromFile( shaderFileName, vsVersion, "DX10_SMAANeighborhoodBlendingVS", inputElements, shaderMacros, true );
        tech->PS->CreateShaderFromFile( shaderFileName, psVersion, "DX10_SMAANeighborhoodBlendingPS", shaderMacros, true );
        tech->DSS = m_DisableDepthStencil;
        tech->BS  = m_Blend;
        tech->BlendFactor[0] = 0.0f; tech->BlendFactor[1] = 0.0f; tech->BlendFactor[2] = 0.0f; tech->BlendFactor[3] = 0.0f;
        tech->BlendFactorAltSource = &m_constants.blendFactor;
        tech->SampleMask = 0xFFFFFFFF;
        tech->StencilRef = 0;
    }
    else if( name == "Resolve" )
    {
        //technique10 Resolve {
        tech->VS->CreateShaderAndILFromFile( shaderFileName, vsVersion, "DX10_SMAAResolveVS", inputElements, shaderMacros, true );
        tech->PS->CreateShaderFromFile( shaderFileName, psVersion, "DX10_SMAAResolvePS", shaderMacros, true );
        tech->DSS = m_DisableDepthStencil;
        tech->BS  = m_NoBlending;
        tech->BlendFactor[0] = 0.0f; tech->BlendFactor[1] = 0.0f; tech->BlendFactor[2] = 0.0f; tech->BlendFactor[3] = 0.0f;
        tech->SampleMask = 0xFFFFFFFF;
        tech->StencilRef = 0;
    }
    else if( name == "Separate" )
    {
        //technique10 Separate {
        tech->VS->CreateShaderAndILFromFile( shaderFileName, vsVersion, "DX10_SMAASeparateVS", inputElements, shaderMacros, true );
        tech->PS->CreateShaderFromFile( shaderFileName, psVersion, "DX10_SMAASeparatePS", shaderMacros, true );
        tech->DSS = m_DisableDepthStencil;
        tech->BS  = m_NoBlending;
        tech->BlendFactor[0] = 0.0f; tech->BlendFactor[1] = 0.0f; tech->BlendFactor[2] = 0.0f; tech->BlendFactor[3] = 0.0f;
        tech->SampleMask = 0xFFFFFFFF;
        tech->StencilRef = 0;
    }
    else if( name.substr(0, 16) == "detectMSAAOrder_" )
    {
        string s =  string("") +
                    "float4 RenderVS(float4 pos : POSITION,    inout float2 coord : TEXCOORD0) : SV_POSITION { pos.x = -0.5 + 0.5 * pos.x; return pos; }" +
                    "float4 RenderPS(float4 pos : SV_POSITION,       float2 coord : TEXCOORD0) : SV_TARGET   { return 1.0; }" + 
                    "Texture2DMS<float4, 2> srcMultiSampled : register( t5 );" + 
                    "float4 LoadVS(float4 pos : POSITION,    inout float2 coord : TEXCOORD0) : SV_POSITION { return pos; }" + 
                    "float4 LoadPS(float4 pos : SV_POSITION,       float2 coord : TEXCOORD0) : SV_TARGET   { int2 ipos = int2(pos.xy); return srcMultiSampled.Load(ipos, 0); }";

        if( name == "detectMSAAOrder_Render" )
        {
            tech->VS->CreateShaderAndILFromBuffer( s, "vs_4_0", "RenderVS", inputElements, shaderMacros, true );
            tech->PS->CreateShaderFromBuffer( s, "ps_4_0", "RenderPS", shaderMacros, true );
            tech->DSS = m_DisableDepthStencil;
            tech->BS  = m_NoBlending;
            tech->BlendFactor[0] = 0.0f; tech->BlendFactor[1] = 0.0f; tech->BlendFactor[2] = 0.0f; tech->BlendFactor[3] = 0.0f;
            tech->SampleMask = 0xFFFFFFFF;
            tech->StencilRef = 0;
        }
        else if( name == "detectMSAAOrder_Load" )
        {
            tech->VS->CreateShaderAndILFromBuffer( s, "vs_4_0", "LoadVS", inputElements, shaderMacros, true );
            tech->PS->CreateShaderFromBuffer( s, "ps_4_0", "LoadPS", shaderMacros, true );
            tech->DSS = m_DisableDepthStencil;
            tech->BS  = m_NoBlending;
            tech->BlendFactor[0] = 0.0f; tech->BlendFactor[1] = 0.0f; tech->BlendFactor[2] = 0.0f; tech->BlendFactor[3] = 0.0f;
            tech->SampleMask = 0xFFFFFFFF;
            tech->StencilRef = 0;
        }
        else
        {
            assert( false );
            return nullptr;
        }
    }
    else
    {
        assert( false ); // technique name not found?
        return nullptr;
    }

    m_techniques.push_back( tech );

    return tech.get();
}
void vaSMAAWrapperDX11::DestroyAllTechniques( )
{
    m_techniques.clear();
}

// SMAATechniqueInterface impl
void TechniqueThingieDX11::ApplyStates( ID3D11DeviceContext * context )
{
    if( BlendFactorAltSource != nullptr )
    {
        // when BlendFactorAltSource is non-null, update BlendFactor values from it each time!
        BlendFactor[0] = BlendFactor[1] = BlendFactor[2] = BlendFactor[3] = *BlendFactorAltSource;
    }
    context->RSSetState( nullptr );
    context->OMSetBlendState( this->BS, this->BlendFactor, this->SampleMask );
    context->OMSetDepthStencilState( this->DSS, this->StencilRef );
    context->IASetInputLayout( this->VS->SafeCast<vaVertexShaderDX11*>()->GetInputLayout() );

    ID3D11VertexShader * vs = this->VS->SafeCast<vaVertexShaderDX11*>()->GetShader();
    ID3D11PixelShader * ps = this->PS->SafeCast<vaPixelShaderDX11*>()->GetShader();
    context->VSSetShader( vs, nullptr, 0 );
    context->PSSetShader( ps, nullptr, 0 );
}

void RegisterSMAAWrapperDX11( )
{
    VA_RENDERING_MODULE_REGISTER( vaRenderDeviceDX11, vaSMAAWrapper, vaSMAAWrapperDX11 );
}

void RegisterSMAAWrapperDX12( )
{
    VA_RENDERING_MODULE_REGISTER( vaRenderDeviceDX12, vaSMAAWrapper, vaSMAAWrapperDX12 );
}
