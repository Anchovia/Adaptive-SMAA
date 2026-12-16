// Windowless D3D11 probe (no demo, no scene): the interpolated TEXCOORD0 of the two full-screen triangles the demo
// draws, written per pixel as float bits. Triangle 0 is the framework's (vaRenderDevice::FillFullscreenPassRenderItem,
// used by the camera velocity pass); triangle 1 is SMAA's (FullscreenTriangle in SMAA/RenderTarget.cpp, used by the
// SMAA passes and the T2x-R Fast neighborhood pass). Both with the vertex shaders the demo uses for them.
// usage: texcoord_interpolation_probe.exe <width> <height> <output.bin>
// output: for triangle 0 then 1, height x width x (u bits, v bits) as uint32.
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <vector>
using Microsoft::WRL::ComPtr;
static void ck(HRESULT h, const char *what) { if (FAILED(h)) throw std::runtime_error(what); }

static const char *kFrameworkVS = "void main( inout const float4 xPos : SV_Position, inout float2 UV : TEXCOORD0 ) { }";
// SMAA's DX10_SMAANeighborhoodBlendingVS passes POSITION (float3, w = 1) and TEXCOORD0 through (offset unused here),
// with the same output order.
static const char *kSmaaVS =
    "void main( float4 position : POSITION, out float4 svPosition : SV_POSITION, inout float2 texcoord : TEXCOORD0 ) { svPosition = position; }";
static const char *kPS = "uint2 main( float4 p : SV_Position, float2 t : TEXCOORD0 ) : SV_Target { return asuint( t ); }";

static ComPtr<ID3DBlob> compile(const char *src, const char *profile) {
    ComPtr<ID3DBlob> code, errors;
    if (FAILED(D3DCompile(src, strlen(src), nullptr, nullptr, nullptr, "main", profile, 0, 0, &code, &errors)))
        throw std::runtime_error(errors ? (const char *)errors->GetBufferPointer() : "compile failed");
    return code;
}

int main(int argc, char **argv) {
    try {
        if (argc != 4) throw std::runtime_error("usage: <width> <height> <output.bin>");
        const UINT w = (UINT)atoi(argv[1]), h = (UINT)atoi(argv[2]);
        ComPtr<ID3D11Device> d; ComPtr<ID3D11DeviceContext> c; D3D_FEATURE_LEVEL fl;
        ck(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &fl, &c), "device");
        D3D11_TEXTURE2D_DESC td{}; td.Width = w; td.Height = h; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R32G32_UINT;
        td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_RENDER_TARGET;
        ComPtr<ID3D11Texture2D> rt, staging; ck(d->CreateTexture2D(&td, nullptr, &rt), "rt");
        td.Usage = D3D11_USAGE_STAGING; td.BindFlags = 0; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ; ck(d->CreateTexture2D(&td, nullptr, &staging), "staging");
        ComPtr<ID3D11RenderTargetView> rtv; ck(d->CreateRenderTargetView(rt.Get(), nullptr, &rtv), "rtv");
        auto ps = compile(kPS, "ps_5_0"); ComPtr<ID3D11PixelShader> pixel; ck(d->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &pixel), "ps");
        std::ofstream out(argv[3], std::ios::binary); if (!out) throw std::runtime_error("output");
        for (int tri = 0; tri < 2; tri++) {
            auto vs = compile(tri == 0 ? kFrameworkVS : kSmaaVS, tri == 0 ? "vs_5_0" : "vs_4_0");
            ComPtr<ID3D11VertexShader> vertex; ck(d->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &vertex), "vs");
            std::vector<float> vb; std::vector<D3D11_INPUT_ELEMENT_DESC> layout; UINT stride;
            if (tri == 0) {   // vaRenderDevice: SimpleVertex(x, y, z, w, u, v), z = 0
                vb = { -1, 1, 0, 1, 0, 0,   3, 1, 0, 1, 2, 0,   -1, -3, 0, 1, 0, 2 };
                layout = { { "SV_Position", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
                           { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 } };
                stride = 24;
            } else {          // SMAA FullscreenTriangle: position (x, y, 1), texcoord
                vb = { -1, -1, 1, 0, 1,   -1, 3, 1, 0, -1,   3, -1, 1, 2, 1 };
                layout = { { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
                           { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 } };
                stride = 20;
            }
            ComPtr<ID3D11InputLayout> il; ck(d->CreateInputLayout(layout.data(), (UINT)layout.size(), vs->GetBufferPointer(), vs->GetBufferSize(), &il), "layout");
            D3D11_BUFFER_DESC bd{}; bd.ByteWidth = (UINT)(vb.size() * 4); bd.Usage = D3D11_USAGE_IMMUTABLE; bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
            D3D11_SUBRESOURCE_DATA sd{}; sd.pSysMem = vb.data(); ComPtr<ID3D11Buffer> buffer; ck(d->CreateBuffer(&bd, &sd, &buffer), "vb");
            D3D11_VIEWPORT vp{ 0, 0, (float)w, (float)h, 0, 1 };
            UINT offset = 0; ID3D11Buffer *b = buffer.Get(); ID3D11RenderTargetView *r = rtv.Get();
            c->IASetInputLayout(il.Get()); c->IASetVertexBuffers(0, 1, &b, &stride, &offset); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            c->VSSetShader(vertex.Get(), nullptr, 0); c->PSSetShader(pixel.Get(), nullptr, 0); c->RSSetViewports(1, &vp); c->OMSetRenderTargets(1, &r, nullptr);
            c->Draw(3, 0);
            c->CopyResource(staging.Get(), rt.Get());
            D3D11_MAPPED_SUBRESOURCE m{}; ck(c->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &m), "map");
            for (UINT y = 0; y < h; y++) out.write((const char *)m.pData + y * m.RowPitch, w * 8);
            c->Unmap(staging.Get(), 0); c->ClearState();
        }
        std::printf("Wrote %ux%u texcoords of 2 triangles\n", w, h);
        return 0;
    } catch (const std::exception &e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
}
