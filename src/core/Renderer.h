// Renderer.h — interface de rendu des effets. Deux implémentations exécutent
// exactement le même code de shading (src/fx) :
//   - D3D11Renderer (Windows) : shaders de calcul HLSL sur le GPU, WARP en
//     repli si aucune carte compatible n'est disponible ;
//   - CpuRenderer : le même code compilé en C++, multi-thread, référence des
//     tests et dernier recours.
#pragma once

#include "fx_params.h"

#include <QImage>
#include <QSize>
#include <QString>
#include <memory>
#include <vector>

namespace ligt {

struct IconJob {
    fx::IconParams params{};
    QImage glyph;               // QImage::Format_Alpha8, size × size
    float glyphSoftSigma = 2.0f; // flou du masque pour la gravure, le relief et l'ombre (px)
    QImage backdrop;            // fond capturé (Format_RGBA8888), facultatif
    int size = 256;
};

struct WallJob {
    fx::WallParams params{};
    QImage source;              // image recadrée en 16:9 (Format_RGBA8888), nulle si générée
    QSize size;
};

struct RendererInfo {
    QString name;               // « GPU Direct3D 11 — NVIDIA GeForce… », « CPU de référence (8 threads) »
    bool gpu = false;
    bool software = false;      // WARP ou CPU
};

class Renderer {
public:
    virtual ~Renderer() = default;
    virtual RendererInfo info() const = 0;
    // Icônes en QImage::Format_ARGB32_Premultiplied, dans l'ordre des travaux.
    virtual std::vector<QImage> renderIcons(const std::vector<IconJob> &jobs, QString *error = nullptr) = 0;
    // Fond en QImage::Format_RGB32.
    virtual QImage renderWallpaper(const WallJob &job, QString *error = nullptr) = 0;
};

// threads = 0 : tous les cœurs sauf un (l'interface reste fluide).
std::unique_ptr<Renderer> createCpuRenderer(int threads = 0);

} // namespace ligt
