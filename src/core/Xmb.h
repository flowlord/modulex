// Xmb.h — géométrie du XMB d'OSAI 22 (XmbBar.qml, XmbCategory.qml, XmbItem.qml,
// StatusBar.qml) : positions exactes utilisées par l'aperçu, par la capture du
// fond derrière les icônes et par les zones d'analyse de contraste.
#pragma once

#include <QRectF>
#include <QSizeF>
#include <QVector>

namespace ligt {

struct XmbGeometry {
    QSizeF size;
    double catSelX = 0, baseY = 0, catSpacing = 0, itemSelY = 0, itemsX = 0;

    static XmbGeometry forSize(const QSizeF &size, double bottomMargin = 0.0);

    // Case de 128 px de la catégorie d'indice relatif « offset » (0 = active).
    QRectF categoryCell(double offset) const;
    // Boîte de l'icône (92 px) de la catégorie active, sans flottement.
    QRectF selectedIconBox() const;
    // Boîte visible d'une icône inactive (57 px, centrée dans la boîte de 92).
    QRectF idleIconBox(double offset) const;
    // Zone du nom de la catégorie active (sous l'icône).
    QRectF categoryLabelBox(double labelWidth = 140.0) const;
    // Ligne de la liste, k relatif à l'entrée sélectionnée.
    QRectF rowRect(int k) const;
    double rowCenterY(int k) const { return rowRect(k).center().y(); }
    QRectF rowIconBox(int k) const;
    // Opacité de bord de la liste (XmbBar.edgeOpacity) pour une ligne.
    double edgeOpacity(int k) const;
};

// Zones normalisées (0..1) où OSAI pose du texte ou des icônes sur le fond.
struct XmbZones {
    QRectF list;          // entrées de la liste
    QRectF selectedRow;   // entrée sélectionnée et sa plaque
    QRectF categoryRow;   // rangée des icônes de catégorie
    QRectF categoryLabel; // nom de la catégorie active
    QRectF statusBar;     // barre d'état
};

XmbZones zonesForSize(const QSizeF &size);
// Union des zones pour les définitions d'écran courantes (720p, 1080p, 1440p).
XmbZones commonZones();
QVector<QSizeF> referenceScreens();

} // namespace ligt
