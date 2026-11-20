#include "Recipe.h"

#include "OsaiFormat.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>

namespace ligt {

Recipe Recipe::defaults()
{
    Recipe r;
    r.meta.author = QStringLiteral("OSAI");
    return r;
}

PaletteSettings Recipe::paletteSettings() const
{
    PaletteSettings s;
    const QString pol = params.choice(QStringLiteral("polarity"));
    s.polarity = pol == QLatin1String("light") ? Polarity::Light : pol == QLatin1String("dark") ? Polarity::Dark : Polarity::Auto;
    const QString h = params.choice(QStringLiteral("harmony"));
    s.harmony = h == QLatin1String("split")       ? Harmony::Split
                : h == QLatin1String("triadic")   ? Harmony::Triadic
                : h == QLatin1String("analogous") ? Harmony::Analogous
                : h == QLatin1String("mono")      ? Harmony::Monochrome
                                                  : Harmony::Opposite;
    if (params.flag(QStringLiteral("use_seed")))
        s.seedAccent = params.colorValue(QStringLiteral("seed"));
    s.level = params.choice(QStringLiteral("level")) == QLatin1String("aaa") ? ContrastLevel::AAA : ContrastLevel::AA;
    s.vividness = float(params.real(QStringLiteral("vividness")) / 100.0);
    s.pinned = pins;
    s.guarantee = params.flag(QStringLiteral("guarantee"));
    const QString sm = params.choice(QStringLiteral("scrim_mode"));
    s.scrim = sm == QLatin1String("off") ? ScrimMode::Off : sm == QLatin1String("manual") ? ScrimMode::Manual : ScrimMode::Auto;
    s.scrimManual = float(params.real(QStringLiteral("scrim_amount")) / 100.0);
    s.scrimMax = float(params.real(QStringLiteral("scrim_max")) / 100.0);
    return s;
}

QString Recipe::metaError() const
{
    static const QRegularExpression idPattern(QString::fromLatin1(osai::kIdPattern));
    const QString id = meta.id.trimmed().toLower();
    if (!idPattern.match(id).hasMatch())
        return QStringLiteral("Identifiant invalide : 2 à 64 caractères a-z, 0-9, « . », « _ » ou « - », "
                              "commençant par une lettre ou un chiffre.");
    if (id == QLatin1String(osai::kReservedId))
        return QStringLiteral("L'identifiant « original » est réservé par OSAI.");
    if (meta.name.trimmed().isEmpty())
        return QStringLiteral("Le nom du Them est obligatoire.");
    return {};
}

namespace {
QString relPath(const QString &path, const QString &baseDir)
{
    if (path.isEmpty() || baseDir.isEmpty())
        return path;
    const QString rel = QDir(baseDir).relativeFilePath(path);
    return rel.startsWith(QLatin1String("..")) ? QDir::fromNativeSeparators(path) : rel;
}
QString absPath(const QString &path, const QString &baseDir)
{
    if (path.isEmpty() || QDir::isAbsolutePath(path) || baseDir.isEmpty())
        return path;
    return QDir(baseDir).absoluteFilePath(path);
}
} // namespace

QJsonObject Recipe::toJson(const QString &baseDir) const
{
    QJsonObject o;
    o.insert(QStringLiteral("format"), QStringLiteral("ligt-recipe"));
    o.insert(QStringLiteral("version"), 2);
    o.insert(QStringLiteral("generator"), QStringLiteral("LIGT " LIGT_VERSION));
    o.insert(QStringLiteral("meta"), QJsonObject{{QStringLiteral("id"), meta.id},
                                                 {QStringLiteral("name"), meta.name},
                                                 {QStringLiteral("author"), meta.author},
                                                 {QStringLiteral("description"), meta.description}});
    o.insert(QStringLiteral("params"), params.toJson());
    QJsonObject p;
    for (const auto &[t, c] : pins)
        p.insert(QString::fromLatin1(tokenKey(t)), color::toHex(c));
    o.insert(QStringLiteral("pins"), p);
    if (!wallpaperFile.isEmpty())
        o.insert(QStringLiteral("wallpaper"), relPath(wallpaperFile, baseDir));
    if (!logoFile.isEmpty())
        o.insert(QStringLiteral("logo"), relPath(logoFile, baseDir));
    QJsonObject g;
    for (const auto &[slot, ov] : glyphs) {
        if (ov.isEmpty())
            continue;
        QJsonObject e;
        if (!ov.glyph.isEmpty())
            e.insert(QStringLiteral("glyph"), ov.glyph);
        if (!ov.file.isEmpty())
            e.insert(QStringLiteral("file"), relPath(ov.file, baseDir));
        if (ov.fromLuminance)
            e.insert(QStringLiteral("luminance"), true);
        if (ov.passthrough)
            e.insert(QStringLiteral("passthrough"), true);
        g.insert(slot, e);
    }
    o.insert(QStringLiteral("glyphs"), g);
    return o;
}

Recipe Recipe::fromJson(const QJsonObject &o, const QString &baseDir, QStringList *warnings)
{
    Recipe r = defaults();
    const QJsonObject m = o.value(QStringLiteral("meta")).toObject();
    r.meta.id = m.value(QStringLiteral("id")).toString(r.meta.id);
    r.meta.name = m.value(QStringLiteral("name")).toString(r.meta.name);
    r.meta.author = m.value(QStringLiteral("author")).toString(r.meta.author);
    r.meta.description = m.value(QStringLiteral("description")).toString();
    r.params = ParamValues::fromJson(o.value(QStringLiteral("params")).toObject(), warnings);
    const QJsonObject p = o.value(QStringLiteral("pins")).toObject();
    for (auto it = p.constBegin(); it != p.constEnd(); ++it) {
        const auto t = tokenFromKey(it.key());
        const auto c = color::fromHex(it.value().toString());
        if (t && c)
            r.pins[*t] = *c;
        else if (warnings)
            *warnings << QStringLiteral("Couleur épinglée ignorée : %1").arg(it.key());
    }
    r.wallpaperFile = absPath(o.value(QStringLiteral("wallpaper")).toString(), baseDir);
    r.logoFile = absPath(o.value(QStringLiteral("logo")).toString(), baseDir);
    const QJsonObject g = o.value(QStringLiteral("glyphs")).toObject();
    for (auto it = g.constBegin(); it != g.constEnd(); ++it) {
        const QJsonObject e = it.value().toObject();
        GlyphOverride ov;
        ov.glyph = e.value(QStringLiteral("glyph")).toString();
        ov.file = absPath(e.value(QStringLiteral("file")).toString(), baseDir);
        ov.fromLuminance = e.value(QStringLiteral("luminance")).toBool();
        ov.passthrough = e.value(QStringLiteral("passthrough")).toBool();
        if (!ov.isEmpty())
            r.glyphs[it.key()] = ov;
    }
    return r;
}

bool Recipe::save(const QString &path, QString *error) const
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error)
            *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(toJson(QFileInfo(path).absolutePath())).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (error)
            *error = f.errorString();
        return false;
    }
    return true;
}

std::optional<Recipe> Recipe::load(const QString &path, QString *error, QStringList *warnings)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = f.errorString();
        return std::nullopt;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.read(4 * 1024 * 1024), &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = QStringLiteral("JSON invalide : %1").arg(pe.errorString());
        return std::nullopt;
    }
    if (doc.object().value(QStringLiteral("format")).toString() != QLatin1String("ligt-recipe")) {
        if (error)
            *error = QStringLiteral("Ce fichier n'est pas un projet LIGT.");
        return std::nullopt;
    }
    return fromJson(doc.object(), QFileInfo(path).absolutePath(), warnings);
}

QString suggestThemeId(const QString &name)
{
    QString s = name.normalized(QString::NormalizationForm_KD).toLower();
    QString out;
    for (const QChar c : s) {
        if ((c >= QLatin1Char('a') && c <= QLatin1Char('z')) || (c >= QLatin1Char('0') && c <= QLatin1Char('9')))
            out += c;
        else if (c == QLatin1Char('.') || c == QLatin1Char('_') || c == QLatin1Char('-'))
            out += c;
        else if (c.isSpace() && !out.endsWith(QLatin1Char('-')))
            out += QLatin1Char('-');
    }
    while (!out.isEmpty() && !out.front().isLetterOrNumber())
        out.remove(0, 1);
    out.truncate(64);
    while (out.endsWith(QLatin1Char('-')))
        out.chop(1);
    if (out.size() < 2 || out == QLatin1String(osai::kReservedId))
        out = QStringLiteral("theme-") + (out.isEmpty() ? QStringLiteral("ligt") : out);
    return out.left(64);
}

} // namespace ligt
