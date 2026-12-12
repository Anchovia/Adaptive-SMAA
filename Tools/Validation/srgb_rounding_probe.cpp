// Windowless D3D11 probe (no demo): how this GPU converts a float written to an R8G8B8A8_UNORM_SRGB render target
// into 8-bit codes. For every code boundary k -> k+1 it finds, by binary search over float bit patterns, the smallest
// float the hardware stores as code k+1, for the sRGB colour channels (R, G and B separately) and for the linear alpha.
// It then writes 2^20 random floats and checks that the thresholds predict every stored code.
// Output (argv[1]): text, one line per boundary "k r g b a" with the threshold floats as hexadecimal bit patterns and as
// decimals, then the check result. Build: cl /EHsc /O2 srgb_rounding_probe.cpp d3d11.lib d3dcompiler.lib
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <random>
#include <stdexcept>
#include <vector>
#include <algorithm>
using Microsoft::WRL::ComPtr;
static void ck(HRESULT h, const char *what) { if (FAILED(h)) throw std::runtime_error(what); }
static uint32_t Bits(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }
static float Float(uint32_t u) { float f; std::memcpy(&f, &u, 4); return f; }
static const char *kShader = R"(
StructuredBuffer<float4> values : register(t0);
float4 VS(uint id : SV_VertexID) : SV_Position { float2 p = float2((id << 1) & 2, id & 2); return float4(p * float2(2, -2) + float2(-1, 1), 0, 1); }
float4 PS(float4 pos : SV_Position) : SV_Target { return values[uint(pos.y) * 1024 + uint(pos.x)]; }
)";

struct Gpu {
    ComPtr<ID3D11Device> d; ComPtr<ID3D11DeviceContext> c; ComPtr<ID3D11VertexShader> vs; ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11Texture2D> rt, staging; ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11Buffer> buf; ComPtr<ID3D11ShaderResourceView> srv;
    static const UINT W = 1024, H = 1024;
    Gpu() {
        D3D_FEATURE_LEVEL fl;
        ck(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &fl, &c), "device");
        ComPtr<ID3DBlob> v, p, err;
        ck(D3DCompile(kShader, std::strlen(kShader), "probe", nullptr, nullptr, "VS", "vs_5_0", 0, 0, &v, &err), "vs compile");
        ck(D3DCompile(kShader, std::strlen(kShader), "probe", nullptr, nullptr, "PS", "ps_5_0", 0, 0, &p, &err), "ps compile");
        ck(d->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vs), "vs");
        ck(d->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &ps), "ps");
        D3D11_TEXTURE2D_DESC td{}; td.Width = W; td.Height = H; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_RENDER_TARGET;
        ck(d->CreateTexture2D(&td, nullptr, &rt), "rt"); ck(d->CreateRenderTargetView(rt.Get(), nullptr, &rtv), "rtv");
        td.Usage = D3D11_USAGE_STAGING; td.BindFlags = 0; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ck(d->CreateTexture2D(&td, nullptr, &staging), "staging");
        D3D11_BUFFER_DESC bd{}; bd.ByteWidth = W * H * 16; bd.Usage = D3D11_USAGE_DEFAULT; bd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED; bd.StructureByteStride = 16;
        ck(d->CreateBuffer(&bd, nullptr, &buf), "buffer"); ck(d->CreateShaderResourceView(buf.Get(), nullptr, &srv), "srv");
    }
    // Writes values (RGBA per pixel, up to W*H) and returns the stored 8-bit codes.
    std::vector<uint8_t> Run(const std::vector<float> &values) {
        std::vector<float> all(W * H * 4, 0.0f); std::memcpy(all.data(), values.data(), values.size() * 4);
        c->UpdateSubresource(buf.Get(), 0, nullptr, all.data(), 0, 0);
        D3D11_VIEWPORT vp{0, 0, float(W), float(H), 0, 1};
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); c->VSSetShader(vs.Get(), nullptr, 0); c->PSSetShader(ps.Get(), nullptr, 0);
        ID3D11ShaderResourceView *s = srv.Get(); c->PSSetShaderResources(0, 1, &s); ID3D11RenderTargetView *r = rtv.Get();
        c->OMSetRenderTargets(1, &r, nullptr); c->RSSetViewports(1, &vp); c->Draw(3, 0);
        c->CopyResource(staging.Get(), rt.Get());
        D3D11_MAPPED_SUBRESOURCE m{}; ck(c->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &m), "map");
        std::vector<uint8_t> out(W * H * 4);
        for (UINT y = 0; y < H; y++) std::memcpy(&out[y * W * 4], (const uint8_t *)m.pData + y * m.RowPitch, W * 4);
        c->Unmap(staging.Get(), 0);
        return out;
    }
};

static double SRGBToLinear(double s) { return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4); }

int wmain(int argc, wchar_t **argv) {
    try {
        if (argc != 2) throw std::runtime_error("Expected the output path");
        Gpu g;
        // lo[ch][k]: a float stored as code <= k; hi[ch][k]: a float stored as code >= k+1 (ch 0..2 sRGB, 3 alpha).
        std::vector<uint32_t> lo[4], hi[4];
        for (int ch = 0; ch < 4; ch++) {
            lo[ch].resize(255); hi[ch].resize(255);
            for (int k = 0; k < 255; k++) {
                const double a = ch < 3 ? SRGBToLinear(k / 255.0) : k / 255.0, b = ch < 3 ? SRGBToLinear((k + 1) / 255.0) : (k + 1) / 255.0;
                lo[ch][k] = Bits(float(a)); hi[ch][k] = Bits(float(b));
            }
        }
        // Check the starting brackets.
        {
            std::vector<float> v(255 * 2 * 4);
            for (int k = 0; k < 255; k++) for (int ch = 0; ch < 4; ch++) { v[k * 4 + ch] = Float(lo[ch][k]); v[(255 + k) * 4 + ch] = Float(hi[ch][k]); }
            auto o = g.Run(v);
            for (int k = 0; k < 255; k++) for (int ch = 0; ch < 4; ch++)
                if (o[k * 4 + ch] > k || o[(255 + k) * 4 + ch] < k + 1) throw std::runtime_error("bracket does not hold");
        }
        for (int it = 0; it < 40; it++) {
            std::vector<float> v(255 * 4); bool open = false;
            for (int k = 0; k < 255; k++) for (int ch = 0; ch < 4; ch++) {
                const uint32_t mid = lo[ch][k] + (hi[ch][k] - lo[ch][k]) / 2; v[k * 4 + ch] = Float(mid); open = open || hi[ch][k] - lo[ch][k] > 1;
            }
            if (!open) break;
            auto o = g.Run(v);
            for (int k = 0; k < 255; k++) for (int ch = 0; ch < 4; ch++) {
                if (hi[ch][k] - lo[ch][k] <= 1) continue;
                const uint32_t mid = lo[ch][k] + (hi[ch][k] - lo[ch][k]) / 2;
                if (o[k * 4 + ch] >= k + 1) hi[ch][k] = mid; else lo[ch][k] = mid;
            }
        }
        FILE *f = _wfopen(argv[1], L"w"); if (!f) throw std::runtime_error("output");
        ComPtr<IDXGIDevice> gd; ck(g.d.As(&gd), "dxgi"); ComPtr<IDXGIAdapter> ad; ck(gd->GetAdapter(&ad), "adapter"); DXGI_ADAPTER_DESC desc{}; ck(ad->GetDesc(&desc), "desc");
        std::fprintf(f, "# adapter vendor %u device %u driver-independent probe; k threshold_bits(r g b a) threshold(r g b a): smallest float stored as k+1\n", desc.VendorId, desc.DeviceId);
        int rgbDiffer = 0;
        for (int k = 0; k < 255; k++) {
            if (hi[0][k] != hi[1][k] || hi[0][k] != hi[2][k]) rgbDiffer++;
            std::fprintf(f, "%d %08x %08x %08x %08x %.9e %.9e %.9e %.9e\n", k, hi[0][k], hi[1][k], hi[2][k], hi[3][k], Float(hi[0][k]), Float(hi[1][k]), Float(hi[2][k]), Float(hi[3][k]));
        }
        // Check: random floats in [0, 1] (uniform and squared, so dark values are covered) against the thresholds.
        std::mt19937 rng(12345); std::uniform_real_distribution<float> u(0.0f, 1.0f);
        long long checked = 0, wrong = 0;
        for (int pass = 0; pass < 4; pass++) {
            std::vector<float> v(Gpu::W * Gpu::H * 4);
            for (auto &x : v) { float r = u(rng); x = pass % 2 ? r * r : r; }
            auto o = g.Run(v);
            for (size_t i = 0; i < v.size(); i++) {
                const int ch = int(i % 4);
                const int code = int(std::upper_bound(hi[ch].begin(), hi[ch].end(), Bits(v[i])) - hi[ch].begin());
                checked++; if (code != o[i]) wrong++;
            }
        }
        std::fprintf(f, "# rgb thresholds differ between channels at %d boundaries; random check %lld values, %lld mispredicted\n", rgbDiffer, checked, wrong);
        // Decode: the float a shader reads (Load through an R8G8B8A8_UNORM_SRGB view) for every code; "d k r a" lines.
        {
            static const char *cs = "Texture2D<float4> t : register(t0); RWStructuredBuffer<float4> o : register(u0);\n"
                                    "[numthreads(256,1,1)] void CS(uint i : SV_DispatchThreadID) { o[i] = t.Load(int3(i, 0, 0)); }";
            ComPtr<ID3DBlob> blob, err; ck(D3DCompile(cs, std::strlen(cs), "decode", nullptr, nullptr, "CS", "cs_5_0", 0, 0, &blob, &err), "cs compile");
            ComPtr<ID3D11ComputeShader> shader; ck(g.d->CreateComputeShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &shader), "cs");
            std::vector<uint8_t> codes(256 * 4); for (int k = 0; k < 256; k++) for (int ch = 0; ch < 4; ch++) codes[k * 4 + ch] = uint8_t(k);
            D3D11_TEXTURE2D_DESC td{}; td.Width = 256; td.Height = 1; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
            td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA init{codes.data(), 256 * 4, 0}; ComPtr<ID3D11Texture2D> tex; ck(g.d->CreateTexture2D(&td, &init, &tex), "tex");
            ComPtr<ID3D11ShaderResourceView> view; ck(g.d->CreateShaderResourceView(tex.Get(), nullptr, &view), "view");
            D3D11_BUFFER_DESC bd{}; bd.ByteWidth = 256 * 16; bd.Usage = D3D11_USAGE_DEFAULT; bd.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
            bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED; bd.StructureByteStride = 16; ComPtr<ID3D11Buffer> ob, rb; ck(g.d->CreateBuffer(&bd, nullptr, &ob), "ob");
            ComPtr<ID3D11UnorderedAccessView> uav; ck(g.d->CreateUnorderedAccessView(ob.Get(), nullptr, &uav), "uav");
            bd.Usage = D3D11_USAGE_STAGING; bd.BindFlags = 0; bd.MiscFlags = 0; bd.StructureByteStride = 0; bd.CPUAccessFlags = D3D11_CPU_ACCESS_READ; ck(g.d->CreateBuffer(&bd, nullptr, &rb), "rb");
            g.c->ClearState(); g.c->CSSetShader(shader.Get(), nullptr, 0); ID3D11ShaderResourceView *sv = view.Get(); g.c->CSSetShaderResources(0, 1, &sv);
            ID3D11UnorderedAccessView *u = uav.Get(); g.c->CSSetUnorderedAccessViews(0, 1, &u, nullptr); g.c->Dispatch(1, 1, 1); g.c->CopyResource(rb.Get(), ob.Get());
            D3D11_MAPPED_SUBRESOURCE m{}; ck(g.c->Map(rb.Get(), 0, D3D11_MAP_READ, 0, &m), "map decode"); const float *fl = (const float *)m.pData;
            int exactRgb = 0, exactAlpha = 0;
            for (int k = 0; k < 256; k++) {
                const float r = fl[k * 4], a = fl[k * 4 + 3];
                exactRgb += Bits(r) == Bits(float(SRGBToLinear(k / 255.0))); exactAlpha += Bits(a) == Bits(float(k / 255.0));
                std::fprintf(f, "d %d %08x %08x %.9e %.9e\n", k, Bits(r), Bits(a), r, a);
            }
            g.c->Unmap(rb.Get(), 0);
            std::fprintf(f, "# decode equals float32 of the exact curve for %d/256 colour codes and float(k/255) for %d/256 alpha codes\n", exactRgb, exactAlpha);
            std::printf("decode exact: colour %d/256, alpha %d/256\n", exactRgb, exactAlpha);
        }
        std::fclose(f);
        std::printf("rgb channel differences %d; random check %lld values, %lld mispredicted\n", rgbDiffer, checked, wrong);
        return wrong == 0 ? 0 : 2;
    } catch (const std::exception &e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
}
