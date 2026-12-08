#include "WallpaperFactory.h"

#include "Filters.h"

#include <QImageReader>
#include <algorithm>
#include <cmath>

namespace ligt {

QImage loadWallpaperCropped(const QString &path, double focusX, double focusY, double zoom, QString *error)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize native = reader.size();
    if (native.isValid() && std::max(native.width(), native.height()) > 8192)
        reader.setScaledSize(native.scaled(8192, 8192, Qt::KeepAspectRatio));
    QImage img = reader.read();
    if (img.isNull()) {
        if (error)
            *error = QStringLiteral("Unreadable wallpaper: %1 (%2)").arg(path, reader.errorString());
        return {};
    }
    const double w = img.width(), h = img.height();
    double cw = w, ch = w * 9.0 / 16.0;
    if (ch > h) {
        ch = h;
        cw = h * 16.0 / 9.0;
    }
    zoom = std::clamp(zoom, 1.0, 3.0);
    cw /= zoom;
    ch /= zoom;
    const double cx = std::clamp(focusX * w, cw / 2.0, w - cw / 2.0);
    const double cy = std::clamp(focusY * h, ch / 2.0, h - ch / 2.0);
    const QRect r(int(std::lround(cx - cw / 2.0)), int(std::lround(cy - ch / 2.0)), std::max(1, int(std::lround(cw))),
                  std::max(1, int(std::lround(ch))));
    return img.copy(r.intersected(img.rect())).convertToFormat(QImage::Format_RGBA8888);
}

QSize exportBackgroundSize(const Recipe &recipe)
{
    const QString v = recipe.params.choice(QStringLiteral("export_bg_size"));
    if (v == QLatin1String("3840x2160"))
        return {3840, 2160};
    if (v == QLatin1String("2560x1440"))
        return {2560, 1440};
    return {1920, 1080};
}

QString WallpaperFactory::sourceMode() const
{
    const QString s = m_recipe.params.choice(QStringLiteral("wall_source"));
    if (s == QLatin1String("image") && m_recipe.wallpaperFile.isEmpty())
        return QStringLiteral("aurora");
    return s;
}

WallJob WallpaperFactory::job(const QSize &size, const QImage &cropped, const ScrimSpec *scrim, bool applyFilter) const
{
    const ParamValues &p = m_recipe.params;
    WallJob j;
    j.size = size;
    fx::WallParams &w = j.params;
    w.size = {float(size.width()), float(size.height()), 1.0f / size.width(), 1.0f / size.height()};
    w.adjust = {float(p.real(QStringLiteral("wall_brightness")) / 100.0), float(p.real(QStringLiteral("wall_contrast")) / 100.0),
                float(p.real(QStringLiteral("wall_saturation")) / 100.0), 0.0f};
    const Rgba tint = p.colorValue(QStringLiteral("wall_tint_color"));
    w.tint = {tint.r, tint.g, tint.b, float(p.real(QStringLiteral("wall_tint")) / 100.0)};
    if (scrim) {
        w.scrim = {scrim->amount, scrim->top, scrim->feather, scrim->rightFade};
        w.scrimCol = {scrim->color.r, scrim->color.g, scrim->color.b, scrim->statusAmount};
    } else {
        w.scrim = {0.0f, 0.27f, 0.08f, 0.55f};
    }
    const QString mode = sourceMode();
    const int modeIdx = mode == QLatin1String("gradient") ? 1
                        : mode == QLatin1String("aurora") ? 2
                        : mode == QLatin1String("metal")  ? 3
                        : mode == QLatin1String("bubbles") ? 4
                                                          : 0;
    w.fx = {float(p.real(QStringLiteral("wall_vignette")) / 100.0), float(p.real(QStringLiteral("wall_grain")) / 100.0),
            float(p.integer(QStringLiteral("gen_seed"))), float(modeIdx)};
    // Couleurs des générateurs : teinte choisie, variante claire ou sombre.
    const float hue = float(p.real(QStringLiteral("gen_hue")));
    const bool light = p.choice(QStringLiteral("polarity")) == QLatin1String("light");
    auto lch = [](float L, float C, float h) { return color::fromOkLch({L, C, color::wrapHue(h)}); };
    const Rgba a = light ? lch(0.95f, 0.025f, hue) : lch(0.15f, 0.04f, hue);
    const Rgba b = light ? lch(0.78f, 0.12f, hue) : lch(0.58f, 0.17f, hue);
    const Rgba c = light ? lch(0.84f, 0.10f, hue + 55.0f) : lch(0.52f, 0.16f, hue + 55.0f);
    const Rgba d = light ? lch(0.88f, 0.09f, hue - 45.0f) : lch(0.66f, 0.14f, hue - 45.0f);
    w.genA = {a.r, a.g, a.b, 1.0f};
    w.genB = {b.r, b.g, b.b, 1.0f};
    w.genC = {c.r, c.g, c.b, 1.0f};
    w.genD = {d.r, d.g, d.b, 0.85f};
    w.gen0 = {float(p.real(QStringLiteral("gen_angle"))), float(p.real(QStringLiteral("gen_scale")) / 100.0),
              float(p.real(QStringLiteral("gen_phase"))), float(p.real(QStringLiteral("gen_intensity")) / 100.0)};
    w.metal0 = {1.5f, 0.05f, 0.45f, 0.45f};
    w.metal1 = {0.1f, 0.4f, 90.0f, float(p.real(QStringLiteral("gen_phase")))};
    w.metalTint = {b.r, b.g, b.b, 0.55f};
    w.out0 = {1.0f, 1.0f, 0.0f, 0.0f};
    // Filtre classique : avant le voile de lisibilité, donc avant
    // l'analyse et le calcul des couleurs opposées.
    if (applyFilter) {
        const FilterSpec filter = filterSpec(p, FilterTarget::Wallpaper, float(size.height()));
        w.filter0 = filter.f0;
        w.filterA = filter.dark;
        w.filterB = filter.light;
    }
    if (modeIdx == 0 && !cropped.isNull())
        j.source = cropped;
    else if (modeIdx == 0)
        w.fx.w = 2.0f; // image manquante : aurore
    return j;
}

} // namespace ligt
