// tst_osai_acceptance.cpp — test d'acceptation par le VRAI gestionnaire de
// thèmes d'OSAI 22 : src/src/backend/ThemeManager.cpp et CommandRunner.cpp du
// kit sont compilés tels quels (option LIGT_OSAI_SRC). Chaque Them produit par
// LIGT doit s'installer, s'activer, exposer exactement nos couleurs et servir
// chaque icône depuis le paquet. Nécessite unzip, comme OSAI.
#include "IconFactory.h"
#include "IconSlots.h"
#include "OsaiFormat.h"
#include "PreviewComposer.h"
#include "ThemeEngine.h"
#include "ThemePackage.h"

#include "backend/CommandRunner.h"
#include "backend/ThemeManager.h"

#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

using namespace ligt;

class OsaiAcceptance : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QVERIFY(m_dir.isValid());
        ligt::installPreviewFonts();
        QVERIFY2(OSAI::CommandRunner::have(QStringLiteral("unzip")), "unzip is required by OSAI");
        // Les thèmes précédents du mode test sont retirés.
        QDir(OSAI::ThemeManager().themesFolder()).removeRecursively();
    }

    void ligtThemeInstallsInOsai_data()
    {
        QTest::addColumn<QString>("material");
        QTest::addColumn<QString>("wallSource");
        QTest::addColumn<QString>("polarity");
        QTest::newRow("verre liquide, aurore") << "liquid" << "aurora" << "auto";
        QTest::newRow("metal, liquid metal") << "metal" << "metal" << "auto";
        QTest::newRow("frosted glass, light gradient") << "frosted" << "gradient" << "light";
        QTest::newRow("verre transparent, bulles") << "clear" << "bubbles" << "dark";
        QTest::newRow("plat, aurore claire") << "flat" << "aurora" << "light";
    }

    void ligtThemeInstallsInOsai()
    {
        QFETCH(QString, material);
        QFETCH(QString, wallSource);
        QFETCH(QString, polarity);
        Recipe r = Recipe::defaults();
        r.meta.id = QStringLiteral("ligt-accept-%1-%2").arg(material, polarity);
        r.meta.name = QStringLiteral("Acceptation %1").arg(material);
        r.params.set(QStringLiteral("material"), material);
        r.params.set(QStringLiteral("wall_source"), wallSource);
        r.params.set(QStringLiteral("polarity"), polarity);
        r.params.set(QStringLiteral("export_icon_large"), QStringLiteral("256"));
        r.params.set(QStringLiteral("export_icon_small"), QStringLiteral("128"));
        r.params.set(QStringLiteral("set_agent"), true);
        ThemeEngine engine(createCpuRenderer());
        const QString path = m_dir.filePath(r.meta.id + QStringLiteral(".them"));
        const BuildResult b = buildTheme(engine, r, path);
        QVERIFY2(b.ok, qPrintable(b.error));

        OSAI::ThemeManager manager;
        QString id, error;
        QVERIFY2(manager.install(path, &id, &error), qPrintable(error));
        QCOMPARE(id, r.meta.id);
        QVERIFY(manager.activate(id));
        const QVariantMap info = manager.themeInfo(id);
        QCOMPARE(info.value(QStringLiteral("shellMajor")).toInt(), osai::kShellMajor);
        QCOMPARE(info.value(QStringLiteral("formatVersion")).toInt(), osai::kFormatVersion);
        QCOMPARE(info.value(QStringLiteral("name")).toString(), r.meta.name);

        // OSAI lit exactement les 12 couleurs produites (aucune valeur par défaut).
        const QVariantMap style = manager.style();
        for (int i = 0; i < kTokenCount; ++i) {
            const QString key = QString::fromLatin1(tokenKey(tokenAt(i)));
            QCOMPARE(style.value(key).toString().toLower(), color::toHex(b.palette.palette.c[size_t(i)]));
        }
        QVERIFY(QFileInfo(QUrl(manager.backgroundUrl()).toLocalFile()).isFile());

        // Chaque icône produite est servie depuis le paquet (pas l'icône intégrée).
        IconFactory factory(r, b.palette, nullptr);
        int served = 0;
        for (const IconSlot &slot : iconSlots()) {
            if (!factory.slotEnabled(slot))
                continue;
            const QUrl url(manager.iconUrl(slot.key));
            QVERIFY2(url.isLocalFile(), qPrintable(slot.key));
            QFile icon(url.toLocalFile());
            QVERIFY2(icon.open(QIODevice::ReadOnly), qPrintable(slot.key));
            const QByteArray header = icon.read(12);
            QVERIFY(header.startsWith("RIFF") && header.mid(8) == "WEBP");
            ++served;
        }
        QVERIFY(QUrl(manager.iconUrl(QStringLiteral("SM1"))).isLocalFile());
        QVERIFY(QUrl(manager.iconUrl(QStringLiteral("logo"))).isLocalFile());
        QCOMPARE(served, 42); // 10 obligatoires + explorer + agent + 9 interface + 21 SMn affichés

        // La galerie expose l'aperçu extrait du paquet.
        bool listed = false;
        for (const QVariant &t : manager.themes())
            if (t.toMap().value(QStringLiteral("id")).toString() == id) {
                listed = true;
                QVERIFY(QFileInfo(QUrl(t.toMap().value(QStringLiteral("preview")).toString()).toLocalFile()).isFile());
            }
        QVERIFY(listed);
    }

    // Mode « compatible OSAI 21 et 22 » : accepté par OSAI 22 en V21.
    void compatThemeInstalls()
    {
        Recipe r = Recipe::defaults();
        r.meta.id = QStringLiteral("ligt-compat-21");
        r.meta.name = QStringLiteral("LIGT compatible 21");
        r.params.set(QStringLiteral("material"), QStringLiteral("flat"));
        r.params.set(QStringLiteral("osai_version"), QStringLiteral("osai21"));
        r.params.set(QStringLiteral("export_icon_large"), QStringLiteral("256"));
        r.params.set(QStringLiteral("export_icon_small"), QStringLiteral("128"));
        ThemeEngine engine(createCpuRenderer());
        const QString path = m_dir.filePath(r.meta.id + QStringLiteral(".them"));
        const BuildResult b = buildTheme(engine, r, path);
        QVERIFY2(b.ok, qPrintable(b.error));
        OSAI::ThemeManager manager;
        QString id, error;
        QVERIFY2(manager.install(path, &id, &error), qPrintable(error));
        QCOMPARE(manager.themeInfo(id).value(QStringLiteral("shellMajor")).toInt(), osai::kCompatShellMajor);
    }
};

QTEST_MAIN(OsaiAcceptance)
#include "tst_osai_acceptance.moc"
