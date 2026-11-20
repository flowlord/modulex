#include "RenderService.h"

#include <QThread>

namespace ligt {

RenderService::RenderService(RendererPreference preference, QObject *parent) : QObject(parent), m_preference(preference)
{
    qRegisterMetaType<ligt::RecipePtr>();
    qRegisterMetaType<ligt::PreviewOutcomePtr>();
    qRegisterMetaType<ligt::BuildResultPtr>();
}

RenderService::~RenderService() = default;

void RenderService::initialize()
{
    // Le travail CPU restant (encodage, analyse) ne doit pas gêner l'interface.
    QThread::currentThread()->setPriority(QThread::LowPriority);
    QString log;
    m_engine = std::make_unique<ThemeEngine>(createRenderer(m_preference, &log));
    const RendererInfo info = m_engine->rendererInfo();
    emit rendererReady(info.name, info.gpu, log);
}

void RenderService::requestPreview(RecipePtr recipe, int scene, QSize size, quint64 generation)
{
    m_pending = Request{std::move(recipe), scene, size, generation};
    if (!m_scheduled) {
        m_scheduled = true;
        // Placé après les demandes déjà en file : seule la dernière est rendue.
        QMetaObject::invokeMethod(this, &RenderService::processPending, Qt::QueuedConnection);
    }
}

void RenderService::processPending()
{
    m_scheduled = false;
    if (!m_pending || !m_engine)
        return;
    const Request req = *m_pending;
    m_pending.reset();
    const quint64 gen = req.generation;
    auto cancel = [this, gen]() { return m_latest.load() > gen; };
    // Aperçu interactif : icônes à 2,5 × (GPU) ou 2 × (CPU) leur taille d'affichage
    // dans OSAI, assez pour un écran haute densité, 8 × moins de pixels à relire
    // et réduire qu'à la taille d'export. L'export garde la pleine définition.
    const double iconScale = m_engine->rendererInfo().gpu ? 2.5 : 2.0;
    PreviewResult r = m_engine->preview(*req.recipe, static_cast<PreviewScene>(req.scene), req.size, iconScale, cancel);
    if (cancel() || r.image.isNull())
        return;
    auto out = std::make_shared<PreviewOutcome>();
    out->generation = gen;
    out->image = std::move(r.image);
    out->palette = r.stage.palette;
    out->icons = std::move(r.icons);
    for (const auto &[slot, plan] : r.plans)
        out->inkContrast[slot] = plan.inkContrast;
    out->milliseconds = r.milliseconds;
    out->warnings = r.warnings;
    emit previewReady(out);
}

void RenderService::requestExport(RecipePtr recipe, QString path)
{
    if (!m_engine)
        return;
    auto result = std::make_shared<BuildResult>(buildTheme(*m_engine, *recipe, path, [this](int done, int total, const QString &step) {
        emit exportProgress(done, total, step);
    }));
    emit exportFinished(result);
}

} // namespace ligt
