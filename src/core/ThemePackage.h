// ThemePackage.h — export d'un Them en paquet .them pour OSAI 22, et import
// d'un .them existant (projet LIGT joint ou thème quelconque) pour le modifier.
#pragma once

#include "ThemeEngine.h"
#include "ThemeValidator.h"

#include <QString>
#include <QStringList>
#include <functional>
#include <map>
#include <optional>

namespace ligt {

using ProgressFn = std::function<void(int done, int total, const QString &step)>;

struct BuildResult {
    bool ok = false;
    QString path;
    QString error;
    ValidationReport validation;
    SolvedPalette palette;
    std::map<QString, float> glyphContrast; // contraste mesuré pictogramme/plaque
    QStringList files;
    QStringList warnings;
    QString sha256;
    qint64 bytes = 0;
    double seconds = 0.0;
};

// Construit le paquet en mémoire, le valide avec les règles d'OSAI 22, puis
// l'écrit de façon atomique (un paquet refusé n'écrase jamais l'ancien).
BuildResult buildTheme(ThemeEngine &engine, const Recipe &recipe, const QString &outputPath,
                       const ProgressFn &progress = {}, const CancelFn &cancel = {});

// Mode « compatible OSAI 21 et 22 » choisi dans l'export (shell_major 21,
// cible osai-desktop) ; sinon natif OSAI 22 (shell_major 22, cible osai).
bool manifestCompatMode(const Recipe &recipe);

// Contenu du manifeste theme.json (format 2 ; OSAI 22 ou compatible 21 et 22).
QByteArray themeManifest(const Recipe &recipe, const Palette &palette, const QString &background, const QString &preview);

// Ouvre un .them : projet LIGT joint (ligt/recipe.json) restauré à l'identique,
// sinon thème quelconque importé (couleurs épinglées, fond, icônes telles quelles).
// Les fichiers nécessaires sont extraits dans « workDir ».
std::optional<Recipe> importTheme(const QString &path, const QString &workDir, QStringList *warnings = nullptr,
                                  QString *error = nullptr);

} // namespace ligt
