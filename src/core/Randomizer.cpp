#include "Randomizer.h"

#include "Color.h"

#include <cmath>
#include <initializer_list>
#include <utility>

namespace ligt {

namespace {

// xorshift64* (Vigna) : rapide, reproductible sur toutes les plateformes.
class Rng {
public:
    explicit Rng(quint64 seed) : m_s(seed ? seed * 0x9E3779B97F4A7C15ULL : 0x2545F4914F6CDD1DULL) {}
    quint64 next()
    {
        m_s ^= m_s >> 12;
        m_s ^= m_s << 25;
        m_s ^= m_s >> 27;
        return m_s * 0x2545F4914F6CDD1DULL;
    }
    double unit() { return double(next() >> 11) * (1.0 / 9007199254740992.0); } // [0, 1)
    double range(double lo, double hi) { return lo + (hi - lo) * unit(); }
    // Choix pondéré : paires (clé, poids).
    QString pick(std::initializer_list<std::pair<const char *, double>> options)
    {
        double total = 0;
        for (const auto &o : options)
            total += o.second;
        double x = unit() * total;
        for (const auto &o : options) {
            if (x < o.second)
                return QString::fromLatin1(o.first);
            x -= o.second;
        }
        return QString::fromLatin1(options.begin()->first);
    }

private:
    quint64 m_s;
};

void setReal(ParamValues &v, Rng &rng, const char *key, double lo, double hi)
{
    const QString k = QString::fromLatin1(key);
    const ParamDesc *d = findParam(k);
    double x = rng.range(lo, hi);
    if (d && d->step > 0)
        x = d->min + std::round((x - d->min) / d->step) * d->step; // valeur « ronde » du curseur
    v.set(k, x);
}

void setChoice(ParamValues &v, const char *key, const QString &choice) { v.set(QString::fromLatin1(key), choice); }

} // namespace

const QStringList &effectGroups()
{
    static const QStringList g = {QStringLiteral("Forme"), QStringLiteral("Matière"), QStringLiteral("Lumière"),
                                  QStringLiteral("Pictogramme"), QStringLiteral("Ombre"), QStringLiteral("Filtres")};
    return g;
}

ParamValues resetGroups(const ParamValues &current, const QStringList &groups)
{
    ParamValues v = current;
    for (const ParamDesc &d : paramSchema())
        if (groups.contains(d.group))
            v.reset(d.key);
    return v;
}

ParamValues randomizeEffects(const ParamValues &current, quint64 seed)
{
    Rng rng(seed);
    // Les réglages techniques du verre (fond capturé ou transparence réelle)
    // relèvent d'un choix de l'utilisateur : conservés.
    const QVariant backdrop = current.raw(QStringLiteral("backdrop"));
    const QVariant smallTransparent = current.raw(QStringLiteral("small_transparent"));
    const QVariant backdropAdapt = current.raw(QStringLiteral("backdrop_adapt"));
    ParamValues v = resetGroups(current, effectGroups());
    v.set(QStringLiteral("backdrop"), backdrop);
    v.set(QStringLiteral("small_transparent"), smallTransparent);
    v.set(QStringLiteral("backdrop_adapt"), backdropAdapt);

    // ---- forme ----
    const QString shape = rng.pick({{"squircle", 0.55}, {"rounded", 0.3}, {"circle", 0.15}});
    setChoice(v, "shape", shape);
    setReal(v, rng, "squircle_n", 4.2, 6.0);
    setReal(v, rng, "corner", 18, 34);
    setReal(v, rng, "margin", 6, 9);
    setReal(v, rng, "bevel", 10, 26);
    setReal(v, rng, "glyph_scale", 48, 60);

    // ---- matière ----
    const QString material = rng.pick({{"metal", 0.26}, {"liquid", 0.26}, {"frosted", 0.2}, {"flat", 0.14}, {"clear", 0.14}});
    setChoice(v, "material", material);
    const QString base = rng.pick({{"accent", 0.65}, {"surface", 0.2}, {"custom", 0.15}});
    setChoice(v, "base_color", base);
    if (base == QLatin1String("custom")) {
        const Rgba c = color::fromOkLch({float(rng.range(0.55, 0.7)), float(rng.range(0.12, 0.19)), float(rng.range(0, 360))});
        v.set(QStringLiteral("base_custom"), color::toHex(c));
    }
    setReal(v, rng, "flat_gradient", 6, 22);
    setReal(v, rng, "flat_gloss", 25, 70);
    setReal(v, rng, "flat_rim", 20, 65);
    setChoice(v, "metal_type", rng.pick({{"badge", 0.45}, {"ring", 0.35}, {"full", 0.2}}));
    setReal(v, rng, "metal_core", 0.85, 0.98);
    setReal(v, rng, "metal_ring", 9, 18);
    setChoice(v, "metal_color", rng.pick({{"chromatic", 0.35}, {"silver", 0.25}, {"gold", 0.2}, {"theme", 0.2}}));
    setReal(v, rng, "metal_strength", 75, 100);
    setReal(v, rng, "metal_scale", 0.9, 1.9);
    setReal(v, rng, "metal_phase", 0, 20);
    setReal(v, rng, "metal_angle", 0, 180);
    setReal(v, rng, "metal_distortion", 0.04, 0.3);
    setReal(v, rng, "metal_contour", 0.2, 0.6);
    setReal(v, rng, "metal_rim", 0.6, 1.0);
    setReal(v, rng, "metal_glint", 0.4, 1.1);
    setReal(v, rng, "metal_tint_amount", 0.35, 0.75);
    setReal(v, rng, "glass_refraction", 30, 80);
    setReal(v, rng, "glass_dispersion", 10, 55);
    setReal(v, rng, "glass_zoom", 102, 116);
    setReal(v, rng, "glass_blur", 10, 55);
    setReal(v, rng, "glass_tint", 6, 32);
    setReal(v, rng, "glass_brightness", -4, 14);
    setReal(v, rng, "glass_specular", 70, 140);
    setReal(v, rng, "glass_rim", 70, 140);
    setReal(v, rng, "glass_caustic", 15, 55);
    setReal(v, rng, "glass_edge", 30, 70);
    setReal(v, rng, "glass_shininess", 30, 110);
    setChoice(v, "frost_tone", rng.pick({{"auto", 0.4}, {"milk", 0.2}, {"smoke", 0.2}, {"tinted", 0.2}}));
    setReal(v, rng, "frost_amount", 40, 80);
    setReal(v, rng, "frost_blur", 50, 90);
    setReal(v, rng, "frost_grain", 15, 50);
    setReal(v, rng, "frost_sheen", 20, 60);
    setReal(v, rng, "frost_hairline", 50, 90);
    setReal(v, rng, "clear_tint", 6, 22);
    setReal(v, rng, "clear_edge", 30, 65);
    setReal(v, rng, "clear_specular", 90, 150);
    setReal(v, rng, "clear_rim", 80, 140);
    setReal(v, rng, "clear_caustic", 15, 45);

    // ---- lumière : toujours venue du haut (de 290° à 60°) ----
    v.set(QStringLiteral("light_angle"), std::fmod(290.0 + std::round(rng.range(0, 130)), 360.0));
    setReal(v, rng, "light_elevation", 30, 60);

    // ---- pictogramme : styles toujours lisibles, encre opposée automatique ----
    // (les styles Métal et Verre et les encres imposées restent un choix manuel :
    // tirés au hasard, ils peuvent manquer de contraste sur certaines plaques).
    setChoice(v, "glyph_style", rng.pick({{"auto", 0.55}, {"ink", 0.2}, {"engraved", 0.125}, {"embossed", 0.125}}));
    setChoice(v, "glyph_ink", QStringLiteral("auto"));
    setReal(v, rng, "glyph_depth", 25, 65);
    setReal(v, rng, "glyph_shadow", 15, 50);

    // ---- ombre ----
    setReal(v, rng, "shadow_opacity", 18, 42);
    setReal(v, rng, "shadow_blur", 3, 7);
    setReal(v, rng, "shadow_offset", 1.2, 3.5);

    // ---- filtre : le plus souvent aucun ; sur les icônes seulement ----
    const QString filter = rng.pick({{"none", 0.6}, {"vintage", 0.05}, {"duotone", 0.06}, {"pastel", 0.05}, {"vivid", 0.06},
                                     {"cold", 0.04}, {"warm", 0.04}, {"mono", 0.03}, {"sepia", 0.03}, {"posterize", 0.02},
                                     {"pixel", 0.02}});
    setChoice(v, "filter", filter);
    if (filter != QLatin1String("none")) {
        setChoice(v, "filter_target", QStringLiteral("icons"));
        setReal(v, rng, "filter_amount", 60, 100);
        if (filter == QLatin1String("duotone")) {
            const float h = float(rng.range(0, 360));
            v.set(QStringLiteral("filter_dark"), color::toHex(color::fromOkLch({0.22f, 0.09f, h})));
            v.set(QStringLiteral("filter_light"), color::toHex(color::fromOkLch({0.86f, 0.11f, color::wrapHue(h + 180.0f)})));
        }
    }
    return v;
}

} // namespace ligt
