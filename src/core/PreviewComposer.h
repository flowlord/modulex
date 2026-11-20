// PreviewComposer.h — générateur d'aperçu : reproduit l'écran d'OSAI 22 avec le
// Them (fond en Fit ou Crop selon la polarité, barre d'état, rangée XMB et
// liste aux positions exactes du QML, plaque de sélection, textes en relief du
// thème sombre, dialogues, notifications, galerie des Them), plus une planche
// d'icônes et une carte de lisibilité du texte sur le fond.
#pragma once

#include "Palette.h"
#include "WallpaperAnalysis.h"

#include <QImage>
#include <QSize>
#include <QString>
#include <map>

namespace ligt {

enum class PreviewScene {
    Settings,      // Paramètres : sous-menus SMn
    Power,         // Alimentation : veille, redémarrer, éteindre…
    User,          // Utilisateur : crédits, compte, informations
    Dialog,        // confirmation modale
    Notifications, // pile de notifications
    Gallery,       // galerie des Them
    IconBoard,     // planche de toutes les icônes du Them
    Legibility,    // carte de lisibilité (contraste du texte sur le fond)
};

QString sceneKey(PreviewScene s);
QString sceneLabel(PreviewScene s);
PreviewScene sceneFromKey(const QString &key);
QList<PreviewScene> allScenes();

struct PreviewInput {
    QImage wallpaper;                    // fond traité (voile compris)
    Palette palette;
    std::map<QString, QImage> icons;     // emplacement → icône rendue (prémultipliée)
    QString themeName;
    QString themeAuthor;
    QString themeFile;
    QImage galleryPreview;               // vignette de la galerie (scène Galerie)
    QSize size{1280, 720};
    PreviewScene scene = PreviewScene::Settings;
    QString fontFamily;                  // vide : Ubuntu si installée, sinon Segoe UI
    const WallpaperAnalysis *analysis = nullptr;
    ScrimSpec scrim;
    QString username = QStringLiteral("Utilisateur");
};

// Police utilisée par l'aperçu (OSAI : « Ubuntu »).
QString previewFontFamily(const QString &preferred = {});

QImage composePreview(const PreviewInput &in);

} // namespace ligt
