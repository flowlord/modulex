#include "ThemeEngine.h"

#include "Filters.h"

#include "WallpaperFactory.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>

namespace ligt {

namespace {

QByteArray groupJson(const ParamValues &params, const QStringList &groups)
{
    QJsonObject o;
    const QJsonObject all = params.toJson();
    for (const ParamDesc &d : paramSchema())
        if (groups.contains(d.group) && all.contains(d.key))
            o.insert(d.key, all.value(d.key));
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

QByteArray fileStamp(const QString &path)
{
    if (path.isEmpty())
        return {};
    const QFileInfo fi(path);
    return path.toUtf8() + '|' + QByteArray::number(fi.size()) + '|' + QByteArray::number(fi.lastModified().toMSecsSinceEpoch());
}

QByteArray sha1(const QByteArray &a) { return QCryptographicHash::hash(a, QCryptographicHash::Sha1); }

} // namespace

int exportIconSize(const Recipe &recipe, const IconSlot &slot)
{
    const bool large = slot.displaySize >= 90.0;
    const QString v = recipe.params.choice(large ? QStringLiteral("export_icon_large") : QStringLiteral("export_icon_small"));
    return std::max(64, v.toInt());
}

ThemeEngine::ThemeEngine(std::unique_ptr<Renderer> renderer) : m_renderer(std::move(renderer)) {}

void ThemeEngine::clearCaches()
{
    m_sources.clear();
    m_stages.clear();
    m_wallpapers.clear();
    m_icons.clear();
    m_plans.clear();
}

QImage ThemeEngine::croppedSource(const Recipe &recipe, QString *error)
{
    const ParamValues &p = recipe.params;
    const QByteArray key = sha1(fileStamp(recipe.wallpaperFile) + '|' + QByteArray::number(p.real(QStringLiteral("wall_focus_x")))
                                + '|' + QByteArray::number(p.real(QStringLiteral("wall_focus_y"))) + '|'
                                + QByteArray::number(p.real(QStringLiteral("wall_zoom"))));
    const auto it = m_sources.constFind(key);
    if (it != m_sources.constEnd())
        return *it;
    QImage img = loadWallpaperCropped(recipe.wallpaperFile, p.real(QStringLiteral("wall_focus_x")) / 100.0,
                                      p.real(QStringLiteral("wall_focus_y")) / 100.0, p.real(QStringLiteral("wall_zoom")) / 100.0, error);
    if (m_sources.size() > 4)
        m_sources.clear();
    if (!img.isNull())
        m_sources.insert(key, img);
    return img;
}

ThemeStage ThemeEngine::stage(const Recipe &recipe)
{
    const WallpaperFactory wf(recipe);
    const bool image = wf.sourceMode() == QLatin1String("image");
    const QByteArray wallKey = sha1(groupJson(recipe.params, {QStringLiteral("Fond d'écran"), QStringLiteral("Filtres")}) + '|'
                                    + recipe.params.choice(QStringLiteral("polarity")).toUtf8() + '|'
                                    + (image ? fileStamp(recipe.wallpaperFile) : QByteArray()));
    QByteArray pins;
    for (const auto &[t, c] : recipe.pins)
        pins += QByteArray(tokenKey(t)) + '=' + color::toHex(c).toUtf8() + ';';
    const QByteArray key = sha1(wallKey + groupJson(recipe.params, {QStringLiteral("Couleurs")}) + pins);
    const auto it = m_stages.constFind(key);
    if (it != m_stages.constEnd())
        return *it;

    ThemeStage st;
    st.wallpaperKey = wallKey;
    // Le fond de travail est partagé par toutes les palettes du même fond.
    ThemeStage *same = nullptr;
    for (auto s = m_stages.begin(); s != m_stages.end(); ++s)
        if (s->wallpaperKey == wallKey) {
            same = &s.value();
            break;
        }
    if (same) {
        st.working = same->working;
        st.backdrop = same->backdrop;
        st.analysis = same->analysis;
        st.sourceError = same->sourceError;
    } else {
        QImage source;
        if (image)
            source = croppedSource(recipe, &st.sourceError);
        const WallJob job = wf.job(QSize(960, 540), source, nullptr);
        st.working = m_renderer->renderWallpaper(job);
        st.analysis = analyzeWallpaper(st.working);
        // Filtre sur le fond ET les icônes : le verre lit le fond non filtré, que
        // le filtre de l'icône transforme ensuite (sinon appliqué deux fois).
        if (filterActive(recipe.params, FilterTarget::Wallpaper) && filterActive(recipe.params, FilterTarget::Icons))
            st.backdrop = m_renderer->renderWallpaper(wf.job(QSize(960, 540), source, nullptr, false));
    }
    st.palette = solvePalette(recipe.paletteSettings(), &st.analysis);
    if (m_stages.size() > 16)
        m_stages.clear();
    m_stages.insert(key, st);
    return st;
}

QImage ThemeEngine::wallpaper(const Recipe &recipe, const QSize &size, const ScrimSpec &scrim)
{
    const ThemeStage st = stage(recipe);
    const QByteArray key = sha1(st.wallpaperKey + '|' + QByteArray::number(size.width()) + 'x' + QByteArray::number(size.height())
                                + '|' + QByteArray::number(scrim.amount) + '|' + QByteArray::number(scrim.statusAmount) + '|'
                                + color::toHex(scrim.color).toUtf8());
    const auto it = m_wallpapers.constFind(key);
    if (it != m_wallpapers.constEnd())
        return *it;
    const WallpaperFactory wf(recipe);
    QImage source;
    QString error;
    if (wf.sourceMode() == QLatin1String("image"))
        source = croppedSource(recipe, &error);
    const QImage img = m_renderer->renderWallpaper(wf.job(size, source, &scrim));
    if (m_wallpapers.size() > 6)
        m_wallpapers.clear();
    m_wallpapers.insert(key, img);
    return img;
}

QImage ThemeEngine::passthroughIcon(const QString &file, int size)
{
    QImageReader reader(file);
    reader.setAutoTransform(true);
    QImage img = reader.read();
    if (img.isNull())
        return {};
    return img.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

std::map<QString, QImage> ThemeEngine::icons(const Recipe &recipe, const ThemeStage &stage,
                                             const std::function<int(const IconSlot &)> &sizeFor,
                                             std::map<QString, IconPlan> *plans, const CancelFn &cancel)
{
    std::map<QString, QImage> out;
    IconFactory factory(recipe, stage.palette, &stage.analysis, &stage.backdrop);
    const QByteArray common = sha1(groupJson(recipe.params, {QStringLiteral("Forme"), QStringLiteral("Matière"), QStringLiteral("Lumière"),
                                                              QStringLiteral("Pictogramme"), QStringLiteral("Ombre")})
                                   + stage.wallpaperKey);
    std::vector<IconJob> jobs;
    std::vector<QString> jobSlots;
    std::vector<QByteArray> jobKeys;
    for (const IconSlot &slot : iconSlots()) {
        if (cancel && cancel())
            return {};
        if (!factory.slotEnabled(slot))
            continue;
        const int size = sizeFor(slot);
        const auto ov = recipe.glyphs.find(slot.key);
        if (slot.group == SlotGroup::Logo || (ov != recipe.glyphs.end() && ov->second.passthrough)) {
            const QString file = slot.group == SlotGroup::Logo ? recipe.logoFile : ov->second.file;
            const QImage img = passthroughIcon(file, size);
            if (!img.isNull())
                out[slot.key] = img;
            continue;
        }
        QByteArray key = common + factory.fingerprint(slot, size);
        for (int i = 0; i < kTokenCount; ++i)
            key += color::toHex(stage.palette.palette.c[size_t(i)]).toUtf8();
        key += QByteArray::number(stage.palette.scrim.amount);
        key = sha1(key);
        const auto hit = m_icons.constFind(key);
        if (hit != m_icons.constEnd()) {
            out[slot.key] = *hit;
            if (plans && m_plans.contains(key))
                (*plans)[slot.key] = m_plans.value(key);
            continue;
        }
        IconPlan plan = factory.plan(slot, size);
        jobs.push_back(plan.job);
        jobSlots.push_back(slot.key);
        jobKeys.push_back(key);
        if (plans)
            (*plans)[slot.key] = plan;
        plan.job.glyph = QImage(); // le plan mis en cache n'a pas besoin du masque
        plan.job.backdrop = QImage();
        m_plans.insert(key, plan);
    }
    if (!jobs.empty()) {
        QString error;
        const std::vector<QImage> imgs = m_renderer->renderIcons(jobs, &error);
        if (m_icons.size() + int(imgs.size()) > 600) {
            m_icons.clear();
            m_plans.clear();
        }
        for (size_t i = 0; i < imgs.size() && i < jobSlots.size(); ++i) {
            out[jobSlots[i]] = imgs[i];
            m_icons.insert(jobKeys[i], imgs[i]);
        }
    }
    return out;
}

PreviewResult ThemeEngine::preview(const Recipe &recipe, PreviewScene scene, const QSize &size, double iconScale,
                                   const CancelFn &cancel)
{
    QElapsedTimer timer;
    timer.start();
    PreviewResult r;
    r.stage = stage(recipe);
    if (!r.stage.sourceError.isEmpty())
        r.warnings << r.stage.sourceError;
    if (cancel && cancel())
        return r;
    const QImage wall = wallpaper(recipe, size, r.stage.palette.scrim);
    if (cancel && cancel())
        return r;
    auto sizeFor = [&](const IconSlot &slot) {
        if (iconScale <= 0.0)
            return exportIconSize(recipe, slot);
        return std::max(32, int(std::lround(slot.displaySize * iconScale)));
    };
    r.icons = icons(recipe, r.stage, sizeFor, &r.plans, cancel);
    if (cancel && cancel())
        return r;
    PreviewInput in;
    in.wallpaper = wall;
    in.palette = r.stage.palette.palette;
    in.icons = r.icons;
    in.themeName = recipe.meta.name;
    in.themeAuthor = recipe.meta.author;
    in.themeFile = QStringLiteral("~/.local/share/osai/themes/%1.them").arg(recipe.meta.id);
    in.size = size;
    in.scene = scene;
    in.analysis = &r.stage.analysis;
    in.scrim = r.stage.palette.scrim;
    if (scene == PreviewScene::Gallery) {
        PreviewInput g = in;
        g.scene = PreviewScene::Settings;
        g.size = QSize(1280, 720);
        g.wallpaper = wallpaper(recipe, g.size, r.stage.palette.scrim);
        in.galleryPreview = composePreview(g).scaled(860, 484, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    r.image = composePreview(in);
    for (const auto &[slot, plan] : r.plans)
        if (!plan.error.isEmpty())
            r.warnings << QStringLiteral("%1 : %2").arg(slot, plan.error);
    r.milliseconds = timer.elapsed();
    return r;
}

} // namespace ligt
