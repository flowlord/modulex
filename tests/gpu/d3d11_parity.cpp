// d3d11_parity.cpp — test de parité Windows (sans Qt) : le même shader est
// exécuté par Direct3D 11 (GPU ou WARP) et par le C++ de référence, puis les
// images sont comparées. Utilisé par la CI Windows (WARP) et sous Wine.
#include "D3D11Engine.h"
#include "fx_params.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace ligt::fx {
#include "fx_common.hlsli"

struct Img1 {
    int w = 0, h = 0;
    std::vector<float> px;
    float at(int x, int y) const { return px[size_t(y * w + x)]; }
    float sample(float2 p) const
    {
        float x = clamp(p.x - 0.5f, 0.0f, float(w - 1)), y = clamp(p.y - 0.5f, 0.0f, float(h - 1));
        int x0 = int(x), y0 = int(y), x1 = x0 + 1 < w ? x0 + 1 : x0, y1 = y0 + 1 < h ? y0 + 1 : y0;
        float tx = x - float(x0), ty = y - float(y0);
        float a = at(x0, y0) + (at(x1, y0) - at(x0, y0)) * tx, b = at(x0, y1) + (at(x1, y1) - at(x0, y1)) * tx;
        return a + (b - a) * ty;
    }
};

struct IconRef {
    IconParams U{};
    const Img1 *glyphImg = nullptr, *softImg = nullptr;
    float GlyphSharp(float2 p) { return glyphImg->sample(p); }
    float GlyphSoft(float2 p) { return softImg->sample(p); }
    float4 Backdrop(float2) { return float4(0.2f, 0.3f, 0.5f, 1.0f); }
#include "fx_icon.hlsli"
};
struct WallRef {
    WallParams W{};
    float3 WallSource(float2) { return float3(0, 0, 0); }
#include "fx_wall.hlsli"
};
} // namespace ligt::fx

using namespace ligt;

static fx::Img1 blur(const fx::Img1 &src, float sigma)
{
    const int r = std::max(1, int(std::ceil(3.0f * sigma)));
    const float inv = -0.5f / (sigma * sigma);
    fx::Img1 tmp = src, out = src;
    float wsum = 0;
    std::vector<float> w(size_t(2 * r + 1));
    for (int k = -r; k <= r; ++k) wsum += (w[size_t(k + r)] = std::exp(float(k * k) * inv));
    for (int y = 0; y < src.h; ++y)
        for (int x = 0; x < src.w; ++x) {
            float a = 0;
            for (int k = -r; k <= r; ++k) a += src.at(std::clamp(x + k, 0, src.w - 1), y) * w[size_t(k + r)];
            tmp.px[size_t(y * src.w + x)] = a / wsum;
        }
    for (int y = 0; y < src.h; ++y)
        for (int x = 0; x < src.w; ++x) {
            float a = 0;
            for (int k = -r; k <= r; ++k) a += tmp.at(x, std::clamp(y + k, 0, src.h - 1)) * w[size_t(k + r)];
            out.px[size_t(y * src.w + x)] = a / wsum;
        }
    return out;
}

static unsigned char b8(float v) { return (unsigned char)(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); }

static int compare(const char *what, const std::vector<unsigned char> &a, const std::vector<unsigned char> &b, int tol)
{
    int maxd = 0;
    double sum = 0;
    size_t over = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        const int d = std::abs(int(a[i]) - int(b[i]));
        maxd = std::max(maxd, d);
        sum += d;
        if (d > tol) ++over;
    }
    std::printf("%s : max difference %d, mean %.4f, %zu values > %d\n", what, maxd, sum / double(a.size()), over, tol);
    return over * 1000 > a.size() ? 1 : 0; // au plus 0,1 % hors tolérance
}

int main(int argc, char **argv)
{
    const bool warp = argc > 1 && std::strcmp(argv[1], "--warp") == 0;
    gpu::D3D11Engine engine;
    std::string err;
    if (!engine.initialize(warp ? gpu::AdapterPreference::Warp : gpu::AdapterPreference::HighPerformance, &err)) {
        std::printf("Initialisation impossible : %s\n", err.c_str());
        return 2;
    }
    std::wprintf(L"Adapter: %ls (WARP %d, precompiled %d)\n", engine.adapter().description.c_str(), int(engine.adapter().warp),
                 int(engine.adapter().precompiledShaders));
    int failures = 0;
    // --- icônes : les cinq matières ---
    const int S = 96;
    fx::Img1 glyph;
    glyph.w = glyph.h = S;
    glyph.px.resize(size_t(S * S));
    std::vector<unsigned char> glyph8(size_t(S * S));
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x) {
            const float d = std::sqrt(float((x - 48) * (x - 48) + (y - 44) * (y - 44))) - 18.0f;
            const unsigned char v = b8(0.5f - d);
            glyph8[size_t(y * S + x)] = v;
            glyph.px[size_t(y * S + x)] = v / 255.0f;
        }
    // Les cinq matières, puis des filtres classiques (mode, niveaux, blocs).
    struct IconCase {
        int material;
        float filter, levels, block;
    };
    const IconCase cases[] = {{0, 0, 0, 0}, {1, 0, 0, 0}, {2, 0, 0, 0}, {3, 0, 0, 0}, {4, 0, 0, 0},
                              {2, 4, 0, 0}, {1, 9, 4, 0}, {0, 10, 0, 8}, {3, 11, 0, 0}, {4, 3, 0, 0}};
    for (const IconCase &ic : cases) {
        const int material = ic.material;
        fx::IconParams u{};
        u.canvas = {float(S), 1.0f / S, 1.0f, 7.0f};
        u.shape = {0.0f, 40.0f, 10.0f, 5.0f};
        u.geo = {48.0f, 48.0f, 7.0f, 0.0f};
        u.light = {-0.7071f, -0.7071f, 0.669f, 0.743f};
        u.material = {float(material), 1.0f, material == 2 || material == 3 ? 1.0f : 0.0f, 0.0f};
        u.colA = {0.2f, 0.4f, 0.9f, 0.3f};
        u.colB = {0.1f, 0.2f, 0.5f, 1.0f};
        u.mat0 = {10.0f, 0.3f, 1.08f, 0.05f};
        u.mat1 = {0.9f, 0.85f, 0.3f, 0.3f};
        u.mat2 = {0.0f, 0.5f, 60.0f, 0.0f};
        u.metal0 = {1.5f, 0.05f, 0.6f, 0.6f};
        u.metal1 = {0.1f, 0.4f, 90.0f, 0.6f};
        u.metal2 = {82.0f, 0.9f, 0.9f, 1.0f};
        u.metalTint = {0.4f, 0.69f, 1.0f, 0.6f};
        u.glyph0 = {material == 1 ? 2.0f : 1.0f, 2.5f, 0.35f, 0.0f};
        u.glyphCol = {1.0f, 1.0f, 1.0f, 1.0f};
        u.shadow0 = {2.0f, 4.0f, 0.3f, 0.0f};
        u.shadowCol = {0.02f, 0.03f, 0.06f, 1.0f};
        u.backdrop0 = {1.0f / S, 1.0f / S, 0.0f, 0.0f};
        u.out0 = {1.0f, 0.0f, 0.0f, 0.0f}; // sans tramage : comparaison exacte
        u.filter0 = {ic.filter, 0.9f, ic.levels, ic.block};
        u.filterA = {0.11f, 0.10f, 0.31f, 1.0f};
        u.filterB = {1.0f, 0.69f, 0.48f, 1.0f};
        std::vector<unsigned char> rgba(4 * 4 * 4, 0);
        for (int i = 0; i < 16; ++i) {
            rgba[size_t(i * 4)] = 51;
            rgba[size_t(i * 4 + 1)] = 77;
            rgba[size_t(i * 4 + 2)] = 128;
            rgba[size_t(i * 4 + 3)] = 255;
        }
        std::vector<unsigned char> gpuOut(size_t(S * S * 4)), cpuOut(size_t(S * S * 4));
        std::vector<gpu::IconTask> tasks(1);
        tasks[0].params = u;
        tasks[0].glyph = {glyph8.data(), S, S, S};
        tasks[0].glyphSoftSigma = 2.5f;
        tasks[0].backdrop = {rgba.data(), 4, 4, 16};
        tasks[0].size = S;
        tasks[0].output = gpuOut.data();
        tasks[0].outputStride = S * 4;
        if (!engine.renderIcons(tasks, &err)) {
            std::printf("renderIcons : %s\n", err.c_str());
            return 3;
        }
        fx::Img1 soft = blur(glyph, 2.5f);
        fx::IconRef k;
        k.U = u;
        k.glyphImg = &glyph;
        k.softImg = &soft;
        for (int y = 0; y < S; ++y)
            for (int x = 0; x < S; ++x) {
                const fx::float4 c = k.IconOutput(k.IconShade(fx::float2(x + 0.5f, y + 0.5f)));
                unsigned char *o = &cpuOut[size_t((y * S + x) * 4)];
                o[0] = b8(c.x); o[1] = b8(c.y); o[2] = b8(c.z); o[3] = b8(c.w);
            }
        char name[64];
        std::snprintf(name, sizeof name, "icon material %d, filter %d", material, int(ic.filter));
        failures += compare(name, gpuOut, cpuOut, 3);
    }
    // --- fond : aurore générée, sans filtre, en sépia puis en pixel art ---
    const float wallFilters[][3] = {{0, 0, 0}, {2, 1, 0}, {10, 1, 6}};
    for (const auto &wf : wallFilters) {
        const int W = 320, H = 180;
        fx::WallParams w{};
        w.size = {float(W), float(H), 1.0f / W, 1.0f / H};
        w.scrim = {0.3f, 0.27f, 0.08f, 0.55f};
        w.scrimCol = {0.02f, 0.02f, 0.05f, 0.2f};
        w.fx = {0.2f, 0.0f, 22.0f, 2.0f};
        w.genA = {0.04f, 0.06f, 0.12f, 1.0f};
        w.genB = {0.1f, 0.6f, 0.9f, 1.0f};
        w.genC = {0.6f, 0.2f, 0.8f, 1.0f};
        w.genD = {0.1f, 0.8f, 0.6f, 0.85f};
        w.gen0 = {35.0f, 1.0f, 3.0f, 0.8f};
        w.out0 = {1.0f, 0.0f, 0.0f, 0.0f};
        w.filter0 = {wf[0], wf[1], 4.0f, wf[2]};
        std::vector<unsigned char> gpuOut(size_t(W * H * 4)), cpuOut(size_t(W * H * 4));
        if (!engine.renderWallpaper(w, nullptr, W, H, gpuOut.data(), W * 4, &err)) {
            std::printf("renderWallpaper : %s\n", err.c_str());
            return 4;
        }
        fx::WallRef k;
        k.W = w;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                const fx::float4 c = k.WallOutput(k.WallShade(fx::float2(x + 0.5f, y + 0.5f)));
                unsigned char *o = &cpuOut[size_t((y * W + x) * 4)];
                o[0] = b8(c.x); o[1] = b8(c.y); o[2] = b8(c.z); o[3] = 255;
            }
        // Le GPU écrit alpha = 1 (0xff) : seules les couleurs sont comparées.
        for (size_t i = 3; i < gpuOut.size(); i += 4) gpuOut[i] = 255;
        char name[64];
        std::snprintf(name, sizeof name, "aurora background, filter %d", int(wf[0]));
        failures += compare(name, gpuOut, cpuOut, 3);
    }
    std::printf(failures ? "FAILED: GPU/CPU parity\n" : "GPU/CPU parity: OK\n");
    return failures ? 1 : 0;
}
