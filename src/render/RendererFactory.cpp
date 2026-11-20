#include "RendererFactory.h"

#if defined(LIGT_WITH_D3D11)
#include "D3D11Renderer.h"
#endif

namespace ligt {

RendererPreference rendererPreferenceFromString(const QString &s)
{
    const QString v = s.trimmed().toLower();
    if (v == QLatin1String("cpu"))
        return RendererPreference::Cpu;
    if (v == QLatin1String("warp"))
        return RendererPreference::Warp;
    if (v == QLatin1String("eco") || v == QLatin1String("power-saving") || v == QLatin1String("integrated"))
        return RendererPreference::PowerSaving;
    return RendererPreference::Auto;
}

std::unique_ptr<Renderer> createRenderer(RendererPreference pref, QString *log)
{
#if defined(LIGT_WITH_D3D11)
    if (pref != RendererPreference::Cpu) {
        QString why;
        if (auto r = createD3D11Renderer(pref == RendererPreference::Warp ? D3D11Mode::Warp
                                         : pref == RendererPreference::PowerSaving ? D3D11Mode::PowerSaving
                                                                                   : D3D11Mode::HighPerformance,
                                         &why))
            return r;
        if (log)
            *log += QStringLiteral("Direct3D 11 indisponible (%1) : rendu CPU.\n").arg(why);
    }
#else
    if (pref != RendererPreference::Cpu && log)
        *log += QStringLiteral("Construction sans Direct3D 11 (hors Windows) : rendu CPU de référence.\n");
#endif
    return createCpuRenderer();
}

} // namespace ligt
