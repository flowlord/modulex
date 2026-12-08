// ligt-cli — LIGT en ligne de commande : construction de Them, validation
// selon OSAI 22, aperçus, palettes et icônes. Même moteur que l'application.
#include "IconSlots.h"
#include "OsaiFormat.h"
#include "PaletteSolver.h"
#include "Params.h"
#include "PreviewComposer.h"
#include "Randomizer.h"
#include "Recipe.h"
#include "RendererFactory.h"
#include "ThemeEngine.h"
#include "ThemePackage.h"
#include "ThemeValidator.h"

#include <QCommandLineParser>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTextStream>
#include <cstdio>

using namespace ligt;

namespace {

QTextStream &out()
{
    static QTextStream s(stdout);
    return s;
}
QTextStream &err()
{
    static QTextStream s(stderr);
    return s;
}

std::optional<Recipe> loadRecipe(const QCommandLineParser &p, const QString &path)
{
    Recipe r = Recipe::defaults();
    if (!path.isEmpty()) {
        QString e;
        QStringList warnings;
        const auto loaded = path.endsWith(QLatin1String(".them"), Qt::CaseInsensitive)
                                ? importTheme(path, QDir::temp().filePath(QStringLiteral("ligt-import")), &warnings, &e)
                                : Recipe::load(path, &e, &warnings);
        if (!loaded) {
            err() << "Error: " << e << Qt::endl;
            return std::nullopt;
        }
        r = *loaded;
        for (const QString &w : warnings)
            err() << "Warning: " << w << Qt::endl;
    }
    // Effets tirés au hasard (bouton « Aléatoire ») avant les --set, qui priment.
    if (p.isSet(QStringLiteral("random-effects"))) {
        bool ok = false;
        const quint64 seed = p.value(QStringLiteral("random-effects")).toULongLong(&ok);
        if (!ok) {
            err() << "Invalid seed for --random-effects: " << p.value(QStringLiteral("random-effects")) << Qt::endl;
            return std::nullopt;
        }
        r.params = randomizeEffects(r.params, seed);
    }
    for (const QString &kv : p.values(QStringLiteral("set"))) {
        const int eq = kv.indexOf(QLatin1Char('='));
        const QString key = kv.left(eq), value = kv.mid(eq + 1);
        QString e;
        if (key == QLatin1String("id"))
            r.meta.id = value;
        else if (key == QLatin1String("name"))
            r.meta.name = value;
        else if (key == QLatin1String("author"))
            r.meta.author = value;
        else if (key == QLatin1String("wallpaper"))
            r.wallpaperFile = QFileInfo(value).absoluteFilePath();
        else if (key == QLatin1String("logo"))
            r.logoFile = QFileInfo(value).absoluteFilePath();
        else if (key.startsWith(QLatin1String("pin."))) {
            const auto t = tokenFromKey(key.mid(4));
            const auto c = color::fromHex(value);
            if (!t || !c) {
                err() << "Invalid pinned color: " << kv << Qt::endl;
                return std::nullopt;
            }
            r.pins[*t] = *c;
        } else if (eq <= 0 || !r.params.setFromText(key, value, &e)) {
            err() << "Setting rejected: " << kv << (e.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(e)) << Qt::endl;
            return std::nullopt;
        }
    }
    return r;
}

QSize parseSize(const QString &s, const QSize &def)
{
    const QStringList parts = s.toLower().split(QLatin1Char('x'));
    if (parts.size() != 2)
        return def;
    const int w = parts[0].toInt(), h = parts[1].toInt();
    return (w >= 320 && h >= 240 && w <= 7680 && h <= 4320) ? QSize(w, h) : def;
}

void printPalette(const SolvedPalette &sp)
{
    out() << "Polarity: " << (sp.light ? "light (Fit background)" : "dark (Crop background)") << Qt::endl;
    for (int i = 0; i < kTokenCount; ++i)
        out() << QStringLiteral("  %1 %2  %3").arg(QString::fromLatin1(tokenKey(tokenAt(i))), -15).arg(color::toHex(sp.palette.c[size_t(i)]), -10).arg(tokenLabel(tokenAt(i)))
              << Qt::endl;
    out() << "Readability scrim: " << int(sp.scrim.amount * 100) << " % (XMB), " << int(sp.scrim.statusAmount * 100)
          << " % (status bar)" << Qt::endl;
    out() << "Contrastes :" << Qt::endl;
    for (const ContrastResult &r : sp.report.results)
        out() << QStringLiteral("  [%1] %2  %3:1 (required %4:1)")
                     .arg(r.passed ? QStringLiteral("OK") : QStringLiteral("FAIL"), -5)
                     .arg(r.rule.label, -58)
                     .arg(QString::number(r.measured, 'f', 2), 6)
                     .arg(QString::number(r.required, 'f', 1))
              << Qt::endl;
    for (const QString &n : sp.notes)
        out() << "• " << n << Qt::endl;
}

void printValidation(const ValidationReport &v)
{
    out() << v.summary() << Qt::endl;
    out() << "  id " << v.themeId << " · format " << v.formatVersion << " · shell_major " << v.shellMajor << " · "
          << v.files.size() << " files · " << v.archiveBytes << " bytes" << Qt::endl;
    out() << "  SHA-256 " << v.sha256 << Qt::endl;
    for (const ValidationIssue &i : v.issues)
        out() << "  [" << severityLabel(i.severity) << "] " << i.message << Qt::endl;
}

QJsonObject validationJson(const ValidationReport &v)
{
    QJsonArray issues;
    for (const ValidationIssue &i : v.issues)
        issues.append(QJsonObject{{QStringLiteral("severity"), severityLabel(i.severity)},
                                  {QStringLiteral("code"), i.code},
                                  {QStringLiteral("message"), i.message}});
    return {{QStringLiteral("accepted"), v.accepted()}, {QStringLiteral("id"), v.themeId},
            {QStringLiteral("shell_major"), v.shellMajor}, {QStringLiteral("sha256"), v.sha256},
            {QStringLiteral("bytes"), qint64(v.archiveBytes)}, {QStringLiteral("issues"), issues},
            {QStringLiteral("files"), QJsonArray::fromStringList(v.files)}};
}

} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const int embeddedFonts = installPreviewFonts();
    QCoreApplication::setApplicationName(QStringLiteral("ligt-cli"));
    QCoreApplication::setApplicationVersion(QStringLiteral(LIGT_VERSION));
    QCommandLineParser p;
    p.setApplicationDescription(QStringLiteral(
        "LIGT — Internal Theme Generator for OSAI (formerly Modulex)\n\n"
        "Commands:\n"
        "  build <project|.them> [-o output.them]   build and validate a theme\n"
        "  validate <file.them> [--json]           check against OSAI 22\n"
        "  preview <project> -o image.png          render a preview (--scene, --size)\n"
        "  palette <project>                       opposite colors and contrasts\n"
        "  icons <project> -o folder               icons at export size\n"
        "  new -o project.ligt.json                default project\n"
        "  import <file.them> -o project.ligt.json\n"
        "  params                                  list the settings (--set key=value)\n"
        "  info                                    rendering engine (GPU)"));
    p.addHelpOption();
    p.addVersionOption();
    p.addPositionalArgument(QStringLiteral("commande"), QStringLiteral("build, validate, preview, palette, icons, new, import, params, info"));
    p.addPositionalArgument(QStringLiteral("input"), QStringLiteral("project .ligt.json or package .them"));
    p.addOption({{QStringLiteral("o"), QStringLiteral("output")}, QStringLiteral("Output file or folder."), QStringLiteral("path")});
    p.addOption({QStringLiteral("set"), QStringLiteral("Setting key=value (repeatable; id, name, author, wallpaper, logo, pin.<token>)."), QStringLiteral("key=value")});
    p.addOption({QStringLiteral("random-effects"),
                 QStringLiteral("Random effects (shape, material, light, pictogram, shadow, filter), like the "
                                "Random button: same seed, same result. --set options are applied afterwards."),
                 QStringLiteral("seed")});
    p.addOption({QStringLiteral("scene"), QStringLiteral("Preview scene: settings, power, user, dialog, notifications, gallery, icons, legibility."), QStringLiteral("scene"), QStringLiteral("settings")});
    p.addOption({QStringLiteral("size"), QStringLiteral("Preview size, e.g. 1920x1080."), QStringLiteral("LxH"), QStringLiteral("1280x720")});
    p.addOption({QStringLiteral("renderer"), QStringLiteral("auto (high-performance GPU), eco, warp or cpu."), QStringLiteral("engine"), QStringLiteral("auto")});
    p.addOption({QStringLiteral("json"), QStringLiteral("JSON output (validate, build).")});
    p.addOption({QStringLiteral("report"), QStringLiteral("Writes the JSON build report."), QStringLiteral("file")});
    p.process(app);

    const QStringList args = p.positionalArguments();
    if (args.isEmpty())
        p.showHelp(1);
    const QString cmd = args.first();
    const QString input = args.value(1);

    if (cmd == QLatin1String("params")) {
        QString group;
        for (const ParamDesc &d : paramSchema()) {
            if (d.group != group) {
                group = d.group;
                out() << Qt::endl << "== " << group << Qt::endl;
            }
            QString range;
            if (d.type == ParamType::Choice) {
                QStringList keys;
                for (const ParamChoice &c : d.choices)
                    keys << c.key;
                range = keys.join(QLatin1Char('|')) + QStringLiteral(" (default ") + d.choices[size_t(d.def)].key + QLatin1Char(')');
            } else if (d.type == ParamType::Bool) {
                range = d.def != 0.0 ? QStringLiteral("true|false (default true)") : QStringLiteral("true|false (default false)");
            } else if (d.type == ParamType::Color) {
                range = QStringLiteral("#RRGGBB (default %1)").arg(d.defColor);
            } else {
                range = QStringLiteral("%1 … %2 %3 (default %4)").arg(d.min).arg(d.max).arg(d.unit).arg(d.def);
            }
            out() << QStringLiteral("  %1 %2  %3").arg(d.key, -20).arg(d.label, -46).arg(range) << Qt::endl;
        }
        return 0;
    }

    if (cmd == QLatin1String("validate")) {
        const ValidationReport v = validateThemeFile(input);
        if (p.isSet(QStringLiteral("json")))
            out() << QJsonDocument(validationJson(v)).toJson(QJsonDocument::Indented);
        else
            printValidation(v);
        return v.accepted() ? 0 : 2;
    }

    if (cmd == QLatin1String("new")) {
        Recipe r = Recipe::defaults();
        const auto loaded = loadRecipe(p, QString());
        if (!loaded)
            return 1;
        r = *loaded;
        const QString path = p.value(QStringLiteral("output")).isEmpty() ? QStringLiteral("project.ligt.json") : p.value(QStringLiteral("output"));
        QString e;
        if (!r.save(path, &e)) {
            err() << "Error: " << e << Qt::endl;
            return 1;
        }
        out() << "Project written: " << QFileInfo(path).absoluteFilePath() << Qt::endl;
        return 0;
    }

    QString log;
    ThemeEngine engine(createRenderer(rendererPreferenceFromString(p.value(QStringLiteral("renderer"))), &log));
    if (!log.isEmpty())
        err() << log;

    if (cmd == QLatin1String("info")) {
        const RendererInfo i = engine.rendererInfo();
        out() << "LIGT " << LIGT_VERSION << Qt::endl << "Rendu : " << i.name << (i.gpu ? " (GPU)" : "") << Qt::endl;
        out() << "Target: OSAI " << osai::kShellMajor << " — format .them 2, shell_major " << osai::kShellMajor
              << ", cible " << osai::kTarget << " (compatible OSAI 21 : shell_major " << osai::kCompatShellMajor << ", cible "
              << osai::kCompatTarget << ")" << Qt::endl;
        const QString font = previewFontFamily();
        // Faces intégrées servant les graisses du QML d'OSAI (normal, DemiBold,
        // Bold), vérifiées sur les fichiers : « Regular / Medium / Bold ».
        const QStringList faces = previewFontFaces();
        out() << "Preview font: " << font
              << (embeddedFonts > 0 && font == QLatin1String("Ubuntu") ? " (OSAI font, embedded)" : "")
              << (faces.isEmpty() ? QString() : QStringLiteral(" — ") + faces.join(QStringLiteral(" / "))) << Qt::endl;
        return 0;
    }

    const auto recipe = loadRecipe(p, input);
    if (!recipe)
        return 1;

    if (cmd == QLatin1String("import")) {
        const QString path = p.value(QStringLiteral("output")).isEmpty() ? QStringLiteral("import.ligt.json") : p.value(QStringLiteral("output"));
        QString e;
        if (!recipe->save(path, &e)) {
            err() << "Error: " << e << Qt::endl;
            return 1;
        }
        out() << "Project written: " << QFileInfo(path).absoluteFilePath() << Qt::endl;
        return 0;
    }

    if (cmd == QLatin1String("palette")) {
        printPalette(engine.stage(*recipe).palette);
        return 0;
    }

    if (cmd == QLatin1String("preview")) {
        const QString path = p.value(QStringLiteral("output")).isEmpty() ? QStringLiteral("apercu.png") : p.value(QStringLiteral("output"));
        // GPU : icônes à la taille d'export réduites comme dans OSAI ; CPU : 2 × l'affichage.
        const double iconScale = engine.rendererInfo().gpu ? 0.0 : 2.0;
        const PreviewResult r = engine.preview(*recipe, sceneFromKey(p.value(QStringLiteral("scene"))),
                                               parseSize(p.value(QStringLiteral("size")), QSize(1280, 720)), iconScale);
        for (const QString &w : r.warnings)
            err() << "Warning: " << w << Qt::endl;
        if (!r.image.save(path)) {
            err() << "Cannot write: " << path << Qt::endl;
            return 1;
        }
        out() << "Preview '" << sceneLabel(sceneFromKey(p.value(QStringLiteral("scene")))) << "' written in " << r.milliseconds
              << " ms : " << QFileInfo(path).absoluteFilePath() << Qt::endl;
        return 0;
    }

    if (cmd == QLatin1String("icons")) {
        const QString dir = p.value(QStringLiteral("output")).isEmpty() ? QStringLiteral("icons") : p.value(QStringLiteral("output"));
        QDir().mkpath(dir);
        const ThemeStage st = engine.stage(*recipe);
        QElapsedTimer t;
        t.start();
        const auto icons = engine.icons(*recipe, st, [&](const IconSlot &s) { return exportIconSize(*recipe, s); });
        for (const auto &[slot, img] : icons)
            img.save(QDir(dir).filePath(slot + QStringLiteral(".png")));
        out() << icons.size() << " icons in " << t.elapsed() << " ms in " << QFileInfo(dir).absoluteFilePath() << Qt::endl;
        return 0;
    }

    if (cmd == QLatin1String("build")) {
        QString path = p.value(QStringLiteral("output"));
        if (path.isEmpty())
            path = recipe->meta.id.trimmed().toLower() + QStringLiteral(".them");
        const BuildResult r = buildTheme(engine, *recipe, path, [](int done, int total, const QString &step) {
            err() << QStringLiteral("[%1/%2] %3").arg(done).arg(total).arg(step) << Qt::endl;
        });
        if (!p.value(QStringLiteral("report")).isEmpty()) {
            QJsonObject rep{{QStringLiteral("ok"), r.ok}, {QStringLiteral("path"), QFileInfo(r.path).absoluteFilePath()},
                            {QStringLiteral("error"), r.error}, {QStringLiteral("seconds"), r.seconds},
                            {QStringLiteral("renderer"), engine.rendererInfo().name},
                            {QStringLiteral("validation"), validationJson(r.validation)},
                            {QStringLiteral("warnings"), QJsonArray::fromStringList(r.warnings)}};
            QJsonObject colors;
            for (int i = 0; i < kTokenCount; ++i)
                colors.insert(QString::fromLatin1(tokenKey(tokenAt(i))), color::toHex(r.palette.palette.c[size_t(i)]));
            rep.insert(QStringLiteral("colors"), colors);
            QJsonArray contrast;
            for (const ContrastResult &c : r.palette.report.results)
                contrast.append(QJsonObject{{QStringLiteral("id"), c.rule.id}, {QStringLiteral("measured"), c.measured},
                                            {QStringLiteral("required"), c.required}, {QStringLiteral("passed"), c.passed}});
            rep.insert(QStringLiteral("contrast"), contrast);
            QFile f(p.value(QStringLiteral("report")));
            if (f.open(QIODevice::WriteOnly))
                f.write(QJsonDocument(rep).toJson(QJsonDocument::Indented));
        }
        if (!r.ok) {
            err() << "Failure: " << r.error << Qt::endl;
            return 2;
        }
        printValidation(r.validation);
        for (const QString &w : r.warnings)
            out() << "Warning: " << w << Qt::endl;
        out() << "Theme written in " << QString::number(r.seconds, 'f', 2) << " s (" << engine.rendererInfo().name << ") : "
              << QFileInfo(r.path).absoluteFilePath() << Qt::endl;
        return 0;
    }

    err() << "Commande inconnue : " << cmd << Qt::endl;
    return 1;
}
