// WallpaperAnalysis.h — analyse du fond d'écran là où OSAI pose du texte :
// échantillons par zone du XMB, luminances, couleurs dominantes (k-moyennes
// en OKLab), couleur des bords. Sert au solveur de couleurs opposées et à la
// capture du fond derrière les icônes en verre.
#pragma once

#include "Color.h"
#include "Xmb.h"

#include <QImage>
#include <QString>
#include <vector>

namespace ligt {

struct ZoneSample {
    Rgba color;
    float u = 0.0f, v = 0.0f; // position normalisée sur le fond
};

struct Zone {
    QString id;
    QRectF rect; // normalisé
    std::vector<ZoneSample> samples;
    float lumP05 = 0.0f, lumP50 = 0.0f, lumP95 = 0.0f;
    Rgba mean;
};

struct DominantColor {
    Rgba color;
    OkLch lch;
    float weight = 0.0f; // part des pixels, 0..1
};

struct WallpaperAnalysis {
    bool valid = false;
    Zone list, selectedRow, categoryRow, categoryLabel, statusBar;
    std::vector<DominantColor> dominant; // triées par poids décroissant
    Rgba mean;
    Rgba edgeMean;
    float meanLuminance = 0.0f;
    // Image de travail (16:9, ~960×540) utilisée pour capturer le fond des icônes.
    QImage working;

    const Zone *zone(const QString &id) const;
    // Teinte dominante la plus « colorée » (chroma suffisante), sinon -1.
    float dominantHue(float minChroma = 0.035f) const;
};

// L'image doit être le fond tel qu'exporté (16:9, avant voile de lisibilité).
WallpaperAnalysis analyzeWallpaper(const QImage &wallpaper);

} // namespace ligt
