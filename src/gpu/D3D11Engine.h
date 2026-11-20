// D3D11Engine.h — moteur Direct3D 11 de LIGT (Windows), sans dépendance à Qt.
//
// Shaders de calcul HLSL (cs_5_0) partagés avec le rendu CPU de référence :
// flou séparable des masques, icônes (forme, matière, pictogramme, ombre),
// fonds d'écran (image recadrée avec mips sRGB, générateurs, voile).
//
// Choix de l'adaptateur : DXGI 1.6 « haute performance » (GPU dédié des
// portables) ou « économie d'énergie », puis WARP, le rasteriseur logiciel
// multi-thread de Windows, qui exécute le même HLSL quand aucune carte
// compatible n'est présente. Aucune dépendance à CUDA : toutes les cartes
// Direct3D 11 (NVIDIA, AMD, Intel, Qualcomm) sont prises en charge.
#pragma once

#include "fx_params.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ligt::gpu {

enum class AdapterPreference { HighPerformance, MinimumPower, Warp };

struct AdapterInfo {
    std::wstring description;
    std::uint64_t dedicatedVideoMemory = 0;
    unsigned vendorId = 0;
    unsigned featureLevel = 0; // 0xb000 = 11_0, 0xb100 = 11_1
    bool warp = false;
    bool precompiledShaders = false;
};

struct ImageView {
    const std::uint8_t *data = nullptr;
    int width = 0, height = 0, stride = 0;
    bool valid() const { return data && width > 0 && height > 0; }
};

struct IconTask {
    fx::IconParams params{};
    ImageView glyph;            // R8 (masque alpha), size × size
    float glyphSoftSigma = 2.0f;
    ImageView backdrop;         // RGBA8, facultatif
    int size = 256;
    std::uint8_t *output = nullptr; // BGRA8 prémultiplié, size × size
    int outputStride = 0;
};

class D3D11Engine {
public:
    D3D11Engine();
    ~D3D11Engine();
    D3D11Engine(const D3D11Engine &) = delete;
    D3D11Engine &operator=(const D3D11Engine &) = delete;

    bool initialize(AdapterPreference preference, std::string *error);
    const AdapterInfo &adapter() const;

    // Rendu groupé : tous les travaux sont soumis avant la première relecture.
    bool renderIcons(std::vector<IconTask> &tasks, std::string *error);
    // source : RGBA8 recadré en 16:9 (nul pour un fond généré). Sortie BGRA8.
    bool renderWallpaper(const fx::WallParams &params, const ImageView *source, int width, int height,
                         std::uint8_t *output, int outputStride, std::string *error);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace ligt::gpu
