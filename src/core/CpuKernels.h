// CpuKernels.h — noyaux de calcul côté CPU : le code HLSL de src/fx est inclus
// tel quel dans des structures C++ (les fonctions deviennent des méthodes qui
// voient les paramètres U/W et les échantillonneurs, comme les globales HLSL).
#pragma once

#include "fx_params.h"

#include <QImage>
#include <vector>

namespace ligt::fx {

// Image flottante, 1 ou 4 canaux, échantillonnage bilinéaire « clamp » identique
// au SamplerState linéaire de Direct3D 11.
struct FloatImage {
    int w = 0, h = 0, channels = 1;
    std::vector<float> px;

    bool empty() const { return w <= 0 || h <= 0; }
    float at(int x, int y, int c = 0) const { return px[size_t((y * w + x) * channels + c)]; }
    float sample1px(float2 p) const;   // coordonnées en pixels (centre du 1er = 0.5)
    float4 sample4uv(float2 uv) const; // coordonnées normalisées

    static FloatImage fromAlpha8(const QImage &img);
    static FloatImage fromRgba(const QImage &img); // tout format, converti en RGBA 8 bits
};

// Flou gaussien séparable : mêmes poids que cs_blur.hlsl.
FloatImage gaussianBlur(const FloatImage &src, float sigma);
int blurRadius(float sigma);

#include "fx_common.hlsli"

struct IconKernel {
    IconParams U{};
    const FloatImage *glyph = nullptr;
    const FloatImage *glyphSoft = nullptr;
    const FloatImage *backdrop = nullptr;

    float GlyphSharp(float2 p) { return glyph ? glyph->sample1px(p) : 0.0f; }
    float GlyphSoft(float2 p) { return glyphSoft ? glyphSoft->sample1px(p) : 0.0f; }
    float4 Backdrop(float2 uv) { return backdrop ? backdrop->sample4uv(uv) : float4(0.0f, 0.0f, 0.0f, 1.0f); }

#include "fx_icon.hlsli"
};

struct WallKernel {
    WallParams W{};
    const FloatImage *source = nullptr;

    float3 WallSource(float2 uv)
    {
        if (!source)
            return float3(0.0f, 0.0f, 0.0f);
        const float4 c = source->sample4uv(uv);
        return float3(c.x, c.y, c.z);
    }

#include "fx_wall.hlsli"
};

} // namespace ligt::fx
