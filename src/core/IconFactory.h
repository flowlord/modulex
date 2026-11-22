// IconFactory.h — traduit un projet (réglages, palette résolue, analyse du
// fond) en travaux de rendu d'icônes : géométrie de la forme arrondie,
// paramètres de la matière (plat, métal, verre liquide, givré, clair), éclat
// statique du métal, encre opposée automatique, fond capturé derrière le verre.
#pragma once

#include "Glyphs.h"
#include "IconSlots.h"
#include "PaletteSolver.h"
#include "Recipe.h"
#include "Renderer.h"

#include <QHash>
#include <QString>

namespace ligt {

struct IconPlan {
    QString slot;
    IconJob job;
    Rgba plateMean;      // couleur moyenne estimée de la plaque (sur le fond)
    Rgba ink;            // encre du pictogramme
    int glyphStyle = 1;  // 0 aucun, 1 encre, 2 gravé, 3 relief, 4 métal, 5 verre
    float inkContrast = 0.0f;
    QString error;
};

class IconFactory {
public:
    // backdropSource : fond vu à travers le verre capturé, s'il diffère du fond
    // de travail de l'analyse (fond non filtré quand le filtre vise aussi les
    // icônes, pour ne pas le filtrer deux fois).
    IconFactory(const Recipe &recipe, const SolvedPalette &palette, const WallpaperAnalysis *wallpaper,
                const QImage *backdropSource = nullptr);

    // size : côté du canevas en pixels (export : 256/512/1024 ; aperçu : plus petit).
    IconPlan plan(const IconSlot &slot, int size);

    GlyphSource glyphFor(const IconSlot &slot) const;
    bool slotEnabled(const IconSlot &slot) const;
    int exportSize(const IconSlot &slot) const;

    // Empreinte des réglages qui influencent le rendu d'un emplacement (cache).
    QByteArray fingerprint(const IconSlot &slot, int size) const;

private:
    QImage captureBackdrop(const QRectF &boxNorm, bool horizontal, float adapt, float sigmaDisplay,
                           double displaySize, int size);
    const Recipe &m_recipe;
    const SolvedPalette &m_palette;
    const WallpaperAnalysis *m_wall;
    const QImage *m_backdropImage = nullptr; // fond lu par le verre capturé
    std::vector<Rgba> m_rowMeans;
    QHash<QString, QImage> m_backdrops;
};

// Couverture et couleur moyennes mesurées sur une icône rendue : contraste
// réel entre pictogramme et plaque (WCAG 1.4.11, 3:1 pour un graphique).
float measuredGlyphContrast(const QImage &icon, const QImage &glyphMask, const Rgba &under);

} // namespace ligt
