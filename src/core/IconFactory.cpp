#include "IconFactory.h"

#include "Filters.h"

#include "CpuKernels.h"
#include "Xmb.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFileInfo>
#include <QJsonDocument>
#include <algorithm>
#include <cmath>

namespace ligt {

namespace {

constexpr float kPi = 3.14159265358979f;

fx::float4 f4(const Rgba &c, float w) { return fx::float4(c.r, c.g, c.b, w); }

Rgba lighten(const Rgba &c, float dL)
{
    OkLch l = color::toOkLch(c);
    l.L = std::clamp(l.L + dL, 0.0f, 1.0f);
    return color::fromOkLch(l, c.a);
}

Rgba bilinear(const QImage &img, float u, float v)
{
    const float x = std::clamp(u * img.width() - 0.5f, 0.0f, float(img.width() - 1));
    const float y = std::clamp(v * img.height() - 0.5f, 0.0f, float(img.height() - 1));
    const int x0 = int(x), y0 = int(y), x1 = std::min(x0 + 1, img.width() - 1), y1 = std::min(y0 + 1, img.height() - 1);
    const float tx = x - x0, ty = y - y0;
    auto px = [&](int xx, int yy) { const QRgb p = img.pixel(xx, yy); return color::fromRgb8(qRed(p), qGreen(p), qBlue(p)); };
    const Rgba a = px(x0, y0), b = px(x1, y0), c = px(x0, y1), d = px(x1, y1);
    auto lerp = [](float p, float q, float t) { return p + (q - p) * t; };
    return {lerp(lerp(a.r, b.r, tx), lerp(c.r, d.r, tx), ty), lerp(lerp(a.g, b.g, tx), lerp(c.g, d.g, tx), ty),
            lerp(lerp(a.b, b.b, tx), lerp(c.b, d.b, tx), ty), 1.0f};
}

// Préréglages du composant Metal d'osai-ui (metal.c, metal_fill) : teinte et
// motif par couleur et par thème.
struct MetalPreset {
    fx::float4 params{1.5f, 0.05f, 0.3f, 0.3f};
    fx::float4 tint{1, 1, 1, 0};
    float speed = 1.0f;
    float opacity = 1.0f;
};

MetalPreset metalPreset(const QString &colorKey, bool dark, const Rgba &accent, float themeAmount)
{
    MetalPreset m;
    if (colorKey == QLatin1String("chromatic")) {
        if (dark) {
            m.tint = {0x88 / 255.0f, 0xCC / 255.0f, 1.0f, 0x2E / 255.0f};
            m.params = {2.0f, 0.09f, 0.75f, 0.75f};
        } else {
            m.tint = {0x66 / 255.0f, 0xB0 / 255.0f, 1.0f, 0x99 / 255.0f};
            m.params = {1.5f, 0.05f, 0.6f, 0.6f};
        }
    } else if (colorKey == QLatin1String("silver")) {
        m.tint = {1.0f, 1.0f, 1.0f, dark ? 0x66 / 255.0f : 0x40 / 255.0f};
        m.opacity = dark ? 0.88f : 1.0f;
    } else if (colorKey == QLatin1String("gold")) {
        if (dark) {
            m.tint = {1.0f, 0xCC / 255.0f, 0x55 / 255.0f, 0xCC / 255.0f};
            m.speed = 0.85f;
            m.opacity = 0.92f;
        } else {
            m.tint = {0xF7 / 255.0f, 0xD4 / 255.0f, 0x88 / 255.0f, 0xAA / 255.0f};
        }
    } else {
        // Teinte du thème : « color burn » à la couleur d'accent.
        m.params = {1.6f, 0.06f, 0.45f, 0.45f};
        m.tint = {accent.r, accent.g, accent.b, themeAmount};
    }
    return m;
}

float shapeSD(int kind, float x, float y, float h, float r, float n)
{
    if (kind == 1)
        return fx::sd_rrect(fx::float2(x, y), fx::float2(h, h), r);
    if (kind == 2)
        return std::sqrt(x * x + y * y) - h;
    return fx::sd_squircle(fx::float2(x, y), h, n);
}

} // namespace

IconFactory::IconFactory(const Recipe &recipe, const SolvedPalette &palette, const WallpaperAnalysis *wallpaper,
                         const QImage *backdropSource)
    : m_recipe(recipe), m_palette(palette), m_wall(wallpaper && wallpaper->valid ? wallpaper : nullptr)
{
    if (m_wall)
        m_backdropImage = backdropSource && !backdropSource->isNull() ? backdropSource : &m_wall->working;
    if (m_wall) {
        const QImage &w = *m_backdropImage;
        m_rowMeans.resize(size_t(w.height()));
        for (int y = 0; y < w.height(); ++y) {
            const QRgb *line = reinterpret_cast<const QRgb *>(w.constScanLine(y));
            float r = 0, g = 0, b = 0;
            for (int x = 0; x < w.width(); ++x) {
                r += qRed(line[x]);
                g += qGreen(line[x]);
                b += qBlue(line[x]);
            }
            const float n = 255.0f * w.width();
            m_rowMeans[size_t(y)] = {r / n, g / n, b / n, 1.0f};
        }
    }
}

bool IconFactory::slotEnabled(const IconSlot &slot) const
{
    const ParamValues &p = m_recipe.params;
    switch (slot.group) {
    case SlotGroup::Category: return true;
    case SlotGroup::OptionalCategory:
        return slot.key == QLatin1String("agent") ? p.flag(QStringLiteral("set_agent")) : p.flag(QStringLiteral("set_explorer"));
    case SlotGroup::Interface: return p.flag(QStringLiteral("set_interface"));
    case SlotGroup::Submenu: return p.flag(QStringLiteral("set_submenus"));
    case SlotGroup::Logo: return !m_recipe.logoFile.isEmpty();
    }
    return false;
}

int IconFactory::exportSize(const IconSlot &slot) const
{
    const bool large = slot.displaySize >= 90.0;
    const QString v = m_recipe.params.choice(large ? QStringLiteral("export_icon_large") : QStringLiteral("export_icon_small"));
    return std::max(64, v.toInt());
}

GlyphSource IconFactory::glyphFor(const IconSlot &slot) const
{
    GlyphSource src;
    src.builtin = slot.glyph;
    const auto it = m_recipe.glyphs.find(slot.key);
    if (it != m_recipe.glyphs.end()) {
        if (!it->second.file.isEmpty()) {
            src.builtin.clear();
            src.file = it->second.file;
            src.fromLuminance = it->second.fromLuminance;
        } else if (!it->second.glyph.isEmpty()) {
            src.builtin = it->second.glyph;
        }
    }
    return src;
}

QByteArray IconFactory::fingerprint(const IconSlot &slot, int size) const
{
    QCryptographicHash h(QCryptographicHash::Sha1);
    h.addData(QJsonDocument(m_recipe.params.toJson()).toJson(QJsonDocument::Compact));
    for (int i = 0; i < kTokenCount; ++i)
        h.addData(color::toHex(m_palette.palette.c[size_t(i)]).toUtf8());
    const GlyphSource g = glyphFor(slot);
    h.addData(g.builtin.toUtf8());
    h.addData(g.file.toUtf8());
    if (!g.file.isEmpty())
        h.addData(QByteArray::number(QFileInfo(g.file).lastModified().toMSecsSinceEpoch()));
    h.addData(slot.key.toUtf8());
    h.addData(QByteArray::number(size));
    h.addData(QByteArray::number(m_wall ? qulonglong(m_backdropImage->cacheKey()) : 0ULL));
    return h.result();
}

QImage IconFactory::captureBackdrop(const QRectF &boxNorm, bool horizontal, float adapt, float sigmaDisplay,
                                    double displaySize, int size)
{
    Q_UNUSED(size);
    const QString key = QStringLiteral("%1|%2|%3|%4|%5|%6")
                            .arg(boxNorm.x()).arg(boxNorm.y()).arg(horizontal).arg(adapt).arg(sigmaDisplay).arg(displaySize);
    const auto cached = m_backdrops.constFind(key);
    if (cached != m_backdrops.constEnd())
        return *cached;
    // Texture de 128 × 128 couvrant le canevas et 25 % de marge de chaque côté
    // (la réfraction lit au-delà du bord de la plaque).
    constexpr int B = 128;
    constexpr float pad = 0.25f;
    const QImage &w = *m_backdropImage;
    std::vector<Rgba> cols;
    if (!horizontal) {
        // Icônes de liste : moyenne verticale sur la zone des entrées.
        cols.resize(size_t(w.width()));
        const int y0 = int(m_wall->list.rect.top() * w.height()), y1 = int(m_wall->list.rect.bottom() * w.height());
        for (int x = 0; x < w.width(); ++x) {
            float r = 0, g = 0, b = 0;
            int n = 0;
            for (int y = std::max(0, y0); y < std::min(w.height(), y1); y += 2, ++n) {
                const QRgb p = w.pixel(x, y);
                r += qRed(p);
                g += qGreen(p);
                b += qBlue(p);
            }
            const float d = 255.0f * std::max(1, n);
            cols[size_t(x)] = {r / d, g / d, b / d, 1.0f};
        }
    }
    fx::FloatImage img;
    img.w = img.h = B;
    img.channels = 1;
    std::vector<fx::FloatImage> planes(3, img);
    for (auto &pl : planes)
        pl.px.assign(size_t(B * B), 0.0f);
    for (int j = 0; j < B; ++j) {
        for (int i = 0; i < B; ++i) {
            const float cx = ((i + 0.5f) / B) * (1.0f + 2.0f * pad) - pad;
            const float cy = ((j + 0.5f) / B) * (1.0f + 2.0f * pad) - pad;
            const float u = float(boxNorm.x() + cx * boxNorm.width());
            const float v = float(boxNorm.y() + cy * boxNorm.height());
            const Rgba local = bilinear(w, std::clamp(u, 0.0f, 1.0f), std::clamp(v, 0.0f, 1.0f));
            Rgba avg;
            if (horizontal) {
                const int row = std::clamp(int(v * w.height()), 0, w.height() - 1);
                avg = m_rowMeans[size_t(row)];
            } else {
                const int col = std::clamp(int(u * w.width()), 0, w.width() - 1);
                avg = cols[size_t(col)];
            }
            const size_t k = size_t(j * B + i);
            planes[0].px[k] = local.r + (avg.r - local.r) * adapt;
            planes[1].px[k] = local.g + (avg.g - local.g) * adapt;
            planes[2].px[k] = local.b + (avg.b - local.b) * adapt;
        }
    }
    // Flou exprimé en pixels d'affichage d'OSAI, converti en texels.
    const float sigmaTex = sigmaDisplay / float(displaySize) * float(B) / (1.0f + 2.0f * pad);
    if (sigmaTex > 0.3f)
        for (auto &pl : planes)
            pl = fx::gaussianBlur(pl, sigmaTex);
    QImage out(B, B, QImage::Format_RGBA8888);
    for (int j = 0; j < B; ++j) {
        uchar *line = out.scanLine(j);
        for (int i = 0; i < B; ++i) {
            const size_t k = size_t(j * B + i);
            for (int c = 0; c < 3; ++c)
                line[i * 4 + c] = uchar(std::clamp(planes[size_t(c)].px[k], 0.0f, 1.0f) * 255.0f + 0.5f);
            line[i * 4 + 3] = 255;
        }
    }
    m_backdrops.insert(key, out);
    return out;
}

IconPlan IconFactory::plan(const IconSlot &slot, int size)
{
    IconPlan out;
    out.slot = slot.key;
    const ParamValues &p = m_recipe.params;
    const Palette &pal = m_palette.palette;
    const bool dark = !m_palette.light;
    const float S = float(size);
    const bool large = slot.displaySize >= 90.0;
    fx::IconParams u{};

    // ---- géométrie ----
    const float margin = float(p.real(QStringLiteral("margin")) / 100.0);
    const float h = S * (1.0f - 2.0f * margin) * 0.5f;
    const QString shape = p.choice(QStringLiteral("shape"));
    const int shapeKind = shape == QLatin1String("rounded") ? 1 : shape == QLatin1String("circle") ? 2 : 0;
    const float corner = float(p.real(QStringLiteral("corner")) / 100.0) * 2.0f * h;
    const float n = float(p.real(QStringLiteral("squircle_n")));
    const float cx = S * 0.5f, cy = S * 0.5f;
    u.canvas = {S, 1.0f / S, 1.0f, float(qHash(slot.key) % 9973u)};
    u.shape = {float(shapeKind), h, std::min(corner, h), n};
    u.geo = {cx, cy, std::max(1.0f, float(p.real(QStringLiteral("bevel")) / 100.0) * h), S * margin};
    const float la = float(p.real(QStringLiteral("light_angle"))) * kPi / 180.0f;
    const float le = float(p.real(QStringLiteral("light_elevation"))) * kPi / 180.0f;
    u.light = {std::sin(la), -std::cos(la), std::sin(le), std::cos(le)};
    u.out0 = {1.0f, 1.0f, 0.0f, 0.0f};
    // Filtre classique : pixel art relatif au côté de l'icône.
    const FilterSpec filter = filterSpec(p, FilterTarget::Icons, S);
    u.filter0 = filter.f0;
    u.filterA = filter.dark;
    u.filterB = filter.light;

    // ---- fond derrière l'icône (sur l'écran d'OSAI) ----
    const XmbGeometry ref = XmbGeometry::forSize(QSizeF(1920, 1080));
    const QRectF boxPx = large ? ref.selectedIconBox() : ref.rowIconBox(0);
    const QRectF boxNorm(boxPx.x() / 1920.0, boxPx.y() / 1080.0, boxPx.width() / 1920.0, boxPx.height() / 1080.0);
    Rgba under = color::opaque(pal[Token::BackgroundBase]);
    if (m_wall) {
        const Zone &z = large ? m_wall->categoryRow : m_wall->list;
        under = z.mean;
        // Le voile de lisibilité éclaircit ou assombrit aussi la zone des icônes.
        ZoneSample probe{under, float(boxNorm.center().x()), float(boxNorm.center().y())};
        under = scrimmed(probe, m_palette.scrim);
    }

    // ---- matière ----
    const QString material = p.choice(QStringLiteral("material"));
    const QString baseKey = p.choice(QStringLiteral("base_color"));
    const Rgba base = baseKey == QLatin1String("surface") ? color::opaque(pal[Token::Surface])
                      : baseKey == QLatin1String("custom") ? p.colorValue(QStringLiteral("base_custom"))
                                                           : pal[Token::Accent];
    const Rgba accent = pal[Token::Accent];
    Rgba plateMean = base;
    int kind = 0;
    bool captured = false;
    float blurDisplay = 0.0f;
    const QString backdropMode = p.choice(QStringLiteral("backdrop"));
    const bool wantCapture = (backdropMode != QLatin1String("transparent"))
                             && !(!large && p.flag(QStringLiteral("small_transparent")));
    u.material.y = 1.0f;

    if (material == QLatin1String("metal")) {
        kind = 1;
        const MetalPreset mp = metalPreset(p.choice(QStringLiteral("metal_color")), dark, accent,
                                           float(p.real(QStringLiteral("metal_tint_amount"))));
        u.colA = f4(base, 1.0f);
        u.metal0 = mp.params;
        u.metal1 = {float(p.real(QStringLiteral("metal_distortion"))), float(p.real(QStringLiteral("metal_contour"))),
                    float(p.real(QStringLiteral("metal_angle"))), float(p.real(QStringLiteral("metal_phase"))) * mp.speed};
        const float strength = float(p.real(QStringLiteral("metal_strength")) / 100.0) * mp.opacity;
        const float world = 2.0f * h * float(p.real(QStringLiteral("metal_scale"))) * 1.03f;
        const QString metalType = p.choice(QStringLiteral("metal_type"));
        const int typeIdx = metalType == QLatin1String("ring") ? 2 : metalType == QLatin1String("full") ? 0 : 1;
        const float k = S / float(slot.displaySize); // pixels du canevas par pixel logique d'OSAI
        u.metal2 = {world, strength, float(p.real(QStringLiteral("metal_rim"))), float(typeIdx)};
        u.metalTint = mp.tint;
        // Calques du type Badge (valeurs par défaut du Studio) et anneau du type bouton.
        u.metalBadge = {0.62f, 0.46f, 1.0f, float(p.real(QStringLiteral("metal_core")))};
        u.metalRing = {0.0f, 0.41f, std::max(1.5f * k, float(p.real(QStringLiteral("metal_ring")) / 100.0) * h), k};
        if (typeIdx == 2) // intérieur sombre teinté : l'anneau et le pictogramme métal ressortent
            u.colA = f4(lighten(color::mixOk(color::opaque(pal[Token::BackgroundBase]), base, 0.22f), dark ? 0.04f : -0.25f), 1.0f);
        // Couleur moyenne et éclat : point le plus lumineux du bord (24 points),
        // comme le halo du composant Metal à l'arrêt.
        fx::MetalParams m;
        m.params = u.metal0;
        m.params2 = fx::float4(u.metal1.x, u.metal1.y, u.metal1.z, 0.0f);
        m.tint = u.metalTint;
        m.misc = fx::float4(u.metal1.w, world, 1.0f, 0.0f);
        const fx::float2 box(2.0f * h, 2.0f * h);
        float mr = 0, mg = 0, mb = 0;
        for (int j = 0; j < 5; ++j)
            for (int i = 0; i < 5; ++i) {
                const fx::float3 c = fx::metal_color(m, fx::float2(h * (0.3f + 0.35f * i), h * (0.3f + 0.35f * j)), box);
                mr += c.x;
                mg += c.y;
                mb += c.z;
            }
        const Rgba metalMean{mr / 25, mg / 25, mb / 25, 1.0f};
        plateMean = {base.r + (metalMean.r - base.r) * strength, base.g + (metalMean.g - base.g) * strength,
                     base.b + (metalMean.b - base.b) * strength, 1.0f};
        if (typeIdx == 1) // le pictogramme repose sur le cœur clair
            plateMean = color::mixOk(plateMean, Rgba{1, 1, 1, 1}, 0.75f * u.metalBadge.w);
        else if (typeIdx == 2) // le pictogramme repose sur l'intérieur de la plaque
            plateMean = Rgba{u.colA.x, u.colA.y, u.colA.z, 1.0f};
        u.glyphFloor = {plateMean.r, plateMean.g, plateMean.b, typeIdx == 0 ? 0.7f : 0.0f};
        const float glint = float(p.real(QStringLiteral("metal_glint")));
        if (glint > 0.0f) {
            float best = -1.0f, bx = cx, by = cy - h, tx = 1, ty = 0;
            fx::float3 bestCol(1, 1, 1);
            const float inset = 2.0f * S / float(slot.displaySize);
            for (int step = 0; step < 24; ++step) {
                const float a = (step / 24.0f) * 2.0f * kPi;
                const float dx = std::sin(a), dy = -std::cos(a);
                float lo = 0.0f, hi = h * 1.6f;
                for (int it = 0; it < 24; ++it) {
                    const float mid = 0.5f * (lo + hi);
                    if (shapeSD(shapeKind, dx * mid, dy * mid, h, u.shape.z, n) < -inset)
                        lo = mid;
                    else
                        hi = mid;
                }
                const float px = cx + dx * lo, py = cy + dy * lo;
                const fx::float3 c = fx::metal_color(m, fx::float2(px - (cx - h), py - (cy - h)), box);
                const float l = 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z;
                if (l > best) {
                    best = l;
                    bx = px;
                    by = py;
                    bestCol = c;
                    const float e = 0.5f;
                    const float gx = shapeSD(shapeKind, px - cx + e, py - cy, h, u.shape.z, n) - shapeSD(shapeKind, px - cx - e, py - cy, h, u.shape.z, n);
                    const float gy = shapeSD(shapeKind, px - cx, py - cy + e, h, u.shape.z, n) - shapeSD(shapeKind, px - cx, py - cy - e, h, u.shape.z, n);
                    const float gl = std::max(1e-5f, std::sqrt(gx * gx + gy * gy));
                    tx = -gy / gl;
                    ty = gx / gl;
                }
            }
            const float op = 0.34f + (0.85f - 0.34f) * std::clamp((best - 0.08f) / 0.24f, 0.0f, 1.0f);
            const float perimeterDisplay = 2.0f * kPi * h * float(slot.displaySize) / S;
            const float scale = std::max(perimeterDisplay / 325.66f, 0.3f) * S / float(slot.displaySize);
            u.halo0 = {bx, by, op * 2.0f * glint * strength, 7.8f * scale};
            u.halo1 = {tx, ty, scale, 3.51f};
            const float mx = std::max({bestCol.x, bestCol.y, bestCol.z, 0.001f});
            u.haloCol = {0.65f * bestCol.x / mx + 0.35f, 0.65f * bestCol.y / mx + 0.35f, 0.65f * bestCol.z / mx + 0.35f, 1.0f};
        }
    } else if (material == QLatin1String("liquid")) {
        kind = 2;
        u.colA = f4(accent, float(p.real(QStringLiteral("glass_tint")) / 100.0) * 0.6f);
        u.mat0 = {float(p.real(QStringLiteral("glass_refraction")) / 100.0) * h * 0.5f,
                  float(p.real(QStringLiteral("glass_dispersion")) / 100.0) * 0.6f,
                  float(p.real(QStringLiteral("glass_zoom")) / 100.0),
                  float(p.real(QStringLiteral("glass_brightness")) / 100.0)};
        u.mat1 = {float(p.real(QStringLiteral("glass_specular")) / 100.0) * 0.9f,
                  float(p.real(QStringLiteral("glass_rim")) / 100.0) * 0.85f,
                  float(p.real(QStringLiteral("glass_caustic")) / 100.0) * 0.45f,
                  float(p.real(QStringLiteral("glass_opacity")) / 100.0)};
        u.mat2 = {0.0f, float(p.real(QStringLiteral("glass_edge")) / 100.0), float(p.real(QStringLiteral("glass_shininess"))), 0.0f};
        blurDisplay = float(p.real(QStringLiteral("glass_blur")) / 100.0) * 0.06f * float(slot.displaySize);
        captured = wantCapture;
        const Rgba tint{u.colA.x, u.colA.y, u.colA.z, 1.0f};
        if (captured) {
            const Rgba seen = color::mixOk(under, tint, u.colA.w);
            plateMean = lighten(seen, 0.06f * (1.0f + u.mat0.w));
        } else {
            // Transparence réelle : corps laiteux légèrement teinté par l'accent.
            const Rgba body = color::mixOk(dark ? Rgba{1, 1, 1, 1} : Rgba{0.93f, 0.95f, 1.0f, 1}, accent,
                                           float(p.real(QStringLiteral("glass_tint")) / 100.0));
            u.colA = f4(body, u.colA.w);
            plateMean = color::over(color::withAlpha(body, u.mat1.w), under);
        }
    } else if (material == QLatin1String("frosted")) {
        kind = 3;
        QString tone = p.choice(QStringLiteral("frost_tone"));
        if (tone == QLatin1String("auto"))
            tone = dark ? QStringLiteral("smoke") : QStringLiteral("milk");
        Rgba toneCol{0.97f, 0.98f, 1.0f, 1.0f};
        fx::float4 grad(100 / 255.0f, 242 / 255.0f, 0, 0); // OSAI Fichiers : verre « lait »
        if (tone == QLatin1String("smoke")) {
            toneCol = {0.06f, 0.07f, 0.09f, 1.0f};
            grad = {140 / 255.0f, 245 / 255.0f, 0, 0};
        } else if (tone == QLatin1String("tinted")) {
            toneCol = color::mixOk(accent, Rgba{1, 1, 1, 1}, 0.35f);
            grad = {0.45f, 0.9f, 0, 0};
        }
        const float amount = float(p.real(QStringLiteral("frost_amount")) / 100.0);
        u.colA = f4(toneCol, amount);
        u.mat0 = {float(p.real(QStringLiteral("frost_grain")) / 100.0), float(p.real(QStringLiteral("frost_sheen")) / 100.0),
                  float(p.real(QStringLiteral("frost_hairline")) / 100.0), float(p.real(QStringLiteral("frost_opacity")) / 100.0)};
        u.mat1 = grad;
        blurDisplay = (0.03f + float(p.real(QStringLiteral("frost_blur")) / 100.0) * 0.12f) * float(slot.displaySize);
        captured = wantCapture;
        const float k = std::clamp(0.5f * (grad.x + grad.y) * amount, 0.0f, 1.0f);
        plateMean = captured ? color::mixOk(under, toneCol, k) : color::over(color::withAlpha(toneCol, k * u.mat0.w), under);
    } else if (material == QLatin1String("clear")) {
        kind = 4;
        const Rgba body = dark ? color::mixOk(Rgba{1, 1, 1, 1}, accent, 0.15f) : color::mixOk(Rgba{0.12f, 0.14f, 0.22f, 1}, accent, 0.2f);
        const Rgba edge = dark ? Rgba{0.92f, 0.95f, 1.0f, 1.0f} : color::mixOk(Rgba{0.10f, 0.12f, 0.2f, 1}, accent, 0.25f);
        u.colA = f4(body, float(p.real(QStringLiteral("clear_tint")) / 100.0));
        u.colB = f4(edge, 1.0f);
        u.mat0 = {float(p.real(QStringLiteral("clear_edge")) / 100.0) * 0.6f, float(p.real(QStringLiteral("clear_specular")) / 100.0),
                  float(p.real(QStringLiteral("clear_rim")) / 100.0) * 0.9f, float(p.real(QStringLiteral("clear_caustic")) / 100.0) * 0.5f};
        u.mat2 = {0.0f, 0.0f, 70.0f, 0.0f};
        plateMean = color::over(color::withAlpha(body, u.colA.w + 0.1f), under);
    } else {
        kind = 0;
        const float g = float(p.real(QStringLiteral("flat_gradient")) / 100.0);
        u.colA = f4(lighten(base, g * 0.5f), 1.0f);
        u.colB = f4(lighten(base, -g * 0.5f), 1.0f);
        u.mat0 = {float(p.real(QStringLiteral("flat_rim")) / 100.0), 0.5f, float(p.real(QStringLiteral("flat_gloss")) / 100.0), 0.0f};
        plateMean = base;
    }
    u.material.x = float(kind);
    if (kind == 2 || kind == 3) {
        if (captured && m_wall) {
            const QString mode = backdropMode;
            const bool local = mode == QLatin1String("local");
            const float adapt = local ? 0.0f : float(p.real(QStringLiteral("backdrop_adapt")) / 100.0);
            out.job.backdrop = captureBackdrop(boxNorm, large, adapt, blurDisplay, slot.displaySize, size);
            u.material.z = 1.0f;
            const float pad = 0.25f;
            u.backdrop0 = {1.0f / (S * (1.0f + 2.0f * pad)), 1.0f / (S * (1.0f + 2.0f * pad)), pad / (1.0f + 2.0f * pad),
                           pad / (1.0f + 2.0f * pad)};
        } else if (captured) {
            // Pas de fond importé : dégradé synthétique aux couleurs du thème.
            u.material.z = 2.0f;
            u.synthTop = f4(lighten(color::mixOk(accent, pal[Token::BackgroundBase], 0.55f), 0.08f), 1.0f);
            u.synthBottom = f4(color::mixOk(accent, pal[Token::BackgroundBase], 0.8f), 1.0f);
        } else {
            u.material.z = 0.0f;
        }
    }

    // ---- pictogramme : style et encre opposée ----
    QString style = p.choice(QStringLiteral("glyph_style"));
    if (style == QLatin1String("auto")) {
        const QString mt = p.choice(QStringLiteral("metal_type"));
        style = kind != 1 ? QStringLiteral("ink")
                : mt == QLatin1String("ring") ? QStringLiteral("metal")
                : mt == QLatin1String("full") ? QStringLiteral("engraved")
                                              : QStringLiteral("ink");
    }
    int styleIdx = style == QLatin1String("none")       ? 0
                   : style == QLatin1String("engraved") ? 2
                   : style == QLatin1String("embossed") ? 3
                   : style == QLatin1String("metal")    ? 4
                   : style == QLatin1String("glass")    ? 5
                                                        : 1;
    const QString inkKey = p.choice(QStringLiteral("glyph_ink"));
    Rgba ink;
    if (inkKey == QLatin1String("auto")) {
        // Couleur opposée : la plus contrastée avec la plaque, en privilégiant
        // les couleurs du thème quand elles sont presque aussi bonnes.
        const std::vector<Rgba> palette = {pal[Token::TextPrimary], pal[Token::AccentText], pal[Token::Accent]};
        const std::vector<Rgba> extremes = {Rgba{0.98f, 0.985f, 1.0f, 1.0f}, Rgba{0.07f, 0.08f, 0.11f, 1.0f}};
        float best = 0.0f;
        for (const Rgba &c : extremes) {
            const float k = color::contrast(c, plateMean);
            if (k > best) {
                best = k;
                ink = c;
            }
        }
        for (const Rgba &c : palette) {
            const float k = color::contrast(color::opaque(c), plateMean);
            if (k >= std::min(best * 0.9f, std::max(4.5f, best * 0.75f)) && k >= 3.0f) {
                ink = color::opaque(c);
                break;
            }
        }
    } else if (inkKey == QLatin1String("text")) {
        ink = pal[Token::TextPrimary];
    } else if (inkKey == QLatin1String("accent")) {
        ink = pal[Token::Accent];
    } else if (inkKey == QLatin1String("accent_text")) {
        ink = pal[Token::AccentText];
    } else if (inkKey == QLatin1String("white")) {
        ink = {1, 1, 1, 1};
    } else if (inkKey == QLatin1String("black")) {
        ink = {0, 0, 0, 1};
    } else {
        ink = p.colorValue(QStringLiteral("glyph_custom"));
    }
    ink.a = 1.0f;
    fx::float4 glyphCol = f4(ink, 1.0f);
    if (styleIdx == 2) {
        // Gravure : fond du creux teinté (sombre sur une plaque claire, clair sinon).
        const bool brightPlate = color::luminance(plateMean) > 0.18f;
        const Rgba floorTint = inkKey == QLatin1String("auto") ? (brightPlate ? Rgba{0.04f, 0.05f, 0.08f, 1} : Rgba{1, 1, 1, 1}) : ink;
        const float floorAmount = brightPlate ? (kind == 1 ? 0.8f : 0.66f) : 0.4f;
        glyphCol = f4(floorTint, floorAmount);
        ink = color::mixOk(plateMean, floorTint, floorAmount);
    } else if (styleIdx == 5) {
        glyphCol = f4(ink, 0.55f);
    }
    const float depth = (0.5f + 3.5f * float(p.real(QStringLiteral("glyph_depth")) / 100.0)) * S / 256.0f;
    u.glyph0 = {float(styleIdx), depth, float(p.real(QStringLiteral("glyph_shadow")) / 100.0), 0.0f};
    u.glyphCol = glyphCol;
    if (styleIdx == 4) {
        const MetalPreset mp = metalPreset(p.choice(QStringLiteral("metal_color")), dark, accent,
                                           float(p.real(QStringLiteral("metal_tint_amount"))));
        if (kind != 1) {
            u.metal0 = mp.params;
            u.metal1 = {float(p.real(QStringLiteral("metal_distortion"))), float(p.real(QStringLiteral("metal_contour"))),
                        float(p.real(QStringLiteral("metal_angle"))), float(p.real(QStringLiteral("metal_phase"))) * mp.speed};
            u.metalTint = mp.tint;
        }
        u.glyphMetal = {2.0f * h * float(p.real(QStringLiteral("metal_scale"))) * 0.8f,
                        std::min(1.0f, float(p.real(QStringLiteral("metal_strength")) / 100.0) * mp.opacity * 1.05f),
                        float(p.real(QStringLiteral("metal_rim"))), 0.0f};
        ink = Rgba{0.8f, 0.82f, 0.86f, 1.0f};
    }

    // ---- ombre ----
    u.shadow0 = {float(p.real(QStringLiteral("shadow_offset")) / 100.0) * S, float(p.real(QStringLiteral("shadow_blur")) / 100.0) * S,
                 float(p.real(QStringLiteral("shadow_opacity")) / 100.0), 0.0f};
    u.shadowCol = {0.02f, 0.03f, 0.06f, 1.0f};

    // ---- masque du pictogramme ----
    const float glyphBox = 2.0f * h * float(p.real(QStringLiteral("glyph_scale")) / 100.0);
    const float offset = 2.0f * h * float(p.real(QStringLiteral("glyph_offset")) / 100.0);
    const QRectF box(cx - glyphBox / 2, cy - glyphBox / 2 + offset, glyphBox, glyphBox);
    QString error;
    out.job.glyph = renderGlyphMask(glyphFor(slot), size, box, &error);
    if (out.job.glyph.isNull()) {
        out.error = error;
        out.job.glyph = renderGlyphMask({QStringLiteral("question"), {}, false}, size, box);
    }
    out.job.glyphSoftSigma = depth;
    out.job.params = u;
    out.job.size = size;
    out.plateMean = plateMean;
    out.ink = ink;
    out.glyphStyle = styleIdx;
    out.inkContrast = color::contrast(ink, plateMean);
    return out;
}

float measuredGlyphContrast(const QImage &icon, const QImage &glyphMask, const Rgba &under)
{
    if (icon.isNull() || glyphMask.isNull() || icon.size() != glyphMask.size())
        return 0.0f;
    const QImage img = icon.convertToFormat(QImage::Format_ARGB32);
    const QImage mask = glyphMask.convertToFormat(QImage::Format_Alpha8);
    // Plaque : pixels opaques hors du pictogramme, dans son voisinage.
    double gr = 0, gg = 0, gb = 0, pr = 0, pg = 0, pb = 0;
    int gn = 0, pn = 0;
    const int w = img.width(), h = img.height();
    const int step = std::max(1, w / 128);
    for (int y = 0; y < h; y += step) {
        const QRgb *line = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        const uchar *m = mask.constScanLine(y);
        for (int x = 0; x < w; x += step) {
            const Rgba c = color::over(color::fromRgb8(qRed(line[x]), qGreen(line[x]), qBlue(line[x]), qAlpha(line[x])), under);
            if (m[x] > 242) {
                gr += c.r;
                gg += c.g;
                gb += c.b;
                ++gn;
            } else if (m[x] < 8 && qAlpha(line[x]) > 200) {
                // Seulement près du pictogramme (dans un rayon de 6 % du canevas).
                bool near = false;
                const int rad = std::max(2, w * 6 / 100);
                for (int dy = -rad; dy <= rad && !near; dy += rad)
                    for (int dx = -rad; dx <= rad && !near; dx += rad) {
                        const int xx = std::clamp(x + dx, 0, w - 1), yy = std::clamp(y + dy, 0, h - 1);
                        near = mask.constScanLine(yy)[xx] > 128;
                    }
                if (near) {
                    pr += c.r;
                    pg += c.g;
                    pb += c.b;
                    ++pn;
                }
            }
        }
    }
    if (!gn || !pn)
        return 0.0f;
    const Rgba glyph{float(gr / gn), float(gg / gn), float(gb / gn), 1.0f};
    const Rgba plate{float(pr / pn), float(pg / pn), float(pb / pn), 1.0f};
    return color::contrast(glyph, plate);
}

} // namespace ligt
