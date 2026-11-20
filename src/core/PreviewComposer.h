// PreviewComposer.h — générateur d'aperçu : reproduit l'écran d'OSAI 22 avec le
// Them (fond en Fit ou Crop selon la polarité, barre d'état, rangée XMB et
// liste aux positions exactes du QML, plaque de sélection, textes en relief du
// thème sombre, dialogues, notifications, galerie des Them), plus une planche
// d'icônes et une carte de lisibilité du texte sur le fond.
#pragma once

#include "Palette.h"
#include "WallpaperAnalysis.h"

#include <QFont>
#include <QImage>
#include <QSize>
#include <QString>
#include <QStringList>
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
    QString fontFamily;                  // vide : Ubuntu (intégrée à LIGT)
    const WallpaperAnalysis *analysis = nullptr;
    ScrimSpec scrim;
    QString username = QStringLiteral("Utilisateur");
};

// Police de l'interface OSAI intégrée à LIGT : Ubuntu 0.83 (Regular, Medium,
// Bold ; fichiers d'origine non modifiés, Ubuntu Font Licence 1.0). L'aperçu
// est ainsi dessiné avec la police d'OSAI sur tout poste Windows, même sans
// police installée. À appeler depuis le thread principal après la création de
// QGuiApplication ; idempotent. Renvoie le nombre de fichiers enregistrés.
int installPreviewFonts();

// Police utilisée par l'aperçu : `preferred` si disponible, sinon Ubuntu
// (intégrée), sinon Segoe UI.
QString previewFontFamily(const QString &preferred = {});

// Police de l'aperçu pour une graisse du QML d'OSAI. Avec la police intégrée,
// chaque graisse est servie par une face vérifiée (normal → Regular,
// DemiBold → Medium, Bold → Bold), quel que soit le moteur de polices, sans
// gras synthétique.
QFont previewFont(const QString &family, double pixelSize, int weight = QFont::Normal);

// Faces intégrées servant les graisses normale, DemiBold et Bold (par exemple
// « Regular », « Medium », « Bold ») ; vide si la police intégrée manque.
QStringList previewFontFaces();

QImage composePreview(const PreviewInput &in);

} // namespace ligt
