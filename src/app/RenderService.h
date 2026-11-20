// RenderService.h — rendu en tâche de fond pour l'interface : le moteur (GPU
// Direct3D 11) vit dans un thread dédié ; les demandes d'aperçu sont fusionnées
// (seule la plus récente est rendue) et une demande périmée est abandonnée
// entre deux étapes. Aucune boucle ni minuterie ne tourne au repos.
#pragma once

#include "RendererFactory.h"
#include "ThemeEngine.h"
#include "ThemePackage.h"

#include <QImage>
#include <QObject>
#include <QSize>
#include <atomic>
#include <memory>
#include <optional>

namespace ligt {

struct PreviewOutcome {
    quint64 generation = 0;
    QImage image;
    SolvedPalette palette;
    std::map<QString, QImage> icons;
    std::map<QString, float> inkContrast;
    qint64 milliseconds = 0;
    QStringList warnings;
};
using PreviewOutcomePtr = std::shared_ptr<const PreviewOutcome>;
using RecipePtr = std::shared_ptr<const Recipe>;
using BuildResultPtr = std::shared_ptr<const BuildResult>;

class RenderService : public QObject {
    Q_OBJECT
public:
    explicit RenderService(RendererPreference preference, QObject *parent = nullptr);
    ~RenderService() override;

    // Appelé depuis le thread de l'interface : rend les demandes plus anciennes caduques.
    void markLatest(quint64 generation) { m_latest.store(generation); }

public slots:
    void initialize();
    void requestPreview(ligt::RecipePtr recipe, int scene, QSize size, quint64 generation);
    void requestExport(ligt::RecipePtr recipe, QString path);

signals:
    void rendererReady(QString name, bool gpu, QString log);
    void previewReady(ligt::PreviewOutcomePtr outcome);
    void exportProgress(int done, int total, QString step);
    void exportFinished(ligt::BuildResultPtr result);

private:
    struct Request {
        RecipePtr recipe;
        int scene = 0;
        QSize size;
        quint64 generation = 0;
    };
    void processPending();

    RendererPreference m_preference;
    std::unique_ptr<ThemeEngine> m_engine;
    std::optional<Request> m_pending;
    bool m_scheduled = false;
    std::atomic<quint64> m_latest{0};
};

} // namespace ligt

Q_DECLARE_METATYPE(ligt::RecipePtr)
Q_DECLARE_METATYPE(ligt::PreviewOutcomePtr)
Q_DECLARE_METATYPE(ligt::BuildResultPtr)
