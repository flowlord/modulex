#include "ThemePackage.h"

#include "IconSlots.h"
#include "OsaiFormat.h"
#include "WallpaperFactory.h"
#include "Zip.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QThread>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentMap>

namespace ligt {

namespace {

QByteArray encodeImage(const QImage &img, const char *format, int quality = -1)
{
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    QImageWriter w(&buf, format);
    if (quality >= 0)
        w.setQuality(quality);
    if (qstrcmp(format, "jpg") == 0) {
        w.setOptimizedWrite(true);
        w.setProgressiveScanWrite(true);
    }
    if (!w.write(img))
        return {};
    return bytes;
}

bool targetsOsai25(const Recipe &recipe)
{
    return recipe.params.choice(QStringLiteral("osai_version")) == QLatin1String("osai25");
}

} // namespace

bool manifestCompatMode(const Recipe &recipe)
{
    return recipe.params.choice(QStringLiteral("osai_version")) == QLatin1String("osai21");
}

QByteArray themeManifest(const Recipe &recipe, const Palette &palette, const QString &background, const QString &preview)
{
    QJsonObject colors;
    for (int i = 0; i < kTokenCount; ++i)
        colors.insert(QString::fromLatin1(tokenKey(tokenAt(i))), color::toHex(palette.c[size_t(i)]));
    // Seuls les 12 jetons lus par OSAI 22 (ThemeManager::styleFor) sont écrits :
    // l'ancien alias « onAccent » n'est jamais lu (OSAI lit « accentText »).
    const bool compat = manifestCompatMode(recipe);
    QJsonObject m;
    m.insert(QStringLiteral("format"), QString::fromLatin1(osai::kFormat));
    m.insert(QStringLiteral("format_version"), osai::kFormatVersion);
    m.insert(QStringLiteral("shell_major"), compat ? osai::kCompatShellMajor : (targetsOsai25(recipe) ? osai::kShellMajor : 22));
    m.insert(QStringLiteral("target"), QString::fromLatin1(compat ? osai::kCompatTarget : osai::kTarget));
    m.insert(QStringLiteral("id"), recipe.meta.id.trimmed().toLower());
    m.insert(QStringLiteral("name"), recipe.meta.name.trimmed());
    if (!recipe.meta.author.trimmed().isEmpty())
        m.insert(QStringLiteral("author"), recipe.meta.author.trimmed());
    if (!recipe.meta.description.trimmed().isEmpty())
        m.insert(QStringLiteral("description"), recipe.meta.description.trimmed());
    m.insert(QStringLiteral("background"), background);
    m.insert(QStringLiteral("preview"), preview);
    m.insert(QStringLiteral("icon_extension"), targetsOsai25(recipe) ? QStringLiteral("webp") : QStringLiteral("png"));
    m.insert(QStringLiteral("colors"), colors);
    m.insert(QStringLiteral("generator"), QStringLiteral("LIGT " LIGT_VERSION));
    return QJsonDocument(m).toJson(QJsonDocument::Indented);
}

BuildResult buildTheme(ThemeEngine &engine, const Recipe &recipeIn, const QString &outputPath, const ProgressFn &progress,
                       const CancelFn &cancel)
{
    QElapsedTimer timer;
    timer.start();
    BuildResult res;
    res.path = outputPath;
    auto fail = [&](const QString &m) {
        res.ok = false;
        res.error = m;
        res.seconds = timer.elapsed() / 1000.0;
        return res;
    };
    auto cancelled = [&]() { return cancel && cancel(); };
    Recipe recipe = recipeIn;
    recipe.meta.id = recipe.meta.id.trimmed().toLower();
    if (const QString e = recipe.metaError(); !e.isEmpty())
        return fail(e);
    if (!outputPath.endsWith(QStringLiteral(".them"), Qt::CaseInsensitive))
        return fail(QStringLiteral("The output must use the .them extension."));

    const int totalSteps = 6;
    auto step = [&](int n, const QString &s) {
        if (progress)
            progress(n, totalSteps, s);
    };

    // 1. Analyse du fond et couleurs opposées.
    step(0, QStringLiteral("Analyzing the background and opposite colors"));
    const ThemeStage st = engine.stage(recipe);
    res.palette = st.palette;
    if (!st.sourceError.isEmpty())
        res.warnings << st.sourceError;
    if (cancelled())
        return fail(QStringLiteral("Export cancelled."));

    // 2. Fond d'écran (16:9, voile compris).
    step(1, QStringLiteral("Wallpaper"));
    const QSize bgSize = exportBackgroundSize(recipe);
    const QImage wall = engine.wallpaper(recipe, bgSize, st.palette.scrim);
    const bool png = recipe.params.choice(QStringLiteral("export_bg_format")) == QLatin1String("png");
    const QString bgName = png ? QStringLiteral("background/background.png") : QStringLiteral("background/background.jpg");
    const QByteArray bgBytes = png ? encodeImage(wall, "png") : encodeImage(wall, "jpg", recipe.params.integer(QStringLiteral("export_jpeg_quality")));
    if (bgBytes.isEmpty())
        return fail(QStringLiteral("Cannot encode the wallpaper."));
    if (cancelled())
        return fail(QStringLiteral("Export cancelled."));

    // 3. Icônes au format d'export (rendu GPU groupé), puis encodage PNG parallèle.
    step(2, QStringLiteral("Icons"));
    std::map<QString, IconPlan> plans;
    const std::map<QString, QImage> icons = engine.icons(recipe, st, [&](const IconSlot &s) { return exportIconSize(recipe, s); },
                                                         &plans, cancel);
    if (cancelled())
        return fail(QStringLiteral("Export cancelled."));
    for (const QString &req : osai::requiredIcons())
        if (!icons.count(req))
            return fail(QStringLiteral("Required icon not produced: %1").arg(req));
    std::vector<std::pair<QString, QImage>> list(icons.begin(), icons.end());
    QThreadPool pool;
    pool.setMaxThreadCount(std::max(1, QThread::idealThreadCount() - 1));
    const bool modern = targetsOsai25(recipe);
    const QList<QByteArray> encoded = QtConcurrent::blockingMapped<QList<QByteArray>>(
        &pool, list, [modern](const std::pair<QString, QImage> &e) { return encodeImage(e.second, modern ? "webp" : "png", modern ? 100 : -1); });
    for (const auto &[slot, plan] : plans) {
        const auto it = icons.find(slot);
        if (it != icons.end() && plan.glyphStyle != 0)
            res.glyphContrast[slot] = measuredGlyphContrast(it->second, plan.job.glyph, plan.plateMean);
        if (!plan.error.isEmpty())
            res.warnings << QStringLiteral("%1 : %2").arg(slot, plan.error);
    }
    for (const auto &[slot, k] : res.glyphContrast)
        if (k > 0.0f && k < 3.0f)
            res.warnings << QStringLiteral("Icon %1: pictogram with low contrast on its plate (%2:1, 3:1 recommended).")
                                .arg(slot)
                                .arg(QString::number(k, 'f', 2));
    if (cancelled())
        return fail(QStringLiteral("Export cancelled."));

    // 4. Aperçu de la galerie (960 × 540, comme la vignette d'OSAI).
    step(3, QStringLiteral("Preview"));
    const PreviewScene scene = sceneFromKey(recipe.params.choice(QStringLiteral("preview_scene")));
    const PreviewResult pr = engine.preview(recipe, scene, QSize(1280, 720), 0.0, cancel);
    const QImage previewImg = pr.image.scaled(960, 540, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const QByteArray previewBytes = encodeImage(previewImg.convertToFormat(QImage::Format_RGB32), "jpg", 90);
    if (previewBytes.isEmpty())
        return fail(QStringLiteral("Cannot encode the preview."));

    // 5. Paquet : manifeste, fond, aperçu, icônes, projet LIGT.
    step(4, QStringLiteral("Package .them"));
    ZipWriter zip;
    QString err;
    const QString previewName = QStringLiteral("background/preview.jpg");
    auto add = [&](const QString &name, const QByteArray &data) {
        if (!zip.add(name, data, &err))
            return false;
        res.files << name;
        return true;
    };
    if (!add(QStringLiteral("theme.json"), themeManifest(recipe, st.palette.palette, bgName, previewName))
        || !add(bgName, bgBytes) || !add(previewName, previewBytes))
        return fail(err);
    for (size_t i = 0; i < list.size() && i < size_t(encoded.size()); ++i) {
        if (encoded[qsizetype(i)].isEmpty())
            return fail(QStringLiteral("Cannot encode icon: %1").arg(list[i].first));
        if (!add(QStringLiteral("icons/%1.%2").arg(list[i].first, modern ? QStringLiteral("webp") : QStringLiteral("png")), encoded[qsizetype(i)]))
            return fail(err);
    }
    if (modern) {
        // Include the official artwork, including both logos and the
        // stock wallpaper. The user's wallpaper and styled icons remain active.
        const QDir catalog(QStringLiteral(":/osai25"));
        const QStringList assets = catalog.entryList(QDir::Files, QDir::Name);
        if (!assets.contains(QStringLiteral("manifest.json")))
            return fail(QStringLiteral("The OSAI 25 image resources are unavailable."));
        for (const QString &name : assets) {
            QFile file(catalog.filePath(name));
            if (!file.open(QIODevice::ReadOnly))
                return fail(file.errorString());
            const QByteArray bytes = file.readAll();
            if (!add(QStringLiteral("images/") + name, bytes))
                return fail(err);
            // ThemeManager looks up logical keys in icons/, including SM1 and
            // logo. Supply the official artwork when the project has no override.
            QString key = QFileInfo(name).completeBaseName();
            if (name == QLatin1String("osai_logo.webp"))
                key = QStringLiteral("logo");
            else if (name == QLatin1String("setting_account.webp") && recipe.params.flag(QStringLiteral("set_submenus")))
                key = QStringLiteral("SM1");
            else
                continue;
            if (name.endsWith(QLatin1String(".webp")) && !icons.count(key)
                && !add(QStringLiteral("icons/%1.webp").arg(key), bytes))
                return fail(err);
        }
    }
    if (recipe.params.flag(QStringLiteral("include_recipe"))) {
        // Projet autonome : source du fond recadrée et fichiers importés joints.
        Recipe embedded = recipe;
        if (!recipe.wallpaperFile.isEmpty() && WallpaperFactory(recipe).sourceMode() == QLatin1String("image")) {
            QString e;
            const QImage src = loadWallpaperCropped(recipe.wallpaperFile, recipe.params.real(QStringLiteral("wall_focus_x")) / 100.0,
                                                    recipe.params.real(QStringLiteral("wall_focus_y")) / 100.0,
                                                    recipe.params.real(QStringLiteral("wall_zoom")) / 100.0, &e);
            if (!src.isNull()) {
                const QImage capped = src.width() > 3840 ? src.scaledToWidth(3840, Qt::SmoothTransformation) : src;
                if (add(QStringLiteral("ligt/source.jpg"), encodeImage(capped.convertToFormat(QImage::Format_RGB32), "jpg", 92))) {
                    embedded.wallpaperFile = QStringLiteral("source.jpg");
                    embedded.params.reset(QStringLiteral("wall_focus_x"));
                    embedded.params.reset(QStringLiteral("wall_focus_y"));
                    embedded.params.reset(QStringLiteral("wall_zoom"));
                }
            }
        }
        for (auto &[slot, ov] : embedded.glyphs) {
            if (ov.file.isEmpty())
                continue;
            QFile f(ov.file);
            const QString suffix = QFileInfo(ov.file).suffix().toLower();
            const QString name = QStringLiteral("ligt/glyphs/%1.%2").arg(slot, suffix.isEmpty() ? QStringLiteral("bin") : suffix);
            if (f.open(QIODevice::ReadOnly) && f.size() < 8 * 1024 * 1024 && add(name, f.readAll()))
                ov.file = name.mid(5);
        }
        if (!embedded.logoFile.isEmpty()) {
            QFile f(embedded.logoFile);
            const QString name = QStringLiteral("ligt/logo.%1").arg(QFileInfo(embedded.logoFile).suffix().toLower());
            if (f.open(QIODevice::ReadOnly) && f.size() < 8 * 1024 * 1024 && add(name, f.readAll()))
                embedded.logoFile = name.mid(5);
        }
        QJsonObject o = embedded.toJson();
        if (!add(QStringLiteral("ligt/recipe.json"), QJsonDocument(o).toJson(QJsonDocument::Indented)))
            return fail(err);
    }
    const QByteArray archive = zip.finish();
    if (quint64(archive.size()) > osai::kArchiveLimit)
        return fail(QStringLiteral("The package exceeds 100 MiB: reduce the wallpaper or icon resolution."));

    // 6. Validation selon OSAI 22, puis écriture atomique.
    step(5, QStringLiteral("Validation OSAI"));
    res.validation = validateThemeBytes(archive, QFileInfo(outputPath).fileName());
    if (!res.validation.accepted()) {
        QStringList errors;
        for (const ValidationIssue &i : res.validation.issues)
            if (i.severity == Severity::Error)
                errors << i.message;
        return fail(QStringLiteral("Package rejected by OSAI validation: %1").arg(errors.join(QStringLiteral(" ; "))));
    }
    QDir().mkpath(QFileInfo(outputPath).absolutePath());
    QSaveFile out(outputPath);
    if (!out.open(QIODevice::WriteOnly) || out.write(archive) != archive.size() || !out.commit())
        return fail(QStringLiteral("Cannot write: %1").arg(out.errorString()));
    res.sha256 = res.validation.sha256;
    res.bytes = archive.size();
    res.ok = true;
    res.seconds = timer.elapsed() / 1000.0;
    step(6, QStringLiteral("Done"));
    return res;
}

std::optional<Recipe> importTheme(const QString &path, const QString &workDir, QStringList *warnings, QString *error)
{
    auto fail = [&](const QString &m) -> std::optional<Recipe> {
        if (error)
            *error = m;
        return std::nullopt;
    };
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || quint64(f.size()) > osai::kArchiveLimit)
        return fail(QStringLiteral("Unreadable package or larger than 100 MiB."));
    const QByteArray bytes = f.readAll();
    const ValidationReport report = validateThemeBytes(bytes, QFileInfo(path).fileName());
    if (!report.accepted() && warnings)
        *warnings << QStringLiteral("This package would be rejected by OSAI: %1").arg(report.summary());
    ZipReader zip;
    QString err;
    if (!zip.open(bytes, &err))
        return fail(err);
    const QString prefix = report.archivePrefix;
    auto readEntry = [&](const QString &name) -> std::optional<QByteArray> {
        const ZipEntry *e = zip.find(prefix + name);
        if (!e)
            return std::nullopt;
        return zip.read(*e, &err);
    };
    const QString dir = QDir(workDir).absoluteFilePath(QStringLiteral("%1-%2").arg(report.themeId.isEmpty() ? QStringLiteral("theme") : report.themeId,
                                                                                   report.sha256.left(12)));
    QDir().mkpath(dir);
    auto extract = [&](const QString &name) -> QString {
        const auto data = readEntry(name);
        if (!data)
            return {};
        const QString local = QDir(dir).absoluteFilePath(name);
        QDir().mkpath(QFileInfo(local).absolutePath());
        QSaveFile out(local);
        if (!out.open(QIODevice::WriteOnly) || out.write(*data) != data->size() || !out.commit())
            return {};
        return local;
    };

    if (const auto recipeJson = readEntry(QStringLiteral("ligt/recipe.json"))) {
        const QJsonDocument doc = QJsonDocument::fromJson(*recipeJson);
        if (doc.isObject()) {
            const QString ligtDir = QDir(dir).absoluteFilePath(QStringLiteral("ligt"));
            for (const ZipEntry &e : zip.entries()) {
                const QString rel = e.name.mid(prefix.size());
                if (rel.startsWith(QLatin1String("ligt/")) && !e.isDirectory())
                    extract(rel);
            }
            Recipe r = Recipe::fromJson(doc.object(), ligtDir, warnings);
            return r;
        }
    }

    // Thème quelconque : couleurs épinglées, fond importé, icônes telles quelles.
    const auto manifest = readEntry(QStringLiteral("theme.json"));
    if (!manifest)
        return fail(QStringLiteral("theme.json not found."));
    const QJsonObject m = QJsonDocument::fromJson(*manifest).object();
    Recipe r = Recipe::defaults();
    r.meta.id = m.value(QStringLiteral("id")).toString(r.meta.id);
    r.meta.name = m.value(QStringLiteral("name")).toString(r.meta.name);
    r.meta.author = m.value(QStringLiteral("author")).toString();
    r.meta.description = m.value(QStringLiteral("description")).toString();
    const QJsonObject colors = m.value(QStringLiteral("colors")).toObject();
    for (auto it = colors.constBegin(); it != colors.constEnd(); ++it) {
        const auto t = tokenFromKey(it.key());
        const auto c = color::fromHex(it.value().toString());
        if (t && c && it.key() != QLatin1String("onAccent"))
            r.pins[*t] = *c;
    }
    const QString bg = extract(m.value(QStringLiteral("background")).toString());
    if (!bg.isEmpty()) {
        r.wallpaperFile = bg;
        r.params.set(QStringLiteral("wall_source"), QStringLiteral("image"));
    }
    const QString ext = m.value(QStringLiteral("icon_extension")).toString(QStringLiteral("png")).toLower();
    // Anciens noms (SM1, SM14, SM17, SM26–SM28, SM11, alias) : jamais lus par
    // OSAI 22, ils ne sont pas repris.
    QStringList obsolete;
    for (const ZipEntry &e : zip.entries()) {
        const QString rel = e.name.mid(prefix.size());
        if (rel.startsWith(QLatin1String("icons/")) && !e.isDirectory() && osai::isObsoleteIconName(QFileInfo(rel).completeBaseName()))
            obsolete << rel;
    }
    if (!obsolete.isEmpty() && warnings)
        *warnings << QStringLiteral("Anciens fichiers non repris (jamais lus par OSAI 22) : %1").arg(obsolete.join(QStringLiteral(", ")));
    for (const IconSlot &slot : iconSlots()) {
        QString local = extract(QStringLiteral("icons/%1.%2").arg(slot.key, ext));
        if (local.isEmpty()) {
            QString stem = slot.key;
            if (slot.group == SlotGroup::Submenu) {
                const int number = slot.key.mid(2).toInt();
                const QString name = QString::fromLatin1(osai::submenuNames().at(size_t(number - 1)));
                stem = name == QLatin1String("search") ? name : QStringLiteral("setting_") + name;
            } else if (slot.group == SlotGroup::Logo) {
                stem = QStringLiteral("osai_logo");
            }
            const QString official = QStringLiteral(":/osai25/%1.webp").arg(stem);
            if (QFile::exists(official))
                local = official;
        }
        if (local.isEmpty())
            continue;
        if (slot.group == SlotGroup::Logo) {
            r.logoFile = local;
            continue;
        }
        GlyphOverride ov;
        ov.file = local;
        ov.passthrough = true;
        r.glyphs[slot.key] = ov;
    }
    r.params.set(QStringLiteral("set_agent"), r.glyphs.count(QStringLiteral("agent")) != 0);
    if (warnings)
        *warnings << QStringLiteral("Theme imported without a LIGT project: icons kept as they are, pinned colors.");
    return r;
}

} // namespace ligt
