#include "D3D11Engine.h"

#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <list>

#include "ligt_shader_sources.h"
#if defined(LIGT_HAVE_PRECOMPILED_SHADERS)
#include "cs_blur.h"
#include "cs_icon.h"
#include "cs_wall.h"
#endif

using Microsoft::WRL::ComPtr;

namespace ligt::gpu {

namespace {

std::string hrText(HRESULT hr)
{
    char buf[512] = {};
    char code[32];
    std::snprintf(code, sizeof code, "0x%08lX", static_cast<unsigned long>(hr));
    const DWORD n = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, DWORD(hr), 0, buf,
                                   DWORD(sizeof buf), nullptr);
    std::string text(buf, n);
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' '))
        text.pop_back();
    return text.empty() ? std::string("HRESULT ") + code : text + " (" + code + ")";
}

bool fail(std::string *error, const std::string &what, HRESULT hr = S_OK)
{
    if (error)
        *error = hr == S_OK ? what : what + " : " + hrText(hr);
    return false;
}

std::string baseName(const char *path)
{
    std::string s(path);
    const size_t slash = s.find_last_of("/\\");
    return slash == std::string::npos ? s : s.substr(slash + 1);
}

const EmbeddedShaderFile *findEmbedded(const std::string &name)
{
    for (size_t i = 0; i < kLigtShaderFileCount; ++i)
        if (baseName(kLigtShaderFiles[i].name) == name)
            return &kLigtShaderFiles[i];
    return nullptr;
}

// Les sources HLSL sont embarquées : #include résolus en mémoire.
class EmbeddedInclude final : public ID3DInclude {
public:
    HRESULT STDMETHODCALLTYPE Open(D3D_INCLUDE_TYPE, LPCSTR fileName, LPCVOID, LPCVOID *data, UINT *bytes) override
    {
        const EmbeddedShaderFile *f = findEmbedded(baseName(fileName));
        if (!f)
            return E_FAIL;
        *data = f->data;
        *bytes = UINT(f->size);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Close(LPCVOID) override { return S_OK; }
};

using CompileFn = HRESULT(WINAPI *)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *, LPCSTR, LPCSTR, UINT,
                                    UINT, ID3DBlob **, ID3DBlob **);

std::uint64_t fnv1a(const void *data, size_t size, std::uint64_t h = 1469598103934665603ULL)
{
    const auto *p = static_cast<const unsigned char *>(data);
    for (size_t i = 0; i < size; ++i) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

std::filesystem::path shaderCacheDir()
{
    wchar_t buf[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return {};
    return std::filesystem::path(buf) / L"LIGT" / L"ShaderCache";
}

enum class Kind { Glyph, Float, Rgba, Out, Staging };

struct PooledTexture {
    Kind kind;
    UINT w = 0, h = 0;
    bool busy = false;
    ComPtr<ID3D11Texture2D> tex;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11UnorderedAccessView> uav;
};

} // namespace

struct D3D11Engine::Impl {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<ID3D11ComputeShader> csIcon, csBlur, csWall;
    ComPtr<ID3D11Buffer> cbIcon, cbBlur, cbWall;
    ComPtr<ID3D11SamplerState> linearClamp;
    ComPtr<ID3D11Texture2D> dummyTex;
    ComPtr<ID3D11ShaderResourceView> dummySrv;
    AdapterInfo info;
    HMODULE compilerDll = nullptr;
    CompileFn compile = nullptr;
    std::list<PooledTexture> pool; // adresses stables pendant un lot

    ~Impl()
    {
        if (ctx)
            ctx->ClearState();
        if (compilerDll)
            FreeLibrary(compilerDll);
    }

    bool createDevice(AdapterPreference pref, std::string *error)
    {
        static const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
        UINT flags = D3D11_CREATE_DEVICE_SINGLETHREADED;
#if !defined(NDEBUG)
        flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
        auto create = [&](IDXGIAdapter *adapter, D3D_DRIVER_TYPE type, UINT f) {
            D3D_FEATURE_LEVEL got{};
            HRESULT hr = D3D11CreateDevice(adapter, type, nullptr, f, levels, 2, D3D11_SDK_VERSION, &device, &got, &ctx);
            if (hr == E_INVALIDARG) // environnement sans niveau 11_1
                hr = D3D11CreateDevice(adapter, type, nullptr, f, levels + 1, 1, D3D11_SDK_VERSION, &device, &got, &ctx);
            if (FAILED(hr) && (f & D3D11_CREATE_DEVICE_DEBUG)) // couches de débogage absentes
                return create_no_debug(adapter, type, f & ~UINT(D3D11_CREATE_DEVICE_DEBUG));
            if (SUCCEEDED(hr))
                info.featureLevel = unsigned(got);
            return hr;
        };
        HRESULT hr = E_FAIL;
        if (pref != AdapterPreference::Warp) {
            ComPtr<IDXGIFactory1> factory;
            if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
                ComPtr<IDXGIAdapter1> adapter;
                ComPtr<IDXGIFactory6> f6;
                if (SUCCEEDED(factory.As(&f6)))
                    f6->EnumAdapterByGpuPreference(0,
                                                   pref == AdapterPreference::MinimumPower ? DXGI_GPU_PREFERENCE_MINIMUM_POWER
                                                                                           : DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                                                   IID_PPV_ARGS(&adapter));
                if (!adapter)
                    factory->EnumAdapters1(0, &adapter);
                DXGI_ADAPTER_DESC1 desc{};
                if (adapter && SUCCEEDED(adapter->GetDesc1(&desc)) && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
                    hr = create(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, flags);
                    if (SUCCEEDED(hr)) {
                        info.description = desc.Description;
                        info.dedicatedVideoMemory = desc.DedicatedVideoMemory;
                        info.vendorId = desc.VendorId;
                        info.warp = false;
                    }
                }
            }
        }
        if (FAILED(hr)) {
            hr = create(nullptr, D3D_DRIVER_TYPE_WARP, flags);
            if (FAILED(hr))
                return fail(error, "Création du périphérique Direct3D 11 (matériel et WARP) impossible", hr);
            info.description = L"Microsoft WARP (Direct3D 11 logiciel)";
            info.warp = true;
        }
        return true;
    }

    HRESULT create_no_debug(IDXGIAdapter *adapter, D3D_DRIVER_TYPE type, UINT f)
    {
        static const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
        D3D_FEATURE_LEVEL got{};
        HRESULT hr = D3D11CreateDevice(adapter, type, nullptr, f, levels, 2, D3D11_SDK_VERSION, &device, &got, &ctx);
        if (hr == E_INVALIDARG)
            hr = D3D11CreateDevice(adapter, type, nullptr, f, levels + 1, 1, D3D11_SDK_VERSION, &device, &got, &ctx);
        if (SUCCEEDED(hr))
            info.featureLevel = unsigned(got);
        return hr;
    }

    // Bytecode : précompilé par fxc (construction) ou compilé une fois par
    // d3dcompiler_47.dll (fourni par Windows 10/11) puis mis en cache disque.
    bool shaderBytecode(const char *file, const char *entry, std::vector<char> *out, std::string *error)
    {
        const EmbeddedShaderFile *src = findEmbedded(file);
        if (!src)
            return fail(error, std::string("Source de shader absente : ") + file);
        std::uint64_t key = fnv1a(entry, std::strlen(entry));
        for (size_t i = 0; i < kLigtShaderFileCount; ++i)
            key = fnv1a(kLigtShaderFiles[i].data, kLigtShaderFiles[i].size, key);
        const std::filesystem::path dir = shaderCacheDir();
        char name[96];
        std::snprintf(name, sizeof name, "%s-%016llx.cso", entry, static_cast<unsigned long long>(key));
        std::error_code ec;
        if (!dir.empty()) {
            std::ifstream in(dir / name, std::ios::binary);
            if (in) {
                out->assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
                if (!out->empty())
                    return true;
            }
        }
        if (!compile) {
            compilerDll = LoadLibraryW(L"d3dcompiler_47.dll");
            if (compilerDll)
                compile = reinterpret_cast<CompileFn>(reinterpret_cast<void *>(GetProcAddress(compilerDll, "D3DCompile")));
            if (!compile)
                return fail(error, "d3dcompiler_47.dll introuvable (Windows 10/11 requis)");
        }
        EmbeddedInclude include;
        ComPtr<ID3DBlob> code, messages;
        const HRESULT hr = compile(src->data, src->size, file, nullptr, &include, entry, "cs_5_0",
                                   D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &messages);
        if (FAILED(hr)) {
            std::string m = messages ? std::string(static_cast<const char *>(messages->GetBufferPointer()), messages->GetBufferSize()) : "";
            return fail(error, std::string("Compilation HLSL de ") + entry + " impossible : " + m, hr);
        }
        out->assign(static_cast<const char *>(code->GetBufferPointer()),
                    static_cast<const char *>(code->GetBufferPointer()) + code->GetBufferSize());
        if (!dir.empty()) {
            std::filesystem::create_directories(dir, ec);
            std::ofstream o(dir / name, std::ios::binary | std::ios::trunc);
            if (o)
                o.write(out->data(), std::streamsize(out->size()));
        }
        return true;
    }

    bool createShader(const char *file, const char *entry, const void *pre, size_t preSize, ComPtr<ID3D11ComputeShader> *cs,
                      std::string *error)
    {
        std::vector<char> code;
        if (pre && preSize) {
            code.assign(static_cast<const char *>(pre), static_cast<const char *>(pre) + preSize);
        } else if (!shaderBytecode(file, entry, &code, error)) {
            return false;
        }
        const HRESULT hr = device->CreateComputeShader(code.data(), code.size(), nullptr, cs->GetAddressOf());
        return SUCCEEDED(hr) || fail(error, std::string("CreateComputeShader ") + entry, hr);
    }

    bool createConstantBuffer(UINT size, ComPtr<ID3D11Buffer> *buf, std::string *error)
    {
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = size;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        const HRESULT hr = device->CreateBuffer(&desc, nullptr, buf->GetAddressOf());
        return SUCCEEDED(hr) || fail(error, "CreateBuffer (constantes)", hr);
    }

    bool createResources(std::string *error)
    {
#if defined(LIGT_HAVE_PRECOMPILED_SHADERS)
        info.precompiledShaders = true;
        if (!createShader("cs_icon.hlsl", "CSIcon", g_cs_icon, sizeof g_cs_icon, &csIcon, error)
            || !createShader("cs_blur.hlsl", "CSBlur", g_cs_blur, sizeof g_cs_blur, &csBlur, error)
            || !createShader("cs_wall.hlsl", "CSWall", g_cs_wall, sizeof g_cs_wall, &csWall, error))
            return false;
#else
        if (!createShader("cs_icon.hlsl", "CSIcon", nullptr, 0, &csIcon, error)
            || !createShader("cs_blur.hlsl", "CSBlur", nullptr, 0, &csBlur, error)
            || !createShader("cs_wall.hlsl", "CSWall", nullptr, 0, &csWall, error))
            return false;
#endif
        if (!createConstantBuffer(sizeof(fx::IconParams), &cbIcon, error) || !createConstantBuffer(sizeof(fx::BlurParams), &cbBlur, error)
            || !createConstantBuffer(sizeof(fx::WallParams), &cbWall, error))
            return false;
        D3D11_SAMPLER_DESC s{};
        s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        s.MaxLOD = D3D11_FLOAT32_MAX;
        s.ComparisonFunc = D3D11_COMPARISON_NEVER;
        HRESULT hr = device->CreateSamplerState(&s, &linearClamp);
        if (FAILED(hr))
            return fail(error, "CreateSamplerState", hr);
        const UINT32 black = 0xff000000u;
        D3D11_TEXTURE2D_DESC td{};
        td.Width = td.Height = 1;
        td.MipLevels = td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_IMMUTABLE;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA init{&black, 4, 4};
        hr = device->CreateTexture2D(&td, &init, &dummyTex);
        if (SUCCEEDED(hr))
            hr = device->CreateShaderResourceView(dummyTex.Get(), nullptr, &dummySrv);
        return SUCCEEDED(hr) || fail(error, "Texture neutre", hr);
    }

    // ---- textures réutilisées d'un rendu à l'autre (pas d'allocation en régime stable) ----
    PooledTexture *acquire(Kind kind, UINT w, UINT h, std::string *error)
    {
        for (PooledTexture &t : pool)
            if (!t.busy && t.kind == kind && t.w == w && t.h == h) {
                t.busy = true;
                return &t;
            }
        if (pool.size() > 96) // borne mémoire : on oublie les textures libres
            pool.remove_if([](const PooledTexture &t) { return !t.busy; });
        PooledTexture t;
        t.kind = kind;
        t.w = w;
        t.h = h;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = w;
        desc.Height = h;
        desc.MipLevels = desc.ArraySize = 1;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        switch (kind) {
        case Kind::Glyph:
            desc.Format = DXGI_FORMAT_R8_UNORM;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            break;
        case Kind::Float:
            desc.Format = DXGI_FORMAT_R32_FLOAT;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
            break;
        case Kind::Rgba:
            desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            break;
        case Kind::Out:
            desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
            break;
        case Kind::Staging:
            desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.Usage = D3D11_USAGE_STAGING;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            break;
        }
        HRESULT hr = device->CreateTexture2D(&desc, nullptr, &t.tex);
        if (SUCCEEDED(hr) && (desc.BindFlags & D3D11_BIND_SHADER_RESOURCE))
            hr = device->CreateShaderResourceView(t.tex.Get(), nullptr, &t.srv);
        if (SUCCEEDED(hr) && (desc.BindFlags & D3D11_BIND_UNORDERED_ACCESS))
            hr = device->CreateUnorderedAccessView(t.tex.Get(), nullptr, &t.uav);
        if (FAILED(hr)) {
            fail(error, "Allocation d'une texture GPU", hr);
            return nullptr;
        }
        t.busy = true;
        pool.push_back(std::move(t));
        return &pool.back();
    }

    void releaseAll()
    {
        for (PooledTexture &t : pool)
            t.busy = false;
    }

    void unbind()
    {
        ID3D11ShaderResourceView *srv[3] = {};
        ID3D11UnorderedAccessView *uav[1] = {};
        ctx->CSSetShaderResources(0, 3, srv);
        ctx->CSSetUnorderedAccessViews(0, 1, uav, nullptr);
    }

    void dispatch(ID3D11ComputeShader *cs, ID3D11Buffer *cb, ID3D11ShaderResourceView *const *srvs, UINT nsrv,
                  ID3D11UnorderedAccessView *uav, UINT gx, UINT gy)
    {
        ctx->CSSetShader(cs, nullptr, 0);
        ctx->CSSetConstantBuffers(0, 1, &cb);
        ctx->CSSetShaderResources(0, nsrv, srvs);
        ID3D11SamplerState *s = linearClamp.Get();
        ctx->CSSetSamplers(0, 1, &s);
        ctx->CSSetUnorderedAccessViews(0, 1, &uav, nullptr);
        ctx->Dispatch(gx, gy, 1);
        unbind();
    }

    bool readback(ID3D11Texture2D *staging, UINT w, UINT h, std::uint8_t *out, int stride, std::string *error)
    {
        D3D11_MAPPED_SUBRESOURCE m{};
        const HRESULT hr = ctx->Map(staging, 0, D3D11_MAP_READ, 0, &m);
        if (FAILED(hr)) {
            const HRESULT reason = device->GetDeviceRemovedReason();
            return fail(error, "Relecture GPU impossible", FAILED(reason) ? reason : hr);
        }
        for (UINT y = 0; y < h; ++y)
            std::memcpy(out + size_t(y) * size_t(stride), static_cast<const std::uint8_t *>(m.pData) + size_t(y) * m.RowPitch, size_t(w) * 4);
        ctx->Unmap(staging, 0);
        return true;
    }
};

D3D11Engine::D3D11Engine() : d(std::make_unique<Impl>()) {}
D3D11Engine::~D3D11Engine() = default;

bool D3D11Engine::initialize(AdapterPreference preference, std::string *error)
{
    return d->createDevice(preference, error) && d->createResources(error);
}

const AdapterInfo &D3D11Engine::adapter() const { return d->info; }

bool D3D11Engine::renderIcons(std::vector<IconTask> &tasks, std::string *error)
{
    struct Pending {
        size_t task;
        PooledTexture *staging;
    };
    std::vector<Pending> pending;
    pending.reserve(tasks.size());
    for (size_t i = 0; i < tasks.size(); ++i) {
        IconTask &t = tasks[i];
        const UINT s = UINT(std::max(1, t.size));
        if (!t.glyph.valid() || t.glyph.width != t.size || t.glyph.height != t.size || !t.output) {
            d->releaseAll();
            return fail(error, "Travail d'icône incomplet");
        }
        PooledTexture *glyph = d->acquire(Kind::Glyph, s, s, error);
        PooledTexture *tmp = d->acquire(Kind::Float, s, s, error);
        PooledTexture *soft = d->acquire(Kind::Float, s, s, error);
        PooledTexture *out = d->acquire(Kind::Out, s, s, error);
        PooledTexture *staging = d->acquire(Kind::Staging, s, s, error);
        if (!glyph || !tmp || !soft || !out || !staging) {
            d->releaseAll();
            return false;
        }
        d->ctx->UpdateSubresource(glyph->tex.Get(), 0, nullptr, t.glyph.data, UINT(t.glyph.stride), 0);

        // Flou séparable du masque (mêmes poids que le CPU).
        const float sigma = std::max(t.glyphSoftSigma, 0.01f);
        fx::BlurParams bp{};
        bp.b0 = fx::float4(sigma, float(std::max(1, int(std::ceil(3.0f * sigma)))), 1.0f, 0.0f);
        bp.b1 = fx::float4(float(s), float(s), 0.0f, 0.0f);
        const UINT bg = (s + 15) / 16;
        d->ctx->UpdateSubresource(d->cbBlur.Get(), 0, nullptr, &bp, 0, 0);
        ID3D11ShaderResourceView *in1 = glyph->srv.Get();
        d->dispatch(d->csBlur.Get(), d->cbBlur.Get(), &in1, 1, tmp->uav.Get(), bg, bg);
        bp.b0.z = 0.0f;
        d->ctx->UpdateSubresource(d->cbBlur.Get(), 0, nullptr, &bp, 0, 0);
        ID3D11ShaderResourceView *in2 = tmp->srv.Get();
        d->dispatch(d->csBlur.Get(), d->cbBlur.Get(), &in2, 1, soft->uav.Get(), bg, bg);

        ID3D11ShaderResourceView *backdrop = d->dummySrv.Get();
        if (t.backdrop.valid()) {
            PooledTexture *b = d->acquire(Kind::Rgba, UINT(t.backdrop.width), UINT(t.backdrop.height), error);
            if (!b) {
                d->releaseAll();
                return false;
            }
            d->ctx->UpdateSubresource(b->tex.Get(), 0, nullptr, t.backdrop.data, UINT(t.backdrop.stride), 0);
            backdrop = b->srv.Get();
        }
        fx::IconParams u = t.params;
        u.out0.x = 1.0f; // BGRA : QImage::Format_ARGB32_Premultiplied
        d->ctx->UpdateSubresource(d->cbIcon.Get(), 0, nullptr, &u, 0, 0);
        ID3D11ShaderResourceView *srvs[3] = {glyph->srv.Get(), soft->srv.Get(), backdrop};
        const UINT ig = (s + 7) / 8;
        d->dispatch(d->csIcon.Get(), d->cbIcon.Get(), srvs, 3, out->uav.Get(), ig, ig);
        d->ctx->CopyResource(staging->tex.Get(), out->tex.Get());
        pending.push_back({i, staging});
    }
    // Toutes les icônes sont soumises : une seule attente GPU pour le lot.
    bool ok = true;
    for (const Pending &p : pending) {
        IconTask &t = tasks[p.task];
        if (!d->readback(p.staging->tex.Get(), UINT(t.size), UINT(t.size), t.output, t.outputStride, error)) {
            ok = false;
            break;
        }
    }
    d->releaseAll();
    return ok;
}

bool D3D11Engine::renderWallpaper(const fx::WallParams &params, const ImageView *source, int width, int height,
                                  std::uint8_t *output, int outputStride, std::string *error)
{
    if (width <= 0 || height <= 0 || !output)
        return fail(error, "Fond : dimensions invalides");
    fx::WallParams w = params;
    w.out0.x = 1.0f; // BGRA : QImage::Format_RGB32
    ComPtr<ID3D11Texture2D> srcTex;
    ComPtr<ID3D11ShaderResourceView> srcSrv;
    if (source && source->valid()) {
        // Texture sRGB avec chaîne de mips : réduction filtrée en lumière linéaire.
        D3D11_TEXTURE2D_DESC td{};
        td.Width = UINT(source->width);
        td.Height = UINT(source->height);
        td.MipLevels = 0;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        HRESULT hr = d->device->CreateTexture2D(&td, nullptr, &srcTex);
        if (SUCCEEDED(hr))
            hr = d->device->CreateShaderResourceView(srcTex.Get(), nullptr, &srcSrv);
        if (FAILED(hr))
            return fail(error, "Texture du fond", hr);
        d->ctx->UpdateSubresource(srcTex.Get(), 0, nullptr, source->data, UINT(source->stride), 0);
        d->ctx->GenerateMips(srcSrv.Get());
        w.source.x = std::max(0.0f, std::log2(std::max(float(source->width) / float(width), float(source->height) / float(height))));
    }
    PooledTexture *out = d->acquire(Kind::Out, UINT(width), UINT(height), error);
    PooledTexture *staging = d->acquire(Kind::Staging, UINT(width), UINT(height), error);
    if (!out || !staging) {
        d->releaseAll();
        return false;
    }
    d->ctx->UpdateSubresource(d->cbWall.Get(), 0, nullptr, &w, 0, 0);
    ID3D11ShaderResourceView *srv = srcSrv ? srcSrv.Get() : d->dummySrv.Get();
    d->dispatch(d->csWall.Get(), d->cbWall.Get(), &srv, 1, out->uav.Get(), UINT((width + 7) / 8), UINT((height + 7) / 8));
    d->ctx->CopyResource(staging->tex.Get(), out->tex.Get());
    const bool ok = d->readback(staging->tex.Get(), UINT(width), UINT(height), output, outputStride, error);
    d->releaseAll();
    return ok;
}

} // namespace ligt::gpu
