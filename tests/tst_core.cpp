// tst_core.cpp — couleurs, contraste, solveur de couleurs opposées, réglages,
// projets JSON.
#include "Color.h"
#include "Palette.h"
#include "PaletteSolver.h"
#include "Params.h"
#include "PreviewComposer.h"
#include "Recipe.h"
#include "WallpaperAnalysis.h"

#include <QFontInfo>
#include <QFontMetricsF>
#include <QPainter>
#include <QTemporaryDir>
#include <QtTest>

using namespace ligt;

namespace {
QImage solidWallpaper(const QColor &c)
{
    QImage img(960, 540, QImage::Format_RGB32);
    img.fill(c);
    return img;
}

// Fond « chargé » : bandes claires et sombres sous toute la zone du XMB.
QImage busyWallpaper()
{
    QImage img(960, 540, QImage::Format_RGB32);
    QPainter p(&img);
    for (int x = 0; x < 960; x += 24)
        p.fillRect(x, 0, 12, 540, QColor(250, 250, 245));
    for (int x = 12; x < 960; x += 24)
        p.fillRect(x, 0, 12, 540, QColor(20, 20, 30));
    return img;
}

QImage colorfulWallpaper()
{
    QImage img(960, 540, QImage::Format_RGB32);
    QPainter p(&img);
    QLinearGradient g(0, 0, 960, 540);
    g.setColorAt(0, QColor(30, 10, 90));
    g.setColorAt(1, QColor(140, 40, 200));
    p.fillRect(img.rect(), g);
    return img;
}
} // namespace

class CoreTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { installPreviewFonts(); }

    // L'aperçu utilise la police d'OSAI intégrée (Ubuntu 0.83), avec de vraies
    // graisses : Medium pour le DemiBold d'OSAI, Bold dessiné par Ubuntu-B.
    void previewFontIsEmbeddedUbuntu()
    {
        QCOMPARE(installPreviewFonts(), 3);
        QCOMPARE(previewFontFamily(), QStringLiteral("Ubuntu"));
        QCOMPARE(previewFontFamily(QStringLiteral("Police absente")), QStringLiteral("Ubuntu"));
        const QString sample = QStringLiteral("Paramètres · Jeux · Musique");
        double advance[3];
        const QFont::Weight weights[3] = {QFont::Normal, QFont::DemiBold, QFont::Bold};
        const QString styles[3] = {QStringLiteral("Regular"), QStringLiteral("Medium"), QStringLiteral("Bold")};
        for (int i = 0; i < 3; ++i) {
            QFont f(QStringLiteral("Ubuntu"));
            f.setPixelSize(30);
            f.setWeight(weights[i]);
            const QFontInfo info(f);
            QCOMPARE(info.family(), QStringLiteral("Ubuntu"));
            QCOMPARE(info.styleName(), styles[i]);
            advance[i] = QFontMetricsF(f).horizontalAdvance(sample);
        }
        QVERIFY2(advance[0] < advance[1] && advance[1] < advance[2],
                 qPrintable(QStringLiteral("chasses %1 / %2 / %3").arg(advance[0]).arg(advance[1]).arg(advance[2])));
    }

    void srgbRoundTrip()
    {
        for (int i = 0; i <= 255; ++i) {
            const float v = i / 255.0f;
            QVERIFY(std::abs(color::toSrgb(color::toLinear(v)) - v) < 1e-4f);
        }
    }

    void oklabRoundTrip()
    {
        const Rgba samples[] = {{1, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}, {0.2f, 0.4f, 0.9f, 1}, {0.5f, 0.5f, 0.5f, 1}};
        for (const Rgba &c : samples) {
            const Rgba back = color::fromOkLabUnclamped(color::toOkLab(c));
            QVERIFY(std::abs(back.r - c.r) < 1e-3f && std::abs(back.g - c.g) < 1e-3f && std::abs(back.b - c.b) < 1e-3f);
        }
        // Une chroma impossible est ramenée dans le gamut sRGB, teinte conservée.
        const Rgba g = color::fromOkLch({0.7f, 0.5f, 150.0f});
        QVERIFY(g.r >= 0 && g.r <= 1 && g.g >= 0 && g.g <= 1 && g.b >= 0 && g.b <= 1);
        QVERIFY(color::hueDistance(color::toOkLch(g).h, 150.0f) < 3.0f);
    }

    void wcagContrast()
    {
        QCOMPARE(qRound(color::contrast(Rgba{0, 0, 0, 1}, Rgba{1, 1, 1, 1}) * 100), 2100);
        // #777777 sur blanc : 4,48:1 (valeur de référence WCAG).
        const float c = color::contrast(*color::fromHex(QStringLiteral("#777777")), Rgba{1, 1, 1, 1});
        QVERIFY(std::abs(c - 4.48f) < 0.02f);
        // Un texte translucide est composé sur son fond avant la mesure.
        const float translucent = color::contrast(Rgba{1, 1, 1, 0.5f}, Rgba{0, 0, 0, 1});
        QVERIFY(translucent < 21.0f && translucent > 4.0f);
    }

    void osaiHexFormat()
    {
        QCOMPARE(color::toHex(Rgba{1, 1, 1, 1}), QStringLiteral("#ffffff"));
        QCOMPARE(color::toHex(Rgba{0, 0, 0, 0.6666667f}), QStringLiteral("#aa000000"));
        const auto argb = color::fromHex(QStringLiteral("#AA543210"));
        QVERIFY(argb);
        QCOMPARE(qRound(argb->a * 255), 0xAA);
        QCOMPARE(qRound(argb->r * 255), 0x54);
        QVERIFY(!color::fromHex(QStringLiteral("#12345")));
        QVERIFY(!color::fromHex(QStringLiteral("red")));
        QVERIFY(!color::fromHex(QStringLiteral("#1234567")));
    }

    void readablePlateRule()
    {
        // Theme.qml : plaque opaque trop proche du texte → 22 % d'opacité.
        Palette p = osaiDefaultDark();
        p[Token::PlateSelected] = *color::fromHex(QStringLiteral("#f0f0f0"));
        QCOMPARE(qRound(effectivePlate(p).a * 100), 22);
        p[Token::PlateSelected] = *color::fromHex(QStringLiteral("#203050"));
        QCOMPARE(qRound(effectivePlate(p).a * 100), 100);
    }

    void solverDarkWallpaper()
    {
        const WallpaperAnalysis a = analyzeWallpaper(solidWallpaper(QColor(10, 14, 30)));
        const SolvedPalette s = solvePalette(PaletteSettings{}, &a);
        QVERIFY(!s.light);
        QVERIFY(color::luminance(s.palette[Token::TextPrimary]) > 0.8f);
        QCOMPARE(s.report.failures(), 0);
        QCOMPARE(s.scrim.amount, 0.0f);
    }

    void solverLightWallpaper()
    {
        const WallpaperAnalysis a = analyzeWallpaper(solidWallpaper(QColor(246, 247, 250)));
        const SolvedPalette s = solvePalette(PaletteSettings{}, &a);
        QVERIFY(s.light);
        QVERIFY(color::luminance(s.palette[Token::TextPrimary]) < 0.1f);
        QCOMPARE(s.report.failures(), 0);
    }

    void solverBusyWallpaperUsesScrim()
    {
        const WallpaperAnalysis a = analyzeWallpaper(busyWallpaper());
        const SolvedPalette s = solvePalette(PaletteSettings{}, &a);
        QVERIFY2(s.scrim.amount > 0.05f, "un fond rayé clair/sombre exige un voile de lisibilité");
        const ContrastResult *items = s.report.find(QStringLiteral("xmb-items"));
        QVERIFY(items && items->passed);
        PaletteSettings off;
        off.scrim = ScrimMode::Off;
        const SolvedPalette noScrim = solvePalette(off, &a);
        QVERIFY(noScrim.report.failures() > 0);
    }

    void solverOppositeHue()
    {
        const WallpaperAnalysis a = analyzeWallpaper(colorfulWallpaper());
        const float wallHue = a.dominantHue();
        QVERIFY(wallHue >= 0.0f);
        const SolvedPalette s = solvePalette(PaletteSettings{}, &a);
        const float accentHue = color::toOkLch(s.palette[Token::Accent]).h;
        QVERIFY2(color::hueDistance(accentHue, wallHue) > 150.0f, "accent opposé à la teinte dominante du fond");
        QCOMPARE(s.report.failures(), 0);
    }

    void pinnedColorIsCorrectedOrKept()
    {
        const WallpaperAnalysis a = analyzeWallpaper(solidWallpaper(QColor(10, 14, 30)));
        PaletteSettings settings;
        settings.pinned[Token::TextPrimary] = Rgba{0.15f, 0.15f, 0.2f, 1}; // illisible sur fond sombre
        const SolvedPalette fixed = solvePalette(settings, &a);
        QVERIFY(fixed.adjustedPins.count(Token::TextPrimary));
        QVERIFY(fixed.report.find(QStringLiteral("xmb-items"))->passed);
        settings.guarantee = false;
        const SolvedPalette kept = solvePalette(settings, &a);
        QCOMPARE(color::toHex(kept.palette[Token::TextPrimary]), color::toHex(Rgba{0.15f, 0.15f, 0.2f, 1}));
        QVERIFY(!kept.report.find(QStringLiteral("xmb-items"))->passed);
    }

    void allLevelsAAA()
    {
        const WallpaperAnalysis a = analyzeWallpaper(colorfulWallpaper());
        PaletteSettings settings;
        settings.level = ContrastLevel::AAA;
        const SolvedPalette s = solvePalette(settings, &a);
        QCOMPARE(s.report.failures(), 0);
    }

    void paramsClampAndVisibility()
    {
        ParamValues v;
        QVERIFY(v.set(QStringLiteral("margin"), 500.0));
        QCOMPARE(v.real(QStringLiteral("margin")), 20.0);
        QVERIFY(!v.set(QStringLiteral("material"), QStringLiteral("plasma")));
        QVERIFY(v.set(QStringLiteral("material"), QStringLiteral("metal")));
        QVERIFY(v.visible(*findParam(QStringLiteral("metal_scale"))));
        QVERIFY(!v.visible(*findParam(QStringLiteral("glass_refraction"))));
        QVERIFY(v.set(QStringLiteral("glyph_style"), QStringLiteral("metal")));
        QVERIFY(v.set(QStringLiteral("material"), QStringLiteral("flat")));
        QVERIFY(v.visible(*findParam(QStringLiteral("metal_scale")))); // OU : pictogramme métal
        QVERIFY(!v.set(QStringLiteral("unknown_key"), 1));
        // Chaque réglage a une valeur par défaut dans ses bornes.
        for (const ParamDesc &d : paramSchema()) {
            if (d.type == ParamType::Real || d.type == ParamType::Int)
                QVERIFY2(d.def >= d.min && d.def <= d.max, qPrintable(d.key));
            if (d.type == ParamType::Choice)
                QVERIFY2(d.def >= 0 && d.def < double(d.choices.size()), qPrintable(d.key));
        }
    }

    void recipeRoundTrip()
    {
        QTemporaryDir dir;
        Recipe r = Recipe::defaults();
        r.meta.id = QStringLiteral("test-roundtrip");
        r.meta.name = QStringLiteral("Aller-retour");
        r.params.set(QStringLiteral("material"), QStringLiteral("frosted"));
        r.params.set(QStringLiteral("frost_amount"), 42);
        r.pins[Token::Accent] = Rgba{1, 0, 0, 1};
        r.glyphs[QStringLiteral("apps")] = GlyphOverride{QStringLiteral("star"), {}, false, false};
        const QString path = dir.filePath(QStringLiteral("p.ligt.json"));
        QVERIFY(r.save(path));
        const auto back = Recipe::load(path);
        QVERIFY(back);
        QCOMPARE(back->meta.id, r.meta.id);
        QCOMPARE(back->params.choice(QStringLiteral("material")), QStringLiteral("frosted"));
        QCOMPARE(back->params.real(QStringLiteral("frost_amount")), 42.0);
        QCOMPARE(color::toHex(back->pins.at(Token::Accent)), QStringLiteral("#ff0000"));
        QCOMPARE(back->glyphs.at(QStringLiteral("apps")).glyph, QStringLiteral("star"));
    }

    void themeIdRules()
    {
        Recipe r = Recipe::defaults();
        r.meta.id = QStringLiteral("original");
        QVERIFY(!r.metaError().isEmpty());
        r.meta.id = QStringLiteral("a");
        QVERIFY(!r.metaError().isEmpty());
        r.meta.id = QStringLiteral("-abc");
        QVERIFY(!r.metaError().isEmpty());
        r.meta.id = QStringLiteral("aurore.v2_bleu-1");
        QVERIFY(r.metaError().isEmpty());
        QCOMPARE(suggestThemeId(QStringLiteral("Été Électrique !")), QStringLiteral("ete-electrique"));
        QCOMPARE(suggestThemeId(QStringLiteral("x")), QStringLiteral("theme-x"));
    }
};

QTEST_MAIN(CoreTests)
#include "tst_core.moc"
