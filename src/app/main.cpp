// LIGT — Logiciel Interne Générateur de Thèmes OSAI (ex-Modulex).
// Application Windows 10/11 x64 : Qt 6 Widgets, rendu des effets par Direct3D 11.
#include "Glyphs.h"
#include "MainWindow.h"
#include "PreviewComposer.h"
#include "RendererFactory.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QPainter>
#include <QPalette>
#include <QStyleFactory>

#if defined(_WIN32)
#include <windows.h>
#include <dwmapi.h>
// Portables à double GPU : demande la carte dédiée (NVIDIA Optimus, AMD
// PowerXpress) ; DXGI choisit de toute façon l'adaptateur « haute performance ».
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace {

QIcon appIcon()
{
    QIcon icon;
    for (int s : {16, 24, 32, 48, 64, 128, 256}) {
        QImage img(s, s, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        QLinearGradient g(0, 0, 0, s);
        g.setColorAt(0, QColor(0x3a, 0x66, 0xf5));
        g.setColorAt(1, QColor(0x1e, 0x47, 0xe1));
        p.setBrush(g);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(s * 0.04, s * 0.04, s * 0.92, s * 0.92), s * 0.24, s * 0.24);
        QImage glyph(s, s, QImage::Format_ARGB32_Premultiplied);
        glyph.fill(Qt::transparent);
        QPainter gp(&glyph);
        ligt::drawBuiltinGlyph(gp, QStringLiteral("palette"), QRectF(s * 0.22, s * 0.22, s * 0.56, s * 0.56));
        gp.end();
        p.drawImage(0, 0, glyph);
        p.end();
        icon.addPixmap(QPixmap::fromImage(img));
    }
    return icon;
}

void applyDarkPalette(QApplication &app)
{
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QPalette p;
    const QColor window(0x15, 0x19, 0x24), base(0x0f, 0x13, 0x1c), text(0xe6, 0xeb, 0xf5), accent(0x1e, 0x47, 0xe1);
    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, window.lighter(115));
    p.setColor(QPalette::ToolTipBase, window.lighter(130));
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::PlaceholderText, QColor(0x8a, 0x94, 0xa8));
    p.setColor(QPalette::Button, window.lighter(120));
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::Highlight, accent);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Link, QColor(0x7d, 0xa2, 0xff));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x6c, 0x74, 0x86));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x6c, 0x74, 0x86));
    app.setPalette(p);
}

} // namespace

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("OSAI"));
    QApplication::setApplicationName(QStringLiteral("LIGT"));
    QApplication::setApplicationDisplayName(QStringLiteral("LIGT"));
    QApplication::setApplicationVersion(QStringLiteral(LIGT_VERSION));
    applyDarkPalette(app);
    app.setWindowIcon(appIcon());
    ligt::installPreviewFonts(); // police d'OSAI pour l'aperçu

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Logiciel Interne Générateur de Thèmes OSAI"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({QStringLiteral("renderer"),
                      QStringLiteral("auto (GPU haute performance), eco (GPU économe), warp ou cpu."),
                      QStringLiteral("moteur"), QStringLiteral("auto")});
    parser.addOption({QStringLiteral("smoke-test"),
                      QStringLiteral("Test de fumée : capture la fenêtre après le premier aperçu, puis quitte."),
                      QStringLiteral("capture.png")});
    parser.addPositionalArgument(QStringLiteral("fichier"), QStringLiteral("Projet .ligt.json ou Them .them à ouvrir."));
    parser.process(app);

    ligt::MainWindow window(ligt::rendererPreferenceFromString(parser.value(QStringLiteral("renderer"))));
#if defined(_WIN32)
    // Barre de titre sombre (Windows 10 20H1+ / 11), assortie à l'interface.
    const BOOL dark = TRUE;
    DwmSetWindowAttribute(reinterpret_cast<HWND>(window.winId()), 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
#endif
    window.show();
    if (!parser.positionalArguments().isEmpty())
        window.openPath(parser.positionalArguments().first());
    if (parser.isSet(QStringLiteral("smoke-test")))
        window.smokeTest(parser.value(QStringLiteral("smoke-test")));
    return app.exec();
}
