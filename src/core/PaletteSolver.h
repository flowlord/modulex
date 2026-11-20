// PaletteSolver.h — système automatique de couleurs opposées.
//
// À partir du fond d'écran (zones où OSAI écrit) et d'un réglage simple
// (polarité, harmonie, accent facultatif), le solveur propose les 12 jetons
// d'un thème OSAI : textes à l'opposé du fond en clarté, accent à l'opposé de
// la teinte dominante (ou harmonie choisie), surfaces teintées, plaque de
// sélection et voile de lisibilité calculés pour que chaque règle de
// contraste passe. Les couleurs épinglées par l'utilisateur sont conservées et,
// si la garantie est active, corrigées au minimum (clarté seule, teinte et
// chroma conservées) jusqu'à être lisibles.
#pragma once

#include "Palette.h"

#include <QStringList>
#include <map>
#include <optional>

namespace ligt {

enum class Polarity { Auto, Light, Dark };
enum class Harmony { Opposite, Split, Triadic, Analogous, Monochrome };
enum class ScrimMode { Auto, Off, Manual };

struct PaletteSettings {
    Polarity polarity = Polarity::Auto;
    Harmony harmony = Harmony::Opposite;
    std::optional<Rgba> seedAccent;   // accent imposé (sinon dérivé du fond)
    ContrastLevel level = ContrastLevel::AA;
    float vividness = 0.8f;           // 0..1, chroma de l'accent
    std::map<Token, Rgba> pinned;     // couleurs choisies à la main
    bool guarantee = true;            // corriger les couleurs épinglées illisibles
    ScrimMode scrim = ScrimMode::Auto;
    float scrimManual = 0.0f;
    float scrimMax = 0.7f;
};

struct SolvedPalette {
    Palette palette;                  // valeurs finales, arrondies à 8 bits
    bool light = false;
    ScrimSpec scrim;
    ContrastReport report;
    float accentHue = 0.0f;
    float wallpaperHue = -1.0f;       // teinte dominante du fond, -1 si neutre
    QStringList notes;                // décisions expliquées à l'utilisateur
    std::map<Token, Rgba> adjustedPins; // épinglées corrigées : valeur d'origine
};

float harmonyHue(float baseHue, Harmony h);
QString harmonyLabel(Harmony h);
QString polarityLabel(Polarity p);

SolvedPalette solvePalette(const PaletteSettings &settings, const WallpaperAnalysis *wallpaper);

} // namespace ligt
