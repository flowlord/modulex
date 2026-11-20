// Recipe.h — projet LIGT : identité du Them, réglages, couleurs épinglées,
// fond importé, pictogrammes remplacés. Enregistré en JSON (.ligt.json) et
// joint au paquet .them (ligt/recipe.json) pour pouvoir le rouvrir.
#pragma once

#include "Palette.h"
#include "PaletteSolver.h"
#include "Params.h"

#include <QJsonObject>
#include <QString>
#include <map>
#include <optional>

namespace ligt {

struct ThemeMeta {
    QString id = QStringLiteral("mon-theme");
    QString name = QStringLiteral("Mon thème");
    QString author;
    QString description;
};

struct GlyphOverride {
    QString glyph;            // pictogramme intégré
    QString file;             // ou fichier importé (.svg, .png…)
    bool fromLuminance = false;
    bool passthrough = false; // le fichier est l'icône finale, sans effet (thème importé)
    bool isEmpty() const { return glyph.isEmpty() && file.isEmpty(); }
};

struct Recipe {
    ThemeMeta meta;
    ParamValues params;
    std::map<Token, Rgba> pins;
    QString wallpaperFile;    // chemin absolu de l'image importée
    QString logoFile;         // logo fourni (facultatif)
    std::map<QString, GlyphOverride> glyphs; // clé d'emplacement → remplacement

    static Recipe defaults();

    PaletteSettings paletteSettings() const;
    // Message d'erreur si l'identité ne respecte pas OSAI (id, nom), sinon vide.
    QString metaError() const;

    QJsonObject toJson(const QString &baseDir = {}) const;
    static Recipe fromJson(const QJsonObject &o, const QString &baseDir, QStringList *warnings = nullptr);
    bool save(const QString &path, QString *error = nullptr) const;
    static std::optional<Recipe> load(const QString &path, QString *error = nullptr, QStringList *warnings = nullptr);
};

// Normalise un nom libre en identifiant OSAI valide (minuscules, a-z0-9._-).
QString suggestThemeId(const QString &name);

} // namespace ligt
