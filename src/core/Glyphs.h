// Glyphs.h — pictogrammes de LIGT : bibliothèque intégrée (dessins originaux,
// géométriques, sur une grille de 24 unités) et pictogrammes importés (SVG ou
// image). Le résultat est un masque alpha à la taille exacte du canevas : le
// shader d'icône le lit pour l'encre, la gravure, le relief ou le métal.
#pragma once

#include <QImage>
#include <QRectF>
#include <QString>
#include <vector>

class QPainter;

namespace ligt {

struct GlyphInfo {
    QString id;
    QString label;
};

const std::vector<GlyphInfo> &builtinGlyphs();
bool hasBuiltinGlyph(const QString &id);

// Pictogramme : intégré (builtin) ou fichier importé (.svg, .png, .webp…).
struct GlyphSource {
    QString builtin;
    QString file;
    bool fromLuminance = false; // image sans alpha : la luminance (inversée) sert de masque
    bool isEmpty() const { return builtin.isEmpty() && file.isEmpty(); }
};

// Dessine le pictogramme intégré en blanc dans « box » (grille 24 × 24).
bool drawBuiltinGlyph(QPainter &painter, const QString &id, const QRectF &box);

// Masque alpha (QImage::Format_Alpha8) de taille canvas × canvas, pictogramme
// centré dans « box ». Image nulle si la source est illisible.
QImage renderGlyphMask(const GlyphSource &source, int canvas, const QRectF &box, QString *error = nullptr);

} // namespace ligt
