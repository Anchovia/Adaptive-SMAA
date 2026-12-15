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
        ID3D11DepthStencilState *   m_DisableDepthNoStencil         = nullptr;   // selected route neighborhood: depth and stencil Off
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

        bool                        m_smaaAdaptiveSearch            = false;    // the setting m_smaa was created with
        bool                        m_smaaReprojection              = false;    // SMAA_REPROJECTION (T2x-R) m_smaa was created with

        // Selected temporal route: history ping-pong, this frame's spatial colour (the resolve writes the
        // next history at the same pixels), camera velocity and the previous frame's velocity for Cross5.
        // T2x and T2x-R: the history ping-pong holds the spatial frames; T2x-R also uses the camera velocity.
        shared_ptr<vaTexture>       m_temporalHistory[2]            = { nullptr, nullptr };
        // Edge T2x-R with the same-phase check (edge variant 5): the spatial frame t-2, which takes this frame's history
        // slot after the frame (a ring of three, no copy), the spatial frames written since the reset and the frames in a
        // row with the previous frame's camera.
        shared_ptr<vaTexture>       m_temporalHistoryPrevious2      = nullptr;
        int                         m_phaseFrames                   = 0;
        int                         m_fusedSameCameraRun            = 0;
        // Edge T2x-R variants 10 and 11: the accumulated history ping-pong ([0] is written this frame, [1] holds the
        // previous output) and whether [1] holds an output since the reset. Variant 10 also swaps the velocity with
        // m_previousVelocity for Cross5.
        shared_ptr<vaTexture>       m_accumHistory[2]               = { nullptr, nullptr };
        bool                        m_accumValid                    = false;
        int                         m_accumPreviousSameRun          = 0;    // m_fusedSameCameraRun of the previous frame (variants 15 and 16)
        shared_ptr<vaTexture>       m_feedbackCurrentSpatial        = nullptr;
        shared_ptr<vaTexture>       m_temporalVelocity              = nullptr;
        shared_ptr<vaTexture>       m_previousVelocity              = nullptr;
        shared_ptr<vaTexture>       m_presentedOutput               = nullptr;  // this frame's next history
        bool                        m_temporalHistoryValid          = false;
        // Still phase: the spatial frames t-1 and t-2 (a ring with m_feedbackCurrentSpatial), the count of replaced
        // frames in a row, whether a velocity texture holds zero everywhere (the flags follow the Cross5 swap), and
        // the previous frame's scene depth (the application's other depth buffer).
        shared_ptr<vaTexture>       m_stillPreviousSpatial          = nullptr;
        shared_ptr<vaTexture>       m_stillPrevious2Spatial         = nullptr;
        bool                        m_stillPreviousSpatialValid     = false;
        int                         m_stillReplacedRun              = 0;
        bool                        m_temporalVelocityZero          = false;
        bool                        m_previousVelocityZero          = false;
        shared_ptr<vaTexture>       m_stillPreviousDepth            = nullptr;
        bool                        m_previousViewProjValid         = false;
        vaMatrix4x4                 m_previousViewProj              = vaMatrix4x4::Identity;
        bool                        m_previousViewProj2Valid        = false;    // Edge T2x-R variant 6: frame t-2's unjittered view-projection
        vaMatrix4x4                 m_previousViewProj2             = vaMatrix4x4::Identity;

        SMAAReprojectionConstants   m_reprojectionConstants;
        vaTypedConstantBufferWrapper<SMAAReprojectionConstants>
                                    m_reprojectionConstantsBuffer;
        vaAutoRMI<vaPixelShader>    m_generateCameraVelocityPS;
        SMAAObjectVelocityConstants m_objectVelocityConstants;     // object motion vectors (SetObjectMotionVectors)
        vaTypedConstantBufferWrapper<SMAAObjectVelocityConstants>
                                    m_objectVelocityConstantsBuffer;
        vaAutoRMI<vaVertexShader>   m_generateObjectVelocityVS;
        vaAutoRMI<vaPixelShader>    m_generateObjectVelocityPS;

        // m_scratchPostProcessColorIgnoreSRGBConvView = vaTexture::CreateView( *m_scratchPostProcessColor, m_scratchPostProcessColor->GetBindSupportFlags(), 
        //     vaResourceFormatHelpers::StripSRGB( m_scratchPostProcessColor->GetSRVFormat() ), vaResourceFormatHelpers::StripSRGB( m_scratchPostProcessColor->GetRTVFormat() ), vaResourceFormatHelpers::StripSRGB( m_scratchPostProcessColor->GetDSVFormat() ), vaResourceFormatHelpers::StripSRGB( m_scratchPostProcessColor->GetUAVFormat() ) );


    protected:
        explicit vaSMAAWrapperDX11( const vaRenderingModuleParams & params );
        ~vaSMAAWrapperDX11( );

    private:
        virtual vaDrawResultFlags       Draw( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor, const shared_ptr<vaTexture> & optionalInLuma = nullptr,
                                                const shared_ptr<vaTexture> & optionalDepth = nullptr, const vaCameraBase * optionalCamera = nullptr,
                                                const vaRenderMeshDrawList * optionalObjectDrawList = nullptr ) override;
        virtual void                    CleanupTemporaryResources( ) override;
        virtual void                    ReleaseTemporalTextures( ) override;
        virtual void                    ResetTemporalHistory( ) override;
        virtual void                    PrepareStillJitter( const vaCameraBase & camera ) override;
        virtual shared_ptr<vaTexture>   GetPresentedOutputOverride( ) const override { return m_presentedOutput; }

    private:
        bool                            SameAsPreviousViewProj( const vaMatrix4x4 & viewProj ) const;
        bool                            UpdateResources( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor );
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
                                            const shared_ptr<vaTexture> & optionalDepth = nullptr, const vaCameraBase * optionalCamera = nullptr,
                                            const vaRenderMeshDrawList * optionalObjectDrawList = nullptr ) override
        {
            // NOT IMPLEMENTED IN DX12
            deviceContext; inputColor, optionalInLuma, optionalDepth, optionalCamera, optionalObjectDrawList;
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
    m_reprojectionConstantsBuffer( params ), m_generateCameraVelocityPS( params.RenderDevice ),
    m_objectVelocityConstantsBuffer( params ), m_generateObjectVelocityVS( params.RenderDevice ), m_generateObjectVelocityPS( params.RenderDevice )
{
    params; // unreferenced

    ID3D11Device * device = params.RenderDevice.SafeCast<vaRenderDeviceDX11*>( )->GetPlatformDevice();
    m_generateCameraVelocityPS->CreateShaderFromFile( L"SMAA/SMAAWrapper.hlsl", "ps_5_0", "DX10_SMAAGenerateCameraVelocityPS", {}, true );
    {   // object motion vectors: the vertex layout of vaRenderMesh::StandardVertex
        std::vector<vaVertexInputElementDesc> inputElements;
        inputElements.push_back( { "SV_Position", 0, vaResourceFormat::R32G32B32_FLOAT, 0, vaVertexInputElementDesc::AppendAlignedElement, vaVertexInputElementDesc::InputClassification::PerVertexData, 0 } );
        inputElements.push_back( { "COLOR", 0, vaResourceFormat::R8G8B8A8_UNORM, 0, vaVertexInputElementDesc::AppendAlignedElement, vaVertexInputElementDesc::InputClassification::PerVertexData, 0 } );
        inputElements.push_back( { "NORMAL", 0, vaResourceFormat::R32G32B32A32_FLOAT, 0, vaVertexInputElementDesc::AppendAlignedElement, vaVertexInputElementDesc::InputClassification::PerVertexData, 0 } );
        inputElements.push_back( { "TEXCOORD", 0, vaResourceFormat::R32G32_FLOAT, 0, vaVertexInputElementDesc::AppendAlignedElement, vaVertexInputElementDesc::InputClassification::PerVertexData, 0 } );
        inputElements.push_back( { "TEXCOORD", 1, vaResourceFormat::R32G32_FLOAT, 0, vaVertexInputElementDesc::AppendAlignedElement, vaVertexInputElementDesc::InputClassification::PerVertexData, 0 } );
        m_generateObjectVelocityVS->CreateShaderAndILFromFile( L"SMAA/SMAAWrapper.hlsl", "vs_5_0", "DX10_SMAAGenerateObjectVelocityVS", inputElements, {}, true );
        m_generateObjectVelocityPS->CreateShaderFromFile( L"SMAA/SMAAWrapper.hlsl", "ps_5_0", "DX10_SMAAGenerateObjectVelocityPS", {}, true );
    }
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
    ReleaseTemporalTextures( );
    ResetTemporalHistory( );
}

void vaSMAAWrapperDX11::ReleaseTemporalTextures( )
{
    m_temporalHistory[0] = nullptr;
    m_temporalHistory[1] = nullptr;
    m_temporalHistoryPrevious2 = nullptr;
    m_accumHistory[0] = nullptr;
    m_accumHistory[1] = nullptr;
    m_feedbackCurrentSpatial = nullptr;
    m_temporalVelocity = nullptr;
    m_previousVelocity = nullptr;
    m_stillPreviousSpatial = nullptr;
    m_stillPrevious2Spatial = nullptr;
}

// The view-projection without the still-phase jitter.
static vaMatrix4x4 UnjitteredViewProj( const vaCameraBase & camera )
{
    vaCameraBase unjitteredCamera = camera;
    vaVector2 zeroJitter( 0.0f, 0.0f );
    unjitteredCamera.SetSubpixelOffset( zeroJitter );
    unjitteredCamera.Tick( 0.0f, false );
    return unjitteredCamera.GetViewMatrix( ) * unjitteredCamera.GetProjMatrix( );
}

// Element-wise comparison with the last drawn frame's unjittered view-projection (relative 1e-6).
bool vaSMAAWrapperDX11::SameAsPreviousViewProj( const vaMatrix4x4 & viewProj ) const
{
    bool same = m_previousViewProjValid;
    for( int r = 0; r < 4 && same; r++ )
        for( int c = 0; c < 4 && same; c++ )
            same = fabsf( viewProj.m[r][c] - m_previousViewProj.m[r][c] ) <= 1e-6f * (std::max)( 1.0f, fabsf( m_previousViewProj.m[r][c] ) );
    return same;
}

// Still frames (jittered) start after two frames with the previous frame's camera.
void vaSMAAWrapperDX11::PrepareStillJitter( const vaCameraBase & camera )
{
    if( !m_selectedTemporal )
        return;
    m_stillFrames = SameAsPreviousViewProj( UnjitteredViewProj( camera ) ) ? m_stillFrames + 1 : 0;
    m_stillJitter = m_stillFrames >= 2;
}

void vaSMAAWrapperDX11::ResetTemporalHistory( )
{
    vaSMAAWrapper::ResetTemporalHistory( );
    m_presentedOutput = nullptr;
    m_temporalHistoryValid = false;
    m_previousViewProjValid = false;
    m_previousViewProj2Valid = false;
    m_stillPreviousSpatialValid = false;
    m_stillReplacedRun = 0;
    m_stillPreviousDepth = nullptr;
    m_phaseFrames = 0;
    m_fusedSameCameraRun = 0;
    m_accumValid = false;
    m_accumPreviousSameRun = 0;
    if( m_smaa != nullptr )
        m_smaa->resetFrame( );
    if( !GetTemporalActive( ) )
        ReleaseTemporalTextures( );
}

bool vaSMAAWrapperDX11::UpdateResources( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor )
{
    // this should go to UpdateResources
    bool smaaPredication = false;   // search for SMAA_PREDICATION - this is for additional edge detection (depth-based, or etc.)
    bool smaaProjection = m_nativeReprojection;     // T2x-R: SMAA's resolve uses the velocity weight
    assert( inputColor->GetSampleCount() == 1 ); // if MSAA we expect inputs in a resolved array
    assert( inputColor->GetArrayCount() == 1 || inputColor->GetArrayCount() == 2 ); // only 1 or 2 samples supported
    if( m_smaa == nullptr || m_smaa->getPreset( ) != m_settings.Preset || m_smaa->getWidth( ) != inputColor->GetSizeX( ) || m_smaa->getHeight( ) != inputColor->GetSizeY( ) || inputColor->GetArrayCount() != m_sampleCount || m_externalInputColor != inputColor
        || m_smaaAdaptiveSearch != m_adaptiveSearch || m_smaaReprojection != smaaProjection )
    {
        SAFE_DELETE( m_smaa );
        CleanupTemporaryResources( );
        SetGlobalStates( deviceContext );
        m_smaa = new SMAA( GetRenderDevice().SafeCast<vaRenderDeviceDX11*>( )->GetPlatformDevice(), (SMAAShaderConstantsInterface*)this, (SMAATexturesInterface*)this, (SMAATechniqueManagerInterface*)this, inputColor->GetSizeX( ), inputColor->GetSizeY( ),
            ( SMAA::Preset )m_settings.Preset, smaaPredication, smaaProjection, nullptr, SMAA::ExternalStorage( ), m_adaptiveSearch );
        m_smaaAdaptiveSearch = m_adaptiveSearch;
        m_smaaReprojection = smaaProjection;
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
    }

    if( m_nativeT2x && m_temporalHistory[0] == nullptr )
    {
        // T2x and T2x-R: two spatial frames; T2x-R also the camera velocity.
        assert( m_sampleCount == 1 );
        const vaResourceBindSupportFlags bindFlags = vaResourceBindSupportFlags::RenderTarget | vaResourceBindSupportFlags::ShaderResource;
        for( shared_ptr<vaTexture> & history : m_temporalHistory )
            history = vaTexture::Create2D( inputColor->GetRenderDevice(), inputColor->GetResourceFormat(), inputColor->GetSizeX(), inputColor->GetSizeY(), 1, 1, 1,
                bindFlags, vaResourceAccessFlags::Default, inputColor->GetSRVFormat(), inputColor->GetRTVFormat(), vaResourceFormat::Unknown, vaResourceFormat::Unknown,
                vaTextureFlags::None, inputColor->GetContentsType() );
        if( m_nativeReprojection )
            m_temporalVelocity = vaTexture::Create2D( inputColor->GetRenderDevice(), vaResourceFormat::R16G16_FLOAT, inputColor->GetSizeX(), inputColor->GetSizeY(), 1, 1, 1,
                bindFlags, vaResourceAccessFlags::Default );
        m_temporalHistoryValid = false;
        m_temporalVelocityZero = false;
        if( m_temporalHistory[0] == nullptr || m_temporalHistory[1] == nullptr || (m_nativeReprojection && m_temporalVelocity == nullptr) )
            return false;
    }
    if( m_fusedEdgeSelective && m_fusedEdgeVariant >= 5 && m_temporalHistoryPrevious2 == nullptr )
    {
        m_temporalHistoryPrevious2 = vaTexture::Create2D( inputColor->GetRenderDevice(), inputColor->GetResourceFormat(), inputColor->GetSizeX(), inputColor->GetSizeY(), 1, 1, 1,
            vaResourceBindSupportFlags::RenderTarget | vaResourceBindSupportFlags::ShaderResource, vaResourceAccessFlags::Default, inputColor->GetSRVFormat(), inputColor->GetRTVFormat(),
            vaResourceFormat::Unknown, vaResourceFormat::Unknown, vaTextureFlags::None, inputColor->GetContentsType() );
        m_phaseFrames = 0;
        if( m_temporalHistoryPrevious2 == nullptr )
            return false;
    }
    const bool accumVariant = m_fusedEdgeSelective && (m_fusedEdgeVariant == 10 || m_fusedEdgeVariant == 11 || (m_fusedEdgeVariant >= 13 && m_fusedEdgeVariant <= 16) || (m_fusedEdgeVariant >= 18 && m_fusedEdgeVariant <= 21) || (m_fusedEdgeVariant >= 23 && m_fusedEdgeVariant <= 31));
    const bool accumVelocity = m_fusedEdgeSelective && (m_fusedEdgeVariant == 10 || m_fusedEdgeVariant == 11);   // Cross5's previous velocity (11 swaps it too)
    if( accumVariant && m_accumHistory[0] == nullptr )
    {
        for( shared_ptr<vaTexture> & history : m_accumHistory )
            history = vaTexture::Create2D( inputColor->GetRenderDevice(), inputColor->GetResourceFormat(), inputColor->GetSizeX(), inputColor->GetSizeY(), 1, 1, 1,
                vaResourceBindSupportFlags::RenderTarget | vaResourceBindSupportFlags::ShaderResource, vaResourceAccessFlags::Default, inputColor->GetSRVFormat(), inputColor->GetRTVFormat(),
                vaResourceFormat::Unknown, vaResourceFormat::Unknown, vaTextureFlags::None, inputColor->GetContentsType() );
        m_accumValid = false;
        if( m_accumHistory[0] == nullptr || m_accumHistory[1] == nullptr )
            return false;
    }
    if( accumVelocity && m_previousVelocity == nullptr )
    {
        m_previousVelocity = vaTexture::Create2D( inputColor->GetRenderDevice(), vaResourceFormat::R16G16_FLOAT, inputColor->GetSizeX(), inputColor->GetSizeY(), 1, 1, 1,
            vaResourceBindSupportFlags::RenderTarget | vaResourceBindSupportFlags::ShaderResource, vaResourceAccessFlags::Default );
        m_previousVelocityZero = false;
        m_accumValid = false;
        if( m_previousVelocity == nullptr )
            return false;
    }

    if( m_selectedTemporal && m_temporalHistory[0] == nullptr )
    {
        assert( m_sampleCount == 1 );
        const vaResourceBindSupportFlags bindFlags = vaResourceBindSupportFlags::RenderTarget | vaResourceBindSupportFlags::ShaderResource;
        auto colorTexture = [&]( ) { return vaTexture::Create2D( inputColor->GetRenderDevice(), inputColor->GetResourceFormat(), inputColor->GetSizeX(), inputColor->GetSizeY(), 1, 1, 1,
            bindFlags, vaResourceAccessFlags::Default, inputColor->GetSRVFormat(), inputColor->GetRTVFormat(), vaResourceFormat::Unknown, vaResourceFormat::Unknown,
            vaTextureFlags::None, inputColor->GetContentsType() ); };
        auto velocityTexture = [&]( ) { return vaTexture::Create2D( inputColor->GetRenderDevice(), vaResourceFormat::R16G16_FLOAT, inputColor->GetSizeX(), inputColor->GetSizeY(), 1, 1, 1,
            bindFlags, vaResourceAccessFlags::Default ); };
        m_temporalHistory[0] = colorTexture( );
        m_temporalHistory[1] = colorTexture( );
        m_feedbackCurrentSpatial = colorTexture( );
        m_stillPreviousSpatial = colorTexture( );
        m_stillPrevious2Spatial = colorTexture( );
        m_temporalVelocity = velocityTexture( );
        m_previousVelocity = velocityTexture( );
        m_temporalHistoryValid = false;
        m_stillPreviousSpatialValid = false;
        m_stillReplacedRun = 0;
        m_temporalVelocityZero = false;
        m_previousVelocityZero = false;
        if( m_temporalHistory[0] == nullptr || m_temporalHistory[1] == nullptr || m_feedbackCurrentSpatial == nullptr || m_stillPreviousSpatial == nullptr || m_stillPrevious2Spatial == nullptr
            || m_temporalVelocity == nullptr || m_previousVelocity == nullptr )
            return false;
    }

    return true;
}

vaDrawResultFlags vaSMAAWrapperDX11::Draw( vaRenderDeviceContext & deviceContext, const shared_ptr<vaTexture> & inputColor, const shared_ptr<vaTexture> & optionalInLuma,
    const shared_ptr<vaTexture> & optionalDepth, const vaCameraBase * optionalCamera, const vaRenderMeshDrawList * optionalObjectDrawList )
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

    // Stage timers (SetStageTimers): one scope at a time inside the caller's SMAA scope; the last one closes on return.
    std::unique_ptr<vaScopeTimer> stageScope;
    auto stage = [&]( const char * name ) { stageScope.reset( ); if( m_stageTimers && name != nullptr ) stageScope = std::make_unique<vaScopeTimer>( name, &deviceContext ); };
    struct StageHookReset { SMAA * smaa; ~StageHookReset( ) { if( smaa != nullptr ) smaa->stageHook = nullptr; } } stageHookReset = { m_smaa };
    if( m_smaa != nullptr )
        m_smaa->stageHook = m_stageTimers? std::function<void( const char * )>( stage ) : std::function<void( const char * )>( );

    for( const shared_ptr<TechniqueThingieDX11> technique : m_techniques )
    {
        if( !technique->PS->IsCreated( ) || !technique->VS->IsCreated( ) )
            { /*VA_WARN( "SMAA: Not all shaders compiled, can't run" );*/ return vaDrawResultFlags::ShadersStillCompiling; }
    }

    // Selected route and T2x-R: camera velocity (current UV - previous UV) from the scene depth and the current
    // and previous view-projection matrices. The camera carries the jitter; the previous matrix and the still test
    // use the unjittered one. The selected route and T2x-R Fast skip the pass on frames with the previous frame's camera.
    bool cameraStill = false;
    m_lastFrameStillVariant = 0; m_lastFrameVelocitySkipped = false; m_lastFrameCameraJittered = false; m_lastFramePhaseCheck = false; m_lastFramePhaseMotionCheck = false; m_lastFrameMovingObjects = 0;   // validation harness
    bool phaseMotion = false;   // Edge T2x-R variant 6: the reprojected same-phase check runs in this frame
    if( m_selectedTemporal || m_nativeReprojection )
    {
        if( optionalDepth == nullptr || optionalCamera == nullptr || !m_generateCameraVelocityPS->IsCreated( ) )
            return vaDrawResultFlags::ShadersStillCompiling;

        stage( "SMAAStageVelocity" );
        const vaMatrix4x4 viewProj = UnjitteredViewProj( *optionalCamera );
        m_fusedSameCameraRun = SameAsPreviousViewProj( viewProj ) ? m_fusedSameCameraRun + 1 : 0;
        cameraStill = (m_selectedTemporal || (m_fusedResolve && !m_fusedStillSkipDisabled)) && SameAsPreviousViewProj( viewProj );
        m_lastFrameVelocitySkipped = cameraStill;   // validation harness
        if( cameraStill )
        {
            // With the previous frame's camera the velocity is zero everywhere: no pass, and the texture is
            // cleared once (the edge pass and the next frame's Cross5 read it).
            if( !m_temporalVelocityZero )
            {
                const float zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                dx11Context->ClearRenderTargetView( m_temporalVelocity->SafeCast<vaTextureDX11*>( )->GetRTV( ), zero );
                m_temporalVelocityZero = true;
            }
        }
        else
        {
            m_reprojectionConstants.CurrentViewProjInv = (optionalCamera->GetViewMatrix( ) * optionalCamera->GetProjMatrix( )).Inverse( );
            m_reprojectionConstants.CurrentUnjitteredViewProj = viewProj;
            m_reprojectionConstants.PreviousViewProj = m_previousViewProjValid? m_previousViewProj : viewProj;
            m_reprojectionConstants.PreviousViewProj2 = m_previousViewProj2Valid? m_previousViewProj2 : m_reprojectionConstants.PreviousViewProj;
            m_reprojectionConstantsBuffer.Update( deviceContext, m_reprojectionConstants );

            m_temporalVelocityZero = false;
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

        // Object motion vectors (SetObjectMotionVectors): the rigid objects whose world transform changed since the
        // previous frame are drawn over the camera velocity with their current and previous transforms, where they are
        // the visible surface. A still frame then holds them over the cleared texture and the next still frame clears it.
        stage( "SMAAStageObjectVelocity" );
        if( m_objectMotionVectors && optionalObjectDrawList != nullptr )
        {
            if( !m_generateObjectVelocityVS->IsCreated( ) || !m_generateObjectVelocityPS->IsCreated( ) )
                return vaDrawResultFlags::ShadersStillCompiling;
            vaRenderMeshDrawList moving;
            for( int i = 0; i < optionalObjectDrawList->Count( ); i++ )
            {
                const vaRenderMeshDrawList::Entry & entry = (*optionalObjectDrawList)[i];
                if( entry.PreviousTransformValid && !vaMatrix4x4::NearEqual( entry.Transform, entry.PreviousTransform, 1.0e-6f ) )
                    moving.Insert( entry.Mesh, entry.Transform, entry.PreviousTransform, true, optionalCamera->GetPosition( ), vaSortType::None );
            }
            m_lastFrameMovingObjects = moving.Count( );
            if( moving.Count( ) > 0 )
            {
                m_temporalVelocityZero = false;
                const vaMatrix4x4 jittered = optionalCamera->GetViewMatrix( ) * optionalCamera->GetProjMatrix( );
                const vaMatrix4x4 previous = m_previousViewProjValid ? m_previousViewProj : viewProj;
                deviceContext.SetRenderTarget( m_temporalVelocity, nullptr, true );
                vaSceneDrawContext drawContext( deviceContext, *const_cast<vaCameraBase *>( optionalCamera ), vaDrawContextOutputType::Forward );
                const vaDrawResultFlags objectResult = GetRenderDevice( ).GetMeshManager( ).Draw( drawContext, moving, vaBlendMode::Opaque, vaRenderMeshDrawFlags::SkipTransparencies,
                    [&]( const vaRenderMeshDrawList::Entry & entry, const vaRenderMaterial &, vaGraphicsItem & item )
                    {
                        m_objectVelocityConstants.CurrentObjectToJitteredClip = entry.Transform * jittered;
                        m_objectVelocityConstants.CurrentObjectToUnjitteredClip = entry.Transform * viewProj;
                        m_objectVelocityConstants.PreviousObjectToClip = entry.PreviousTransform * previous;
                        m_objectVelocityConstantsBuffer.Update( deviceContext, m_objectVelocityConstants );
                        item.ConstantBuffers[3] = m_objectVelocityConstantsBuffer;
                        item.ShaderResourceViews[6] = optionalDepth;
                        item.VertexShader = m_generateObjectVelocityVS;
                        item.PixelShader = m_generateObjectVelocityPS;
                        item.BlendMode = vaBlendMode::Opaque;
                        item.DepthEnable = false;
                        item.DepthWriteEnable = false;
                    } );
                deviceContext.SetRenderTarget( nullptr, nullptr, false );
                if( objectResult != vaDrawResultFlags::None )
                    return objectResult;
            }
        }
        stage( nullptr );

        // Edge T2x-R variant 6: frames whose camera moved in t-2..t (not two frames in a row with the previous frame's
        // camera) reproject frame t-2. A still frame skipped the velocity pass above, so it fills the constants here.
        phaseMotion = m_fusedEdgeSelective && (m_fusedEdgeVariant == 6 || m_fusedEdgeVariant == 7 || m_fusedEdgeVariant == 9) && m_temporalHistoryPrevious2 != nullptr && m_phaseFrames >= 2
            && m_fusedSameCameraRun < 2 && m_previousViewProj2Valid;
        if( phaseMotion && cameraStill )
        {
            m_reprojectionConstants.CurrentViewProjInv = (optionalCamera->GetViewMatrix( ) * optionalCamera->GetProjMatrix( )).Inverse( );
            m_reprojectionConstants.CurrentUnjitteredViewProj = viewProj;
            m_reprojectionConstants.PreviousViewProj = m_previousViewProj;
            m_reprojectionConstants.PreviousViewProj2 = m_previousViewProj2;
            m_reprojectionConstantsBuffer.Update( deviceContext, m_reprojectionConstants );
        }
        m_previousViewProj2 = m_previousViewProj;
        m_previousViewProj2Valid = m_previousViewProjValid;
        m_previousViewProj = viewProj;
        m_previousViewProjValid = true;
    }

    SetGlobalStates( deviceContext );

    if( inputColor->GetArrayCount() == 1 && m_selectedTemporal )
    {
        // 1. go(): the edge pass marks the stencil at the current raw edges and the camera-reprojected
        //    previous raw edges, and neighborhood blending writes the spatial result to the current spatial
        //    copy and to the next history.
        // 2. resolveSelected(): the marked pixels of the next history mix in the previous history; the next
        //    history is this frame's output (GetPresentedOutputOverride).
        // A still frame (m_stillJitter) runs go() with T2x's subsample indices. From the second one on it is a
        // replaced frame: the neighborhood pass writes the output and the resolve does not run. The first two
        // replaced frames of a run have no frame of the same jitter phase yet and test the depth instead.
        const bool stillFrame = m_stillJitter;
        const int stillVariant = (stillFrame && m_stillPreviousSpatialValid) ? (m_stillReplacedRun >= 2 ? 1 : 2) : 0;
        const bool stillDepthUsable = m_stillPreviousDepth != nullptr && m_stillPreviousDepth != optionalDepth
            && m_stillPreviousDepth->GetSizeX( ) == optionalDepth->GetSizeX( ) && m_stillPreviousDepth->GetSizeY( ) == optionalDepth->GetSizeY( );
        // The previous frame of such a frame had the same camera, so it kept its depth and the application swapped.
        assert( stillVariant != 2 || stillDepthUsable );
        const bool replacedFrame = stillVariant == 1 || (stillVariant == 2 && stillDepthUsable);
        {   // validation harness
            const vaVector2 cameraJitter = const_cast<vaCameraBase*>( optionalCamera )->GetSubpixelOffset( );
            m_lastFrameStillVariant = replacedFrame? stillVariant : 0;
            m_lastFrameVelocitySkipped = cameraStill;
            m_lastFrameCameraJittered = cameraJitter.x != 0.0f || cameraJitter.y != 0.0f;
        }

        ID3D11ShaderResourceView * colorGammaSRV = (optionalInLuma == nullptr)? m_viewColorIgnoreSRGB0->SafeCast<vaTextureDX11*>( )->GetSRV( ) : optionalInLuma->SafeCast<vaTextureDX11*>( )->GetSRV( );
        SMAA::Input inputMode = (optionalInLuma == nullptr)? SMAA::INPUT_LUMA : SMAA::INPUT_LUMA_RAW;
        const shared_ptr<vaTexture> & nextHistory = m_temporalHistory[m_temporalFrameIndex];
        const shared_ptr<vaTexture> & previousHistory = m_temporalHistory[1 - m_temporalFrameIndex];
        ID3D11RenderTargetView * nextHistoryRTV = nextHistory->SafeCast<vaTextureDX11*>( )->GetRTV( );
        ID3D11ShaderResourceView * velocitySRV = m_temporalVelocity->SafeCast<vaTextureDX11*>( )->GetSRV( );
        ID3D11DepthStencilView * dsv = m_texDepthStencil->SafeCast<vaTextureDX11*>( )->GetDSV( );

        SMAA::SelectedTemporalTargets selected = { nextHistoryRTV, m_temporalHistoryValid };
        if( replacedFrame )
        {
            selected.stillPrevious = m_stillPreviousSpatial->SafeCast<vaTextureDX11*>( )->GetSRV( );
            selected.stillVariant = stillVariant;
            if( stillVariant == 1 )
                selected.stillPrevious2 = m_stillPrevious2Spatial->SafeCast<vaTextureDX11*>( )->GetSRV( );
            else
            {
                selected.stillDepth = optionalDepth->SafeCast<vaTextureDX11*>( )->GetSRV( );
                selected.stillPreviousDepth = m_stillPreviousDepth->SafeCast<vaTextureDX11*>( )->GetSRV( );
            }
        }
        assert( m_smaa->getFrameIndex( ) == m_temporalFrameIndex );
        m_smaa->go( dx11Context, colorGammaSRV, m_viewColor0->SafeCast<vaTextureDX11*>( )->GetSRV( ), nullptr, velocitySRV,
            m_feedbackCurrentSpatial->SafeCast<vaTextureDX11*>( )->GetRTV( ), dsv, inputMode, stillFrame? SMAA::MODE_SMAA_T2X : SMAA::MODE_SMAA_1X, 0, &selected );

        stage( "SMAAStageResolve" );   // entered every frame, so a replaced frame has an (empty) result too
        if( !replacedFrame )
        {
            // Without valid history the previous history is this frame's spatial colour (seed).
            ID3D11ShaderResourceView * currentSpatialSRV = m_feedbackCurrentSpatial->SafeCast<vaTextureDX11*>( )->GetSRV( );
            ID3D11ShaderResourceView * previousHistorySRV = m_temporalHistoryValid? previousHistory->SafeCast<vaTextureDX11*>( )->GetSRV( ) : currentSpatialSRV;
            m_smaa->resolveSelected( dx11Context, currentSpatialSRV, previousHistorySRV, velocitySRV, nextHistoryRTV, dsv, !m_temporalHistoryValid,
                m_previousVelocity->SafeCast<vaTextureDX11*>( )->GetSRV( ) );
        }
        stage( nullptr );

        std::swap( m_temporalVelocity, m_previousVelocity );
        std::swap( m_temporalVelocityZero, m_previousVelocityZero );
        m_presentedOutput = nextHistory;
        // This frame's spatial colour becomes the previous spatial frame, and that one the frame t-2.
        std::swap( m_stillPreviousSpatial, m_stillPrevious2Spatial );
        std::swap( m_feedbackCurrentSpatial, m_stillPreviousSpatial );
        m_stillPreviousSpatialValid = true;
        m_stillReplacedRun = replacedFrame? m_stillReplacedRun + 1 : 0;
        // The next frame can be one of the first two replaced frames of a run only if this frame had the previous
        // frame's camera. Then this frame's depth buffer is kept and the application renders into its other one.
        m_stillPreviousDepth = (cameraStill && m_stillReplacedRun < 2)? optionalDepth : nullptr;
        m_stillDepthSwapRequest = m_stillDepthSwapRequest || m_stillPreviousDepth != nullptr;
        m_stillJitter = false;
        m_temporalHistoryValid = true;
        m_smaa->nextFrame( );
        m_temporalFrameIndex = 1 - m_temporalFrameIndex;
    }
    else if( inputColor->GetArrayCount() == 1 && m_nativeT2x )
    {
        // T2x and T2x-R: go() runs SMAA T2x with this frame's subsample indices and writes the spatial frame to this
        // frame's history; reproject() mixes it with the previous spatial frame (seed: itself), 1:1 at the same
        // pixel for T2x and reprojected with the velocity weight for T2x-R.
        ID3D11ShaderResourceView * colorGammaSRV = (optionalInLuma == nullptr)? m_viewColorIgnoreSRGB0->SafeCast<vaTextureDX11*>( )->GetSRV( ) : optionalInLuma->SafeCast<vaTextureDX11*>( )->GetSRV( );
        SMAA::Input inputMode = (optionalInLuma == nullptr)? SMAA::INPUT_LUMA : SMAA::INPUT_LUMA_RAW;
        assert( m_smaa->getFrameIndex( ) == m_temporalFrameIndex );
        if( optionalCamera != nullptr )
        {   // validation harness
            const vaVector2 cameraJitter = const_cast<vaCameraBase*>( optionalCamera )->GetSubpixelOffset( );
            m_lastFrameCameraJittered = cameraJitter.x != 0.0f || cameraJitter.y != 0.0f;
        }
        const shared_ptr<vaTexture> & currentHistory = m_temporalHistory[m_temporalFrameIndex];
        const shared_ptr<vaTexture> & previousHistory = m_temporalHistory[1 - m_temporalFrameIndex];
        ID3D11ShaderResourceView * velocitySRV = m_nativeReprojection? m_temporalVelocity->SafeCast<vaTextureDX11*>( )->GetSRV( ) : nullptr;
        // T2x-R Fast: the neighborhood pass also resolves (with valid history; the first frame resolves as T2x-R does).
        SMAA::FusedResolveTargets fused = { dstRT->SafeCast<vaTextureDX11*>( )->GetRTV( ), m_temporalHistoryValid? previousHistory->SafeCast<vaTextureDX11*>( )->GetSRV( ) : nullptr,
            m_fusedEdgeSelective, m_fusedEdgeVariant };
        if( m_fusedEdgeImpl != 0 && (!m_fusedEdgeSelective || (m_fusedEdgeVariant != 4 && m_fusedEdgeVariant != 5) || m_fusedEdgeImpl < 0 || m_fusedEdgeImpl > 7) )
            return vaDrawResultFlags::UnspecifiedError;   // SetFusedEdgeImpl: variants 4 and 5 only
        fused.edgeImpl = m_fusedEdgeImpl;
        // Same-phase check (edge variant 5): frames t, t-1 and t-2 with one camera and a spatial frame t-2 since the reset.
        // Variant 6 also checks the other frames with a spatial frame t-2 (reprojected, phaseMotion).
        const bool phaseRing = m_fusedEdgeSelective && m_fusedEdgeVariant >= 5 && m_temporalHistoryPrevious2 != nullptr;
        if( phaseRing && m_phaseFrames >= 2 && (m_fusedSameCameraRun >= 2 || phaseMotion) )
            fused.previous2 = m_temporalHistoryPrevious2->SafeCast<vaTextureDX11*>( )->GetSRV( );
        if( phaseMotion )
        {
            fused.phaseMotion = true;
            fused.depth = optionalDepth->SafeCast<vaTextureDX11*>( )->GetSRV( );
            fused.reprojectionConstants = m_reprojectionConstantsBuffer.GetBuffer( )->SafeCast<vaConstantBufferDX11*>( )->GetBuffer( );
        }
        m_lastFramePhaseCheck = fused.previous2 != nullptr && !phaseMotion;   // validation harness
        m_lastFramePhaseMotionCheck = phaseMotion;
        const bool fusedFrame = m_fusedResolve && m_temporalHistoryValid;
        // Variants 10 and 11: the first fused frame since the reset takes the previous spatial frame as the accumulated
        // history and a zero previous velocity.
        const bool accumFrame = fusedFrame && m_fusedEdgeSelective && (m_fusedEdgeVariant == 10 || m_fusedEdgeVariant == 11 || (m_fusedEdgeVariant >= 13 && m_fusedEdgeVariant <= 16) || (m_fusedEdgeVariant >= 18 && m_fusedEdgeVariant <= 21) || (m_fusedEdgeVariant >= 23 && m_fusedEdgeVariant <= 31)) && m_accumHistory[0] != nullptr;
        const bool accumVelocity = accumFrame && (m_fusedEdgeVariant == 10 || m_fusedEdgeVariant == 11);   // 13 and 14 use the velocity alphas
        if( accumFrame )
        {
            if( accumVelocity && !m_accumValid && !m_previousVelocityZero )
            {
                const float zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                dx11Context->ClearRenderTargetView( m_previousVelocity->SafeCast<vaTextureDX11*>( )->GetRTV( ), zero );
                m_previousVelocityZero = true;
            }
            fused.accumOutput = m_accumHistory[0]->SafeCast<vaTextureDX11*>( )->GetRTV( );
            fused.accumPrevious = m_accumValid? m_accumHistory[1]->SafeCast<vaTextureDX11*>( )->GetSRV( ) : fused.previous;
            fused.previousVelocity = accumVelocity? m_previousVelocity->SafeCast<vaTextureDX11*>( )->GetSRV( ) : nullptr;
            // Variants 15 and 16: the camera moved in this frame but not in the previous one (whose velocity is zero).
            fused.accumRestart = m_fusedSameCameraRun == 0 && m_accumPreviousSameRun >= 1;
            m_accumPreviousSameRun = m_fusedSameCameraRun;
        }
        m_smaa->go( dx11Context, colorGammaSRV, m_viewColor0->SafeCast<vaTextureDX11*>( )->GetSRV( ), nullptr, velocitySRV,
            currentHistory->SafeCast<vaTextureDX11*>( )->GetRTV( ), m_texDepthStencil->SafeCast<vaTextureDX11*>( )->GetDSV( ), inputMode, SMAA::MODE_SMAA_T2X, 0, nullptr,
            fusedFrame? &fused : nullptr );
        ID3D11ShaderResourceView * currentSRV = currentHistory->SafeCast<vaTextureDX11*>( )->GetSRV( );
        stage( "SMAAStageResolve" );   // entered every frame, so a fused frame has an (empty) result too
        if( !fusedFrame )
            m_smaa->reproject( dx11Context, currentSRV, m_temporalHistoryValid? previousHistory->SafeCast<vaTextureDX11*>( )->GetSRV( ) : currentSRV, velocitySRV,
                dstRT->SafeCast<vaTextureDX11*>( )->GetRTV( ) );
        stage( nullptr );
        m_temporalHistoryValid = true;
        if( accumFrame )
        {   // This frame's output becomes the accumulated history and its velocity the previous velocity.
            std::swap( m_accumHistory[0], m_accumHistory[1] );
            m_accumValid = true;
            if( accumVelocity )
            {
                std::swap( m_temporalVelocity, m_previousVelocity );
                std::swap( m_temporalVelocityZero, m_previousVelocityZero );
            }
        }
        if( phaseRing )
        {   // The previous frame becomes t-2 and the old t-2 the next frame's history slot.
            std::swap( m_temporalHistory[1 - m_temporalFrameIndex], m_temporalHistoryPrevious2 );
            m_phaseFrames++;
        }
        m_smaa->nextFrame( );
        m_temporalFrameIndex = 1 - m_temporalFrameIndex;
    }
    else if( inputColor->GetArrayCount() == 1 )
    {
        if( optionalInLuma == nullptr )
        {
            m_smaa->go( dx11Context, m_viewColorIgnoreSRGB0->SafeCast<vaTextureDX11*>( )->GetSRV( ), m_viewColor0->SafeCast<vaTextureDX11*>( )->GetSRV( ), nullptr, nullptr, dstRT->SafeCast<vaTextureDX11*>( )->GetRTV( ), m_texDepthStencil->SafeCast<vaTextureDX11*>( )->GetDSV(), 
            SMAA::INPUT_LUMA, SMAA::MODE_SMAA_1X );
        }
        else
        {
            // this is the luma-raw path that uses the R8 luma input (instead of R8G8B8A8 and luma in .a) to reduce BW in the first pass
            m_smaa->go( dx11Context, optionalInLuma->SafeCast<vaTextureDX11*>( )->GetSRV( ), m_viewColor0->SafeCast<vaTextureDX11*>( )->GetSRV( ), nullptr, nullptr, dstRT->SafeCast<vaTextureDX11*>( )->GetRTV( ), m_texDepthStencil->SafeCast<vaTextureDX11*>( )->GetDSV(), 
                SMAA::INPUT_LUMA_RAW, SMAA::MODE_SMAA_1X );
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

    // Edge T2x-R edgeImpl 7: SMAA's edge pass that also marks the near-edge mask (a UAV, so ps_5_0); states of the edge pass.
    if( name.substr( 0, 13 ) == "FusedNearMask" )
    {
        tech->VS->CreateShaderAndILFromFile( shaderFileName, vsVersion, "DX10_SMAAEdgeDetectionVS", inputElements, shaderMacros, true );
        tech->PS->CreateShaderFromFile( L"SMAA/FusedT2xReprojection.hlsl", "ps_5_0", name, shaderMacros, true );
        tech->DSS = m_DisableDepthReplaceStencil;
        tech->BS  = m_NoBlending;
        for( int i = 0; i < 4; i++ ) tech->BlendFactor[i] = 0;
        tech->SampleMask = 0xFFFFFFFF;
        tech->StencilRef = 1;
    }
    // T2x-R Fast: SMAA's neighborhood pass (T2x, blend factor 1) with the resolve; two outputs, no blending.
    else if( name == "FusedT2xReprojectionNeighborhoodPS" )
    {
        tech->VS->CreateShaderAndILFromFile( shaderFileName, vsVersion, "DX10_SMAANeighborhoodBlendingVS", inputElements, shaderMacros, true );
        // Edge T2x-R selection cost: the gather implementations (FUSED_PS_5_0) and their control compile as ps_5_0.
        bool ps50 = false;
        for( const auto & m : shaderMacros ) ps50 = ps50 || (m.first == "FUSED_PS_5_0" && m.second == "1");
        tech->PS->CreateShaderFromFile( L"SMAA/FusedT2xReprojection.hlsl", ps50? "ps_5_0" : psVersion, name, shaderMacros, true );
        tech->DSS = m_DisableDepthStencil;
        tech->BS = m_NoBlending;
        for( int i = 0; i < 4; i++ ) tech->BlendFactor[i] = 0;
        tech->SampleMask = 0xFFFFFFFF;
        tech->StencilRef = 0;
    }
    // Selected temporal route: the edge pass marks the stencil, the neighborhood pass ignores it and writes
    // no depth, and the resolve runs on the marked pixels.
    else if( name.substr( 0, 8 ) == "Selected" )
    {
        const bool edge = name.find( "EdgePS" ) != string::npos, neighborhood = name.find( "Neighborhood" ) != string::npos;
        // The replaced still frames' second output keeps SMAA's packed velocity alpha, like the T2x pass they stand in for.
        if( neighborhood && name != "SelectedNeighborhoodPS" )
            shaderMacros.push_back( { "SMAA_REPROJECTION", "1" } );
        tech->VS->CreateShaderAndILFromFile( shaderFileName, vsVersion, edge? "DX10_SMAAEdgeDetectionVS" : (neighborhood? "DX10_SMAANeighborhoodBlendingVS" : "DX10_SMAAResolveVS"), inputElements, shaderMacros, true );
        tech->PS->CreateShaderFromFile( L"SMAA/SelectedTemporal.hlsl", "ps_5_0", name, shaderMacros, true );
        tech->DSS = edge? m_DisableDepthReplaceStencil : (neighborhood? m_DisableDepthNoStencil : m_DisableDepthUseStencil);
        tech->BS = m_NoBlending;
        for( int i = 0; i < 4; i++ ) tech->BlendFactor[i] = 0;
        tech->SampleMask = 0xFFFFFFFF;
        tech->StencilRef = neighborhood? 0 : 1;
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