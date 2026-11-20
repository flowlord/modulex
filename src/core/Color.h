// Color.h — science des couleurs de LIGT : sRGB, OKLab/OKLCH, contraste WCAG,
// composition et format des couleurs OSAI (#RRGGBB ou #AARRGGBB, alpha en tête
// comme Qt).
#pragma once

#include <QColor>
#include <QString>
#include <optional>

namespace ligt {

// Couleur sRGB d'affichage, composantes 0..1, alpha droit (non prémultiplié).
struct Rgba {
    float r = 0.0f, g = 0.0f, b = 0.0f, a = 1.0f;
    friend bool operator==(const Rgba &, const Rgba &) = default;
};

struct OkLab { float L = 0.0f, a = 0.0f, b = 0.0f; };
struct OkLch { float L = 0.0f, C = 0.0f, h = 0.0f; }; // h en degrés [0, 360)

namespace color {

float toLinear(float c);
float toSrgb(float c);

OkLab toOkLab(const Rgba &c);
// Conversion directe, sans correction de gamut (composantes possiblement hors 0..1).
Rgba fromOkLabUnclamped(const OkLab &lab, float alpha = 1.0f);
bool inGamut(const OkLab &lab, float eps = 1e-4f);
OkLch toOkLch(const Rgba &c);
OkLab fromLch(const OkLch &lch);
// OKLCH → sRGB avec réduction de chroma jusqu'à rentrer dans le gamut sRGB
// (la teinte et la clarté perçues sont conservées).
Rgba fromOkLch(const OkLch &lch, float alpha = 1.0f);

// Luminance relative WCAG 2.x (alpha ignoré).
float luminance(const Rgba &c);
// Rapport de contraste WCAG entre deux luminances, 1..21.
float contrast(float y1, float y2);
// Contraste du premier plan composé sur un fond considéré opaque.
float contrast(const Rgba &fg, const Rgba &bg);

// Composition « top » par-dessus « bottom » en espace sRGB, comme Qt Quick.
Rgba over(const Rgba &top, const Rgba &bottom);
Rgba withAlpha(Rgba c, float a);
Rgba opaque(const Rgba &c);
// Mélange perceptuel (OKLab), t = 0 → a, t = 1 → b.
Rgba mixOk(const Rgba &a, const Rgba &b, float t);
// Arrondi à 8 bits par composante (ce que l'export écrit vraiment).
Rgba quantized(const Rgba &c);

// Format OSAI/Qt : "#rrggbb" si opaque, sinon "#aarrggbb" (minuscules).
QString toHex(const Rgba &c);
// N'accepte que ce qu'OSAI accepte : #RRGGBB ou #AARRGGBB.
std::optional<Rgba> fromHex(const QString &text);

QColor toQColor(const Rgba &c);
Rgba fromQColor(const QColor &c);
Rgba fromRgb8(int r, int g, int b, int a = 255);

// Écart angulaire de teinte, 0..180.
float hueDistance(float h1, float h2);
float wrapHue(float h);

} // namespace color
} // namespace ligt
