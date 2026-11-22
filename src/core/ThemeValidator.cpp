#include "ThemeValidator.h"

#include "Color.h"
#include "IconSlots.h"
#include "OsaiFormat.h"
#include "Palette.h"
#include "Zip.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QtEndian>
#include <cmath>

namespace ligt {

bool ValidationReport::accepted() const { return count(Severity::Error) == 0; }

int ValidationReport::count(Severity s) const
{
    int n = 0;
    for (const ValidationIssue &i : issues)
        if (i.severity == s)
            ++n;
    return n;
}

void ValidationReport::add(Severity s, const QString &code, const QString &message) { issues.push_back({s, code, message}); }

QString ValidationReport::summary() const
{
    if (!accepted())
        return QStringLiteral("Refusé par OSAI 22 : %1 erreur(s), %2 avertissement(s)").arg(count(Severity::Error)).arg(count(Severity::Warning));
    return QStringLiteral("Conforme OSAI 22 : %1 avertissement(s), %2 information(s)").arg(count(Severity::Warning)).arg(count(Severity::Info));
}

QString severityLabel(Severity s)
{
    switch (s) {
    case Severity::Error: return QStringLiteral("Erreur");
    case Severity::Warning: return QStringLiteral("Avertissement");
    case Severity::Info: return QStringLiteral("Information");
    }
    return {};
}

namespace {

bool safeArchivePath(const QString &path)
{
    if (path.isEmpty() || path.startsWith(QLatin1Char('/')) || path.startsWith(QLatin1Char('\\')) || path.contains(QLatin1Char('\\')))
        return false;
    for (const QString &part : path.split(QLatin1Char('/'), Qt::SkipEmptyParts))
        if (part == QLatin1String("..") || part == QLatin1String("."))
            return false;
    return true;
}

// Transcription de zipFiles() (ThemeManager.cpp) avec un message par refus.
bool strictCentralDirectory(const QByteArray &bytes, QMap<QString, quint64> *files, ValidationReport &r)
{
    auto fail = [&](const QString &code, const QString &m) {
        r.add(Severity::Error, code, m);
        return false;
    };
    const qint64 fileSize = bytes.size();
    if (fileSize < 22 || quint64(fileSize) > osai::kArchiveLimit)
        return fail(QStringLiteral("zip.size"), QStringLiteral("Archive de taille invalide (22 octets à 100 Mio)."));
    const qint64 tailStart = std::max<qint64>(0, fileSize - 65557);
    const QByteArray tail = bytes.mid(tailStart);
    qsizetype end = -1;
    for (qsizetype i = tail.size() - 22; i >= 0; --i) {
        if (tail.mid(i, 4) == QByteArray("PK\x05\x06", 4)
            && i + 22 + qFromLittleEndian<quint16>(tail.constData() + i + 20) == tail.size()) {
            end = i;
            break;
        }
    }
    if (end < 0)
        return fail(QStringLiteral("zip.eocd"), QStringLiteral("Fin de répertoire central introuvable ou suivie de données (commentaire tronqué)."));
    auto u16 = [&](qsizetype o) { return qFromLittleEndian<quint16>(tail.constData() + end + o); };
    auto u32 = [&](qsizetype o) { return qFromLittleEndian<quint32>(tail.constData() + end + o); };
    const quint16 count = u16(10);
    const quint32 directorySize = u32(12), directoryOffset = u32(16);
    if (u16(4) || u16(6))
        return fail(QStringLiteral("zip.multidisk"), QStringLiteral("Archive multidisque refusée."));
    if (count != u16(8) || count == 0 || count > osai::kMaxEntries)
        return fail(QStringLiteral("zip.count"), QStringLiteral("Nombre d'entrées invalide (1 à 256)."));
    if (quint64(directoryOffset) + directorySize != quint64(tailStart + end))
        return fail(QStringLiteral("zip.layout"), QStringLiteral("Répertoire central non contigu à sa fin (ZIP64 ou données intercalées)."));
    if (directorySize > osai::kMaxCentralDirectory)
        return fail(QStringLiteral("zip.directory"), QStringLiteral("Répertoire central de plus de 1 Mio."));
    const QByteArray directory = bytes.mid(directoryOffset, directorySize);
    if (directory.size() != qsizetype(directorySize))
        return fail(QStringLiteral("zip.directory"), QStringLiteral("Répertoire central tronqué."));
    qsizetype offset = 0;
    quint64 total = 0;
    QSet<QString> names;
    static const QRegularExpression portable(QString::fromLatin1(osai::kPortableNamePattern));
    for (quint16 i = 0; i < count; ++i) {
        if (offset + 46 > directory.size() || directory.mid(offset, 4) != QByteArray("PK\x01\x02", 4))
            return fail(QStringLiteral("zip.entry"), QStringLiteral("Entrée %1 du répertoire central invalide.").arg(i));
        const char *data = directory.constData() + offset;
        const quint16 flags = qFromLittleEndian<quint16>(data + 8), method = qFromLittleEndian<quint16>(data + 10);
        const quint32 compressed = qFromLittleEndian<quint32>(data + 20), size = qFromLittleEndian<quint32>(data + 24);
        const quint16 nameSize = qFromLittleEndian<quint16>(data + 28), extraSize = qFromLittleEndian<quint16>(data + 30),
                      commentSize = qFromLittleEndian<quint16>(data + 32);
        const quint32 attributes = qFromLittleEndian<quint32>(data + 38), localOffset = qFromLittleEndian<quint32>(data + 42);
        const qsizetype next = offset + 46 + nameSize + extraSize + commentSize;
        const QString shown = QString::fromUtf8(directory.mid(offset + 46, std::min<int>(nameSize, 240)));
        if (next > directory.size() || !nameSize || nameSize > osai::kMaxNameBytes)
            return fail(QStringLiteral("zip.name"), QStringLiteral("Nom d'entrée vide, tronqué ou de plus de 240 octets : %1").arg(shown));
        if (flags & (1 | 32 | 64))
            return fail(QStringLiteral("zip.encrypted"), QStringLiteral("Entrée chiffrée ou à données corrigées refusée : %1").arg(shown));
        if (method != 0 && method != 8)
            return fail(QStringLiteral("zip.method"), QStringLiteral("Méthode %1 refusée (stockage ou Deflate seulement) : %2").arg(method).arg(shown));
        if (qFromLittleEndian<quint16>(data + 34))
            return fail(QStringLiteral("zip.disk"), QStringLiteral("Entrée sur un autre disque : %1").arg(shown));
        if (size > osai::kArchiveLimit)
            return fail(QStringLiteral("zip.filesize"), QStringLiteral("Fichier de plus de 100 Mio : %1").arg(shown));
        if (quint64(localOffset) + 30 + nameSize + compressed > directoryOffset)
            return fail(QStringLiteral("zip.bounds"), QStringLiteral("Données de l'entrée hors limites : %1").arg(shown));
        const quint32 fileType = (attributes >> 16) & 0170000;
        if (fileType && fileType != 0100000 && fileType != 0040000)
            return fail(QStringLiteral("zip.special"), QStringLiteral("Lien ou fichier spécial refusé : %1").arg(shown));
        const QByteArray rawName = directory.mid(offset + 46, nameSize);
        const QString name = QString::fromUtf8(rawName);
        if (!portable.match(name).hasMatch() || name.toUtf8() != rawName || name.contains(QStringLiteral("//")))
            return fail(QStringLiteral("zip.portable"), QStringLiteral("Nom non portable : %1").arg(name));
        const QString normalized = name.endsWith(QLatin1Char('/')) ? name.chopped(1) : name;
        for (const QString &part : normalized.split(QLatin1Char('/'))) {
            if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String("..") || part.endsWith(QLatin1Char(' '))
                || part.endsWith(QLatin1Char('.')))
                return fail(QStringLiteral("zip.segment"), QStringLiteral("Segment de chemin refusé : %1").arg(name));
        }
        if (names.contains(normalized.toCaseFolded()))
            return fail(QStringLiteral("zip.duplicate"), QStringLiteral("Nom en double (casse ignorée) : %1").arg(name));
        names.insert(normalized.toCaseFolded());
        if (name.endsWith(QLatin1Char('/'))) {
            if (size != 0)
                return fail(QStringLiteral("zip.dirsize"), QStringLiteral("Dossier de taille non nulle : %1").arg(name));
        } else {
            if (fileType == 0040000)
                return fail(QStringLiteral("zip.dirfile"), QStringLiteral("Fichier marqué comme dossier : %1").arg(name));
            total += size;
            if (total > osai::kContentLimit)
                return fail(QStringLiteral("zip.content"), QStringLiteral("Contenu décompressé au-delà de 150 Mio."));
            if (name == QLatin1String("theme.json") && size > osai::kManifestLimit)
                return fail(QStringLiteral("zip.manifest"), QStringLiteral("theme.json dépasse 64 Kio."));
            files->insert(name, size);
        }
        offset = next;
    }
    if (offset != directory.size())
        return fail(QStringLiteral("zip.trailing"), QStringLiteral("Données inattendues à la fin du répertoire central."));
    r.contentBytes = total;
    return true;
}

} // namespace

ValidationReport validateThemeFile(const QString &path)
{
    ValidationReport r;
    const QFileInfo info(path);
    if (info.suffix().compare(QStringLiteral("them"), Qt::CaseInsensitive) != 0)
        r.add(Severity::Error, QStringLiteral("file.extension"), QStringLiteral("Extension incompatible : un thème OSAI doit utiliser .them."));
    if (!info.isFile()) {
        r.add(Severity::Error, QStringLiteral("file.missing"), QStringLiteral("Fichier de thème introuvable."));
        return r;
    }
    if (quint64(info.size()) > osai::kArchiveLimit) {
        r.add(Severity::Error, QStringLiteral("file.size"), QStringLiteral("Le paquet .them dépasse la limite de 100 Mo."));
        return r;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        r.add(Severity::Error, QStringLiteral("file.read"), f.errorString());
        return r;
    }
    ValidationReport content = validateThemeBytes(f.readAll(), info.fileName());
    for (const ValidationIssue &i : r.issues)
        content.issues.insert(content.issues.begin(), i);
    return content;
}

ValidationReport validateThemeBytes(const QByteArray &bytes, const QString &fileName)
{
    ValidationReport r;
    r.archiveBytes = quint64(bytes.size());
    r.sha256 = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
    QMap<QString, quint64> files;
    if (!strictCentralDirectory(bytes, &files, r))
        return r;

    // Dossier unique englobant (« Compresser » d'un gestionnaire de fichiers).
    QString prefix;
    if (!files.contains(QStringLiteral("theme.json"))) {
        const QString first = files.firstKey();
        const qsizetype slash = first.indexOf(u'/');
        if (slash > 0) {
            const QString candidate = first.left(slash + 1);
            bool allInside = true;
            for (auto it = files.cbegin(); it != files.cend() && allInside; ++it)
                allInside = it.key().startsWith(candidate);
            if (allInside && files.contains(candidate + QStringLiteral("theme.json"))) {
                QMap<QString, quint64> relative;
                for (auto it = files.cbegin(); it != files.cend(); ++it)
                    relative.insert(it.key().mid(candidate.size()), it.value());
                files = relative;
                prefix = candidate;
                r.add(Severity::Info, QStringLiteral("layout.wrapped"),
                      QStringLiteral("Thème rangé dans un dossier unique « %1 » : accepté par OSAI 18 et suivants.").arg(candidate));
            }
        }
    }
    r.archivePrefix = prefix;
    r.files = files.keys();
    if (!files.contains(QStringLiteral("theme.json"))) {
        r.add(Severity::Error, QStringLiteral("manifest.missing"),
              QStringLiteral("theme.json est obligatoire à la racine du thème (ou dans un unique dossier contenant tout le thème)."));
        return r;
    }

    ZipReader reader;
    QString err;
    if (!reader.open(bytes, &err)) {
        r.add(Severity::Error, QStringLiteral("zip.read"), err);
        return r;
    }
    // Chaque entrée doit s'extraire (unzip -p) avec la taille et le CRC annoncés.
    QMap<QString, QByteArray> payloads;
    for (const ZipEntry &e : reader.entries()) {
        if (e.isDirectory())
            continue;
        const auto data = reader.read(e, &err);
        if (!data) {
            r.add(Severity::Error, QStringLiteral("zip.extract"), QStringLiteral("Extraction impossible : %1").arg(err));
            continue;
        }
        payloads.insert(e.name.mid(prefix.size()), *data);
    }
    if (r.count(Severity::Error))
        return r;

    QJsonParseError pe;
    const QJsonDocument document = QJsonDocument::fromJson(payloads.value(QStringLiteral("theme.json")), &pe);
    if (pe.error != QJsonParseError::NoError || !document.isObject()) {
        r.add(Severity::Error, QStringLiteral("manifest.json"), QStringLiteral("theme.json n'est pas un JSON valide."));
        return r;
    }
    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("format")).toString() != QLatin1String(osai::kFormat))
        r.add(Severity::Error, QStringLiteral("manifest.format"), QStringLiteral("Format de thème incompatible (« osai-theme » attendu)."));
    r.formatVersion = root.value(QStringLiteral("format_version")).toInt(-1);
    r.shellMajor = root.value(QStringLiteral("shell_major")).toInt(-1);
    const bool legacyV14 = r.formatVersion == 1 && r.shellMajor == 14;
    const bool v2 = r.formatVersion == 2 && r.shellMajor >= osai::kMinShellMajor && r.shellMajor <= osai::kShellMajor;
    if (!legacyV14 && !v2)
        r.add(Severity::Error, QStringLiteral("manifest.version"),
              QStringLiteral("Thème incompatible : OSAI %1 accepte format_version 2 avec shell_major %2 à %1, "
                             "ou 1 avec 14 ; une version future est refusée (trouvé : %3 / %4).")
                  .arg(osai::kShellMajor).arg(osai::kMinShellMajor).arg(r.formatVersion).arg(r.shellMajor));
    else if (r.shellMajor != osai::kShellMajor)
        r.add(Severity::Info, QStringLiteral("manifest.legacy"),
              QStringLiteral("Thème V%1, accepté par OSAI 22 par compatibilité%2.")
                  .arg(r.shellMajor)
                  .arg(r.shellMajor == osai::kCompatShellMajor ? QStringLiteral(" (s'installe aussi sous OSAI 21)") : QString()));

    r.themeId = root.value(QStringLiteral("id")).toString().trimmed().toLower();
    static const QRegularExpression idPattern(QString::fromLatin1(osai::kIdPattern));
    if (!idPattern.match(r.themeId).hasMatch() || r.themeId == QLatin1String(osai::kReservedId))
        r.add(Severity::Error, QStringLiteral("manifest.id"), QStringLiteral("Identifiant de thème invalide ou réservé : « %1 ».").arg(r.themeId));
    r.themeName = root.value(QStringLiteral("name")).toString().trimmed();
    if (r.themeName.isEmpty())
        r.add(Severity::Error, QStringLiteral("manifest.name"), QStringLiteral("Le nom du thème est obligatoire."));
    // OSAI 22 : « osai » par défaut ; « osai-shell » et « osai-desktop » acceptés.
    const QString target = root.value(QStringLiteral("target")).toString(QString::fromLatin1(osai::kTarget));
    if (!osai::acceptedTargets().contains(target))
        r.add(Severity::Error, QStringLiteral("manifest.target"), QStringLiteral("Ce paquet n'est pas destiné à OSAI (target « %1 »).").arg(target));
    else if (target == QLatin1String(osai::kTarget) && r.shellMajor < osai::kShellMajor)
        r.add(Severity::Info, QStringLiteral("manifest.target"),
              QStringLiteral("Cible « osai » : refusée par OSAI 21 et antérieurs (« osai-desktop » reste compatible)."));

    const QStringList entries = files.keys();
    const QString background = root.value(QStringLiteral("background")).toString().trimmed();
    if (!safeArchivePath(background) || !background.startsWith(QLatin1String("background/")))
        r.add(Severity::Error, QStringLiteral("manifest.background"), QStringLiteral("Le fond doit se trouver dans background/."));
    else if (!entries.contains(background))
        r.add(Severity::Error, QStringLiteral("manifest.background"), QStringLiteral("L'image de fond déclarée est absente : %1").arg(background));
    const QString preview = root.value(QStringLiteral("preview")).toString(background).trimmed();
    if (!safeArchivePath(preview) || !preview.startsWith(QLatin1String("background/")))
        r.add(Severity::Error, QStringLiteral("manifest.preview"), QStringLiteral("La preview doit se trouver dans background/."));
    else if (!entries.contains(preview))
        r.add(Severity::Error, QStringLiteral("manifest.preview"), QStringLiteral("L'image de preview déclarée est absente : %1").arg(preview));
    const QString ext = root.value(QStringLiteral("icon_extension")).toString(QStringLiteral("png")).trimmed().toLower();
    if (!osai::allowedIconExtensions().contains(ext))
        r.add(Severity::Error, QStringLiteral("manifest.extension"), QStringLiteral("Extension d'icône non prise en charge : %1").arg(ext));
    for (const QString &category : osai::requiredIcons()) {
        if (category == QLatin1String("system") && r.formatVersion != 2)
            continue;
        const QString required = QStringLiteral("icons/%1.%2").arg(category, ext);
        if (!entries.contains(required))
            r.add(Severity::Error, QStringLiteral("icons.required"), QStringLiteral("Icône obligatoire absente : %1").arg(required));
    }
    if (r.count(Severity::Error))
        return r;

    // ---- contrôles de qualité LIGT ----
    auto checkImage = [&](const QString &name, bool icon) {
        QByteArray data = payloads.value(name);
        QBuffer buf(&data);
        buf.open(QIODevice::ReadOnly);
        QImageReader reader(&buf);
        const QSize size = reader.size();
        const QImage img = reader.read();
        if (img.isNull()) {
            r.add(Severity::Error, QStringLiteral("image.decode"), QStringLiteral("Image illisible par Qt : %1").arg(name));
            return;
        }
        if (icon && (size.width() < 128 || size.height() < 128))
            r.add(Severity::Warning, QStringLiteral("image.small"), QStringLiteral("Icône de moins de 128 px (floue en haute densité) : %1").arg(name));
        if (icon && std::max(size.width(), size.height()) > 1024)
            r.add(Severity::Warning, QStringLiteral("image.large"), QStringLiteral("Icône de plus de 1024 px (inutilement lourde) : %1").arg(name));
        if (!icon && name == background) {
            const double ratio = double(size.width()) / std::max(1, size.height());
            if (std::abs(ratio - 16.0 / 9.0) > 0.01)
                r.add(Severity::Warning, QStringLiteral("background.ratio"),
                      QStringLiteral("Fond de %1 × %2 : hors 16:9, OSAI affiche des bandes (thème clair, Fit) ou rogne (thème sombre).")
                          .arg(size.width()).arg(size.height()));
            if (size.width() < 1920)
                r.add(Severity::Warning, QStringLiteral("background.small"), QStringLiteral("Fond de moins de 1920 px de large."));
        }
    };
    checkImage(background, false);
    if (preview != background)
        checkImage(preview, false);
    for (const QString &name : entries) {
        if (!name.startsWith(QLatin1String("icons/")))
            continue;
        const QString stem = QFileInfo(name).completeBaseName();
        const QString suffix = QFileInfo(name).suffix();
        if (suffix != ext) {
            r.add(Severity::Warning, QStringLiteral("icons.ignored"),
                  QStringLiteral("%1 ignorée : OSAI ne lit que l'extension « %2 ».").arg(name, ext));
            continue;
        }
        checkImage(name, true);
        if (osai::isObsoleteIconName(stem))
            r.add(Severity::Warning, QStringLiteral("icons.obsolete"),
                  QStringLiteral("%1 : ancien nom, jamais lu par OSAI 22 (fichier inutile à retirer).").arg(name));
        else if (stem == QLatin1String("agent"))
            r.add(Severity::Info, QStringLiteral("icons.agent"),
                  QStringLiteral("icons/agent remplace l'icône animée native de la catégorie Agent par une image fixe."));
        else if (!osai::readIconKeys().contains(stem))
            r.add(Severity::Info, QStringLiteral("icons.unknown"), QStringLiteral("%1 n'est lue par aucun écran d'OSAI 22.").arg(name));
    }
    const QJsonObject colors = root.value(QStringLiteral("colors")).toObject();
    r.colors = colors.toVariantMap();
    for (auto it = colors.constBegin(); it != colors.constEnd(); ++it) {
        const auto token = tokenFromKey(it.key());
        if (!token) {
            r.add(Severity::Info, QStringLiteral("colors.unknown"), QStringLiteral("Couleur « %1 » ignorée par OSAI.").arg(it.key()));
            continue;
        }
        if (!color::fromHex(it.value().toString()))
            r.add(Severity::Warning, QStringLiteral("colors.format"),
                  QStringLiteral("Couleur « %1 » invalide (%2) : OSAI garde la valeur intégrée.").arg(it.key(), it.value().toString()));
    }
    if (!colors.contains(QStringLiteral("textPrimary")))
        r.add(Severity::Info, QStringLiteral("colors.default"), QStringLiteral("Pas de textPrimary : OSAI utilise ses couleurs par défaut."));
    Q_UNUSED(fileName);
    return r;
}

} // namespace ligt
