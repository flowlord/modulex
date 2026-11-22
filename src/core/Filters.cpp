#include "Filters.h"

#include <algorithm>

namespace ligt {

const QStringList &filterKeys()
{
    static const QStringList keys = {QStringLiteral("none"),    QStringLiteral("mono"),   QStringLiteral("sepia"),
                                     QStringLiteral("vintage"), QStringLiteral("duotone"), QStringLiteral("pastel"),
                                     QStringLiteral("vivid"),   QStringLiteral("cold"),   QStringLiteral("warm"),
                                     QStringLiteral("posterize"), QStringLiteral("pixel"), QStringLiteral("invert")};
    return keys;
}

bool filterActive(const ParamValues &p, FilterTarget target)
{
    const int mode = int(filterKeys().indexOf(p.choice(QStringLiteral("filter"))));
    if (mode <= 0 || p.real(QStringLiteral("filter_amount")) <= 0.0)
        return false;
    const QString t = p.choice(QStringLiteral("filter_target"));
    return t == QLatin1String("all") || (target == FilterTarget::Icons ? t == QLatin1String("icons") : t == QLatin1String("wall"));
}

FilterSpec filterSpec(const ParamValues &p, FilterTarget target, float referencePx)
{
    FilterSpec s;
    if (!filterActive(p, target))
        return s;
    const int mode = int(filterKeys().indexOf(p.choice(QStringLiteral("filter"))));
    s.active = true;
    // Pixel art : côté du bloc en % de l'icône ; le fond, bien plus grand, prend
    // des blocs quatre fois plus petits en proportion de sa hauteur.
    float block = 0.0f;
    if (filterKeys().at(mode) == QLatin1String("pixel")) {
        const float pct = float(p.real(QStringLiteral("filter_pixel")) / 100.0);
        block = std::max(2.0f, pct * referencePx * (target == FilterTarget::Wallpaper ? 0.25f : 1.0f));
    }
    s.f0 = {float(mode), float(p.real(QStringLiteral("filter_amount")) / 100.0), float(p.integer(QStringLiteral("filter_levels"))),
            block};
    const Rgba d = p.colorValue(QStringLiteral("filter_dark"));
    const Rgba l = p.colorValue(QStringLiteral("filter_light"));
    s.dark = {d.r, d.g, d.b, 1.0f};
    s.light = {l.r, l.g, l.b, 1.0f};
    return s;
}

} // namespace ligt
