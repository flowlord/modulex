// tst_package.cpp — ZIP strict, Deflate, validation OSAI 22 (y compris les
// archives malveillantes du test d'OSAI), rendu des effets, export complet et
// réimport d'un Them.
#include "CpuKernels.h"
#include "IconFactory.h"
#include "IconSlots.h"
#include "OsaiFormat.h"
#include "PreviewComposer.h"
#include "Renderer.h"
#include "ThemeEngine.h"
#include "ThemePackage.h"
#include "ThemeValidator.h"
#include "WallpaperFactory.h"
#include "Zip.h"
#include "inflate_vectors.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtEndian>
#include <QtTest>

using namespace ligt;

namespace {

// Archive écrite à la main, comme writeZip() de src/tests/test_themes.cpp
// d'OSAI : permet de forger les attaques que ZipWriter refuse de produire.
struct RawEntry {
    QByteArray name, data;
    quint32 attributes = 0100644U << 16;
    quint32 advertised = 0;
};
QByteArray rawZip(const QList<RawEntry> &entries)
{
    QByteArray bytes, dir;
    QDataStream out(&bytes, QIODevice::WriteOnly), central(&dir, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    central.setByteOrder(QDataStream::LittleEndian);
    for (const RawEntry &e : entries) {
        const quint32 offset = quint32(bytes.size()), size = e.advertised ? e.advertised : quint32(e.data.size());
        const quint32 crc = crc32(e.data);
        out << quint32(0x04034b50) << quint16(20) << quint16(0) << quint16(0) << quint16(0) << quint16(0) << crc
            << quint32(e.data.size()) << size << quint16(e.name.size()) << quint16(0);
        out.writeRawData(e.name.constData(), int(e.name.size()));
        out.writeRawData(e.data.constData(), int(e.data.size()));
        central << quint32(0x02014b50) << quint16(0x0314) << quint16(20) << quint16(0) << quint16(0) << quint16(0) << quint16(0)
                << crc << quint32(e.data.size()) << size << quint16(e.name.size()) << quint16(0) << quint16(0) << quint16(0)
                << quint16(0) << e.attributes << offset;
        central.writeRawData(e.name.constData(), int(e.name.size()));
    }
    const quint32 start = quint32(bytes.size());
    out.writeRawData(dir.constData(), int(dir.size()));
    out << quint32(0x06054b50) << quint16(0) << quint16(0) << quint16(entries.size()) << quint16(entries.size())
        << quint32(dir.size()) << start << quint16(0);
    return bytes;
}

QByteArray pngBytes(int size)
{
    QImage img(size, size, QImage::Format_ARGB32);
    img.fill(QColor(30, 70, 220));
    QByteArray b;
    QBuffer buf(&b);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return b;
}

QList<RawEntry> validEntries(const QString &id, int shellMajor = 21, const QByteArray &prefix = {})
{
    const QJsonObject manifest{{QStringLiteral("format"), QStringLiteral("osai-theme")},
                               {QStringLiteral("format_version"), 2},
                               {QStringLiteral("shell_major"), shellMajor},
                               {QStringLiteral("target"), QStringLiteral("osai-desktop")},
                               {QStringLiteral("id"), id},
                               {QStringLiteral("name"), QStringLiteral("Test")},
                               {QStringLiteral("background"), QStringLiteral("background/wallpaper.png")}};
    QImage bg(1920, 1080, QImage::Format_RGB32);
    bg.fill(QColor(10, 20, 40));
    QByteArray bgBytes;
    QBuffer buf(&bgBytes);
    buf.open(QIODevice::WriteOnly);
    bg.save(&buf, "PNG");
    QList<RawEntry> entries{{prefix + "theme.json", QJsonDocument(manifest).toJson()}, {prefix + "background/wallpaper.png", bgBytes}};
    const QByteArray icon = pngBytes(256);
    for (const QString &n : osai::requiredIcons())
        entries << RawEntry{prefix + "icons/" + n.toUtf8() + ".png", icon};
    return entries;
}

bool hasError(const ValidationReport &r, const QString &code)
{
    for (const ValidationIssue &i : r.issues)
        if (i.severity == Severity::Error && i.code == code)
            return true;
    return false;
}

Recipe smallRecipe(const QString &material)
{
    Recipe r = Recipe::defaults();
    r.meta.id = QStringLiteral("ligt-test-") + material;
    r.meta.name = QStringLiteral("Test %1").arg(material);
    r.params.set(QStringLiteral("material"), material);
    r.params.set(QStringLiteral("export_icon_large"), QStringLiteral("256"));
    r.params.set(QStringLiteral("export_icon_small"), QStringLiteral("128"));
    return r;
}

} // namespace

class PackageTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { installPreviewFonts(); }

    void inflateVectors()
    {
        const std::pair<QByteArray, QByteArray> v[] = {{k_dynamic_plain, k_dynamic_deflate}, {k_fixed_plain, k_fixed_deflate},
                                                      {k_stored_plain, k_stored_deflate}, {k_mixed_plain, k_mixed_deflate}};
        for (const auto &[plain, comp] : v) {
            QString err;
            const auto out = inflateRaw(comp, quint64(plain.size()), &err);
            QVERIFY2(out, qPrintable(err));
            QCOMPARE(*out, plain);
            // Taille annoncée plus petite : refus (protection contre les bombes).
            QVERIFY(!inflateRaw(comp, quint64(plain.size() - 1)));
        }
        QCOMPARE(crc32(QByteArray("123456789")), 0xCBF43926U);
    }

    void writerRefusesWhatOsaiRefuses()
    {
        ZipWriter z;
        QVERIFY(z.add(QStringLiteral("theme.json"), "{}"));
        QVERIFY(!z.add(QStringLiteral("THEME.JSON"), "{}"));          // doublon (casse ignorée)
        QVERIFY(!z.add(QStringLiteral("background/../x"), "x"));      // traversée
        QVERIFY(!z.add(QStringLiteral("/abs"), "x"));                 // absolu
        QVERIFY(!z.add(QStringLiteral("icons/*.png"), "x"));          // joker
        QVERIFY(!z.add(QStringLiteral("icons/é.png"), "x"));          // non ASCII
        QVERIFY(!z.add(QStringLiteral("icons/a ."), "x"));            // segment finissant par un point
        QVERIFY(!z.add(QStringLiteral("theme.json.bak/x "), "x"));    // segment finissant par une espace
    }

    void validMinimalArchiveAccepted()
    {
        const ValidationReport r = validateThemeBytes(rawZip(validEntries(QStringLiteral("test-valid"))), QStringLiteral("t.them"));
        QVERIFY2(r.accepted(), qPrintable(r.summary()));
        QCOMPARE(r.shellMajor, 21);
    }

    void wrappedFolderAccepted()
    {
        const ValidationReport r = validateThemeBytes(rawZip(validEntries(QStringLiteral("test-wrapped"), 21, "butterfly/")),
                                                      QStringLiteral("t.them"));
        QVERIFY2(r.accepted(), qPrintable(r.summary()));
        QCOMPARE(r.archivePrefix, QStringLiteral("butterfly/"));
    }

    void versionRules_data()
    {
        QTest::addColumn<int>("major");
        QTest::addColumn<bool>("accepted");
        QTest::newRow("v15") << 15 << true;
        QTest::newRow("v19") << 19 << true;
        QTest::newRow("v21") << 21 << true;
        QTest::newRow("v22 refusé par le bureau 21") << 22 << false;
        QTest::newRow("v14 en format 2") << 14 << false;
    }
    void versionRules()
    {
        QFETCH(int, major);
        QFETCH(bool, accepted);
        const ValidationReport r = validateThemeBytes(rawZip(validEntries(QStringLiteral("test-version"), major)), QStringLiteral("t.them"));
        QCOMPARE(r.accepted(), accepted);
    }

    void missingSystemIconRefused()
    {
        auto entries = validEntries(QStringLiteral("test-system"));
        entries.removeIf([](const RawEntry &e) { return e.name == "icons/system.png"; });
        const ValidationReport r = validateThemeBytes(rawZip(entries), QStringLiteral("t.them"));
        QVERIFY(hasError(r, QStringLiteral("icons.required")));
    }

    void unsafeArchive_data()
    {
        // Mêmes attaques que unsafeArchive() de src/tests/test_themes.cpp (OSAI).
        QTest::addColumn<int>("attack");
        QTest::newRow("parent traversal") << 0;
        QTest::newRow("symbolic link") << 1;
        QTest::newRow("duplicate manifest") << 2;
        QTest::newRow("oversized output") << 3;
        QTest::newRow("wildcard filename") << 4;
        QTest::newRow("absolute path") << 5;
        QTest::newRow("backslash traversal") << 6;
        QTest::newRow("reserved id") << 7;
        QTest::newRow("manifest outside root") << 8;
    }
    void unsafeArchive()
    {
        QFETCH(int, attack);
        auto entries = validEntries(QStringLiteral("test-unsafe"));
        switch (attack) {
        case 0: entries << RawEntry{"background/../escape", "bad"}; break;
        case 1: entries << RawEntry{"background/link", "/tmp/target", 0120777U << 16}; break;
        case 2: entries << entries.first(); break;
        case 3: entries << RawEntry{"background/bomb", "x", 0100644U << 16, 200U * 1024 * 1024}; break;
        case 4: entries << RawEntry{"background/*.png", "bad"}; break;
        case 5: entries << RawEntry{"/tmp/escape", "bad"}; break;
        case 6: entries << RawEntry{"background\\..\\escape", "bad"}; break;
        case 7: entries = validEntries(QStringLiteral("original")); break;
        case 8: entries.first().name = "a/theme.json"; entries << RawEntry{"b/x.txt", "x"}; break;
        }
        const ValidationReport r = validateThemeBytes(rawZip(entries), QStringLiteral("unsafe.them"));
        QVERIFY2(!r.accepted(), "archive dangereuse acceptée");
    }

    void cpuRendererMaterials_data()
    {
        QTest::addColumn<QString>("material");
        for (const char *m : {"flat", "metal", "liquid", "frosted", "clear"})
            QTest::newRow(m) << QString::fromLatin1(m);
    }
    void cpuRendererMaterials()
    {
        QFETCH(QString, material);
        auto renderer = createCpuRenderer(2);
        Recipe r = smallRecipe(material);
        ThemeEngine engine(createCpuRenderer(2));
        const ThemeStage st = engine.stage(r);
        IconFactory f(r, st.palette, &st.analysis);
        const IconSlot *slot = findSlot(QStringLiteral("settings"));
        const IconPlan plan = f.plan(*slot, 128);
        const std::vector<QImage> a = renderer->renderIcons({plan.job});
        const std::vector<QImage> b = renderer->renderIcons({plan.job});
        QCOMPARE(a.size(), size_t(1));
        QCOMPARE(a[0], b[0]); // déterministe
        // Coins transparents (forme arrondie), centre couvert.
        QVERIFY(qAlpha(a[0].pixel(1, 1)) < 16);
        QVERIFY(qAlpha(a[0].pixel(64, 64)) > 20);
        // Encre opposée : pictogramme lisible sur sa plaque (3:1, graphique).
        if (material != QLatin1String("clear"))
            QVERIFY2(plan.inkContrast >= 3.0f, qPrintable(QString::number(plan.inkContrast)));
    }

    void wallpaperGenerators()
    {
        auto renderer = createCpuRenderer(2);
        for (const char *mode : {"gradient", "aurora", "metal", "bubbles"}) {
            Recipe r = Recipe::defaults();
            r.params.set(QStringLiteral("wall_source"), QString::fromLatin1(mode));
            const QImage img = renderer->renderWallpaper(WallpaperFactory(r).job(QSize(192, 108), {}, nullptr));
            QCOMPARE(img.size(), QSize(192, 108));
            QVERIFY2(img.pixel(10, 10) != img.pixel(180, 100), mode);
        }
    }

    void buildValidateAndImport()
    {
        QTemporaryDir dir;
        ThemeEngine engine(createCpuRenderer());
        Recipe r = smallRecipe(QStringLiteral("liquid"));
        r.params.set(QStringLiteral("set_agent"), true);
        const QString path = dir.filePath(QStringLiteral("liquid.them"));
        const BuildResult b = buildTheme(engine, r, path);
        QVERIFY2(b.ok, qPrintable(b.error));
        const ValidationReport v = validateThemeFile(path);
        QVERIFY2(v.accepted(), qPrintable(v.summary()));
        QCOMPARE(v.shellMajor, osai::kShellMajor);
        QCOMPARE(v.formatVersion, osai::kFormatVersion);
        QCOMPARE(v.themeId, r.meta.id);
        for (const QString &req : osai::requiredIcons())
            QVERIFY2(v.files.contains(QStringLiteral("icons/%1.png").arg(req)), qPrintable(req));
        QVERIFY(!v.files.contains(QStringLiteral("icons/SM11.png")));
        QVERIFY(v.files.contains(QStringLiteral("icons/SM28.png")));
        QVERIFY(v.files.contains(QStringLiteral("icons/agent.png")));
        QVERIFY(v.files.contains(QStringLiteral("background/preview.jpg")));
        QCOMPARE(v.colors.size(), kTokenCount + 1); // 12 jetons + alias onAccent
        for (auto it = v.colors.constBegin(); it != v.colors.constEnd(); ++it)
            QVERIFY2(color::fromHex(it.value().toString()), qPrintable(it.key()));
        QCOMPARE(b.palette.report.failures(), 0);
        // Reproductible : même projet → mêmes octets → même SHA-256.
        const BuildResult again = buildTheme(engine, r, dir.filePath(QStringLiteral("again.them")));
        QCOMPARE(again.sha256, b.sha256);
        // Réimport : le projet joint est restauré.
        QStringList warnings;
        QString err;
        const auto back = importTheme(path, dir.filePath(QStringLiteral("work")), &warnings, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->meta.id, r.meta.id);
        QCOMPARE(back->params.choice(QStringLiteral("material")), QStringLiteral("liquid"));
        QVERIFY(back->params.flag(QStringLiteral("set_agent")));
    }

    void importForeignTheme()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("foreign.them"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(rawZip(validEntries(QStringLiteral("foreign-theme"))));
        f.close();
        QStringList warnings;
        const auto r = importTheme(path, dir.filePath(QStringLiteral("work")), &warnings);
        QVERIFY(r);
        QCOMPARE(r->meta.id, QStringLiteral("foreign-theme"));
        QVERIFY(r->glyphs.at(QStringLiteral("user")).passthrough);
        QVERIFY(QFileInfo::exists(r->wallpaperFile));
    }
};

QTEST_MAIN(PackageTests)
#include "tst_package.moc"
