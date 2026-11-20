// RendererFactory.h — choix du moteur de rendu : Direct3D 11 sur la carte
// graphique la plus performante, WARP (rasteriseur logiciel de Windows, même
// HLSL) si aucune carte compatible, CPU de référence en dernier recours.
#pragma once

#include "Renderer.h"

#include <QString>
#include <memory>

namespace ligt {

enum class RendererPreference {
    Auto,            // GPU haute performance → WARP → CPU
    PowerSaving,     // GPU économe (intégré) → WARP → CPU
    Warp,            // WARP uniquement (diagnostic)
    Cpu,             // CPU de référence
};

RendererPreference rendererPreferenceFromString(const QString &s);
std::unique_ptr<Renderer> createRenderer(RendererPreference pref, QString *log = nullptr);

} // namespace ligt
