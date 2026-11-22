// WallpaperFactory.h — fond d'écran du Them : image importée recadrée en 16:9
// (point focal, zoom) ou fond généré (dégradé, aurore, métal liquide, bulles de
// verre), réglages d'image et voile de lisibilité. L'export en 16:9 exact rend
// l'affichage identique en « Fit » (thème clair) et en « Crop » (thème sombre).
#pragma once

#include "Palette.h"
#include "Recipe.h"
#include "Renderer.h"

#include <QImage>
#include <QSize>

namespace ligt {

// Charge l'image (orientation EXIF appliquée, au plus 8192 px de côté) et la
// recadre en 16:9 autour du point focal. Image nulle en cas d'erreur.
QImage loadWallpaperCropped(const QString &path, double focusX, double focusY, double zoom, QString *error = nullptr);

QSize exportBackgroundSize(const Recipe &recipe);

class WallpaperFactory {
public:
    explicit WallpaperFactory(const Recipe &recipe) : m_recipe(recipe) {}
    // Source effectivement utilisée (« image » sans fichier : aurore).
    QString sourceMode() const;
    // Paramètres du noyau pour une sortie de taille « size ». scrim nul : sans voile.
    // applyFilter = false : sans le filtre classique (fond vu à travers le verre
    // quand le filtre vise aussi les icônes).
    WallJob job(const QSize &size, const QImage &cropped, const ScrimSpec *scrim, bool applyFilter = true) const;

private:
    const Recipe &m_recipe;
};

} // namespace ligt
