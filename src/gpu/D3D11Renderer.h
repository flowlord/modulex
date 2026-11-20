// D3D11Renderer.h — adaptateur Qt du moteur Direct3D 11 (interface Renderer).
// En cas de perte du périphérique (pilote réinitialisé, carte retirée), le
// rendu bascule sur le CPU de référence sans interrompre l'application.
#pragma once

#include "Renderer.h"

#include <QString>
#include <memory>

namespace ligt {

enum class D3D11Mode { HighPerformance, PowerSaving, Warp };

std::unique_ptr<Renderer> createD3D11Renderer(D3D11Mode mode, QString *why = nullptr);

} // namespace ligt
