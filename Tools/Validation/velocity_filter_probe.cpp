// Windowless D3D11 probe (no demo, no scene): what the linear sampler returns from an R16G16_FLOAT texture, the format
// and sampler (MIN_MAG_LINEAR_MIP_POINT, clamp) of SMAA's velocity reads. The texture holds random float16 values of
// velocity-like magnitudes; the coordinates are random float32 values. Writes the texture, the coordinates and the
// results for an offline model fit.
// usage: velocity_filter_probe.exe <width> <height> <samples> <seed> <output prefix> [<texture.bin> <coords.bin>]
// With the two optional files (the formats of the outputs below) the texture and the coordinates are read instead of
// drawn at random; samples is then the number of coordinates in the file.
// output: <prefix>_tex.bin (height x width x 2 uint16), <prefix>_coord.bin (samples x 2 float32),
//         <prefix>_out.bin (samples x 2 float32)
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
using Microsoft::WRL::ComPtr;
static void ck(HRESULT h, const char *what) { if (FAILED(h)) throw std::runtime_error(what); }

static const char *kCS =
    "Texture2D<float2> tex : register(t0); StructuredBuffer<float2> coords : register(t1);\n"
    "RWStructuredBuffer<float2> result : register(u0); SamplerState linearSampler : register(s0);\n"
    "[numthreads(64, 1, 1)] void main(uint3 id : SV_DispatchThreadID) {\n"
    "    result[id.x] = tex.SampleLevel(linearSampler, coords[id.x], 0); }\n";

template <class T> static void writeFile(const std::string &path, const std::vector<T> &v) {
    std::ofstream f(path, std::ios::binary); if (!f) throw std::runtime_error("output");
    f.write((const char *)v.data(), v.size() * sizeof(T));
}

int main(int argc, char **argv) {
    try {
        if (argc != 6 && argc != 8) throw std::runtime_error("usage: <width> <height> <samples> <seed> <output prefix> [<texture> <coords>]");
        const UINT w = (UINT)atoi(argv[1]), h = (UINT)atoi(argv[2]), n = (UINT)atoi(argv[3]) / 64 * 64;
        std::mt19937 rng((unsigned)atoi(argv[4]));
        std::vector<uint16_t> texels(w * h * 2);
        for (auto &t : texels) {   // sign, exponent 0..14 (subnormals to about 0.5), random mantissa
            const uint16_t e = (uint16_t)(rng() % 15), m = (uint16_t)(rng() & 0x3ff), s = (uint16_t)(rng() & 1);
            t = (uint16_t)((s << 15) | (e << 10) | m);
        }
        std::vector<float> coords(n * 2);
        std::uniform_real_distribution<float> du(0.0f, 1.0f);
        for (auto &c : coords) c = du(rng);
        if (argc == 8) {
            std::ifstream ft(argv[6], std::ios::binary), fc(argv[7], std::ios::binary);
            if (!ft.read((char *)texels.data(), texels.size() * 2) || !fc.read((char *)coords.data(), coords.size() * 4))
                throw std::runtime_error("input files too short");
        }
        ComPtr<ID3D11Device> d; ComPtr<ID3D11DeviceContext> c; D3D_FEATURE_LEVEL fl;
        ck(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &fl, &c), "device");
        D3D11_TEXTURE2D_DESC td{}; td.Width = w; td.Height = h; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R16G16_FLOAT;
        td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{}; sd.pSysMem = texels.data(); sd.SysMemPitch = w * 4;
        ComPtr<ID3D11Texture2D> tex; ck(d->CreateTexture2D(&td, &sd, &tex), "texture");
        ComPtr<ID3D11ShaderResourceView> texSRV; ck(d->CreateShaderResourceView(tex.Get(), nullptr, &texSRV), "texture srv");
        D3D11_BUFFER_DESC bd{}; bd.ByteWidth = n * 8; bd.Usage = D3D11_USAGE_IMMUTABLE; bd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED; bd.StructureByteStride = 8;
        D3D11_SUBRESOURCE_DATA cd{}; cd.pSysMem = coords.data();
        ComPtr<ID3D11Buffer> coordBuffer; ck(d->CreateBuffer(&bd, &cd, &coordBuffer), "coords");
        ComPtr<ID3D11ShaderResourceView> coordSRV; ck(d->CreateShaderResourceView(coordBuffer.Get(), nullptr, &coordSRV), "coord srv");
        bd.Usage = D3D11_USAGE_DEFAULT; bd.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
        ComPtr<ID3D11Buffer> out, staging; ck(d->CreateBuffer(&bd, nullptr, &out), "out");
        ComPtr<ID3D11UnorderedAccessView> uav; ck(d->CreateUnorderedAccessView(out.Get(), nullptr, &uav), "uav");
        bd.Usage = D3D11_USAGE_STAGING; bd.BindFlags = 0; bd.MiscFlags = 0; bd.StructureByteStride = 0; bd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ck(d->CreateBuffer(&bd, nullptr, &staging), "staging");
        D3D11_SAMPLER_DESC ss{}; ss.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        ss.AddressU = ss.AddressV = ss.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; ss.MaxLOD = D3D11_FLOAT32_MAX;
        ComPtr<ID3D11SamplerState> sampler; ck(d->CreateSamplerState(&ss, &sampler), "sampler");
        ComPtr<ID3DBlob> code, errors;
        if (FAILED(D3DCompile(kCS, strlen(kCS), nullptr, nullptr, nullptr, "main", "cs_5_0", 0, 0, &code, &errors)))
            throw std::runtime_error(errors ? (const char *)errors->GetBufferPointer() : "compile");
        ComPtr<ID3D11ComputeShader> cs; ck(d->CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &cs), "cs");
        ID3D11ShaderResourceView *views[] = { texSRV.Get(), coordSRV.Get() }; ID3D11UnorderedAccessView *u = uav.Get(); ID3D11SamplerState *s = sampler.Get();
        c->CSSetShader(cs.Get(), nullptr, 0); c->CSSetShaderResources(0, 2, views); c->CSSetSamplers(0, 1, &s); c->CSSetUnorderedAccessViews(0, 1, &u, nullptr);
        c->Dispatch(n / 64, 1, 1);
        c->CopyResource(staging.Get(), out.Get());
        D3D11_MAPPED_SUBRESOURCE m{}; ck(c->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &m), "map");
        std::vector<float> result((const float *)m.pData, (const float *)m.pData + n * 2); c->Unmap(staging.Get(), 0);
        const std::string prefix = argv[5];
        writeFile(prefix + "_tex.bin", texels); writeFile(prefix + "_coord.bin", coords); writeFile(prefix + "_out.bin", result);
        std::printf("Sampled %u coordinates of a %ux%u R16G16_FLOAT texture\n", n, w, h);
        return 0;
    } catch (const std::exception &e) { std::fprintf(stderr, "FAIL: %s\n", e.what()); return 1; }
}
