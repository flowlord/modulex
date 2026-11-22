// ThemeEngine.h — orchestration du pipeline avec caches : source du fond →
// fond de travail → analyse → palette opposée → fond final (voile) → icônes →
// aperçu. Chaque étape n'est recalculée que si ses entrées changent : bouger
// un réglage d'icône ne relance ni l'analyse du fond ni la palette, et les
// icônes inchangées restent en cache (économie de CPU et de GPU).
#pragma once

#include "IconFactory.h"
#include "PaletteSolver.h"
#include "PreviewComposer.h"
#include "Recipe.h"
#include "Renderer.h"
#include "WallpaperAnalysis.h"

#include <QHash>
#include <QImage>
#include <functional>
#include <map>
#include <memory>

namespace ligt {

using CancelFn = std::function<bool()>;

struct ThemeStage {
    QImage working;            // fond de travail 960 × 540, sans voile
    QImage backdrop;           // même fond sans filtre, si le filtre vise aussi les icônes (verre capturé)
    WallpaperAnalysis analysis;
    SolvedPalette palette;
    QString sourceError;       // fond importé illisible
    QByteArray wallpaperKey;
};

struct PreviewResult {
    QImage image;
    ThemeStage stage;
    std::map<QString, QImage> icons;
    std::map<QString, IconPlan> plans;
    qint64 milliseconds = 0;
    QStringList warnings;
};

class ThemeEngine {
public:
    explicit ThemeEngine(std::unique_ptr<Renderer> renderer);

    Renderer &renderer() { return *m_renderer; }
    RendererInfo rendererInfo() const { return m_renderer->info(); }

    ThemeStage stage(const Recipe &recipe);
    QImage wallpaper(const Recipe &recipe, const QSize &size, const ScrimSpec &scrim);
    // Icônes des emplacements activés, à la taille donnée par sizeFor.
    std::map<QString, QImage> icons(const Recipe &recipe, const ThemeStage &stage,
                                    const std::function<int(const IconSlot &)> &sizeFor,
                                    std::map<QString, IconPlan> *plans = nullptr, const CancelFn &cancel = {});
    // iconScale : taille des icônes rendues pour l'aperçu, en multiple de leur
    // taille d'affichage (0 : taille d'export, comme OSAI qui réduit le PNG).
    PreviewResult preview(const Recipe &recipe, PreviewScene scene, const QSize &size, double iconScale = 0.0,
                          const CancelFn &cancel = {});

    void clearCaches();

private:
    QImage croppedSource(const Recipe &recipe, QString *error);
    QImage passthroughIcon(const QString &file, int size);

    std::unique_ptr<Renderer> m_renderer;
    QHash<QByteArray, QImage> m_sources;
    QHash<QByteArray, ThemeStage> m_stages;
    QHash<QByteArray, QImage> m_wallpapers;
    QHash<QByteArray, QImage> m_icons;
    QHash<QByteArray, IconPlan> m_plans;
};

// Taille d'export d'une icône (256/512/1024 selon les réglages).
int exportIconSize(const Recipe &recipe, const IconSlot &slot);

} // namespace ligt
